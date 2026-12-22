#define CINTERFACE
#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0700
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
#include <math.h>
#include <mmsystem.h>
HRESULT WINAPI DirectInputCreateA(HINSTANCE, DWORD, LPDIRECTINPUTA *, LPUNKNOWN);
typedef struct { DWORD p; WORD b; BYTE lt, rt; SHORT lx, ly, rx, ry; } ST;
static const GUID IID2 = {0x5944E682,0xC92E,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static GUID joy; static int njoy, ndev;
static BOOL CALLBACK devcb(LPCDIDEVICEINSTANCEA d, LPVOID r) { (void)r; ndev++; printf("device: %s type %lx\n", d->tszInstanceName, d->dwDevType); if ((d->dwDevType & 0xff) == 4) { joy = d->guidInstance; njoy++; } return 1; }
/* engine trigger (0x1cd5550 / 0x1cd4220) */
typedef struct { char name[64]; int type; DWORD dwType; int ec; int f0, f4, f8; DWORD fc, span; float rate, scale, lo, hi; } Trig;
static const char *want; static Trig *found;
static BOOL CALLBACK objcb(LPCDIDEVICEOBJECTINSTANCEA o, LPVOID r) { (void)r; if (lstrcmpiA(o->tszName, want)) return 1; found->dwType = o->dwType; found->type = (o->dwType & 4) ? 0 : (o->dwType & 2) ? 2 : 3; return 0; }
static int fails;
#define CHECK(c, ...) do { int ok_ = (c); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
static Trig T[8]; static int nt; static IDirectInputDevice2A *dv; static DWORD last_now;
static void tbind(const char *n, float scale)
{
    Trig *t = &T[nt]; memset(t, 0, sizeof *t); strcpy(t->name, n); want = n; found = t; t->type = -1; t->scale = scale;
    dv->lpVtbl->EnumObjects(dv, objcb, NULL, 0);
    if (t->type < 0) { printf("bind %s: NOT FOUND\n", n); fails++; return; }
    if (t->type == 2) { DIPROPRANGE r = { { sizeof r, sizeof(DIPROPHEADER), t->dwType, DIPH_BYID }, 0, 0 }; dv->lpVtbl->GetProperty(dv, (REFGUID)(ULONG_PTR)4, &r.diph); t->lo = (float)r.lMin; t->hi = (float)r.lMax; }
    nt++;
    DIOBJECTDATAFORMAT o[8]; for (int i = 0; i < nt; i++) { o[i].pguid = NULL; o[i].dwOfs = i * 4; o[i].dwType = T[i].dwType; o[i].dwFlags = 0; }
    DIDATAFORMAT f = { sizeof f, sizeof o[0], 1, nt * 4, nt, o };
    if (dv->lpVtbl->SetDataFormat(dv, &f)) { printf("SetDataFormat failed\n"); fails++; }
    dv->lpVtbl->Acquire(dv);
    LONG st[8] = {0}; dv->lpVtbl->GetDeviceState(dv, nt * 4, st);
    for (int i = 0; i < nt; i++) { T[i].ec = T[i].type == 2 ? st[i] * 10000 : st[i]; T[i].f8 = st[i]; T[i].f4 = 0; T[i].span = 0; }
}
static float val[8]; static int on[8];
static void frame(void)      /* one engine frame of 0x1cd4220 for a joystick, InputRate 0 */
{
    DWORD now = GetTickCount(); now = timeGetTime(); DWORD fdt = now - last_now;
    dv->lpVtbl->Poll(dv);
    DIDEVICEOBJECTDATA e[64]; DWORD n = 64; memset(e, 0, sizeof e);
    dv->lpVtbl->GetDeviceData(dv, 16 + (sizeof(DIDEVICEOBJECTDATA) - 16), e, &n, 0);
    for (DWORD i = 0; i < n; i++) {
        Trig *t = &T[e[i].dwOfs / 4];
        if (t->type == 0) { if (e[i].dwData) t->ec = e[i].dwData; continue; }
        if (!t->f4) { t->f4 = 1; t->rate = 0; t->span = 0; t->fc = last_now; } else t->rate *= t->span;
        DWORD dt = e[i].dwTimeStamp - t->fc; if ((int)dt <= 0) dt = 1;
        t->span += dt; t->fc = e[i].dwTimeStamp;
        int old = t->f8; t->f8 = (int)e[i].dwData;
        t->rate = ((float)(int)((e[i].dwData - old) * 10000) + t->rate) / (float)(int)t->span;
    }
    for (int i = 0; i < nt; i++) {
        Trig *t = &T[i];
        if (t->type == 0) { on[i] = t->ec != 0; continue; }
        if (t->f4) { DWORD m = t->span < fdt ? t->span : fdt; t->ec += (int)(t->rate * m); if (m < t->span) t->span -= m; else { t->span = 0; t->f4 = 0; t->f8 = (int)floor(t->ec * 0.0001 + 0.5); t->rate = 0; } }
        float v = t->ec * 0.0001f; if (v < t->lo) v = t->lo; if (v > t->hi) v = t->hi; val[i] = v * t->scale;
    }
    for (DWORD i = 0; i < n; i++) { Trig *t = &T[e[i].dwOfs / 4]; if (t->type == 0 && !e[i].dwData) t->ec = 0; }
    last_now = now;
}
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID);
static int keys[32], nk;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_KEYDOWN && nk < 32) keys[nk++] = (int)w; return DefWindowProcA(h, m, w, l); }
static void pump(int ms) { MSG m; DWORD t = timeGetTime(); do { while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); Sleep(2); } while (timeGetTime() - t < (DWORD)ms); }
int main(void)
{
    HMODULE x = LoadLibraryA("xinput1_4.dll"); volatile ST *st = (void *)GetProcAddress(x, "g_st"); volatile LONG *conn = (void *)GetProcAddress(x, "g_conn");
    timeBeginPeriod(1); DllMain(GetModuleHandleA(0), 1, 0); printf("fake pad %p %p\n", (void*)st, (void*)conn);
    HWND w = CreateWindowExA(0, "STATIC", "h", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, 0, 0, 0, 0); SetForegroundWindow(w);
    MSG m; for (int i = 0; i < 20; i++) { while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); Sleep(20); }
    printf("foreground ok: %d\n", GetForegroundWindow() == w);
    LPDIRECTINPUTA di; if (DirectInputCreateA(GetModuleHandleA(0), 0x700, &di, NULL)) return 9;
    di->lpVtbl->EnumDevices(di, 0, devcb, NULL, 1);
    CHECK(ndev == 3 && njoy == 1, "three devices, one joystick");
    LPDIRECTINPUTDEVICEA d; di->lpVtbl->CreateDevice(di, &joy, &d, NULL); d->lpVtbl->QueryInterface(d, &IID2, (void **)&dv);
    dv->lpVtbl->SetCooperativeLevel(dv, w, 5);
    tbind("Pad Look X", 0.001f); tbind("Pad Look Y", 0.001f); tbind("Pad A", 1); tbind("Pad Move Up", 1);
    Sleep(300);
    static const int fps[] = { 30, 60, 120, 240 };
    for (int k = 0; k < 4; k++) {
        ZeroMemory((void *)st, sizeof *st); Sleep(30); last_now = timeGetTime(); for (int i = 0; i < 5; i++) { Sleep(1000 / fps[k]); frame(); }
        st->rx = 32767; Sleep(12); frame();
        double yaw = 0, t0 = timeGetTime(); while (timeGetTime() - t0 < 1000) { Sleep(1000 / fps[k]); frame(); yaw += val[0] * 1.0 * 0.1 * 0.05; }
        double secs = (timeGetTime() - t0) / 1000, deg = yaw * 180 / 3.14159265 / secs;
        CHECK(fabs(deg - 220) < 8, "full right at %3d fps: %.1f degrees a second", fps[k], deg);
        st->rx = 0; Sleep(12); frame(); frame();
        CHECK(fabs(val[0]) < 0.0001, "   and stops dead (%g)", val[0]);
    }
    st->b = 0x1000; Sleep(15); frame(); int a = on[2]; frame(); int b = on[2]; st->b = 0; Sleep(15); frame(); frame(); int c = on[2];
    CHECK(a && b && !c, "A: on while held, off after");
    st->b = 0x1000; Sleep(12); st->b = 0; Sleep(12); frame(); a = on[2]; frame(); b = on[2];
    CHECK(a && !b, "A tapped between two frames: on for one frame");
    st->ly = 32767; Sleep(15); frame(); a = on[3]; *conn = 0; Sleep(120); frame(); frame(); b = on[3];
    CHECK(a && !b, "controller unplugged while moving: movement stops");
    st->ly = 0; st->b = 0; *conn = 1; Sleep(1200); st->b = 0x1000; Sleep(20); frame(); CHECK(on[2], "plugged back in: works again"); st->b = 0; Sleep(20); frame(); frame();
    HWND o = CreateWindowExA(0, "STATIC", "other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 0, 200, 200, 0, 0, 0, 0); SetForegroundWindow(o); Sleep(50);
    while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m);
    st->b = 0x1000; Sleep(30); frame(); CHECK(!on[2], "another window in front: ignored"); SetForegroundWindow(w); Sleep(50); frame(); CHECK(!on[2], "button held while coming back: still ignored");
    st->b = 0; Sleep(20); st->b = 0x1000; Sleep(20); frame(); CHECK(on[2], "pressed afresh: works");
    st->b = 0; SetWindowLongPtrA(w, GWLP_WNDPROC, (LONG_PTR)wp); pump(30);
    HMODULE cs = LoadLibraryA("tmpcs01.dll"); char *B = (char *)cs; char *sh = VirtualAlloc((void *)0x30000000, 0x10000, 0x3000, 4);
    printf("stand-in game code at %p, object %p\n", cs, sh);
    *(DWORD *)(B + 0x1c8de8) = (DWORD)(ULONG_PTR)sh; *(DWORD *)(B + 0x1d30e4) = (DWORD)(ULONG_PTR)(sh + 0x4000);
    *(float *)(sh + 0x4418) = 2.0f; int *state = (int *)(sh + 0x1398); *state = 2; pump(700); frame();
    nk = 0; st->b = 0x1000; pump(60); frame(); CHECK(nk == 1 && keys[0] == VK_RETURN && !on[2], "menu: A sends Enter, and isn't Fire/Jump");
    *state = 1; pump(40); frame(); CHECK(!on[2], "menu closed with A held: still no action"); st->b = 0; pump(30); frame(); st->b = 0x1000; pump(30); frame(); CHECK(on[2] && nk == 1, "A pressed afresh in play: action, no key"); st->b = 0; pump(30); frame(); frame();
    nk = 0; st->b = 0x10; pump(40); CHECK(nk == 1 && keys[0] == VK_ESCAPE, "in play: Start sends Esc"); *state = 2; pump(40); CHECK(nk == 1, "the same press doesn't close the menu"); st->b = 0; pump(30);
    nk = 0; st->ly = -32768; pump(900); st->ly = 0; pump(30); int dn = 0; for (int i = 0; i < nk; i++) dn += keys[i] == VK_DOWN; CHECK(dn == nk && nk >= 4 && nk <= 7, "menu: stick held down moves %d steps in 0.9 s", nk);
    *state = 1; B[0x1c4824] = 1; pump(40); nk = 0; st->b = 0x1000; pump(40); frame(); CHECK(nk == 1 && keys[0] == VK_SPACE && !on[2], "cutscene: A sends Space, no jump"); B[0x1c4824] = 0; pump(20); frame(); CHECK(!on[2], "   nor when the cutscene ends"); st->b = 0; pump(30);
    *state = 3; pump(30); nk = 0; st->b = 0x1000; pump(40); CHECK(nk == 1 && keys[0] == VK_ESCAPE, "movie: A skips"); st->b = 0; *state = 1; pump(30);
    { st->rx = 32767; Sleep(20); last_now = timeGetTime(); frame(); double yaw = 0; DWORD t0 = timeGetTime(); while (timeGetTime() - t0 < 1000) { Sleep(8); frame(); yaw += val[0] * 2.0 * 0.1 * 0.05; } double g = yaw * 180 / 3.14159265 / ((timeGetTime() - t0) / 1000.0); CHECK(fabs(g - 220) < 8, "c_JoySensitivity 2 allowed for: %.1f degrees a second", g); st->rx = 0; }
    FreeLibrary(cs); pump(60); CHECK(1, "game code unloaded while running: no crash");
    /* keyboard and mouse names */
    static const GUID kb = {0x6F1D2B61,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0,0}}, ms = {0x6F1D2B60,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0,0}};
    di->lpVtbl->CreateDevice(di, &kb, &d, NULL); d->lpVtbl->QueryInterface(d, &IID2, (void **)&dv);
    static const char *kn[] = { "Space", "W", "Left Ctrl", "Up Arrow", "Numpad 5", "Page Down" }; static const int kd[] = { 0x39, 0x11, 0x1d, 0xc8, 0x4c, 0xd1 };
    for (int i = 0; i < 6; i++) { Trig t; memset(&t, 0, sizeof t); t.type = -1; found = &t; want = kn[i]; dv->lpVtbl->EnumObjects(dv, objcb, NULL, 0); CHECK(t.type == 0 && DIDFT_GETINSTANCE(t.dwType) == kd[i], "key \"%s\" -> code %02x", kn[i], (int)DIDFT_GETINSTANCE(t.dwType)); }
    di->lpVtbl->CreateDevice(di, &ms, &d, NULL); d->lpVtbl->QueryInterface(d, &IID2, (void **)&dv); dv->lpVtbl->SetCooperativeLevel(dv, w, 6);
    static const char *mn[] = { "Wheel", "Button 0", "Button 2", "Button 3", "Button 4" }; DIOBJECTDATAFORMAT of[5];
    for (int i = 0; i < 5; i++) { Trig t; memset(&t, 0, sizeof t); t.type = -1; found = &t; want = mn[i]; dv->lpVtbl->EnumObjects(dv, objcb, NULL, 0); CHECK(t.type == (i ? 0 : 3), "mouse \"%s\"", mn[i]); of[i].pguid = NULL; of[i].dwOfs = i * 4; of[i].dwType = t.dwType; of[i].dwFlags = 0; }
    DIDATAFORMAT f = { sizeof f, sizeof of[0], 2, 20, 5, of }; HRESULT hr = dv->lpVtbl->SetDataFormat(dv, &f); CHECK(hr == 0, "mouse format with wheel and five buttons accepted (%lx)", hr);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
