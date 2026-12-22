/*
 * IDirectInputDevice2A wrapper.
 *
 * Everything forwards to the real device. Extra behaviour:
 *  - setup calls (SetDataFormat, SetProperty, SetCooperativeLevel, ...) are logged
 *  - for the mouse, every "drain" is logged. The engine (client.exe 1.13,
 *    0x1cd4321) reads the mouse one event per GetDeviceData call and loops
 *    until a call returns 0 events, once per frame; one such loop = one drain.
 *  - optional MouseCoalesce: on the first read of a drain, fetch everything the
 *    real device has buffered, merge consecutive movement events per axis, and
 *    hand the merged events to the engine one at a time.
 */
#include "proxy.h"
#include "coalesce.h"
#include "rawmouse.h"
#include "precisetime.h"
#include "wheel.h"
#include "pad.h"
#include "keynames.h"
#include <stdio.h>

static const GUID kIID_IUnknown       = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID kIID_DeviceA        = {0x5944E680,0xC92E,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kIID_Device2A       = {0x5944E682,0xC92E,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};

#define MAX_OBJS   64
#define QUEUE_CAP  1024
#define SUM_SLOTS  16

typedef struct {
    IDirectInputDevice2AVtbl *lpVtbl;
    LONG ref;
    IDirectInputDevice2A *real;
    int kind;                       /* 1 mouse, 2 keyboard, 0 other */
    const char *tag;

    /* data format, as last set by the game */
    int nobj; DWORD fmtFlags;
    DWORD objOfs[MAX_OBJS], objType[MAX_OBJS];

    /* coalescing queue */
    co_event q[QUEUE_CAP]; int qhead, qlen;
    HRESULT qhr;                    /* DI_BUFFEROVERFLOW to report once, else DI_OK */

    /* drain statistics */
    int drainActive;
    unsigned long drainIdx;
    double tStart, tPrevStart;
    long backlog;
    int calls, raw, delivered, ovf;
    long sums[SUM_SLOTS];
    DWORD tsFirst, tsLast, maxGap; int haveTs;
    /* once-per-second summary after the per-drain log limit */
    double sumT0; unsigned long sDrains; double sMaxDt; long sEv, sMaxBacklog; int sOvf;

    unsigned long acquires, stateCalls;

    /* Raw Input mouse source */
    int useRaw;                     /* raw input registered and enabled */
    int rawFallback;                /* gave up on raw input, using DirectInput data */
    int rawAnnounced;
    unsigned long diFlushed;        /* DirectInput events discarded while on raw input */
    DWORD seq;

    wheel_state wheel;
    unsigned long wheelDrain;       /* drainIdx + 1 of the drain that has had its wheel step */
} ProxyDev;

static IDirectInputDevice2AVtbl g_devVtbl;

static ProxyDev *PD(void *This) { return (ProxyDev *)This; }

/* ------------------------------------------------------------ helpers */
static int is_axis_cb(uint32_t ofs, void *ctx)
{
    ProxyDev *d = (ProxyDev *)ctx;
    for (int i = 0; i < d->nobj; i++)
        if (d->objOfs[i] == ofs) return (d->objType[i] & DIDFT_AXIS) != 0;
    return 0;
}

static int can_coalesce(ProxyDev *d)
{
    if (!g_coalesce || d->kind != 1 || !(d->fmtFlags & DIDF_RELAXIS)) return 0;
    for (int i = 0; i < d->nobj; i++) if (d->objType[i] & DIDFT_AXIS) return 1;
    return 0;
}

static void prop_name(REFGUID g, char *out, size_t n)
{
    ULONG_PTR v = (ULONG_PTR)g;
    if (v < 0x10000) {   /* DIPROP_* are small integers, not real GUIDs: never dereference */
        const char *nm = v == 1 ? "BUFFERSIZE" : v == 2 ? "AXISMODE" : v == 3 ? "GRANULARITY" :
                         v == 4 ? "RANGE" : v == 5 ? "DEADZONE" : v == 6 ? "SATURATION" :
                         v == 7 ? "FFGAIN" : v == 8 ? "FFLOAD" : v == 9 ? "AUTOCENTER" : v == 10 ? "CALIBRATIONMODE" : "?";
        snprintf(out, n, "DIPROP_%s(%lu)", nm, (unsigned long)v);
    } else guid_str(g, out, n);
}

static void log_prop(ProxyDev *d, const char *op, REFGUID g, const DIPROPHEADER *h, HRESULT hr)
{
    char nm[64]; prop_name(g, nm, sizeof nm);
    if (!h) { logf_("[%s] %s(%s, NULL) -> 0x%08lX", d->tag, op, nm, (unsigned long)hr); return; }
    if (h->dwSize >= sizeof(DIPROPHEADER) + 4)
        logf_("[%s] %s(%s, obj=%lu how=%lu, dword=%lu) -> 0x%08lX", d->tag, op, nm,
              (unsigned long)h->dwObj, (unsigned long)h->dwHow,
              (unsigned long)((const DIPROPDWORD *)h)->dwData, (unsigned long)hr);
    else
        logf_("[%s] %s(%s, size=%lu) -> 0x%08lX", d->tag, op, nm, (unsigned long)h->dwSize, (unsigned long)hr);
}

/* ------------------------------------------------------ drain logging */
static void drain_begin(ProxyDev *d)
{
    d->drainActive = 1;
    d->tPrevStart = d->tStart;
    d->tStart = now_ms();
    d->calls = d->raw = d->delivered = d->ovf = 0;
    for (int i = 0; i < SUM_SLOTS; i++) d->sums[i] = 0;
    d->haveTs = 0; d->maxGap = 0;
    /* How many events are waiting right now? (peek, nothing removed) */
    DWORD n = INFINITE;
    HRESULT hr = d->real->lpVtbl->GetDeviceData(d->real, sizeof(DIDEVICEOBJECTDATA), NULL, &n, DIGDD_PEEK);
    d->backlog = SUCCEEDED(hr) ? (long)n : -1;
    if (hr == DI_BUFFEROVERFLOW) d->ovf++;
    /* plus anything still sitting in our own coalescing queue */
    if (d->backlog >= 0 && d->qlen > d->qhead) d->backlog += d->qlen - d->qhead;
}

static void note_events(ProxyDev *d, const DIDEVICEOBJECTDATA *ev, DWORD n)
{
    for (DWORD i = 0; i < n; i++) {
        DWORD ofs = ev[i].dwOfs;
        if (ofs / 4 < SUM_SLOTS && is_axis_cb(ofs, d)) d->sums[ofs / 4] += (LONG)ev[i].dwData;
        if (d->haveTs) {
            DWORD gap = ev[i].dwTimeStamp - d->tsLast;
            if (gap > d->maxGap && gap < 0x80000000u) d->maxGap = gap;
        } else { d->tsFirst = ev[i].dwTimeStamp; d->haveTs = 1; }
        d->tsLast = ev[i].dwTimeStamp;
    }
    d->delivered += (int)n;
}

/* Counters for Ringmaster's frame monitor (renderer), read through RingmasterMouseCounters. */
static volatile unsigned long g_ctr_drains, g_ctr_moving;
__declspec(dllexport) void __cdecl RingmasterMouseCounters(unsigned long *drains, unsigned long *moving,
                                                            unsigned long *reports)
{
    if (drains) *drains = g_ctr_drains;
    if (moving) *moving = g_ctr_moving;
    if (reports) *reports = rm_total_reports();
}

static void drain_end(ProxyDev *d, HRESULT hr)
{
    d->drainActive = 0;
    {
        int mv = 0;
        for (int i = 0; i < SUM_SLOTS; i++) if (d->sums[i]) mv = 1;
        g_ctr_drains++;
        if (mv) g_ctr_moving++;
    }
    double dt = d->drainIdx ? d->tStart - d->tPrevStart : 0.0;
    double took = now_ms() - d->tStart;
    if (d->drainIdx < (unsigned long)g_drainLogMax) {
        char sums[160]; int p = 0; sums[0] = 0;
        for (int i = 0; i < SUM_SLOTS && p < (int)sizeof sums - 20; i++)
            if (d->sums[i]) p += snprintf(sums + p, sizeof sums - p, " ofs%d=%+ld", i * 4, d->sums[i]);
        long lag = d->haveTs ? (long)(pt_tick() - d->tsLast) : -1;
        logf_("[mouse] drain %lu dt=%.1fms took=%.2fms backlog=%ld calls=%d raw=%d given=%d%s ts=%s%lu..%lu gap=%lums lag=%ldms ovf=%d%s",
              d->drainIdx, dt, took, d->backlog, d->calls, d->raw, d->delivered,
              sums[0] ? sums : " (no movement)",
              d->haveTs ? "" : "-", d->haveTs ? (unsigned long)d->tsFirst : 0UL,
              d->haveTs ? (unsigned long)d->tsLast : 0UL, (unsigned long)d->maxGap, lag, d->ovf,
              FAILED(hr) ? " (ended by error)" : "");
        if (d->drainIdx + 1 == (unsigned long)g_drainLogMax)
            logf_("[mouse] per-drain log limit reached; switching to one summary line per second");
        d->sumT0 = now_ms();
    } else {
        d->sDrains++; d->sEv += d->delivered; d->sOvf += d->ovf;
        if (dt > d->sMaxDt) d->sMaxDt = dt;
        if (d->backlog > d->sMaxBacklog) d->sMaxBacklog = d->backlog;
        double t = now_ms();
        if (t - d->sumT0 >= 1000.0) {
            logf_("[mouse] 1s summary: drains=%lu events=%ld maxDt=%.1fms maxBacklog=%ld ovf=%d",
                  d->sDrains, d->sEv, d->sMaxDt, d->sMaxBacklog, d->sOvf);
            d->sumT0 = t; d->sDrains = 0; d->sEv = 0; d->sMaxDt = 0; d->sMaxBacklog = 0; d->sOvf = 0;
        }
    }
    d->drainIdx++;
}

/* Offset of the game's data-format object for a given DirectInput object
 * instance (SysMouse: X=0, Y=1, wheel=2, buttons=3..7), or -1 if the game
 * didn't include it in its format. */
static long ofs_for_instance(ProxyDev *d, DWORD inst, int wantAxis)
{
    for (int i = 0; i < d->nobj; i++) {
        DWORD t = d->objType[i];
        int isAxis = (t & DIDFT_AXIS) != 0, isButton = (t & DIDFT_BUTTON) != 0;
        if (DIDFT_GETINSTANCE(t) == inst && (wantAxis ? isAxis : isButton)) return (long)d->objOfs[i];
    }
    return -1;
}

/* One wheel step per frame at most, as its own event (see wheel.h). refill runs more than once
 * per frame, so the frame's step is taken on the first. */
static void wheel_step(ProxyDev *d)
{
    if (d->wheelDrain == d->drainIdx + 1) return;
    d->wheelDrain = d->drainIdx + 1;
    int s = wheel_frame(&d->wheel);
    long ofs = ofs_for_instance(d, RM_WHEEL, 1);
    if (!s || ofs < 0 || d->qlen >= QUEUE_CAP) return;
    co_event *e = &d->q[d->qlen++];
    e->dwOfs = (uint32_t)ofs; e->dwData = (uint32_t)(s * WHEEL_EVENT);
    e->dwTimeStamp = pt_tick(); e->dwSequence = ++d->seq;
}

static int raw_ready(ProxyDev *d)
{
    return d->kind == 1 && d->useRaw && !d->rawFallback && d->nobj > 0 && (d->fmtFlags & DIDF_RELAXIS);
}

/* Raw Input path: DirectInput is only asked whether the mouse is acquired
 * (and its buffer emptied); the movement itself comes from Raw Input. */
static HRESULT refill_raw(ProxyDev *d)
{
    static rm_record recs[QUEUE_CAP];
    static co_event evs[QUEUE_CAP];
    DWORD n = INFINITE;
    HRESULT hr = d->real->lpVtbl->GetDeviceData(d->real, sizeof(DIDEVICEOBJECTDATA), NULL, &n, 0);
    if (FAILED(hr)) return hr;                 /* not acquired / input lost: let the engine handle it */
    if (n != INFINITE) d->diFlushed += n;
    if (rm_total_reports() == 0 && d->diFlushed > 300) {
        d->rawFallback = 1;
        logf_("[raw] no raw input received but DirectInput has had %lu events: falling back to DirectInput",
              d->diFlushed);
        return DI_OK;
    }
    int nr = rm_take(recs, QUEUE_CAP), ne = 0;
    if (nr && !d->rawAnnounced) { d->rawAnnounced = 1; logf_("[raw] first raw mouse data received; mouse now driven by Raw Input"); }
    for (int i = 0; i < nr && ne < QUEUE_CAP; i++) {
        if (recs[i].kind == RM_WHEEL) { wheel_add(&d->wheel, recs[i].value); continue; }
        long ofs = recs[i].kind <= RM_WHEEL ? ofs_for_instance(d, recs[i].kind, 1)
                                            : ofs_for_instance(d, recs[i].kind, 0);
        if (ofs < 0) continue;
        evs[ne].dwOfs = (uint32_t)ofs;
        evs[ne].dwData = (uint32_t)recs[i].value;
        evs[ne].dwTimeStamp = 0;
        evs[ne].dwSequence = ++d->seq;
        ne++;
    }
    d->raw += ne;
    d->qhead = 0;
    d->qlen = co_coalesce(evs, ne, d->q, QUEUE_CAP, is_axis_cb, d);
    DWORD now = pt_tick();                     /* same clock the engine reads for its frame (see refill) */
    for (int i = 0; i < d->qlen; i++) d->q[i].dwTimeStamp = now;
    wheel_step(d);
    return DI_OK;
}

/* Pull everything the real device has buffered, coalesce into our queue. */
static HRESULT refill(ProxyDev *d)
{
    if (raw_ready(d)) return refill_raw(d);
    static co_event raw[QUEUE_CAP];   /* only ever touched from the game's input thread */
    int nraw = 0;
    HRESULT result = DI_OK;
    for (;;) {
        DWORD n = (DWORD)(QUEUE_CAP - nraw);
        if (n == 0) break;
        if (n > 64) n = 64;
        HRESULT hr = d->real->lpVtbl->GetDeviceData(d->real, sizeof(DIDEVICEOBJECTDATA),
                                                    (LPDIDEVICEOBJECTDATA)&raw[nraw], &n, 0);
        if (FAILED(hr)) { if (nraw == 0) return hr; break; }
        if (hr == DI_BUFFEROVERFLOW) { result = DI_BUFFEROVERFLOW; d->ovf++; }
        nraw += (int)n;
        if (n == 0) break;
    }
    d->raw += nraw;
    d->qhead = 0;
    {   /* wheel movement goes through the same pacing as with Raw Input */
        long wo = ofs_for_instance(d, RM_WHEEL, 1); int k = 0;
        for (int i = 0; i < nraw; i++) {
            if (wo >= 0 && raw[i].dwOfs == (uint32_t)wo) wheel_add(&d->wheel, (int32_t)raw[i].dwData);
            else raw[k++] = raw[i];
        }
        nraw = k;
    }
    d->qlen = co_coalesce(raw, nraw, d->q, QUEUE_CAP, is_axis_cb, d);
    if (g_coalesce == 2 && d->qlen > 0) {
        /* Retime: the engine (client.exe 0x1cd42c3) reads GetTickCount() just
         * before polling the devices and remembers it as the frame's "now".
         * Its per-axis rate filter measures each event against the previous
         * frame's "now". Stamping this frame's events with the same clock
         * reading makes the measured span exactly one frame, so the filter
         * outputs exactly the movement that arrived (with InputRate <= ~1). */
        DWORD now = pt_tick();
        for (int i = 0; i < d->qlen; i++) d->q[i].dwTimeStamp = now;
    }
    wheel_step(d);
    return result;
}

/* --------------------------------------------------------- IUnknown */
static HRESULT WINAPI D_QueryInterface(IDirectInputDevice2A *This, REFIID riid, void **ppv)
{
    ProxyDev *d = PD(This);
    if (IsEqualGUID(riid, &kIID_IUnknown) || IsEqualGUID(riid, &kIID_DeviceA) || IsEqualGUID(riid, &kIID_Device2A)) {
        InterlockedIncrement(&d->ref); *ppv = This;
        return S_OK;
    }
    char g[64]; guid_str(riid, g, sizeof g);
    HRESULT hr = d->real->lpVtbl->QueryInterface(d->real, riid, ppv);
    logf_("[%s] QueryInterface(%s) -> real, hr=0x%08lX (NOT wrapped)", d->tag, g, (unsigned long)hr);
    return hr;
}

static ULONG WINAPI D_AddRef(IDirectInputDevice2A *This) { return (ULONG)InterlockedIncrement(&PD(This)->ref); }

static ULONG WINAPI D_Release(IDirectInputDevice2A *This)
{
    ProxyDev *d = PD(This);
    LONG r = InterlockedDecrement(&d->ref);
    if (r == 0) {
        logf_("[%s] released", d->tag);
        d->real->lpVtbl->Release(d->real);
        HeapFree(GetProcessHeap(), 0, d);
    }
    return (ULONG)r;
}

/* ---------------------------------------------- logged / modified methods */
static HRESULT WINAPI D_SetProperty(IDirectInputDevice2A *This, REFGUID g, LPCDIPROPHEADER h)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->SetProperty(d->real, g, h);
    log_prop(d, "SetProperty", g, h, hr);
    return hr;
}

static HRESULT WINAPI D_GetProperty(IDirectInputDevice2A *This, REFGUID g, LPDIPROPHEADER h)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->GetProperty(d->real, g, h);
    log_prop(d, "GetProperty", g, h, hr);
    return hr;
}

static HRESULT WINAPI D_SetDataFormat(IDirectInputDevice2A *This, LPCDIDATAFORMAT f)
{
    ProxyDev *d = PD(This);
    HRESULT hr;
    if (d->kind == 1 && f && f->rgodf && f->dwNumObjs <= MAX_OBJS && f->dwObjSize == sizeof(DIOBJECTDATAFORMAT)) {
        /* The wheel and the extra buttons may be ones Windows' mouse doesn't list (see
           D_EnumObjects); marked optional, it leaves them out instead of refusing the format. */
        DIOBJECTDATAFORMAT o[MAX_OBJS]; DIDATAFORMAT g = *f;
        CopyMemory(o, f->rgodf, f->dwNumObjs * sizeof o[0]);
        for (DWORD i = 0; i < f->dwNumObjs; i++)
            if (((o[i].dwType & DIDFT_BUTTON) && DIDFT_GETINSTANCE(o[i].dwType) >= RM_BUTTON0 + 2) ||
                ((o[i].dwType & DIDFT_AXIS) && DIDFT_GETINSTANCE(o[i].dwType) == RM_WHEEL)) o[i].dwType |= 0x80000000u;
        g.rgodf = o;
        hr = d->real->lpVtbl->SetDataFormat(d->real, &g);
    } else hr = d->real->lpVtbl->SetDataFormat(d->real, f);
    if (!f) { logf_("[%s] SetDataFormat(NULL) -> 0x%08lX", d->tag, (unsigned long)hr); return hr; }
    logf_("[%s] SetDataFormat(flags=0x%lX dataSize=%lu objs=%lu) -> 0x%08lX", d->tag,
          (unsigned long)f->dwFlags, (unsigned long)f->dwDataSize, (unsigned long)f->dwNumObjs, (unsigned long)hr);
    if (SUCCEEDED(hr)) {
        d->fmtFlags = f->dwFlags;
        d->nobj = 0;
        for (DWORD i = 0; i < f->dwNumObjs && f->rgodf; i++) {
            const DIOBJECTDATAFORMAT *o = &f->rgodf[i];
            if (d->nobj < MAX_OBJS) { d->objOfs[d->nobj] = o->dwOfs; d->objType[d->nobj] = o->dwType; d->nobj++; }
            char g[64] = "NULL"; if (o->pguid) guid_str(o->pguid, g, sizeof g);
            logf_("[%s]   obj %lu: ofs=%lu type=0x%08lX%s flags=0x%lX guid=%s", d->tag, (unsigned long)i,
                  (unsigned long)o->dwOfs, (unsigned long)o->dwType,
                  (o->dwType & DIDFT_AXIS) ? " (axis)" : (o->dwType & DIDFT_BUTTON) ? " (button)" : "",
                  (unsigned long)o->dwFlags, g);
        }
        d->qhead = d->qlen = 0;
        if (d->kind == 1) logf_("[mouse] coalescing %s", can_coalesce(d) ? "ON for this format" : "off");
    }
    return hr;
}

static HRESULT WINAPI D_SetCooperativeLevel(IDirectInputDevice2A *This, HWND h, DWORD fl)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->SetCooperativeLevel(d->real, h, fl);
    if (d->kind == 1 && SUCCEEDED(hr)) rm_set_foreground_window(h);
    pad_set_window(h);
    logf_("[%s] SetCooperativeLevel(hwnd=%p, flags=0x%lX%s%s%s%s) -> 0x%08lX", d->tag, (void *)h, (unsigned long)fl,
          (fl & DISCL_EXCLUSIVE) ? " EXCLUSIVE" : "", (fl & DISCL_NONEXCLUSIVE) ? " NONEXCLUSIVE" : "",
          (fl & DISCL_FOREGROUND) ? " FOREGROUND" : "", (fl & DISCL_BACKGROUND) ? " BACKGROUND" : "",
          (unsigned long)hr);
    return hr;
}

static HRESULT WINAPI D_Acquire(IDirectInputDevice2A *This)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->Acquire(d->real);
    d->acquires++;
    if (d->kind == 1 && d->useRaw && hr == DI_OK) { rm_clear(); d->qhead = d->qlen = 0; }  /* drop stale movement */
    if (d->acquires <= 50 || d->acquires % 100 == 0)
        logf_("[%s] Acquire #%lu -> 0x%08lX", d->tag, d->acquires, (unsigned long)hr);
    return hr;
}

static HRESULT WINAPI D_Unacquire(IDirectInputDevice2A *This)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->Unacquire(d->real);
    logf_("[%s] Unacquire -> 0x%08lX", d->tag, (unsigned long)hr);
    d->qhead = d->qlen = 0;
    return hr;
}

static HRESULT WINAPI D_GetDeviceState(IDirectInputDevice2A *This, DWORD cb, LPVOID data)
{
    ProxyDev *d = PD(This);
    HRESULT hr = d->real->lpVtbl->GetDeviceState(d->real, cb, data);
    if (d->stateCalls++ == 0) logf_("[%s] first GetDeviceState(size=%lu) -> 0x%08lX", d->tag, (unsigned long)cb, (unsigned long)hr);
    return hr;
}

static HRESULT WINAPI D_GetDeviceData(IDirectInputDevice2A *This, DWORD cb, LPDIDEVICEOBJECTDATA rg,
                                      LPDWORD pn, DWORD fl)
{
    ProxyDev *d = PD(This);
    if (d->kind != 1) return d->real->lpVtbl->GetDeviceData(d->real, cb, rg, pn, fl);

    int unusual = (cb != sizeof(DIDEVICEOBJECTDATA) || !rg || !pn || fl != 0);
    if (!d->drainActive) drain_begin(d);
    d->calls++;

    HRESULT hr;
    if (!unusual && (raw_ready(d) || can_coalesce(d))) {
        hr = DI_OK;
        if (d->qhead >= d->qlen) {
            hr = refill(d);
            if (FAILED(hr)) { *pn = 0; drain_end(d, hr); return hr; }
            if (hr == DI_BUFFEROVERFLOW) d->qhr = DI_BUFFEROVERFLOW;
        }
        DWORD want = *pn, give = 0;
        while (give < want && d->qhead < d->qlen) {
            const co_event *e = &d->q[d->qhead++];
            rg[give].dwOfs = e->dwOfs; rg[give].dwData = e->dwData;
            rg[give].dwTimeStamp = e->dwTimeStamp; rg[give].dwSequence = e->dwSequence;
            give++;
        }
        *pn = give;
        hr = d->qhr; d->qhr = DI_OK;
    } else {
        hr = d->real->lpVtbl->GetDeviceData(d->real, cb, rg, pn, fl);
        if (hr == DI_BUFFEROVERFLOW) d->ovf++;
        if (SUCCEEDED(hr) && pn && rg && cb == sizeof(DIDEVICEOBJECTDATA)) d->raw += (int)*pn;
    }

    if (SUCCEEDED(hr) && pn && rg && cb == sizeof(DIDEVICEOBJECTDATA)) note_events(d, rg, *pn);
    if (FAILED(hr) || !pn || *pn == 0) drain_end(d, hr);
    return hr;
}

/* ----------------------------------------------------- plain forwards */
#define R(d) ((d)->real)
static HRESULT WINAPI D_GetCapabilities(IDirectInputDevice2A *T, LPDIDEVCAPS c)
{ ProxyDev *d = PD(T); HRESULT hr = R(d)->lpVtbl->GetCapabilities(R(d), c);
  if (SUCCEEDED(hr) && c) logf_("[%s] GetCapabilities: axes=%lu buttons=%lu povs=%lu flags=0x%lX", d->tag,
      (unsigned long)c->dwAxes, (unsigned long)c->dwButtons, (unsigned long)c->dwPOVs, (unsigned long)c->dwFlags);
  return hr; }
/* Names. The engine finds the key or button for a binding by comparing its name with each object's
 * (client.exe 0x1cd5c60), and Windows gives the names in its own display language, so on, say, a
 * German PC "Space" in the game's files matched nothing. The real names go first; then, for a
 * plain listing (flags 0, which is what binding uses), the English names of the same keys. The
 * menu's "press a key" tracking lists with flags 0x1f and builds a data format from the result,
 * so it must see every object once: it gets no second names.
 * The mouse also gets the wheel and buttons 0-4 if Windows' own list is shorter: Raw Input reads
 * them whatever DirectInput says. */
typedef struct { LPDIENUMDEVICEOBJECTSCALLBACKA cb; LPVOID ref; int stopped, n; unsigned btn; int wheel;
                 DIDEVICEOBJECTINSTANCEA *all; int nall; } ObjCtx;
static BOOL CALLBACK obj_tramp(LPCDIDEVICEOBJECTINSTANCEA o, LPVOID v)
{
    ObjCtx *c = (ObjCtx *)v; int inst = DIDFT_GETINSTANCE(o->dwType);
    c->n++;
    if ((o->dwType & DIDFT_BUTTON) && inst >= RM_BUTTON0 && inst < RM_BUTTON0 + 5) c->btn |= 1u << (inst - RM_BUTTON0);
    if ((o->dwType & DIDFT_AXIS) && inst == RM_WHEEL) c->wheel = 1;
    if (c->all && c->nall < 256) c->all[c->nall++] = *o;
    BOOL r = c->cb(o, c->ref);
    if (r == DIENUM_STOP) c->stopped = 1;
    return r;
}
static int obj_extra(ObjCtx *c, int wheel, int n, DWORD fl)
{
    static const GUID zaxis  = {0xA36D02E2,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
    static const GUID button = {0xA36D02F0,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
    DIDEVICEOBJECTINSTANCEA o; ZeroMemory(&o, sizeof o); o.dwSize = sizeof o;
    if (wheel) { o.guidType = zaxis; o.dwOfs = 8; o.dwType = DIDFT_RELAXIS | DIDFT_MAKEINSTANCE(RM_WHEEL); lstrcpynA(o.tszName, "Wheel", MAX_PATH); }
    else { o.guidType = button; o.dwOfs = 12 + (DWORD)n; o.dwType = DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(RM_BUTTON0 + n); wsprintfA(o.tszName, "Button %d", n); }
    if ((fl & 0xFF) && !(o.dwType & fl & 0xFF)) return 0;
    if (c->cb(&o, c->ref) == DIENUM_STOP) c->stopped = 1;
    return 1;
}
static HRESULT WINAPI D_EnumObjects(IDirectInputDevice2A *T, LPDIENUMDEVICEOBJECTSCALLBACKA cb, LPVOID r, DWORD f)
{
    ProxyDev *d = PD(T);
    ObjCtx c; ZeroMemory(&c, sizeof c); c.cb = cb; c.ref = r;
    if (f == 0 && (d->kind == 1 || d->kind == 2)) c.all = (DIDEVICEOBJECTINSTANCEA *)HeapAlloc(GetProcessHeap(), 0, 256 * sizeof *c.all);
    HRESULT hr = R(d)->lpVtbl->EnumObjects(R(d), obj_tramp, &c, f);
    if (SUCCEEDED(hr) && d->kind == 1) {
        if (!c.stopped && !c.wheel) obj_extra(&c, 1, 0, f);
        for (int b = 0; b < 5 && !c.stopped; b++) if (!(c.btn & (1u << b))) obj_extra(&c, 0, b, f);
    }
    if (SUCCEEDED(hr) && c.all && !c.stopped) {
        for (int i = 0; i < c.nall && !c.stopped; i++) {
            DIDEVICEOBJECTINSTANCEA o = c.all[i]; int inst = DIDFT_GETINSTANCE(o.dwType);
            if (d->kind == 2) {
                for (int k = 0; k < N_KEY_NAMES && !c.stopped; k++) {
                    if (k_key_names[k].dik != inst || !lstrcmpiA(k_key_names[k].name, c.all[i].tszName)) continue;
                    lstrcpynA(o.tszName, k_key_names[k].name, MAX_PATH);
                    if (cb(&o, r) == DIENUM_STOP) c.stopped = 1;
                }
            } else {
                char nm[32] = "";
                if ((o.dwType & DIDFT_AXIS) && inst == RM_WHEEL) lstrcpynA(nm, "Wheel", sizeof nm);
                else if ((o.dwType & DIDFT_BUTTON) && inst >= RM_BUTTON0 && inst < RM_BUTTON0 + 5) wsprintfA(nm, "Button %d", inst - RM_BUTTON0);
                if (!nm[0] || !lstrcmpiA(nm, c.all[i].tszName)) continue;
                lstrcpynA(o.tszName, nm, MAX_PATH);
                if (cb(&o, r) == DIENUM_STOP) c.stopped = 1;
            }
        }
    }
    if (c.all) HeapFree(GetProcessHeap(), 0, c.all);
    static int logs;
    if (logs++ < 12) logf_("[%s] EnumObjects(flags=0x%lX): %d objects%s -> 0x%08lX", d->tag, (unsigned long)f, c.n, c.stopped ? " (match)" : "", (unsigned long)hr);
    return hr;
}
static HRESULT WINAPI D_SetEventNotification(IDirectInputDevice2A *T, HANDLE h)
{ return R(PD(T))->lpVtbl->SetEventNotification(R(PD(T)), h); }
static HRESULT WINAPI D_GetObjectInfo(IDirectInputDevice2A *T, LPDIDEVICEOBJECTINSTANCEA p, DWORD o, DWORD h)
{ return R(PD(T))->lpVtbl->GetObjectInfo(R(PD(T)), p, o, h); }
static HRESULT WINAPI D_GetDeviceInfo(IDirectInputDevice2A *T, LPDIDEVICEINSTANCEA p)
{ return R(PD(T))->lpVtbl->GetDeviceInfo(R(PD(T)), p); }
static HRESULT WINAPI D_RunControlPanel(IDirectInputDevice2A *T, HWND h, DWORD f)
{ return R(PD(T))->lpVtbl->RunControlPanel(R(PD(T)), h, f); }
static HRESULT WINAPI D_Initialize(IDirectInputDevice2A *T, HINSTANCE hi, DWORD v, REFGUID g)
{ return R(PD(T))->lpVtbl->Initialize(R(PD(T)), hi, v, g); }
static HRESULT WINAPI D_CreateEffect(IDirectInputDevice2A *T, REFGUID g, LPCDIEFFECT e, LPDIRECTINPUTEFFECT *pe, LPUNKNOWN u)
{ return R(PD(T))->lpVtbl->CreateEffect(R(PD(T)), g, e, pe, u); }
static HRESULT WINAPI D_EnumEffects(IDirectInputDevice2A *T, LPDIENUMEFFECTSCALLBACKA cb, LPVOID r, DWORD t)
{ return R(PD(T))->lpVtbl->EnumEffects(R(PD(T)), cb, r, t); }
static HRESULT WINAPI D_GetEffectInfo(IDirectInputDevice2A *T, LPDIEFFECTINFOA p, REFGUID g)
{ return R(PD(T))->lpVtbl->GetEffectInfo(R(PD(T)), p, g); }
static HRESULT WINAPI D_GetForceFeedbackState(IDirectInputDevice2A *T, LPDWORD p)
{ return R(PD(T))->lpVtbl->GetForceFeedbackState(R(PD(T)), p); }
static HRESULT WINAPI D_SendForceFeedbackCommand(IDirectInputDevice2A *T, DWORD f)
{ return R(PD(T))->lpVtbl->SendForceFeedbackCommand(R(PD(T)), f); }
static HRESULT WINAPI D_EnumCreatedEffectObjects(IDirectInputDevice2A *T, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK cb, LPVOID r, DWORD f)
{ return R(PD(T))->lpVtbl->EnumCreatedEffectObjects(R(PD(T)), cb, r, f); }
static HRESULT WINAPI D_Escape(IDirectInputDevice2A *T, LPDIEFFESCAPE e)
{ return R(PD(T))->lpVtbl->Escape(R(PD(T)), e); }
static HRESULT WINAPI D_Poll(IDirectInputDevice2A *T)
{ return R(PD(T))->lpVtbl->Poll(R(PD(T))); }
static HRESULT WINAPI D_SendDeviceData(IDirectInputDevice2A *T, DWORD cb, LPCDIDEVICEOBJECTDATA rg, LPDWORD pn, DWORD f)
{ return R(PD(T))->lpVtbl->SendDeviceData(R(PD(T)), cb, rg, pn, f); }

static IDirectInputDevice2AVtbl g_devVtbl = {
    .QueryInterface = D_QueryInterface, .AddRef = D_AddRef, .Release = D_Release,
    .GetCapabilities = D_GetCapabilities, .EnumObjects = D_EnumObjects,
    .GetProperty = D_GetProperty, .SetProperty = D_SetProperty,
    .Acquire = D_Acquire, .Unacquire = D_Unacquire,
    .GetDeviceState = D_GetDeviceState, .GetDeviceData = D_GetDeviceData,
    .SetDataFormat = D_SetDataFormat, .SetEventNotification = D_SetEventNotification,
    .SetCooperativeLevel = D_SetCooperativeLevel, .GetObjectInfo = D_GetObjectInfo,
    .GetDeviceInfo = D_GetDeviceInfo, .RunControlPanel = D_RunControlPanel,
    .Initialize = D_Initialize, .CreateEffect = D_CreateEffect, .EnumEffects = D_EnumEffects,
    .GetEffectInfo = D_GetEffectInfo, .GetForceFeedbackState = D_GetForceFeedbackState,
    .SendForceFeedbackCommand = D_SendForceFeedbackCommand,
    .EnumCreatedEffectObjects = D_EnumCreatedEffectObjects, .Escape = D_Escape,
    .Poll = D_Poll, .SendDeviceData = D_SendDeviceData,
};

/* ------------------------------------------------------------ factory */
LPDIRECTINPUTDEVICEA wrap_device(LPDIRECTINPUTDEVICEA real, int kind)
{
    IDirectInputDevice2A *r2 = NULL;
    HRESULT hr = real->lpVtbl->QueryInterface(real, &kIID_Device2A, (void **)&r2);
    if (FAILED(hr) || !r2) {
        logf_("  device has no IDirectInputDevice2A (hr=0x%08lX); not wrapped", (unsigned long)hr);
        return real;
    }
    real->lpVtbl->Release(real);          /* r2 now holds the reference */
    ProxyDev *d = (ProxyDev *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d);
    if (!d) { logf_("  out of memory; not wrapped"); return (LPDIRECTINPUTDEVICEA)r2; }
    d->lpVtbl = &g_devVtbl; d->ref = 1; d->real = r2; d->kind = kind;
    d->tag = kind == 1 ? "mouse" : kind == 2 ? "keyboard" : "device";
    d->qhr = DI_OK;
    if (kind == 1 && g_mouseRaw) {
        d->useRaw = rm_start();
        logf_("[mouse] Raw Input source %s", d->useRaw ? "enabled" : "unavailable, using DirectInput");
    }
    return (LPDIRECTINPUTDEVICEA)d;
}
