/*
 * kpc_dinput - diagnostic DirectInput proxy for KISS Psycho Circus (LithTech)
 *
 * Drop dinput.dll next to CLIENT.EXE. The game's single import,
 * DirectInputCreateA, lands here. We create the real system DirectInput,
 * wrap the returned IDirectInputA, and control what EnumDevices does.
 *
 * The engine (client.exe 1.13, 0x1cd3c3c) calls
 *     EnumDevices(0 = all types, cb, NULL, DIEDFL_ATTACHEDONLY)
 * during startup, before default.cfg is read. On the affected PC the system
 * DirectInput corrupts memory while parsing one of the HID devices it finds.
 *
 * Modes (dinput_proxy.ini, [Proxy] Mode=):
 *   0 = pass everything through untouched, log only
 *   1 = "all devices" becomes keyboards + mice only; joystick enumeration
 *       returns nothing. The system DirectInput still does the enumeration.
 *   2 = (default) never call the system EnumDevices at all. Report exactly
 *       one system keyboard and one system mouse, which is what the engine
 *       uses for "##keyboard" / "##mouse" (it creates them via
 *       GUID_SysKeyboard / GUID_SysMouse), plus Ringmaster's own controller
 *       device (joydev.c) as its one "##joystick".
 *
 * Everything is logged to dinput_proxy.log next to CLIENT.EXE, flushed per
 * line so the log survives a crash or a forced End Task.
 */

#include "proxy.h"
#include "precisetime.h"
#include "screenfix.h"
#include "pad.h"
#include "gamefix.h"
#include "watchdog.h"
#include "joydev.h"
#include <stdio.h>
#include <stdarg.h>

/* ---------------------------------------------------------------- GUIDs */
/* Defined here so we don't depend on libdxguid. */
static const GUID kGUID_SysMouse    = {0x6F1D2B60,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kGUID_SysKeyboard = {0x6F1D2B61,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID kIID_IUnknown     = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID kIID_IDirectInputA= {0x89521360,0xAA8A,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};

/* --------------------------------------------------------------- logging */
static FILE *g_log;
static CRITICAL_SECTION g_logLock;
static int g_mode = 2;
int g_coalesce = 0;
int g_drainLogMax = 6000;
int g_mouseRaw = 1;
static LARGE_INTEGER g_qpcFreq, g_qpc0;

double now_ms(void)
{
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - g_qpc0.QuadPart) * 1000.0 / (double)g_qpcFreq.QuadPart;
}

#include "../logname.h"
void logf_(const char *fmt, ...)
{
    if (!g_log) return;
    EnterCriticalSection(&g_logLock);
    fprintf(g_log, "[%10.2f ms] ", now_ms());
    char line[4096]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
    log_hide_user(line); fputs(line, g_log);
    fputc('\n', g_log);
    fflush(g_log);
    LeaveCriticalSection(&g_logLock);
}

void guid_str(const GUID *g, char *out, size_t n)
{
    snprintf(out, n, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
        (unsigned long)g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1],
        g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

static void exe_dir_path(char *out, size_t n, const char *file)
{
    char p[MAX_PATH]; DWORD len = GetModuleFileNameA(NULL, p, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) { snprintf(out, n, "%s", file); return; }
    char *s = strrchr(p, '\\'); if (s) s[1] = 0; else p[0] = 0;
    snprintf(out, n, "%s%s", p, file);
}

/* ------------------------------------------------------- real dinput.dll */
typedef HRESULT (WINAPI *PFN_DICreateA)(HINSTANCE, DWORD, LPDIRECTINPUTA *, LPUNKNOWN);
typedef HRESULT (WINAPI *PFN_DICreateW)(HINSTANCE, DWORD, LPDIRECTINPUTW *, LPUNKNOWN);
typedef HRESULT (WINAPI *PFN_DICreateEx)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
typedef HRESULT (WINAPI *PFN_GetClassObject)(REFCLSID, REFIID, LPVOID *);
typedef HRESULT (WINAPI *PFN_Void)(void);

static HMODULE g_real;

static BOOL load_real(void)
{
    if (g_real) return TRUE;
    char sys[MAX_PATH], path[MAX_PATH];
    /* In a 32-bit process on 64-bit Windows this resolves to SysWOW64. */
    UINT n = GetSystemDirectoryA(sys, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return FALSE;
    snprintf(path, sizeof path, "%s\\dinput.dll", sys);
    g_real = LoadLibraryA(path);
    logf_("load real DirectInput: %s -> %p (err %lu)", path, (void *)g_real,
          g_real ? 0UL : (unsigned long)GetLastError());
    return g_real != NULL;
}

static FARPROC real_proc(const char *name)
{
    if (!load_real()) return NULL;
    FARPROC p = GetProcAddress(g_real, name);
    if (!p) logf_("GetProcAddress(%s) failed", name);
    return p;
}

/* ------------------------------------------------ IDirectInputA wrapper */
typedef struct {
    IDirectInputAVtbl *lpVtbl;
    LONG ref;
    IDirectInputA *real;
} ProxyDI;

static IDirectInputAVtbl g_vtbl;

static HRESULT WINAPI P_QueryInterface(IDirectInputA *This, REFIID riid, void **ppv)
{
    ProxyDI *p = (ProxyDI *)This; char g[64]; guid_str(riid, g, sizeof g);
    if (IsEqualGUID(riid, &kIID_IUnknown) || IsEqualGUID(riid, &kIID_IDirectInputA)) {
        InterlockedIncrement(&p->ref); *ppv = This;
        logf_("IDirectInputA::QueryInterface(%s) -> proxy", g);
        return S_OK;
    }
    /* Anything newer goes to the real object unfiltered; log it so we know. */
    HRESULT hr = IDirectInput_QueryInterface(p->real, riid, ppv);
    logf_("IDirectInputA::QueryInterface(%s) -> real, hr=0x%08lX (NOT filtered)", g, (unsigned long)hr);
    return hr;
}

static ULONG WINAPI P_AddRef(IDirectInputA *This)
{
    return (ULONG)InterlockedIncrement(&((ProxyDI *)This)->ref);
}

static ULONG WINAPI P_Release(IDirectInputA *This)
{
    ProxyDI *p = (ProxyDI *)This;
    LONG r = InterlockedDecrement(&p->ref);
    if (r == 0) {
        logf_("IDirectInputA released");
        IDirectInput_Release(p->real);
        HeapFree(GetProcessHeap(), 0, p);
    }
    return (ULONG)r;
}

static HRESULT WINAPI P_CreateDevice(IDirectInputA *This, REFGUID rguid,
                                     LPDIRECTINPUTDEVICEA *out, LPUNKNOWN outer)
{
    ProxyDI *p = (ProxyDI *)This; char g[64]; guid_str(rguid, g, sizeof g);
    const char *what = IsEqualGUID(rguid, &kGUID_SysKeyboard) ? " (SysKeyboard)" :
                       IsEqualGUID(rguid, &kGUID_SysMouse) ? " (SysMouse)" : "";
    if (IsEqualGUID(rguid, &kGUID_RmPad)) {
        if (!out) return E_POINTER;
        *out = joydev_create();
        logf_("CreateDevice(Ringmaster controller) -> %p", (void *)*out);
        return *out ? DI_OK : DIERR_OUTOFMEMORY;
    }
    logf_("CreateDevice(%s%s) ...", g, what);
    HRESULT hr = IDirectInput_CreateDevice(p->real, rguid, out, outer);
    logf_("CreateDevice(%s%s) -> hr=0x%08lX dev=%p", g, what, (unsigned long)hr,
          out ? (void *)*out : NULL);
    if (SUCCEEDED(hr) && out && *out && !outer) {
        int kind = IsEqualGUID(rguid, &kGUID_SysMouse) ? 1 : IsEqualGUID(rguid, &kGUID_SysKeyboard) ? 2 : 0;
        *out = wrap_device(*out, kind);
    }
    return hr;
}

/* Logging trampoline around the game's EnumDevices callback. */
typedef struct { LPDIENUMDEVICESCALLBACKA cb; LPVOID ref; int count; } EnumCtx;

static BOOL CALLBACK enum_tramp(LPCDIDEVICEINSTANCEA d, LPVOID ctxv)
{
    EnumCtx *c = (EnumCtx *)ctxv; char g[64]; guid_str(&d->guidInstance, g, sizeof g);
    c->count++;
    logf_("  device #%d: type=0x%08lX inst=\"%s\" prod=\"%s\" guid=%s",
          c->count, (unsigned long)d->dwDevType, d->tszInstanceName, d->tszProductName, g);
    BOOL r = c->cb(d, c->ref);
    logf_("  device #%d: game callback returned %d", c->count, r);
    return r;
}

static HRESULT real_enum(ProxyDI *p, DWORD type, EnumCtx *ctx, DWORD flags)
{
    logf_("system EnumDevices(type=%lu, flags=0x%lX) ...", (unsigned long)type, (unsigned long)flags);
    HRESULT hr = IDirectInput_EnumDevices(p->real, type, enum_tramp, ctx, flags);
    logf_("system EnumDevices(type=%lu) -> hr=0x%08lX", (unsigned long)type, (unsigned long)hr);
    return hr;
}

static BOOL synth_device(EnumCtx *ctx, const GUID *g, DWORD type, const char *name)
{
    DIDEVICEINSTANCEA d;
    ZeroMemory(&d, sizeof d);
    d.dwSize = sizeof d;
    d.guidInstance = *g;
    d.guidProduct = *g;
    d.dwDevType = type;
    lstrcpynA(d.tszInstanceName, name, MAX_PATH);
    lstrcpynA(d.tszProductName, name, MAX_PATH);
    return enum_tramp(&d, ctx);
}

static HRESULT WINAPI P_EnumDevices(IDirectInputA *This, DWORD type,
                                    LPDIENUMDEVICESCALLBACKA cb, LPVOID ref, DWORD flags)
{
    ProxyDI *p = (ProxyDI *)This;
    EnumCtx ctx = { cb, ref, 0 };
    logf_("game EnumDevices(type=%lu, flags=0x%lX) mode=%d", (unsigned long)type, (unsigned long)flags, g_mode);
    HRESULT hr = DI_OK;

    if (g_mode == 0) {
        hr = real_enum(p, type, &ctx, flags);
    } else if (g_mode == 1) {
        if (type == 0) {
            hr = real_enum(p, DIDEVTYPE_KEYBOARD, &ctx, flags);
            /* DI stops enumerating early if the callback says stop; respect that. */
            if (SUCCEEDED(hr)) hr = real_enum(p, DIDEVTYPE_MOUSE, &ctx, flags);
        } else if (type == DIDEVTYPE_KEYBOARD || type == DIDEVTYPE_MOUSE) {
            hr = real_enum(p, type, &ctx, flags);
        } else {
            logf_("  (type %lu suppressed)", (unsigned long)type);
        }
    } else {
        /* Mode 2: system DirectInput never enumerates. */
        if (type == 0 || type == DIDEVTYPE_MOUSE) {
            if (synth_device(&ctx, &kGUID_SysMouse,
                    DIDEVTYPE_MOUSE | (DIDEVTYPEMOUSE_UNKNOWN << 8), "Mouse") == DIENUM_STOP)
                goto done;
        }
        if (type == 0 || type == DIDEVTYPE_KEYBOARD) {
            if (synth_device(&ctx, &kGUID_SysKeyboard,
                    DIDEVTYPE_KEYBOARD | (DIDEVTYPEKEYBOARD_PCENH << 8), "Keyboard") == DIENUM_STOP)
                goto done;
        }
        if (g_padEnabled && (type == 0 || type == DIDEVTYPE_JOYSTICK)) {
            DIDEVICEINSTANCEA d; joydev_info(&d);
            enum_tramp(&d, &ctx);
        }
    }
done:
    logf_("game EnumDevices -> hr=0x%08lX, %d device(s) reported", (unsigned long)hr, ctx.count);
    return hr;
}

static HRESULT WINAPI P_GetDeviceStatus(IDirectInputA *This, REFGUID g)
{
    HRESULT hr = IDirectInput_GetDeviceStatus(((ProxyDI *)This)->real, g);
    logf_("GetDeviceStatus -> 0x%08lX", (unsigned long)hr);
    return hr;
}

static HRESULT WINAPI P_RunControlPanel(IDirectInputA *This, HWND h, DWORD f)
{
    logf_("RunControlPanel");
    return IDirectInput_RunControlPanel(((ProxyDI *)This)->real, h, f);
}

static HRESULT WINAPI P_Initialize(IDirectInputA *This, HINSTANCE hi, DWORD ver)
{
    HRESULT hr = IDirectInput_Initialize(((ProxyDI *)This)->real, hi, ver);
    logf_("Initialize(ver=0x%lX) -> 0x%08lX", (unsigned long)ver, (unsigned long)hr);
    return hr;
}

static IDirectInputAVtbl g_vtbl = {
    P_QueryInterface, P_AddRef, P_Release,
    P_CreateDevice, P_EnumDevices, P_GetDeviceStatus, P_RunControlPanel, P_Initialize
};

/* ---------------------------------------------------------- exports */
HRESULT WINAPI DirectInputCreateA(HINSTANCE hinst, DWORD ver,
                                                        LPDIRECTINPUTA *out, LPUNKNOWN outer)
{
    logf_("DirectInputCreateA(ver=0x%lX)", (unsigned long)ver);
    PFN_DICreateA real = (PFN_DICreateA)real_proc("DirectInputCreateA");
    if (!real) return DIERR_GENERIC;
    IDirectInputA *ri = NULL;
    HRESULT hr = real(hinst, ver, &ri, outer);
    logf_("  system DirectInputCreateA -> hr=0x%08lX", (unsigned long)hr);
    if (FAILED(hr) || !ri) { if (out) *out = NULL; return hr; }
    if (outer) { *out = ri; logf_("  aggregated create, not wrapped"); return hr; }
    ProxyDI *p = (ProxyDI *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *p);
    if (!p) { IDirectInput_Release(ri); return DIERR_OUTOFMEMORY; }
    p->lpVtbl = &g_vtbl; p->ref = 1; p->real = ri;
    *out = (LPDIRECTINPUTA)p;
    if (g_mode == 2) pad_start(); else g_padEnabled = 0;   /* modes 0 and 1 are for testing */
    return hr;
}

/* Unfiltered passthroughs so anything else asking for dinput.dll still works. */
HRESULT WINAPI DirectInputCreateW(HINSTANCE h, DWORD v, LPDIRECTINPUTW *o, LPUNKNOWN u)
{
    logf_("DirectInputCreateW(ver=0x%lX) passthrough", (unsigned long)v);
    PFN_DICreateW f = (PFN_DICreateW)real_proc("DirectInputCreateW");
    return f ? f(h, v, o, u) : DIERR_GENERIC;
}

HRESULT WINAPI DirectInputCreateEx(HINSTANCE h, DWORD v, REFIID r, LPVOID *o, LPUNKNOWN u)
{
    logf_("DirectInputCreateEx(ver=0x%lX) passthrough", (unsigned long)v);
    PFN_DICreateEx f = (PFN_DICreateEx)real_proc("DirectInputCreateEx");
    return f ? f(h, v, r, o, u) : DIERR_GENERIC;
}

HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID r, LPVOID *o)
{
    logf_("DllGetClassObject passthrough");
    PFN_GetClassObject f = (PFN_GetClassObject)real_proc("DllGetClassObject");
    return f ? f(c, r, o) : CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    PFN_Void f = (PFN_Void)real_proc("DllCanUnloadNow");
    return f ? f() : S_FALSE;
}

/* Windows display scaling. client.exe never says it can handle it, so on a scaled screen Windows
   may report a smaller monitor and stretch the game's window: blurry, whatever the resolution.
   It has to be said before the process makes its first window; client.exe imports this DLL, so
   DllMain is early enough. Fails harmlessly when something (a manifest, the exe's Compatibility
   settings) has already decided. */
static void dpi_aware(void)
{
    typedef BOOL (WINAPI *PFN_Ctx)(HANDLE);
    typedef BOOL (WINAPI *PFN_Old)(void);
    HMODULE u = GetModuleHandleA("user32.dll");
    PFN_Ctx ctx = u ? (PFN_Ctx)(void *)GetProcAddress(u, "SetProcessDpiAwarenessContext") : NULL;
    PFN_Old old = u ? (PFN_Old)(void *)GetProcAddress(u, "SetProcessDPIAware") : NULL;
    PFN_Old is = u ? (PFN_Old)(void *)GetProcAddress(u, "IsProcessDPIAware") : NULL;
    int before = is ? is() : -1;
    const char *how = "not available";
    if (ctx && ctx((HANDLE)-4)) how = "per monitor (v2)";
    else if (ctx && ctx((HANDLE)-3)) how = "per monitor";
    else if (old && old()) how = "system";
    else if (old) how = "already decided";
    logf_("display scaling: %s; the process %s aware before, %s now", how, before > 0 ? "was" : "wasn't", is && is() ? "is" : "isn't");
}

/* ---------------------------------------------------------- DllMain */
BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        InitializeCriticalSection(&g_logLock);
        QueryPerformanceFrequency(&g_qpcFreq);
        QueryPerformanceCounter(&g_qpc0);
        char ini[MAX_PATH], logp[MAX_PATH];
        exe_dir_path(ini, sizeof ini, "dinput_proxy.ini");
        exe_dir_path(logp, sizeof logp, "dinput_proxy.log");
        g_mode = (int)GetPrivateProfileIntA("Proxy", "Mode", 2, ini);
        if (g_mode < 0 || g_mode > 2) g_mode = 2;
        g_coalesce = (int)GetPrivateProfileIntA("Proxy", "MouseCoalesce", 2, ini);
        if (g_coalesce < 0 || g_coalesce > 2) g_coalesce = 2;
        g_drainLogMax = (int)GetPrivateProfileIntA("Proxy", "DrainLogLines", 6000, ini);
        g_mouseRaw = GetPrivateProfileIntA("Proxy", "MouseRaw", 1, ini) != 0;
        if (g_drainLogMax < 0) g_drainLogMax = 0;
        if (GetPrivateProfileIntA("Proxy", "Log", 1, ini)) g_log = fopen(logp, "w");
        char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
        logf_("kpc_dinput proxy v37 loaded into %s, mode=%d MouseCoalesce=%d MouseRaw=%d DrainLogLines=%d",
              exe, g_mode, g_coalesce, g_mouseRaw, g_drainLogMax);
        if (GetPrivateProfileIntA("Proxy", "DpiAware", 1, ini)) dpi_aware();
        pad_load_settings(ini);
        if (GetPrivateProfileIntA("Proxy", "PreciseTimer", 1, ini))
            logf_("precise frame clock: %s", pt_install() ? "installed (GetTickCount -> 1 ms timer)" : "FAILED (import not found)");
        else
            logf_("precise frame clock: off");
        if (GetPrivateProfileIntA("Proxy", "Watch", 1, ini)) watchdog_start();     /* its thread starts running once loading is done */
        gamefix_install(ini);
        screenfix_install(GetPrivateProfileIntA("Screen", "Fix32BitScreen", 1, ini) != 0,
                          (int)GetPrivateProfileIntA("Screen", "Force16BitLayout", 0, ini));
    } else if (reason == DLL_PROCESS_DETACH) {
        logf_("unloading");
        if (g_log) { fclose(g_log); g_log = NULL; }
        /* Don't FreeLibrary the real DLL from DllMain. */
    }
    return TRUE;
}
