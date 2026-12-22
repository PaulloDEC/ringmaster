/* See joydev.h. How the engine uses it (client.exe 1.13):
 *  - bind (0x1cd5550): EnumObjects, matching an object by name; axis range from DIPROP_RANGE;
 *  - then SetDataFormat with one 4-byte slot per bound object, BUFFERSIZE, Acquire, GetDeviceState;
 *  - every frame (0x1cd4220): Poll, then up to 64 events from GetDeviceData. Button releases are
 *    applied after the frame's bindings, so down + up in one batch still counts as a press.
 * Look axes: the game adds AxisYaw / AxisPitch x c_JoySensitivity x 0.1 x 0.05 radians to the view
 * every frame, without the frame time (cshell 0x200e4971), so turning would depend on the frame
 * rate. The axis value sent here is the angle for this frame (speed x frame time) turned round
 * through that formula, which makes the speed the same at any frame rate. */
#include "joydev.h"
#include "pad.h"
#include "precisetime.h"
#include <stdio.h>
#include <math.h>

const GUID kGUID_RmPad = {0x52494E47,0x4D53,0x5445,{0x52,0x50,0x41,0x44,0x00,0x00,0x00,0x01}};
static const GUID kIID_IUnknown = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID kIID_DeviceA  = {0x5944E680,0xC92E,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kIID_Device2A = {0x5944E682,0xC92E,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kUnknown = {0xA36D02F3,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kButton = {0xA36D02F0,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};

#define AXIS_MAX   60000        /* axis units; the config's "scale" line makes 1000 of them 1.0 */
#define AXIS_UNIT  1000.0
#define MAX_FMT    64
#define MAX_EV     64

typedef struct {
    IDirectInputDevice2AVtbl *lpVtbl;
    LONG ref;
    int nfmt; DWORD ofs[MAX_FMT]; int obj[MAX_FMT];  /* 0/1 = look axes, 2 + n = button n, -1 none */
    uint32_t delivered; LONG axis[2];
    DIDEVICEOBJECTDATA q[MAX_EV]; int qh, qn;
    double last; DWORD seq;
} JoyDev;
#define JD(p) ((JoyDev *)(p))

static HRESULT WINAPI J_QueryInterface(IDirectInputDevice2A *T, REFIID r, void **ppv)
{
    if (IsEqualGUID(r, &kIID_IUnknown) || IsEqualGUID(r, &kIID_DeviceA) || IsEqualGUID(r, &kIID_Device2A)) {
        InterlockedIncrement(&JD(T)->ref); *ppv = T; return S_OK;
    }
    *ppv = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI J_AddRef(IDirectInputDevice2A *T) { return (ULONG)InterlockedIncrement(&JD(T)->ref); }
static ULONG WINAPI J_Release(IDirectInputDevice2A *T)
{
    LONG r = InterlockedDecrement(&JD(T)->ref);
    if (r == 0) { logf_("[pad] joystick device released"); HeapFree(GetProcessHeap(), 0, T); }
    return (ULONG)r;
}

static HRESULT WINAPI J_GetCapabilities(IDirectInputDevice2A *T, LPDIDEVCAPS c)
{
    (void)T;
    if (!c) return E_POINTER;
    c->dwFlags = DIDC_ATTACHED | DIDC_POLLEDDEVICE;
    c->dwDevType = DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_GAMEPAD << 8);
    c->dwAxes = 2; c->dwButtons = PB_COUNT; c->dwPOVs = 0;
    return DI_OK;
}

static void obj_instance(int o, DIDEVICEOBJECTINSTANCEA *d)
{
    DWORD size = d->dwSize ? d->dwSize : sizeof *d;
    ZeroMemory(d, sizeof *d); d->dwSize = size;
    if (o < 2) {
        /* Not GUID_XAxis / GUID_YAxis: the engine matches "##x-axis" by that type (0x1cd5c60), and the
         * game's default.cfg binds the joystick's ##x-axis / ##y-axis to stepping and walking, which
         * would then sit on the look stick whenever the launcher's own lines are missing. */
        d->guidType = kUnknown;
        d->dwOfs = (DWORD)o * 4;                          /* as in c_dfDIJoystick */
        d->dwType = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(o);
        lstrcpynA(d->tszName, o ? PAD_AXIS_Y : PAD_AXIS_X, MAX_PATH);
    } else {
        int b = o - 2;
        d->guidType = kButton;
        d->dwOfs = 0x30 + (DWORD)b;
        d->dwType = DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(b);
        lstrcpynA(d->tszName, pad_button_name[b], MAX_PATH);
    }
}

static HRESULT WINAPI J_EnumObjects(IDirectInputDevice2A *T, LPDIENUMDEVICEOBJECTSCALLBACKA cb, LPVOID ref, DWORD fl)
{
    (void)T;
    DWORD want = fl & 0xFF;
    for (int o = 0; o < 2 + PB_COUNT; o++) {
        DIDEVICEOBJECTINSTANCEA d; ZeroMemory(&d, sizeof d); obj_instance(o, &d);
        if (want && !(d.dwType & want)) continue;
        if (cb(&d, ref) == DIENUM_STOP) break;
    }
    return DI_OK;
}

static HRESULT WINAPI J_GetProperty(IDirectInputDevice2A *T, REFGUID g, LPDIPROPHEADER h)
{
    (void)T;
    ULONG_PTR p = (ULONG_PTR)g;
    if (!h) return E_POINTER;
    if (p == 4 /* RANGE */ && h->dwSize >= sizeof(DIPROPRANGE)) { ((DIPROPRANGE *)h)->lMin = -AXIS_MAX; ((DIPROPRANGE *)h)->lMax = AXIS_MAX; return DI_OK; }
    if (p == 1 /* BUFFERSIZE */ && h->dwSize >= sizeof(DIPROPDWORD)) { ((DIPROPDWORD *)h)->dwData = MAX_EV; return DI_OK; }
    if ((p == 5 || p == 3) && h->dwSize >= sizeof(DIPROPDWORD)) { ((DIPROPDWORD *)h)->dwData = p == 3; return DI_OK; }
    return DIERR_UNSUPPORTED;
}
static HRESULT WINAPI J_SetProperty(IDirectInputDevice2A *T, REFGUID g, LPCDIPROPHEADER h) { (void)T; (void)g; (void)h; return DI_OK; }

static HRESULT WINAPI J_Acquire(IDirectInputDevice2A *T) { JD(T)->last = 0; return DI_OK; }
static HRESULT WINAPI J_Unacquire(IDirectInputDevice2A *T) { JD(T)->qh = JD(T)->qn = 0; return DI_OK; }

static HRESULT WINAPI J_GetDeviceState(IDirectInputDevice2A *T, DWORD cb, LPVOID data)
{
    JoyDev *j = JD(T);
    if (!data) return E_POINTER;
    ZeroMemory(data, cb);
    for (int i = 0; i < j->nfmt; i++) {
        if (j->obj[i] < 0) continue;
        if (j->obj[i] < 2) { if (j->ofs[i] + 4 <= cb) *(LONG *)((BYTE *)data + j->ofs[i]) = j->axis[j->obj[i]]; }
        else if (j->ofs[i] < cb) ((BYTE *)data)[j->ofs[i]] = (j->delivered & PBIT(j->obj[i] - 2)) ? 0x80 : 0;
    }
    return DI_OK;
}

static void put(JoyDev *j, int obj, DWORD data)
{
    for (int i = 0; i < j->nfmt; i++) {
        if (j->obj[i] != obj || j->qn >= MAX_EV) continue;
        DIDEVICEOBJECTDATA *e = &j->q[j->qn++];
        e->dwOfs = j->ofs[i]; e->dwData = data; e->dwTimeStamp = pt_tick(); e->dwSequence = ++j->seq;
        return;
    }
}

/* called by the engine once per frame, just before it reads the events */
static HRESULT WINAPI J_Poll(IDirectInputDevice2A *T)
{
    JoyDev *j = JD(T);
    double t = now_ms(), dt = j->last > 0 ? (t - j->last) / 1000.0 : 0;
    j->last = t;
    if (dt > 0.1) dt = 0.1;                     /* a stall mustn't fling the view round */
    j->qh = j->qn = 0;
    uint32_t now, tapped; float vx, vy;
    pad_take(&now, &tapped, &vx, &vy);
    pad_event ev[2 * PB_COUNT];
    int n = pad_events(&j->delivered, now, tapped, ev);
    for (int i = 0; i < n; i++) put(j, 2 + ev[i].button, ev[i].down ? 0x80 : 0);

    LONG want[2] = { 0, 0 };
    if (vx != 0 || vy != 0) {
        float sens; int inv; pad_game_look(&sens, &inv);
        double k = dt * 3.14159265358979 / 180.0 / (0.1 * 0.05 * sens) * AXIS_UNIT;
        double a = vx * k, b = vy * k * (inv ? -1 : 1);     /* the game's mouse invert turns this axis too */
        want[0] = (LONG)(a > AXIS_MAX ? AXIS_MAX : a < -AXIS_MAX ? -AXIS_MAX : a);
        want[1] = (LONG)(b > AXIS_MAX ? AXIS_MAX : b < -AXIS_MAX ? -AXIS_MAX : b);
    }
    for (int a = 0; a < 2; a++) if (want[a] != j->axis[a]) { j->axis[a] = want[a]; put(j, a, (DWORD)want[a]); }
    return DI_OK;
}

static HRESULT WINAPI J_GetDeviceData(IDirectInputDevice2A *T, DWORD cb, LPDIDEVICEOBJECTDATA rg, LPDWORD pn, DWORD fl)
{
    JoyDev *j = JD(T);
    if (!pn || cb < sizeof(DIDEVICEOBJECTDATA)) return DIERR_INVALIDPARAM;
    DWORD give = 0; int h = j->qh;
    while (give < *pn && h < j->qn) { if (rg) rg[give] = j->q[h]; h++; give++; }
    if (!(fl & DIGDD_PEEK)) j->qh = h;
    *pn = give;
    return DI_OK;
}

static HRESULT WINAPI J_SetDataFormat(IDirectInputDevice2A *T, LPCDIDATAFORMAT f)
{
    JoyDev *j = JD(T);
    if (!f) return E_POINTER;
    j->nfmt = 0; j->qh = j->qn = 0;
    for (DWORD i = 0; i < f->dwNumObjs && f->rgodf && j->nfmt < MAX_FMT; i++) {
        DWORD t = f->rgodf[i].dwType; int inst = DIDFT_GETINSTANCE(t), o = -1;
        /* the generic format set when the device is opened has "any instance"; the engine ignores
           events until it has bound something, and then every object is named exactly */
        if ((t & DIDFT_AXIS) && inst < 2) o = inst;
        else if ((t & DIDFT_BUTTON) && !(t & DIDFT_AXIS) && inst < PB_COUNT) o = 2 + inst;
        if (o < 0) continue;
        j->ofs[j->nfmt] = f->rgodf[i].dwOfs; j->obj[j->nfmt++] = o;
    }
    logf_("[pad] SetDataFormat: %lu objects, %d in use", (unsigned long)f->dwNumObjs, j->nfmt);
    return DI_OK;
}

static HRESULT WINAPI J_SetEventNotification(IDirectInputDevice2A *T, HANDLE h) { (void)T; (void)h; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_SetCooperativeLevel(IDirectInputDevice2A *T, HWND h, DWORD fl)
{ (void)T; (void)fl; pad_set_window(h); logf_("[pad] joystick opened by the game"); return DI_OK; }
static HRESULT WINAPI J_GetObjectInfo(IDirectInputDevice2A *T, LPDIDEVICEOBJECTINSTANCEA d, DWORD obj, DWORD how)
{
    (void)T;
    if (!d) return E_POINTER;
    for (int o = 0; o < 2 + PB_COUNT; o++) {
        DIDEVICEOBJECTINSTANCEA t; ZeroMemory(&t, sizeof t); obj_instance(o, &t);
        if ((how == DIPH_BYOFFSET && t.dwOfs == obj) || (how == DIPH_BYID && (t.dwType & 0xFFFFFF) == (obj & 0xFFFFFF))) {
            DWORD size = d->dwSize; if (size > sizeof t) size = sizeof t;
            t.dwSize = d->dwSize; CopyMemory(d, &t, size); return DI_OK;
        }
    }
    return DIERR_OBJECTNOTFOUND;
}

void joydev_info(DIDEVICEINSTANCEA *d)
{
    ZeroMemory(d, sizeof *d);
    d->dwSize = sizeof *d; d->guidInstance = d->guidProduct = kGUID_RmPad;
    d->dwDevType = DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_GAMEPAD << 8);
    lstrcpynA(d->tszInstanceName, RMPAD_NAME, MAX_PATH);
    lstrcpynA(d->tszProductName, RMPAD_NAME, MAX_PATH);
}
static HRESULT WINAPI J_GetDeviceInfo(IDirectInputDevice2A *T, LPDIDEVICEINSTANCEA d)
{
    (void)T;
    if (!d) return E_POINTER;
    DIDEVICEINSTANCEA t; joydev_info(&t);
    DWORD size = d->dwSize; if (size > sizeof t) size = sizeof t;
    t.dwSize = d->dwSize; CopyMemory(d, &t, size);
    return DI_OK;
}
static HRESULT WINAPI J_RunControlPanel(IDirectInputDevice2A *T, HWND h, DWORD f) { (void)T; (void)h; (void)f; return DI_OK; }
static HRESULT WINAPI J_Initialize(IDirectInputDevice2A *T, HINSTANCE h, DWORD v, REFGUID g) { (void)T; (void)h; (void)v; (void)g; return DI_OK; }
static HRESULT WINAPI J_CreateEffect(IDirectInputDevice2A *T, REFGUID g, LPCDIEFFECT e, LPDIRECTINPUTEFFECT *p, LPUNKNOWN u)
{ (void)T; (void)g; (void)e; (void)u; if (p) *p = NULL; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_EnumEffects(IDirectInputDevice2A *T, LPDIENUMEFFECTSCALLBACKA c, LPVOID r, DWORD t) { (void)T; (void)c; (void)r; (void)t; return DI_OK; }
static HRESULT WINAPI J_GetEffectInfo(IDirectInputDevice2A *T, LPDIEFFECTINFOA p, REFGUID g) { (void)T; (void)p; (void)g; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_GetForceFeedbackState(IDirectInputDevice2A *T, LPDWORD p) { (void)T; (void)p; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_SendForceFeedbackCommand(IDirectInputDevice2A *T, DWORD f) { (void)T; (void)f; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_EnumCreatedEffectObjects(IDirectInputDevice2A *T, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK c, LPVOID r, DWORD f)
{ (void)T; (void)c; (void)r; (void)f; return DI_OK; }
static HRESULT WINAPI J_Escape(IDirectInputDevice2A *T, LPDIEFFESCAPE e) { (void)T; (void)e; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI J_SendDeviceData(IDirectInputDevice2A *T, DWORD cb, LPCDIDEVICEOBJECTDATA rg, LPDWORD pn, DWORD f)
{ (void)T; (void)cb; (void)rg; (void)pn; (void)f; return DIERR_UNSUPPORTED; }

static IDirectInputDevice2AVtbl g_joyVtbl = {
    .QueryInterface = J_QueryInterface, .AddRef = J_AddRef, .Release = J_Release,
    .GetCapabilities = J_GetCapabilities, .EnumObjects = J_EnumObjects,
    .GetProperty = J_GetProperty, .SetProperty = J_SetProperty, .Acquire = J_Acquire, .Unacquire = J_Unacquire,
    .GetDeviceState = J_GetDeviceState, .GetDeviceData = J_GetDeviceData, .SetDataFormat = J_SetDataFormat,
    .SetEventNotification = J_SetEventNotification, .SetCooperativeLevel = J_SetCooperativeLevel,
    .GetObjectInfo = J_GetObjectInfo, .GetDeviceInfo = J_GetDeviceInfo, .RunControlPanel = J_RunControlPanel,
    .Initialize = J_Initialize, .CreateEffect = J_CreateEffect, .EnumEffects = J_EnumEffects,
    .GetEffectInfo = J_GetEffectInfo, .GetForceFeedbackState = J_GetForceFeedbackState,
    .SendForceFeedbackCommand = J_SendForceFeedbackCommand, .EnumCreatedEffectObjects = J_EnumCreatedEffectObjects,
    .Escape = J_Escape, .Poll = J_Poll, .SendDeviceData = J_SendDeviceData,
};

LPDIRECTINPUTDEVICEA joydev_create(void)
{
    JoyDev *j = (JoyDev *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *j);
    if (!j) return NULL;
    j->lpVtbl = &g_joyVtbl; j->ref = 1;
    return (LPDIRECTINPUTDEVICEA)j;
}
