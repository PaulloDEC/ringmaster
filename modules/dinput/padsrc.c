/* See padsrc.h.
 * PlayStation controllers: found through the raw input device list, opened as plain HID devices
 * and read with overlapped reads. Nothing is ever written to them, so other programs using the
 * same controller aren't disturbed; whichever report form they have switched it to is understood. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "padsrc.h"
#include "dspad.h"

void (*padsrc_log)(const char *fmt, ...);
#define LOG(...) do { if (padsrc_log) padsrc_log(__VA_ARGS__); } while (0)
#define RESCAN_MS 1000
#define SWITCH_MS 500       /* the one in use must have been let go this long before another takes over */

typedef struct { int live; pad_kind kind; pad_raw s; ULONGLONG busy; } Source;

/* ------------------------------------------------------------------ XInput */
typedef struct { DWORD packet; pad_raw g; } xi_state;         /* layout of XINPUT_STATE */
typedef DWORD (WINAPI *PFN_XGet)(DWORD, xi_state *);
static PFN_XGet g_xget;
static int g_xidx = -1;

static void xi_open(void)
{
    static const char *dll[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3 && !g_xget; i++) {
        HMODULE m = LoadLibraryA(dll[i]);
        if (m) g_xget = (PFN_XGet)(void *)GetProcAddress(m, "XInputGetState");
        if (g_xget) LOG("[pad] using %s", dll[i]);
    }
    if (!g_xget) LOG("[pad] no XInput on this PC; only PlayStation controllers will work");
}

static void xi_read(Source *o, int scan)
{
    xi_state s; memset(&s, 0, sizeof s);
    o->live = 0;
    if (!g_xget) return;
    if (g_xidx >= 0) {
        if (g_xget((DWORD)g_xidx, &s) == 0) o->live = 1;
        else { LOG("[pad] controller %d disconnected", g_xidx + 1); g_xidx = -1; scan = 1; }
    }
    if (g_xidx < 0 && scan)                                   /* asking about empty slots is slow */
        for (int i = 0; i < 4 && !o->live; i++) if (g_xget((DWORD)i, &s) == 0) { g_xidx = i; o->live = 1; LOG("[pad] controller %d connected", i + 1); }
    if (o->live) o->s = s.g;
}

/* ------------------------------------------------------------- PlayStation */
typedef struct { USHORT Usage, UsagePage, InputReportByteLength, OutputReportByteLength, FeatureReportByteLength, rest[27]; } Caps;   /* HIDP_CAPS */
typedef BOOLEAN (WINAPI *PFN_GetPre)(HANDLE, void **);
typedef BOOLEAN (WINAPI *PFN_FreePre)(void *);
typedef LONG (WINAPI *PFN_GetCaps)(void *, Caps *);
typedef BOOLEAN (WINAPI *PFN_NumBuf)(HANDLE, ULONG);

#define MAX_DS 4
typedef struct {
    HANDLE h; OVERLAPPED ov; BYTE *buf; DWORD len; ds_model model; int pending, refused; Source *src;
    char path[MAX_PATH];
} Ds;
static Ds g_ds[MAX_DS];

#ifdef PADSRC_TEST              /* test/wine/padsrc_test.c: a pipe stands in for the controller */
extern const char *padsrc_test_path; extern ds_model padsrc_test_model; extern DWORD padsrc_test_len;
#endif

static int hid_length(HANDLE h, DWORD *len)
{
#ifdef PADSRC_TEST
    if (padsrc_test_len) { *len = padsrc_test_len; return 1; }
#endif
    static int tried; static PFN_GetPre gp; static PFN_FreePre fp; static PFN_GetCaps gc; static PFN_NumBuf nb;
    if (!tried) {
        tried = 1;
        HMODULE m = LoadLibraryA("hid.dll");
        if (m) {
            gp = (PFN_GetPre)(void *)GetProcAddress(m, "HidD_GetPreparsedData"); fp = (PFN_FreePre)(void *)GetProcAddress(m, "HidD_FreePreparsedData");
            gc = (PFN_GetCaps)(void *)GetProcAddress(m, "HidP_GetCaps"); nb = (PFN_NumBuf)(void *)GetProcAddress(m, "HidD_SetNumInputBuffers");
        }
    }
    void *pre = NULL; Caps c; memset(&c, 0, sizeof c);
    if (!gp || !fp || !gc || !gp(h, &pre)) return 0;
    LONG st = gc(pre, &c); fp(pre);
    if (st != 0x00110000 /* HIDP_STATUS_SUCCESS */ || c.InputReportByteLength < 10) return 0;
    if (nb) nb(h, 64);
    *len = c.InputReportByteLength;
    return 1;
}

static void ds_close(Ds *d)
{
    if (d->h) {
        DWORD n;
        if (d->pending) { CancelIo(d->h); GetOverlappedResult(d->h, &d->ov, &n, TRUE); }
        CloseHandle(d->h); CloseHandle(d->ov.hEvent); HeapFree(GetProcessHeap(), 0, d->buf);
        LOG("[pad] PlayStation controller disconnected");
    }
    Source *s = d->src; memset(d, 0, sizeof *d); d->src = s; s->live = 0;
}

static void ds_add(const char *path, ds_model model)
{
    Ds *d = NULL;
    for (int i = 0; i < MAX_DS; i++) if (g_ds[i].path[0] && !lstrcmpiA(g_ds[i].path, path)) { if (g_ds[i].h) return; d = &g_ds[i]; }
    for (int i = 0; i < MAX_DS && !d; i++) if (!g_ds[i].path[0]) d = &g_ds[i];
    if (!d) return;
    int again = d->refused;
    lstrcpynA(d->path, path, sizeof d->path); d->model = model; d->refused = 1;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if (h == INVALID_HANDLE_VALUE) { if (!again) LOG("[pad] a PlayStation controller is there but can't be opened (error %lu): another program may hold it", GetLastError()); return; }
    DWORD len = 0;
    if (!hid_length(h, &len)) { if (!again) LOG("[pad] a PlayStation controller gave no report size"); CloseHandle(h); return; }
    d->h = h; d->len = len; d->refused = 0;
    d->buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
    d->ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    LOG("[pad] PlayStation %s controller connected (%lu-byte reports)", model == DS_PS5 ? "5" : "4", len);
}

static void ds_scan(void)
{
    UINT n = 0; char seen[MAX_DS] = { 0 };
    RAWINPUTDEVICELIST *l = NULL;
    if (GetRawInputDeviceList(NULL, &n, sizeof *l) == 0 && n) {
        n += 8; l = HeapAlloc(GetProcessHeap(), 0, n * sizeof *l);
        UINT got = l ? GetRawInputDeviceList(l, &n, sizeof *l) : (UINT)-1;
        for (UINT i = 0; got != (UINT)-1 && i < got; i++) {
            if (l[i].dwType != RIM_TYPEHID) continue;
            RID_DEVICE_INFO info; UINT cb = sizeof info; info.cbSize = sizeof info;
            if (GetRawInputDeviceInfoA(l[i].hDevice, RIDI_DEVICEINFO, &info, &cb) == (UINT)-1) continue;
            ds_model m = ds_model_of(info.hid.dwVendorId, info.hid.dwProductId);
            if (m == DS_NONE || info.hid.usUsagePage != 1 || (info.hid.usUsage != 5 && info.hid.usUsage != 4)) continue;
            char path[MAX_PATH] = ""; cb = sizeof path;
            if (GetRawInputDeviceInfoA(l[i].hDevice, RIDI_DEVICENAME, path, &cb) == (UINT)-1 || !path[0]) continue;
            ds_add(path, m);
            for (int k = 0; k < MAX_DS; k++) if (!lstrcmpiA(g_ds[k].path, path)) seen[k] = 1;
        }
        if (l) HeapFree(GetProcessHeap(), 0, l);
        if (got == (UINT)-1) return;
    }
#ifdef PADSRC_TEST
    { if (padsrc_test_path) { ds_add(padsrc_test_path, padsrc_test_model); for (int k = 0; k < MAX_DS; k++) if (!lstrcmpiA(g_ds[k].path, padsrc_test_path)) seen[k] = 1; } }
#endif
    for (int k = 0; k < MAX_DS; k++) if (g_ds[k].path[0] && !seen[k]) ds_close(&g_ds[k]);    /* gone from the list */
}

static void ds_read(Ds *d)
{
    for (int k = 0; d->h && k < 64; k++) {                   /* everything that has arrived; the newest counts */
        DWORD n = 0; int done;
        if (!d->pending) {
            ResetEvent(d->ov.hEvent);
            done = ReadFile(d->h, d->buf, d->len, &n, &d->ov);
            if (!done && GetLastError() != ERROR_IO_PENDING) { ds_close(d); return; }
            d->pending = 1;
        }
        if (!GetOverlappedResult(d->h, &d->ov, &n, FALSE)) {
            if (GetLastError() == ERROR_IO_INCOMPLETE) return;
            d->pending = 0; ds_close(d); return;
        }
        d->pending = 0;
        pad_raw s; int r = ds_decode(d->model, d->buf, (int)n, &s);
        if (r > 0) { d->src->s = s; d->src->live = 1; }
        else if (r < 0) d->src->live = 0;
    }
}

/* --------------------------------------------------------------- choosing */
static int big(int v) { return v > 10000 || v < -10000; }
static int touched(const pad_raw *s) { return s->buttons || s->lt > 40 || s->rt > 40 || big(s->lx) || big(s->ly) || big(s->rx) || big(s->ry); }

pad_kind padsrc_read(pad_raw *out)
{
    static Source src[1 + MAX_DS]; static int cur = -1, started; static ULONGLONG next;
    ULONGLONG t = GetTickCount64();
    if (!started) {
        started = 1; xi_open();
        src[0].kind = PAD_XBOX;
        for (int i = 0; i < MAX_DS; i++) { src[1 + i].kind = PAD_PS; g_ds[i].src = &src[1 + i]; }
    }
    int scan = t >= next;
    if (scan) { next = t + RESCAN_MS; ds_scan(); }
    xi_read(&src[0], scan);
    for (int i = 0; i < MAX_DS; i++) ds_read(&g_ds[i]);
    for (int i = 0; i <= MAX_DS; i++) if (src[i].live && touched(&src[i].s)) src[i].busy = t;
    if (cur >= 0 && !src[cur].live) cur = -1;
    for (int i = 0; i <= MAX_DS; i++) {
        if (!src[i].live || i == cur) continue;
        if (cur < 0 || (src[i].busy == t && t - src[cur].busy > SWITCH_MS)) cur = i;
    }
    memset(out, 0, sizeof *out);
    if (cur < 0) return PAD_NONE;
    *out = src[cur].s;
    return src[cur].kind;
}
