/* Ringmaster renderer (d3d.ren replacement) - test build 1.
 *
 * Purpose of this build: answer research questions on real PCs.
 *   1. Can we create an OpenGL context on the window LithTech gives us?
 *   2. Does the engine accept our renderer (mode list, Init, table)?
 *   3. How does the engine drive the 2D functions? (every function logs its
 *      first calls with arguments to ringmaster_ren.log)
 * 2D is implemented (16-bit RGB565 images and screen, shown through OpenGL
 * with the aspect ratio kept); 3D functions are safe stubs, and the video
 * hooks return NULL so the engine skips the videos.
 *
 * Interface layout: docs/renderer-interface.md (offsets checked against the
 * US 1.13 d3d.ren and client.exe).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "blit16.h"
#include "fakedd.h"
#include "offscreen.h"
#include "rmgl.h"
#include "ui.h"
#include "thumb.h"
#include "world3d.h"
#include "perfmon.h"

#define KEY565 0xF81F   /* the engine's transparent colour; where the 2D screen is this, the 3D view shows */

#ifndef GL_UNSIGNED_SHORT_5_6_5
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#define REN_VERSION "Ringmaster renderer 0.9.2 (test 120)"

/* ------------------------------------------------------------------ log */
static FILE *g_log;
static LARGE_INTEGER g_qf, g_q0;

static int g_snapshotOn;

static void exe_dir_file(char *p, const char *name)
{
    GetModuleFileNameA(NULL, p, MAX_PATH);
    char *s = strrchr(p, '\\'); if (s) s[1] = 0; else p[0] = 0;
    strncat(p, name, MAX_PATH - strlen(p) - 1);
}

static CRITICAL_SECTION g_log_cs;   /* the focus watcher thread logs too */
static int g_log_cs_ready;
#include "../logname.h"
static void logf_(const char *fmt, ...)
{
    if (!g_log) return;
    if (g_log_cs_ready) EnterCriticalSection(&g_log_cs);
    LARGE_INTEGER n; QueryPerformanceCounter(&n);
    fprintf(g_log, "[%10.2f ms] ", (double)(n.QuadPart - g_q0.QuadPart) * 1000.0 / g_qf.QuadPart);
    char line[4096]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
    log_hide_user(line); fputs(line, g_log);
    fputc('\n', g_log);
    fflush(g_log);
    if (g_log_cs_ready) LeaveCriticalSection(&g_log_cs);
}

static void hexdump(const char *what, const void *p, size_t n)
{
    if (!g_log || !p) return;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT) { logf_("%s %p: not readable", what, p); return; }
    size_t avail = (size_t)((uint8_t *)mi.BaseAddress + mi.RegionSize - (uint8_t *)p);
    if (n > avail) n = avail;
    logf_("%s %p (%u bytes):", what, p, (unsigned)n);
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i += 16) {
        char line[128]; int k = sprintf(line, "  +%03x ", (unsigned)i);
        for (size_t j = 0; j < 16 && i + j < n; j++) k += sprintf(line + k, "%02x ", b[i + j]);
        fprintf(g_log, "%s\n", line);
    }
    fflush(g_log);
}

/* One memory snapshot per run, a little way into the first level, for offline study.
   Format (all little-endian): "RMSNAP01", then records of
   { uint32 base, uint32 size, uint32 type, uint32 protect, size bytes of data },
   ending with a record of size 0. Only committed, readable+writable private
   and image memory is saved (no mapped files, nothing over 64 MB). */
static int g_dumped, g_scenesSinceContext;
static void write_snapshot(const char *why)
{
    if (g_dumped >= 9) return;      /* up to 9 per run: ringmaster_snapshot1.bin ... 9 */
    g_dumped++;
    char p[MAX_PATH]; GetModuleFileNameA(NULL, p, MAX_PATH);
    char *s = strrchr(p, '\\'); if (s) s[1] = 0; else p[0] = 0;
    char fn[40];
    wsprintfA(fn, "ringmaster_snapshot%d.bin", g_dumped);
    strncat(p, fn, MAX_PATH - strlen(p) - 1);
    FILE *f = fopen(p, "wb");
    if (!f) { logf_("snapshot: cannot create %s", p); return; }
    fwrite("RMSNAP01", 1, 8, f);
    uint8_t *a = NULL;
    unsigned regions = 0; unsigned long long total = 0;
    MEMORY_BASIC_INFORMATION mi;
    while ((uintptr_t)a < 0x7fff0000u && VirtualQuery(a, &mi, sizeof mi) == sizeof mi) {
        uint8_t *next = (uint8_t *)mi.BaseAddress + mi.RegionSize;
        DWORD pr = mi.Protect & 0xff;
        int rw = pr == PAGE_READWRITE || pr == PAGE_WRITECOPY || pr == PAGE_EXECUTE_READWRITE || pr == PAGE_EXECUTE_WRITECOPY;
        if (mi.State == MEM_COMMIT && rw && !(mi.Protect & PAGE_GUARD) && mi.Type != MEM_MAPPED &&
            mi.RegionSize <= (64u << 20) && total < (1200ull << 20)) {
            uint32_t hdr[4] = { (uint32_t)(uintptr_t)mi.BaseAddress, (uint32_t)mi.RegionSize, mi.Type, mi.Protect };
            fwrite(hdr, 4, 4, f);
            fwrite(mi.BaseAddress, 1, mi.RegionSize, f);
            regions++; total += mi.RegionSize;
        }
        if (next <= a) break;
        a = next;
    }
    uint32_t end[4] = { 0, 0, 0, 0 };
    fwrite(end, 4, 4, f);
    fclose(f);
    logf_("snapshot (%s): %u regions, %llu bytes, %s", why, regions, total, p);
}

/* Log the first few calls of each function, then a count every so often. */
#define CALL_LOG(name, fmt, ...) do { \
        static unsigned n_; n_++; \
        if (n_ <= 8) logf_("%s #%u " fmt, name, n_, ##__VA_ARGS__); \
        else if ((n_ & (n_ - 1)) == 0) logf_("%s called %u times", name, n_); \
    } while (0)

/* ------------------------------------------------------------ interface */
typedef struct { int x1, y1, x2, y2; } LTRect;

typedef struct {                    /* RMode, 0x1a4 bytes */
    uint8_t is_hardware;
    char    filename[200];
    char    driver_name[100];       /* +0xc9 */
    char    display_name[100];      /* +0x12d */
    uint8_t pad[3];
    int     width, height;          /* +0x194, +0x198 */
    uint32_t depth;                 /* +0x19c */
    void   *next;                   /* +0x1a0 */
} RMode;
_Static_assert(sizeof(RMode) == 0x1a4, "RMode size");
_Static_assert(offsetof(RMode, driver_name) == 0xc9, "RMode driver_name");
_Static_assert(offsetof(RMode, width) == 0x194, "RMode width");

typedef struct {
    RMode mode;
    HWND  main_window;              /* +0x1a4 */
} RenderInit;

typedef struct {                    /* BlitToScreen request */
    void    *surface;
    uint32_t flags;                 /* 1 = colour key */
    uint16_t colour_key, pad;
    LTRect  *src;
    LTRect  *dst;
    float    alpha;                 /* +0x14: 0..1 (the original draws textured images with it) */
} BlitRequest;
/* flags: 1 = colour key, 2 = (set on most draws; meaning unknown), 4 = additive.
   The original renderer only applies alpha/additive to images it has turned
   into textures; ours applies them in software to every image. */

typedef struct {                    /* our 2D image */
    int w, h, pitch;                /* pitch in bytes */
    uint16_t *px;
} Surface;

/* The engine's RenderStruct: +0x00..+0x58 filled by the engine,
   +0x5c..+0xf8 by RenderDLLSetup. */
#define RS_CPRINT        0x20
#define RS_GETVAR        0x24
#define RS_VARSTRING     0x2c
#define RS_SCREENW       0x40
#define RS_SCREENH       0x44
static uint8_t *g_rs;

typedef void *(__cdecl *PFN_GetVar)(const char *);
typedef const char *(__cdecl *PFN_VarString)(void *);

static const char *cvar_string(const char *name)
{
    if (!g_rs) return NULL;
    PFN_GetVar gv = *(PFN_GetVar *)(g_rs + RS_GETVAR);
    PFN_VarString vs = *(PFN_VarString *)(g_rs + RS_VARSTRING);
    if (!gv || !vs) return NULL;
    void *v = gv(name);
    return v ? vs(v) : NULL;
}

/* ------------------------------------------------------------ frame cap */
/* [Display] FrameCap: Ringmaster's own frame-rate cap (0 = off). The engine's cap (console
   variable MaxFPS, client.exe 0x1cb3570) times the frame with QueryPerformanceCounter but waits
   with Sleep(1) checked against timeGetTime in whole milliseconds, so frames end 1-2 ms late: a
   120 cap gave ~105-115 fps. This one waits before SwapBuffers on a fixed schedule (frame n at
   start + n x period; a late frame doesn't push the next one back, a very late one restarts the
   schedule), sleeping while over 2 ms remain and spinning the rest. Use with MaxFPS 0. */
static int g_frame_cap;
static double now_ms(void);
static void frame_cap_wait(void)
{
    static double next;
    static int period_set;
    if (g_frame_cap <= 0) { next = 0; return; }
    if (!period_set) { period_set = 1; timeBeginPeriod(1); }
    double period = 1000.0 / g_frame_cap, now = now_ms();
    if (next == 0 || now > next + period) next = now;      /* first frame, or far behind */
    else {
        while (next - now > 2.0) { Sleep(1); now = now_ms(); }
        while (now < next) { YieldProcessor(); now = now_ms(); }
    }
    next += period;
}

/* ------------------------------------------------------------ GL state */
static HWND  g_hwnd;
static HDC   g_hdc;
static HGLRC g_glrc;
static GLuint g_tex;
static GLuint g_bgtex;    /* 2D drawn behind object-list scenes (draw_2d_under) */
static int g_w, g_h;                /* the 2D screen the game draws on (ui.h), not the monitor's pixels */
static int g_winw, g_winh;          /* the window's size in windowed mode: the game's own mode */
static int g_ui_on;                 /* the 2D screen has the monitor's shape and the input proxy handles menus */
static int g_hud_middle = 1;        /* [Display] HudMiddle */
static int g_ui_filter = 2;         /* [Display] UiFilter */
static int g_hor_plus = 1;
static uint16_t *g_screen;          /* RGB565, g_w x g_h */
static int g_texW, g_texH;
static int g_in3d, g_inOpt2d;
static int g_windowed;

static int gl_setup(HWND hwnd)
{
    g_hdc = GetDC(hwnd);
    if (!g_hdc) { logf_("GL: GetDC failed (%lu)", GetLastError()); return 0; }
    int cur = GetPixelFormat(g_hdc);
    logf_("GL: window %p, DC %p, existing pixel format %d", (void *)hwnd, (void *)g_hdc, cur);
    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 24; pfd.cStencilBits = 8;   /* stencil: mirrors */
    pfd.iLayerType = PFD_MAIN_PLANE;
    int pf = ChoosePixelFormat(g_hdc, &pfd);
    logf_("GL: ChoosePixelFormat -> %d", pf);
    {
        PIXELFORMATDESCRIPTOR got; memset(&got, 0, sizeof got);
        if (DescribePixelFormat(g_hdc, pf, sizeof got, &got))
            logf_("GL: pixel format %d: colour %d, depth %d, stencil %d", pf, got.cColorBits, got.cDepthBits, got.cStencilBits);
    }
    if (!pf) return 0;
    if (cur == 0) {
        if (!SetPixelFormat(g_hdc, pf, &pfd)) {
            logf_("GL: SetPixelFormat failed (%lu)", GetLastError());
            return 0;
        }
    } else if (cur != pf) {
        logf_("GL: window already has pixel format %d; trying to use it", cur);
    }
    g_glrc = wglCreateContext(g_hdc);
    if (!g_glrc) { logf_("GL: wglCreateContext failed (%lu)", GetLastError()); return 0; }
    if (!wglMakeCurrent(g_hdc, g_glrc)) { logf_("GL: wglMakeCurrent failed (%lu)", GetLastError()); return 0; }
    logf_("GL: context OK. Vendor '%s', renderer '%s', version '%s'",
          (const char *)glGetString(GL_VENDOR), (const char *)glGetString(GL_RENDERER),
          (const char *)glGetString(GL_VERSION));
    glGenTextures(1, &g_tex);
    return 1;
}

static void gamma_gl_lost(void);
static void shot_gl_lost(void);
static void gl_teardown(void)
{
    if (g_glrc) {
        if (g_tex) glDeleteTextures(1, &g_tex);
        g_tex = 0;
        if (g_bgtex) glDeleteTextures(1, &g_bgtex);
        g_bgtex = 0;
        w3d_gl_lost(); pm_gl_lost(); gamma_gl_lost(); shot_gl_lost(); os_gl_lost();
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_glrc);
        g_glrc = NULL;
    }
    if (g_hdc) { ReleaseDC(g_hwnd, g_hdc); g_hdc = NULL; }
    g_texW = g_texH = 0;
}

/* [Display] Monitor: Windows device name of the monitor to use ("\\\\.\\DISPLAY2"); empty, or a
   monitor that isn't connected, = the primary. (The original always used the primary display.) */
typedef struct { const char *want; HMONITOR found; } MonFind;
static BOOL CALLBACK mon_find_cb(HMONITOR m, HDC dc, LPRECT rc, LPARAM lp)
{
    (void)dc; (void)rc;
    MonFind *f = (MonFind *)lp;
    MONITORINFOEXA mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi;
    if (GetMonitorInfoA(m, (MONITORINFO *)&mi) && !_stricmp(mi.szDevice, f->want)) { f->found = m; return FALSE; }
    return TRUE;
}
static HMONITOR chosen_monitor(MONITORINFOEXA *mi)
{
    char ini[MAX_PATH], want[64];
    exe_dir_file(ini, "ringmaster_ren.ini");
    GetPrivateProfileStringA("Display", "Monitor", "", want, sizeof want, ini);
    HMONITOR m = NULL;
    if (*want) {
        MonFind f = { want, NULL };
        EnumDisplayMonitors(NULL, NULL, mon_find_cb, (LPARAM)&f);
        m = f.found;
        static int warned;
        if (!m && !warned) { warned = 1; logf_("monitor: %s is not connected; using the primary monitor", want); }
    }
    if (!m) { POINT o = { 0, 0 }; m = MonitorFromPoint(o, MONITOR_DEFAULTTOPRIMARY); }
    memset(mi, 0, sizeof *mi); mi->cbSize = sizeof *mi;
    GetMonitorInfoA(m, (MONITORINFO *)mi);
    return m;
}

/* Borderless window covering the monitor (or a normal window if "windowed"). */
static void place_window(void)
{
    MONITORINFOEXA mi;
    chosen_monitor(&mi);
    if (g_windowed) {
        RECT r = { 0, 0, g_winw, g_winh };
        DWORD st = (DWORD)GetWindowLongA(g_hwnd, GWL_STYLE);
        AdjustWindowRect(&r, st, FALSE);
        int w = r.right - r.left, h = r.bottom - r.top;
        RECT a = mi.rcWork;          /* centred on the chosen monitor's work area */
        int x = a.left + ((a.right - a.left) - w) / 2, y = a.top + ((a.bottom - a.top) - h) / 2;
        if (x < a.left) x = a.left;
        if (y < a.top) y = a.top;
        SetWindowPos(g_hwnd, HWND_NOTOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_FRAMECHANGED);
        logf_("window: windowed %dx%d on %s", g_winw, g_winh, mi.szDevice);
        return;
    }
    SetWindowLongA(g_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    int front = GetForegroundWindow() == g_hwnd;
    /* [Display] Overscan=1 (default since 18 Dec, confirmed by PaulloDEC): one pixel taller than the
       monitor, so the driver never puts the window in exclusive fullscreen, which held back
       the activation messages and left the picture on screen at the first alt-tab. */
    char ini[MAX_PATH]; exe_dir_file(ini, "ringmaster_ren.ini");
    int over = (int)GetPrivateProfileIntA("Display", "Overscan", 1, ini) ? 1 : 0;
    /* not under Wine or Proton: no such driver there, and the Steam Deck would squeeze 801 lines into its 800, a slight blur */
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    const char *(__cdecl *wv)(void) = nt ? (const char *(__cdecl *)(void))(void *)GetProcAddress(nt, "wine_get_version") : NULL;
    if (wv) { over = 0; logf_("running under Wine or Proton (%s)", wv()); }
    SetWindowPos(g_hwnd, front ? HWND_TOP : NULL, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top + over,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE | (front ? 0 : SWP_NOZORDER));
    logf_("window: borderless %ldx%ld on %s%s", mi.rcMonitor.right - mi.rcMonitor.left,
          mi.rcMonitor.bottom - mi.rcMonitor.top, mi.szDevice, over ? " (+1 pixel overscan)" : "");
}

/* F12: save what is on screen as ringmaster_shotNNN.bmp next to the exe. */
static void save_screenshot(int w, int h)
{
    static int n;
    int row = (w * 3 + 3) & ~3;
    uint8_t *buf = malloc((size_t)row * h);
    if (!buf) return;
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, 0x80E0 /* GL_BGR */, GL_UNSIGNED_BYTE, buf);
    char name[32], p[MAX_PATH];
    for (;;) {
        sprintf(name, "ringmaster_shot%03d.bmp", n++);
        exe_dir_file(p, name);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES || n > 999) break;
    }
    FILE *f = fopen(p, "wb");
    if (f) {
        uint32_t size = 54 + (uint32_t)row * h;
        uint8_t hd[54] = { 'B', 'M' };
        *(uint32_t *)(hd + 2) = size; *(uint32_t *)(hd + 10) = 54; *(uint32_t *)(hd + 14) = 40;
        *(int32_t *)(hd + 18) = w; *(int32_t *)(hd + 22) = h;
        *(uint16_t *)(hd + 26) = 1; *(uint16_t *)(hd + 28) = 24; *(uint32_t *)(hd + 34) = (uint32_t)row * h;
        fwrite(hd, 1, 54, f); fwrite(buf, 1, (size_t)row * h, f); fclose(f);
        logf_("screenshot saved: %s", p);
    }
    free(buf);
}

static uint32_t *g_overlay;     /* RGBA copy of the 2D screen; KEY565 -> transparent */

/* ------------------------------------------------------------ timing */
static LARGE_INTEGER g_qpf;
static double now_ms(void)
{
    LARGE_INTEGER t;
    if (!g_qpf.QuadPart) QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)g_qpf.QuadPart;
}
static struct { double start, last, t3d, t2d, tswap, worst; int frames; } g_perf;
static double g_f3d;            /* this frame's 3D time, for the frame monitor */
static void perf_frame_done(void)
{
    double t = now_ms();
    if (g_perf.last > 0) { double d = t - g_perf.last; if (d > g_perf.worst) g_perf.worst = d; }
    g_perf.last = t;
    if (!g_perf.start) g_perf.start = t;
    g_perf.frames++;
    if (t - g_perf.start >= 5000.0) {
        int n = g_perf.frames;
        PmStats ps; pm_stats(t, 5000.0, &ps);
        unsigned hit = ps.frames ? pm_hitches(t, 5000.0, ps.median) : 0;
        logf_("perf: %.1f fps, frame %.2f ms (worst %.1f, 1%% low %.1f fps, jitter %.2f ms, %u hitches): 3D %.2f ms, 2D convert+upload %.2f ms, swap %.2f ms",
              n * 1000.0 / (t - g_perf.start), (t - g_perf.start) / n, g_perf.worst, ps.low1, ps.jitter, hit,
              g_perf.t3d / n, g_perf.t2d / n, g_perf.tswap / n);
        w3d_parts_log();
        memset(&g_perf, 0, sizeof g_perf);
        g_perf.last = t;
    }
}

/* ------------------------------------------------------------ window behaviour */
static WNDPROC g_prevProc;
static int g_vsync = 1;

static void clip_to_window(int on)
{
    if (!on || g_windowed) { ClipCursor(NULL); return; }
    RECT r; GetWindowRect(g_hwnd, &r);
    ClipCursor(&r);
}

/* ---- switching away (alt-tab) ----
   The engine only stops pulling the cursor to the middle of the window, and only shuts the
   renderer down, when WM_ACTIVATEAPP(FALSE) reaches its window procedure. Test 59's log
   showed no such message at all, even with Task Manager in front, so test 60 logs every
   focus message the window gets, and a watcher thread checks which window is really in
   front. If another program is in front and the engine was never told, the watcher posts
   the message itself (ini [Display] FocusFallback=1). */
static volatile LONG g_wnd_msgs;        /* messages seen by our hook */
static volatile LONG g_app_active = -1; /* last WM_ACTIVATEAPP the engine got: -1 none yet, 0, 1 */
static volatile LONG g_app_synth;       /* the last one was posted by the watcher */
static int g_focus_fallback = 1, g_min_on_switch = 1;
static int g_focus_log_left = 400;

static const char *msg_name(UINT m)
{
    switch (m) {
    case WM_ACTIVATE: return "WM_ACTIVATE";
    case WM_ACTIVATEAPP: return "WM_ACTIVATEAPP";
    case WM_NCACTIVATE: return "WM_NCACTIVATE";
    case WM_SETFOCUS: return "WM_SETFOCUS";
    case WM_KILLFOCUS: return "WM_KILLFOCUS";
    case WM_SYSKEYDOWN: return "WM_SYSKEYDOWN";
    case WM_SYSKEYUP: return "WM_SYSKEYUP";
    case WM_SYSCOMMAND: return "WM_SYSCOMMAND";
    case WM_SHOWWINDOW: return "WM_SHOWWINDOW";
    case WM_SIZE: return "WM_SIZE";
    case WM_CANCELMODE: return "WM_CANCELMODE";
    case WM_CAPTURECHANGED: return "WM_CAPTURECHANGED";
    }
    return NULL;
}

static LRESULT CALLBACK ring_wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    InterlockedIncrement(&g_wnd_msgs);
    {
        const char *nm = msg_name(msg);
        if (nm && g_focus_log_left > 0) {
            g_focus_log_left--;
            logf_("wndproc: %s wp %08lx lp %08lx (foreground %p)", nm, (unsigned long)wp, (unsigned long)lp,
                  (void *)GetForegroundWindow());
        }
    }
    switch (msg) {
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) { SetCursor(NULL); return TRUE; }
        break;
    case WM_ACTIVATEAPP: {
        int synth = lp == 0x52494e47;   /* 'RING': posted by our watcher */
        logf_("window %s%s", wp ? "activated" : "deactivated (switched away)", synth ? " [posted by Ringmaster]" : "");
        InterlockedExchange(&g_app_active, wp ? 1 : 0);
        InterlockedExchange(&g_app_synth, synth);
        if (wp) SetCursor(NULL);
        clip_to_window(wp != 0);
        WNDPROC prev = g_prevProc;
        LRESULT r = CallWindowProcA(prev, h, msg, wp, lp);
        if (!wp && !g_windowed && g_min_on_switch) {
            ShowWindow(h, SW_SHOWMINNOACTIVE);
            logf_("window: minimised while switched away");
        }
        return r;
    }
    }
    return CallWindowProcA(g_prevProc, h, msg, wp, lp);
}

static HWND g_watch_hwnd;               /* the game window, kept across renderer restarts */
static HANDLE g_watch_thread;

/* which window is in front, for focus problems. Never its title: it can be a web page or a document of the player's. */
static void describe_window(HWND w, char *out, size_t n)
{
    char cls[64] = "";
    DWORD pid = 0;
    if (w) {
        GetClassNameA(w, cls, sizeof cls);
        GetWindowThreadProcessId(w, &pid);
    }
    snprintf(out, n, "%p class '%s' pid %lu%s", (void *)w, cls, (unsigned long)pid,
             pid == GetCurrentProcessId() ? " (the game)" : "");
}

static DWORD WINAPI focus_watch(void *unused)
{
    (void)unused;
    HWND last = (HWND)-1;
    int other_polls = 0, ours_polls = 0;
    LONG last_msgs = 0; DWORD last_msg_log = GetTickCount();
    for (;;) {
        Sleep(200);
        HWND gw = g_watch_hwnd;
        if (!gw || !IsWindow(gw)) continue;
        HWND fg = GetForegroundWindow();
        DWORD pid = 0;
        if (fg) GetWindowThreadProcessId(fg, &pid);
        int ours = fg && pid == GetCurrentProcessId();
        if (fg != last) {
            char d[200]; describe_window(fg, d, sizeof d);
            logf_("foreground: %s", fg ? d : "none");
            last = fg;
        }
        /* is our hook still the window procedure while the renderer is running? */
        if (g_prevProc && (WNDPROC)GetWindowLongPtrA(gw, GWLP_WNDPROC) != ring_wndproc) {
            static int told;
            if (!told) {
                told = 1;
                void *pw = (void *)GetWindowLongPtrW(gw, GWLP_WNDPROC);
                HMODULE mod = NULL; char mn[MAX_PATH] = "?";
                if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                       (LPCSTR)pw, &mod) && mod)
                    GetModuleFileNameA(mod, mn, sizeof mn);
                logf_("window hook: another layer on top of ours: %p (wide %p, in %s)",
                      (void *)GetWindowLongPtrA(gw, GWLP_WNDPROC), pw, mn);
            }
        }
        if (GetTickCount() - last_msg_log > 5000) {
            LONG m = g_wnd_msgs;
            logf_("window: %ld messages through the hook in the last 5 s; engine told %s%s", (long)(m - last_msgs),
                  g_app_active < 0 ? "nothing yet" : g_app_active ? "active" : "switched away",
                  g_app_synth ? " (by Ringmaster)" : "");
            last_msgs = m; last_msg_log = GetTickCount();
        }
        other_polls = (!ours && fg) ? other_polls + 1 : 0;
        ours_polls = ours ? ours_polls + 1 : 0;
        if (!g_focus_fallback) continue;
        if (other_polls == 2 && g_app_active != 0) {
            logf_("focus: another program is in front but the engine was never told; posting WM_ACTIVATEAPP(FALSE)");
            PostMessageA(gw, WM_ACTIVATEAPP, FALSE, 0x52494e47);
        } else if (ours_polls == 2 && g_app_active == 0 && g_app_synth) {
            logf_("focus: the game is in front again; posting WM_ACTIVATEAPP(TRUE)");
            PostMessageA(gw, WM_ACTIVATEAPP, TRUE, 0x52494e47);
        }
    }
    return 0;
}

static void start_focus_watch(void)
{
    g_watch_hwnd = g_hwnd;
    if (!g_watch_thread) {
        g_watch_thread = CreateThread(NULL, 0, focus_watch, NULL, 0, NULL);
        logf_("focus watcher: %s (fallback %s, minimise on switch %s)", g_watch_thread ? "running" : "could not start",
              g_focus_fallback ? "on" : "off", g_min_on_switch ? "on" : "off");
    }
}

/* Hooked once for the whole run and never unhooked: something else (seen 18 Dec: a handle
   ffff0b8d, set about 0.4 s after start) wraps the window on top of us, so we could never take
   ourselves out of the chain safely, and the renderer stays loaded (DllMain pins it). */
static HWND g_hooked;
static void hook_window(void)
{
    if (g_hooked == g_hwnd) return;
    WNDPROC cur = (WNDPROC)GetWindowLongPtrA(g_hwnd, GWLP_WNDPROC);
    if (cur == ring_wndproc) { g_hooked = g_hwnd; return; }
    g_prevProc = cur;
    SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)ring_wndproc);
    g_hooked = g_hwnd;
}

static void unhook_window(void)
{
    ClipCursor(NULL);
}

/* Windows often refuses to hand focus to a newly started game window; borrow the
   current foreground thread's input state for a moment so it is allowed. */
static void bring_to_front(void)
{
    HWND fg = GetForegroundWindow();
    if (fg == g_hwnd) return;
    DWORD me = GetCurrentThreadId();
    DWORD other = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    if (other && other != me) AttachThreadInput(other, me, TRUE);
    /* No HWND_TOPMOST toggle any more (test 62): a topmost window covering the screen looks
       like a candidate for the driver's exclusive fullscreen, and after the first start the
       first alt-tab left the last frame on screen with activation messages held back. */
    BringWindowToTop(g_hwnd);
    SetForegroundWindow(g_hwnd);
    SetActiveWindow(g_hwnd);
    SetFocus(g_hwnd);
    if (other && other != me) AttachThreadInput(other, me, FALSE);
    logf_("window: brought to front (%s)", GetForegroundWindow() == g_hwnd ? "ok" : "Windows refused");
}

static void apply_vsync(void)
{
    typedef BOOL (WINAPI *PFN_Swap)(int);
    PFN_Swap sw = (PFN_Swap)(void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (g_vsync >= 0 && sw) sw(g_vsync);
    logf_("vsync: %s", g_vsync < 0 ? "driver default" : (sw ? (g_vsync ? "on" : "off") : "not supported"));
}

static uint32_t g_lut565[65536];
static int g_lutReady;
static void lut_build(void)
{
    if (g_lutReady) return;
    for (uint32_t p = 0; p < 65536; p++) {
        uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
        r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
        g_lut565[p] = r | (g << 8) | (b << 16) | 0xFF000000u;
    }
    g_lut565[KEY565] = 0;
    g_lutReady = 1;
}

/* The original draws the 3D view straight over the back buffer, so 2D the game drew earlier in
   the frame stays behind it wherever the 3D draws nothing. Object-list scenes (draw mode 2: the
   intermission's player portrait, character select) rely on that: their background is 2D art.
   Before the view's rectangle is handed to the 3D, its current 2D pixels are drawn into the
   frame as the background (KEY565 = nothing drawn stays as is). Levels (draw mode 1) cover their
   whole view and keep the old behaviour. */
/* ------------------------------------------------------------ the 2D screen on the monitor */
static int g_movie_on, g_movie_rect[6];     /* a movie is showing: where, and its own size */
static int g_drawn2d;                       /* the game drew something else since the last frame */
/* A page drawn over a movie in the same frame (a skipped movie, then the menu) ends the movie: shown as
   part of it, the menu had the wrong shape for one frame. */
static void note_draw(int w, int h)
{
    g_drawn2d = 1;
    if (w >= UI_MENU_W * 3 / 4 && h >= UI_MENU_H * 3 / 4) { fakedd_drop_movie(); g_movie_on = 0; }
}

static int ui_mode(void)
{
    static HMODULE at; static int (__cdecl *f)(void);
    if (!g_ui_on) return UI_OFF;
    HMODULE h = GetModuleHandleA("dinput.dll");
    if (h != at) { at = h; f = h ? (int (__cdecl *)(void))(void *)GetProcAddress(h, "RingmasterUiMode") : NULL; }
    return f ? f() : UI_OFF;
}
__declspec(dllexport) int __cdecl RingmasterWideUi(void)    { return g_ui_on; }
__declspec(dllexport) int __cdecl RingmasterHudMargin(void) { return g_ui_on && g_hud_middle ? ui_margin(g_w, g_h) : 0; }
__declspec(dllexport) void __cdecl RingmasterTrueFov(float *x, float *y) { if (g_hor_plus) ui_true_fov(g_w, g_h, x, y); }

/* Which part of the 2D screen is shown, and where in the window (y down). */
static void ui_view(int ww, int wh, UiRect *src, UiRect *dst)
{
    UiRect all = { 0, 0, g_w, g_h };
    double shape = (double)g_w / g_h;
    *src = all;
    if (g_ui_on && g_movie_on) {
        /* The video player stretches a movie over the whole 2D screen, or centres it there. */
        const int *m = g_movie_rect;
        int x1 = m[0] < 0 ? 0 : m[0], y1 = m[1] < 0 ? 0 : m[1], x2 = m[2] > g_w ? g_w : m[2], y2 = m[3] > g_h ? g_h : m[3];
        if (x2 > x1 && y2 > y1) {
            UiRect r = { x1, y1, x2 - x1, y2 - y1 };
            *src = r;
            shape = m[5] > 0 ? (double)m[4] / m[5] : 0;
            if (shape < 1.2 || shape > 2.5) shape = 4.0 / 3.0;      /* e.g. stored at half height */
        }
    } else if (ui_mode() == UI_MENU) {
        UiRect r = { 0, 0, UI_MENU_W, UI_MENU_H };
        *src = r; shape = 4.0 / 3.0;
    }
    *dst = ui_fit(shape, ww, wh);
}

static void draw_2d_under(int x1, int y1, int x2, int y2, int ww, int wh)
{
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > g_w) x2 = g_w;
    if (y2 > g_h) y2 = g_h;
    int w = x2 - x1, h = y2 - y1;
    if (w <= 0 || h <= 0 || ww <= 0 || wh <= 0) return;
    lut_build();
    uint32_t *rgba = malloc((size_t)w * h * 4);
    if (!rgba) return;
    int any = 0;
    for (int y = 0; y < h; y++) {
        const uint16_t *src = g_screen + (size_t)(y1 + y) * g_w + x1;
        uint32_t *d = rgba + (size_t)y * w;
        for (int x = 0; x < w; x++) { d[x] = g_lut565[src[x]]; any |= src[x] != KEY565; }
    }
    if (any) {
        if (!g_bgtex) glGenTextures(1, &g_bgtex);
        glBindTexture(GL_TEXTURE_2D, g_bgtex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        /* the game screen fitted into the window, as present() */
        UiRect src, dst;
        ui_view(ww, wh, &src, &dst);
        glViewport(dst.x, wh - dst.y - dst.h, dst.w, dst.h);
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glOrtho(src.x, src.x + src.w, src.y + src.h, src.y, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_FOG); glDisable(GL_CULL_FACE);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
        glEnable(GL_TEXTURE_2D);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1, 1, 1, 1);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f((float)x1, (float)y1);
        glTexCoord2f(1, 0); glVertex2f((float)x2, (float)y1);
        glTexCoord2f(1, 1); glVertex2f((float)x2, (float)y2);
        glTexCoord2f(0, 1); glVertex2f((float)x1, (float)y2);
        glEnd();
        glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST);
        static int logged;
        if (logged < 3) { logged++; logf_("object-list scene: 2D under the view (%d,%d)-(%d,%d) drawn as its background", x1, y1, x2, y2); }
    }
    free(rgba);
}


/* ------------------------------------------------------------ crash log */
extern volatile const char *g_ci_step;
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep)
{
    static int count;
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    /* vectored: sees exceptions the game may handle itself too, so log only real faults, a few times */
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION && er->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION &&
        er->ExceptionCode != EXCEPTION_INT_DIVIDE_BY_ZERO && er->ExceptionCode != EXCEPTION_PRIV_INSTRUCTION)
        return EXCEPTION_CONTINUE_SEARCH;
    if (++count > 4) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT *c = ep->ContextRecord;
    char mod[MAX_PATH] = "?";
    HMODULE hm = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)er->ExceptionAddress, &hm))
        GetModuleFileNameA(hm, mod, MAX_PATH);
    logf_("CRASH: code %08lx at %p (%s + 0x%lx), canvas step '%s'", er->ExceptionCode, er->ExceptionAddress, mod,
          hm ? (unsigned long)((uintptr_t)er->ExceptionAddress - (uintptr_t)hm) : 0UL, (const char *)g_ci_step);
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
        logf_("CRASH: %s address %p", er->ExceptionInformation[0] ? "writing" : "reading", (void *)er->ExceptionInformation[1]);
    logf_("CRASH: eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx",
          c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    const uint32_t *sp = (const uint32_t *)c->Esp;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery(sp, &mi, sizeof mi) && mi.State == MEM_COMMIT)
        logf_("CRASH: stack %08x %08x %08x %08x %08x %08x %08x %08x", sp[0], sp[1], sp[2], sp[3], sp[4], sp[5], sp[6], sp[7]);
    /* the way there: everything on the stack that points just behind a call in some module, newest first. A crash in
       ntdll says nothing by itself; the module that asked does */
    if (VirtualQuery(sp, &mi, sizeof mi) && mi.State == MEM_COMMIT) {
        const uint32_t *end = (const uint32_t *)((const uint8_t *)mi.BaseAddress + mi.RegionSize);
        char line[900] = ""; int len = 0, found = 0;
        for (int i = 0; i < 2000 && sp + i < end && found < 32; i++) {
            const uint8_t *r = (const uint8_t *)(uintptr_t)sp[i]; MEMORY_BASIC_INFORMATION m2; HMODULE rm = NULL; char rn[MAX_PATH] = "?";
            if ((uintptr_t)r < 0x10000 || !VirtualQuery(r, &m2, sizeof m2) || m2.State != MEM_COMMIT || !(m2.Protect & 0xF0) || (m2.Protect & (PAGE_GUARD | PAGE_EXECUTE))
                || r < (const uint8_t *)m2.BaseAddress + 6) continue;
            if (r[-5] != 0xE8 && !(r[-6] == 0xFF && r[-5] == 0x15) && !(r[-2] == 0xFF && (r[-1] & 0x38) == 0x10) && !(r[-3] == 0xFF && (r[-2] & 0x38) == 0x10) && !(r[-6] == 0xFF && (r[-5] & 0x38) == 0x10)) continue;
            if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)r, &rm)) continue;
            GetModuleFileNameA(rm, rn, MAX_PATH); const char *b = strrchr(rn, '\\'); b = b ? b + 1 : rn;
            int w = snprintf(line + len, sizeof line - len, " %s+%lx", b, (unsigned long)(r - (const uint8_t *)rm)); if (w < 0 || w >= (int)sizeof line - len) break;
            len += w; found++;
            if (len > 380 || found == 32) { logf_("CRASH: called from%s", line); len = 0; line[0] = 0; }
        }
        if (len) logf_("CRASH: called from%s", line);
    }
    /* which sound and music parts are loaded: under Wine these are half finished */
    { static const char *const k[] = { "dmusic.dll", "dmime.dll", "dmsynth.dll", "dmstyle.dll", "dmband.dll", "dmloader.dll", "dsound.dll", "mss32.dll", "dinput.dll" }; char l[256] = "";
      for (int i = 0; i < 9; i++) { HMODULE q = GetModuleHandleA(k[i]); if (q) snprintf(l + strlen(l), sizeof l - strlen(l), " %s=%p", k[i], (void *)q); } logf_("CRASH: loaded:%s", l); }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ---- Gamma (brightness). The original (d3d.ren 0x1001f0e0) reads the console variable Gamma every
   frame and, in fullscreen only, sets the screen's gamma ramp to ramp[i] = pow(i / 255, Gamma) * 255
   for red, green and blue alike (pow at 0x10038fe0, x = i * (1/255), y = Gamma). The game's menu
   keeps Gamma in 0.05..2.0 (cshell 0x20032250; slider = 100 - Gamma * 50, so lower is brighter).
   Ringmaster applies the same curve to the finished frame (3D and 2D) instead of the screen's ramp,
   so the desktop is never touched and a crash can't leave it changed; and in a window too. */
typedef GLuint (APIENTRY *PFN_CreateShader)(GLenum);
typedef void (APIENTRY *PFN_ShaderSource)(GLuint, GLsizei, const char *const *, const GLint *);
typedef void (APIENTRY *PFN_Uint)(GLuint);
typedef GLuint (APIENTRY *PFN_CreateProgram)(void);
typedef void (APIENTRY *PFN_Attach)(GLuint, GLuint);
typedef void (APIENTRY *PFN_GetIv)(GLuint, GLenum, GLint *);
typedef GLint (APIENTRY *PFN_GetUniLoc)(GLuint, const char *);
typedef void (APIENTRY *PFN_Uni1f)(GLint, GLfloat);
typedef void (APIENTRY *PFN_Uni1i)(GLint, GLint);
static PFN_Uint glUseProgram_;
static PFN_Uni1f glUniform1f_;
static GLuint g_gamma_prog, g_gamma_tex;
static GLint g_gamma_loc_g;
static int g_gamma_state;              /* 0 untried, 1 ready, -1 unavailable */
static int g_gamma_tw, g_gamma_th;

static PFN_GetUniLoc g_gul;
/* A fragment program with its texture on unit 0; 0 if the driver can't. */
static GLuint make_program(const char *fs, const char *what)
{
    PFN_CreateShader cs = (PFN_CreateShader)(void *)wglGetProcAddress("glCreateShader");
    PFN_ShaderSource ss = (PFN_ShaderSource)(void *)wglGetProcAddress("glShaderSource");
    PFN_Uint comp = (PFN_Uint)(void *)wglGetProcAddress("glCompileShader");
    PFN_CreateProgram cp = (PFN_CreateProgram)(void *)wglGetProcAddress("glCreateProgram");
    PFN_Attach at = (PFN_Attach)(void *)wglGetProcAddress("glAttachShader");
    PFN_Uint link = (PFN_Uint)(void *)wglGetProcAddress("glLinkProgram");
    PFN_GetIv giv = (PFN_GetIv)(void *)wglGetProcAddress("glGetProgramiv");
    PFN_Uni1i u1i = (PFN_Uni1i)(void *)wglGetProcAddress("glUniform1i");
    g_gul = (PFN_GetUniLoc)(void *)wglGetProcAddress("glGetUniformLocation");
    glUseProgram_ = (PFN_Uint)(void *)wglGetProcAddress("glUseProgram");
    glUniform1f_ = (PFN_Uni1f)(void *)wglGetProcAddress("glUniform1f");
    if (!cs || !ss || !comp || !cp || !at || !link || !giv || !g_gul || !u1i || !glUseProgram_ || !glUniform1f_) {
        logf_("%s: no GLSL in this OpenGL driver; not used", what);
        return 0;
    }
    GLuint sh = cs(0x8B30 /* GL_FRAGMENT_SHADER */);
    ss(sh, 1, &fs, NULL); comp(sh);
    GLuint pr = cp(); at(pr, sh); link(pr);
    GLint ok = 0; giv(pr, 0x8B82 /* GL_LINK_STATUS */, &ok);
    if (!ok) { logf_("%s: shader didn't link; not used", what); return 0; }
    glUseProgram_(pr); u1i(g_gul(pr, "t"), 0); glUseProgram_(0);
    logf_("%s: ready", what);
    return pr;
}

static int gamma_init(void)
{
    if (g_gamma_state) return g_gamma_state > 0;
    g_gamma_state = -1;
    g_gamma_prog = make_program(
        "uniform sampler2D t; uniform float g;\n"
        "void main() { vec3 c = texture2D(t, gl_TexCoord[0].st).rgb;\n"
        "  gl_FragColor = vec4(pow(c, vec3(g)), 1.0); }\n", "gamma");
    if (!g_gamma_prog) return 0;
    g_gamma_loc_g = g_gul(g_gamma_prog, "g");
    glGenTextures(1, &g_gamma_tex);
    g_gamma_state = 1;
    return 1;
}

/* [Display] UiFilter: how the 2D screen is enlarged. 0 = bilinear (soft), 1 = sharp (Catmull-Rom,
   kept within the colours around each point so edges get no halo), 2 = the original's square pixels
   with even edges. x0..y1 is the part shown: nothing outside it may bleed in. The colours are
   premultiplied (see-through is all zero), so edges over the 3D view get no dark rim. */
static GLuint g_ui_prog[5];             /* 3, 4: 1 and 2 with dithering, for the 3D picture */
static int g_ui_state[5];
static GLint g_ui_loc[5][7];
static int ui_program(int k)
{
    static const char *head =
        "uniform sampler2D t; uniform float w, h, x0, y0, x1, y1, s;\n"
        "vec4 at(vec2 p) { return texture2D(t, clamp(p, vec2(x0, y0) + 0.5, vec2(x1, y1) - 0.5) / vec2(w, h)); }\n";
    static const char *body[3] = { "",
        "void main() { vec2 p = gl_TexCoord[0].st, c = floor(p - 0.5) + 0.5, f = p - c;\n"
        "  vec2 a = f * (-0.5 + f * (1.0 - 0.5 * f)), b = 1.0 + f * f * (-2.5 + 1.5 * f);\n"
        "  vec2 d = f * (0.5 + f * (2.0 - 1.5 * f)), e = f * f * (-0.5 + 0.5 * f), m = b + d, q = c + d / m;\n"
        "  vec4 r = at(vec2(q.x, c.y - 1.0)) * m.x * a.y + at(vec2(c.x - 1.0, q.y)) * a.x * m.y\n"
        "         + at(q) * m.x * m.y + at(vec2(c.x + 2.0, q.y)) * e.x * m.y + at(vec2(q.x, c.y + 2.0)) * m.x * e.y\n"
        "         + at(c + vec2(-1.0, -1.0)) * a.x * a.y + at(c + vec2(2.0, -1.0)) * e.x * a.y\n"
        "         + at(c + vec2(-1.0, 2.0)) * a.x * e.y + at(c + vec2(2.0, 2.0)) * e.x * e.y;\n"
        "  vec4 i = at(c), j = at(c + vec2(1.0, 0.0)), k = at(c + vec2(0.0, 1.0)), l = at(c + 1.0);\n"
        "  gl_FragColor = clamp(r, min(min(i, j), min(k, l)), max(max(i, j), max(k, l))); }\n",
        "void main() { vec2 p = gl_TexCoord[0].st, c = floor(p) + 0.5, f = p - c;\n"
        "  float e = 0.5 - 0.5 / max(s, 1.0);\n"
        "  gl_FragColor = at(c + (f - clamp(f, -e, e)) * max(s, 1.0)); }\n" };
    static const char *names[7] = { "w", "h", "x0", "y0", "x1", "y1", "s" };
    if (k < 1 || k > 4) return 0;
    if (!g_ui_state[k]) {
        static const char *what[5] = { "", "2D filter (sharp)", "2D filter (pixels)", "3D filter (sharp)", "3D filter (pixels)" };
        char src[3200];
        snprintf(src, sizeof src, "%s%s%s%s", k > 2 ? RM_DITHER_HEAD : "", head, body[k > 2 ? k - 2 : k], k > 2 ? RM_DITHER_TAIL : "");
        g_ui_prog[k] = make_program(src, what[k]);
        g_ui_state[k] = g_ui_prog[k] ? 1 : -1;
        for (int i = 0; i < 7 && g_ui_prog[k]; i++) g_ui_loc[k][i] = g_gul(g_ui_prog[k], names[i]);
    }
    return g_ui_state[k] > 0;
}

/* for offscreen.c (rmgl.h) */
GLuint rm_make_program(const char *fs, const char *what) { return make_program(fs, what); }
GLint rm_uniform(GLuint p, const char *n) { return g_gul(p, n); }
void rm_use_program(GLuint p) { glUseProgram_(p); }
void rm_uniform1f(GLint l, float v) { glUniform1f_(l, v); }
int rm_ui_filter(int k, int w, int h, float scale, int dither)
{
    if (dither && ui_program(k + 2)) k += 2;
    if (!ui_program(k)) return 0;
    const float v[7] = { (float)w, (float)h, 0, 0, (float)w, (float)h, scale };
    glUseProgram_(g_ui_prog[k]);
    for (int i = 0; i < 7; i++) glUniform1f_(g_ui_loc[k][i], v[i]);
    return 1;
}

/* The context is about to go: its program and texture go with it (resolution change, restart). */
static void gamma_gl_lost(void)
{
    if (g_gamma_tex) glDeleteTextures(1, &g_gamma_tex);
    g_gamma_tex = 0; g_gamma_prog = 0; g_gamma_state = 0; g_gamma_tw = g_gamma_th = 0;
    memset(g_ui_state, 0, sizeof g_ui_state); memset(g_ui_prog, 0, sizeof g_ui_prog);
}

/* Runs after the 2D layer, before the screenshot key and the frame monitor. */
static void gamma_pass(int ww, int wh)
{
    const char *v = cvar_string("Gamma");
    float g = v ? (float)atof(v) : 1.0f;
    if (g <= 0.0f || (g > 0.999f && g < 1.001f)) return;   /* 1.0 = unchanged; 0 or unset = as 1.0 */
    if (!gamma_init()) return;
    glBindTexture(GL_TEXTURE_2D, g_gamma_tex);
    if (g_gamma_tw != ww || g_gamma_th != wh) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, ww, wh, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        g_gamma_tw = ww; g_gamma_th = wh;
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, ww, wh);
    glViewport(0, 0, ww, wh);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glUseProgram_(g_gamma_prog);
    glUniform1f_(g_gamma_loc_g, g);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(1, 0); glVertex2f(1, -1);
    glTexCoord2f(1, 1); glVertex2f(1, 1);
    glTexCoord2f(0, 1); glVertex2f(-1, 1);
    glEnd();
    glUseProgram_(0);
    glDisable(GL_TEXTURE_2D);
}

/* ------------------------------------------------------------ save-game thumbnails
   The game asks for one (renderer table +0xec) just as the menu opens, on a quick save, and a few frames
   into a level. The original read the picture then on the monitor. We can't rely on reading that back, so the
   middle 4:3 part of the last frame of a level is kept in a texture, renewed a few times a second. */
static GLuint g_shot_tex; static int g_shot_w, g_shot_h, g_shot_ok; static double g_shot_at;
static int g_late_clear = 1;                /* [Display] LateClear */
static int g_level_frame;                   /* this frame shows a level */
static struct { char file[MAX_PATH]; int w, h; } g_shot_ask;    /* wanted before there was one */

static void shot_write(const char *file, int w, int h)
{
    uint8_t *px = malloc((size_t)g_shot_w * g_shot_h * 3);
    if (!px) return;
    double t0 = now_ms();
    glBindTexture(GL_TEXTURE_2D, g_shot_tex);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    int ok = thumb_write_pcx(file, px, g_shot_w, g_shot_h, w, h);
    logf_("thumbnail %dx%d %s: %s (%.1f ms)", w, h, ok ? "saved" : "could not be saved", file, now_ms() - t0);
    free(px);
}
static void shot_keep(int ww, int wh)       /* before gamma: the menu showing it gets gamma too */
{
    double t = now_ms();
    if (!g_level_frame || (g_shot_ok && !g_shot_ask.file[0] && t - g_shot_at < 250)) return;
    UiRect r = ui_fit(4.0 / 3.0, ww, wh);
    if (!g_shot_tex) glGenTextures(1, &g_shot_tex);
    glBindTexture(GL_TEXTURE_2D, g_shot_tex);
    if (g_shot_w != r.w || g_shot_h != r.h) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, r.w, r.h, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        g_shot_w = r.w; g_shot_h = r.h;
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, r.x, wh - r.y - r.h, r.w, r.h);
    g_shot_ok = 1; g_shot_at = t;
    if (g_shot_ask.file[0]) { shot_write(g_shot_ask.file, g_shot_ask.w, g_shot_ask.h); g_shot_ask.file[0] = 0; }
}
static void shot_gl_lost(void)
{
    if (g_shot_tex) glDeleteTextures(1, &g_shot_tex);
    g_shot_tex = 0; g_shot_w = g_shot_h = g_shot_ok = 0;
}
/* +0xec */
static void __cdecl r_ScreenToPCX(const char *file, int w, int h)
{
    logf_("ScreenToPCX '%s' %d x %d", file ? file : "(null)", w, h);
    if (!file || !*file || w < 1 || h < 1) return;
    if (g_glrc && g_shot_ok) { shot_write(file, w, h); return; }
    snprintf(g_shot_ask.file, sizeof g_shot_ask.file, "%s", file); g_shot_ask.w = w; g_shot_ask.h = h;
}

static void present(void)
{
    if (!g_glrc || !g_screen) return;
    RECT cr; GetClientRect(g_hwnd, &cr);
    int ww = cr.right - cr.left, wh = cr.bottom - cr.top;
    if (ww <= 0 || wh <= 0) return;

    static uint16_t *prev;          /* last frame's 2D layer, to skip unchanged rows */
    int fresh = 0;
    if (g_texW != g_w || g_texH != g_h) {
        free(g_overlay); free(prev);
        g_overlay = malloc((size_t)g_w * g_h * 4);
        prev = malloc((size_t)g_w * g_h * 2);
        fresh = 1;
    }
    if (!g_overlay || !prev) return;
    double t0 = now_ms();
    lut_build();
    /* Only rows that changed since last frame are converted and sent to the card.
       In play most of the layer is the transparent 3D area and the HUD rarely changes. */
    int y0 = g_h, y1 = -1;
    for (int y = 0; y < g_h; y++) {
        const uint16_t *s = g_screen + (size_t)y * g_w;
        uint16_t *p = prev + (size_t)y * g_w;
        if (!fresh && memcmp(s, p, (size_t)g_w * 2) == 0) continue;
        memcpy(p, s, (size_t)g_w * 2);
        uint32_t *d = g_overlay + (size_t)y * g_w;
        for (int x = 0; x < g_w; x++) d[x] = g_lut565[s[x]];
        if (y < y0) y0 = y;
        y1 = y;
    }

    glBindTexture(GL_TEXTURE_2D, g_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (g_texW != g_w || g_texH != g_h) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_w, g_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_overlay);
        g_texW = g_w; g_texH = g_h;
        logf_("GL: screen texture %dx%d created (glGetError %u)", g_w, g_h, (unsigned)glGetError());
    } else if (y1 >= y0) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y0, g_w, y1 - y0 + 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        g_overlay + (size_t)y0 * g_w);
    }

    /* A movie is on screen from its first frame until the game draws something else. */
    if (fakedd_take_movie(g_movie_rect)) g_movie_on = 1;
    else if (g_drawn2d) g_movie_on = 0;
    g_drawn2d = 0;

    os_end(ww, wh);              /* the 3D view, if it has its own resolution */
    os_black_now();              /* a frame without one */
    {   /* [Display] PictureShape: a view sliding out of the picture (the information panel's ball) used to be
           cut off by the edge of the screen; the bars beside the picture must do it now */
        UiRect p = ui_fit((double)g_w / g_h, ww, wh);
        const int bar[4][4] = { { 0, 0, p.x, wh }, { p.x + p.w, 0, ww - p.x - p.w, wh }, { 0, 0, ww, p.y }, { 0, p.y + p.h, ww, wh - p.y - p.h } };
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glClearColor(0, 0, 0, 1); glEnable(GL_SCISSOR_TEST);
        for (int i = 0; i < 4; i++)
            if (bar[i][2] > 0 && bar[i][3] > 0) { glScissor(bar[i][0], wh - bar[i][1] - bar[i][3], bar[i][2], bar[i][3]); glClear(GL_COLOR_BUFFER_BIT); }
        glDisable(GL_SCISSOR_TEST);
    }
    glBindTexture(GL_TEXTURE_2D, g_tex);        /* os_end leaves its own picture bound */

    UiRect src, dst;
    ui_view(ww, wh, &src, &dst);
    {
        static UiRect ls, ld; static int logged;
        if (logged < 60 && (memcmp(&ls, &src, sizeof src) || memcmp(&ld, &dst, sizeof dst))) {
            logged++; ls = src; ld = dst;
            logf_("2D: %dx%d at (%d,%d) of the %dx%d screen shown at (%d,%d) %dx%d%s", src.w, src.h, src.x, src.y,
                  g_w, g_h, dst.x, dst.y, dst.w, dst.h, g_movie_on ? ", movie" : "");
        }
    }
    glViewport(dst.x, wh - dst.y - dst.h, dst.w, dst.h);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);     /* the 2D screen's colours are premultiplied */
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4f(1, 1, 1, 1);
    float tx0 = (float)src.x, ty0 = (float)src.y, tx1 = (float)(src.x + src.w), ty1 = (float)(src.y + src.h);
    int k = dst.h > src.h ? g_ui_filter : 0;       /* only for enlarging */
    if (ui_program(k)) {
        const float v[7] = { (float)g_w, (float)g_h, tx0, ty0, tx1, ty1, (float)dst.h / src.h };
        glUseProgram_(g_ui_prog[k]);
        for (int i = 0; i < 7; i++) glUniform1f_(g_ui_loc[k][i], v[i]);
    } else {
        k = 0;
        /* stay half a pixel inside a part of the screen, so its neighbours don't bleed in */
        float in = src.w < g_w || src.h < g_h ? 0.5f : 0.0f;
        tx0 = (tx0 + in) / g_w; tx1 = (tx1 - in) / g_w; ty0 = (ty0 + in) / g_h; ty1 = (ty1 - in) / g_h;
    }
    glBegin(GL_QUADS);
    glTexCoord2f(tx0, ty1); glVertex2f(-1, -1);
    glTexCoord2f(tx1, ty1); glVertex2f(1, -1);
    glTexCoord2f(tx1, ty0); glVertex2f(1, 1);
    glTexCoord2f(tx0, ty0); glVertex2f(-1, 1);
    glEnd();
    if (k) glUseProgram_(0);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    shot_keep(ww, wh);
    g_level_frame = 0;
    gamma_pass(ww, wh);
    if (GetAsyncKeyState(VK_F12) & 1) save_screenshot(ww, wh);
    {   /* once: which input proxy is loaded (the monitor's mouse line needs v13 or later) */
        static int checked;
        if (!checked) {
            checked = 1;
            HMODULE h = GetModuleHandleA("dinput.dll");
            logf_("input proxy: %s", !h ? "no dinput.dll loaded" :
                  GetProcAddress(h, "RingmasterMouseCounters") ? "Ringmaster v13 or later" :
                  "a dinput.dll older than Ringmaster v13 (or not Ringmaster's)");
        }
    }
    { int sw, sh, sa; os_last(&sw, &sh, &sa); pm_3d_size(sw, sh, sa); }
    pm_draw(now_ms(), ww, wh, dst.x + dst.w);     /* after the screenshot: never in it */
    pm_gpu_end();
    double t1 = now_ms();
    frame_cap_wait();          /* counted in WAIT on the monitor, with vsync */
    SwapBuffers(g_hdc);
    double t2 = now_ms();
    g_perf.t2d += t1 - t0; g_perf.tswap += t2 - t1;
    pm_frame(t2, g_f3d, t1 - t0, t2 - t1);
    g_f3d = 0;
    perf_frame_done();

    os_new_frame();
    w3d_clear_due = 1;           /* a frame the game doesn't clear keeps the last colour */
    pm_gpu_begin();
    /* next frame starts black; the 3D view (if any) is drawn into it by RenderScene */
    glViewport(0, 0, ww, wh);
    glClearColor(0, 0, 0, 1);
    if (g_late_clear) { os_black_due(); glClear(GL_DEPTH_BUFFER_BIT); }     /* black only when it's needed: see findings.md, black flashes */
    else glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

/* ------------------------------------------------------------ functions */
static int __cdecl r_Init(RenderInit *in)
{
    CALL_LOG("Init", "mode %dx%d depth %u hw %d driver '%s' window %p",
             in->mode.width, in->mode.height, in->mode.depth, in->mode.is_hardware,
             in->mode.driver_name, (void *)in->main_window);
    g_hwnd = in->main_window;
    logf_("command line: %s", GetCommandLineA());
    g_w = in->mode.width; g_h = in->mode.height;
    if (g_w <= 0 || g_h <= 0) { g_w = 640; g_h = 480; }
    g_winw = g_w; g_winh = g_h;
    const char *win = cvar_string("windowed");
    g_windowed = win && atoi(win) == 1;
    logf_("windowed cvar '%s'", win ? win : "(none)");

    {   /* The 2D screen's size. The engine takes it from g_rs below, after this function returns
           (client 0x1cf34f0), and everything in the game asks the engine, so it needn't be the
           mode's. The menus need the input proxy's help; with an older dinput.dll all stays as it was. */
        char ini[MAX_PATH]; exe_dir_file(ini, "ringmaster_ren.ini");
        HMODULE h = GetModuleHandleA("dinput.dll");
        int want = (int)GetPrivateProfileIntA("Display", "WideUi", 1, ini);
        int size = (int)GetPrivateProfileIntA("Display", "HudSize", 100, ini);
        g_hud_middle = (int)GetPrivateProfileIntA("Display", "HudMiddle", 1, ini);
        g_ui_filter = (int)GetPrivateProfileIntA("Display", "UiFilter", 2, ini);
        g_ui_on = want && h && GetProcAddress(h, "RingmasterUiMode");
        g_movie_on = 0;
        if (g_ui_on) {
            int mw = g_winw, mh = g_winh;
            if (!g_windowed) { MONITORINFOEXA mi; chosen_monitor(&mi); mw = mi.rcMonitor.right - mi.rcMonitor.left; mh = mi.rcMonitor.bottom - mi.rcMonitor.top; }
            char shape[16]; GetPrivateProfileStringA("Display", "PictureShape", "0", shape, sizeof shape, ini);
            int sw = mw, sh = mh; ui_shape(shape, &sw, &sh);
            ui_layer_size(sw, sh, size, &g_w, &g_h);
            int whole = g_ui_filter == 2 ? ui_whole(mw, mh, &g_w, &g_h) : 0;
            logf_("2D screen: %dx%d (%s) for a %dx%d %s, picture shape %s, HUD size %d%%, side panels %s (%d in), filter %d", g_w, g_h, whole ? "whole-number enlargement" : "as asked", mw, mh,
                  g_windowed ? "window" : "monitor", shape, size, g_hud_middle ? "towards the middle" : "at the edges", RingmasterHudMargin(), g_ui_filter);
        } else logf_("2D screen: %dx%d, the game's mode (%s)", g_w, g_h, want ? "needs Ringmaster's dinput.dll v17 or later" : "WideUi=0");
    }

    free(g_screen);
    g_screen = calloc((size_t)g_w * g_h, 2);
    if (!g_screen) return 10;
    fakedd_set_screen(g_screen, g_w, g_h);
    *(int *)(g_rs + RS_SCREENW) = g_w;
    *(int *)(g_rs + RS_SCREENH) = g_h;

    place_window();
    /* No Windows cursor over the game window (DirectDraw fullscreen used to hide it). */
    SetClassLongPtrA(g_hwnd, GCLP_HCURSOR, 0);
    SetCursor(NULL);
    {
        char ini[MAX_PATH]; exe_dir_file(ini, "ringmaster_ren.ini");
        g_focus_fallback = (int)GetPrivateProfileIntA("Display", "FocusFallback", 1, ini);
        g_min_on_switch = (int)GetPrivateProfileIntA("Display", "MinimizeOnSwitch", 1, ini);
    }
    hook_window();
    start_focus_watch();
    {
        /* Pull the window to the front only on the game's first start. The engine also restarts
           the renderer when the player switches away (alt-tab) and back; stealing focus then
           made it impossible to leave the game (18 Dec). */
        char seen[8];
        int first = GetEnvironmentVariableA("RINGMASTER_REN_FRONTED", seen, sizeof seen) == 0;
        if (first) { SetEnvironmentVariableA("RINGMASTER_REN_FRONTED", "1"); bring_to_front(); }
        else logf_("window: restart, %s", GetForegroundWindow() == g_hwnd ? "in front" : "not in front (left alone)");
    }
    clip_to_window(GetForegroundWindow() == g_hwnd);
    if (!gl_setup(g_hwnd)) { logf_("Init: OpenGL setup failed"); gl_teardown(); return 10; }
    {
        char ini[MAX_PATH]; exe_dir_file(ini, "ringmaster_ren.ini");
        int hp = (int)GetPrivateProfileIntA("Display", "HorPlus", 1, ini);
        g_hor_plus = hp;
        g_snapshotOn = (int)GetPrivateProfileIntA("Debug", "Snapshot", 0, ini);
        extern int g_door_xform;
        g_door_xform = (int)GetPrivateProfileIntA("Debug", "DoorTransform", 1, ini);
        extern int g_models_on;
        extern int g_sky_on, g_sprite_blend, g_fog_setting, g_canvas_on;
        g_canvas_on = (int)GetPrivateProfileIntA("Display", "Canvases", 1, ini);
        g_fog_setting = (int)GetPrivateProfileIntA("Display", "Fog", 1, ini);
        g_sprite_blend = (int)GetPrivateProfileIntA("Display", "SpriteBlend", 0, ini);
        g_sky_on = (int)GetPrivateProfileIntA("Display", "Sky", 1, ini);
        g_pm_on = (int)GetPrivateProfileIntA("Display", "FrameMonitor", 0, ini);
        g_pm_key = (int)GetPrivateProfileIntA("Display", "FrameMonitorKey", VK_F10, ini);
        g_pm_trace_key = (int)GetPrivateProfileIntA("Display", "FrameTraceKey", VK_SCROLL, ini);
        g_pm_log = logf_;
        extern int g_sky_parallax, g_sky_sharp, g_flares_on, g_mirrors_on;
        g_mirrors_on = (int)GetPrivateProfileIntA("Display", "Mirrors", 1, ini);
        g_flares_on = (int)GetPrivateProfileIntA("Display", "LensFlares", 1, ini);
        { extern int g_sprite_light; g_sprite_light = (int)GetPrivateProfileIntA("Display", "SpriteLighting", 1, ini); }
        { extern int g_whip_light, g_fix_textures; g_whip_light = (int)GetPrivateProfileIntA("Display", "WhipLighting", 1, ini);
          g_fix_textures = (int)GetPrivateProfileIntA("Display", "FixTextures", 1, ini); }
        { extern int g_model_grid_light; g_model_grid_light = (int)GetPrivateProfileIntA("Display", "ModelLighting", 1, ini); }
        { extern int g_line_scale; g_line_scale = (int)GetPrivateProfileIntA("Display", "LineScale", 1, ini); }
        { extern int g_model_cull; g_model_cull = (int)GetPrivateProfileIntA("Display", "ModelCulling", 1, ini); }
        { extern int g_portrait_zoom; g_portrait_zoom = (int)GetPrivateProfileIntA("Display", "PortraitZoomOut", 110, ini); }
        { extern int g_decal_max; g_decal_max = (int)GetPrivateProfileIntA("Display", "Decals", 1024, ini); }
        { extern int g_key_flat; g_key_flat = (int)GetPrivateProfileIntA("Display", "KeyFlatSprites", 1, ini); }
        { extern int g_tex_filter; g_tex_filter = (int)GetPrivateProfileIntA("Display", "TextureFilter", 5, ini); }
        { extern int g_chrome_on; g_chrome_on = (int)GetPrivateProfileIntA("Display", "Chrome", 1, ini); }
        { extern int g_dlights_on; g_dlights_on = (int)GetPrivateProfileIntA("Display", "DynamicLights", 1, ini); }
        { extern int g_shadows_on; g_shadows_on = (int)GetPrivateProfileIntA("Display", "BlobShadows", 1, ini); }
        g_sky_parallax = (int)GetPrivateProfileIntA("Display", "SkyParallax", 1, ini);
        g_sky_sharp = (int)GetPrivateProfileIntA("Display", "SkySharp", 1, ini);
        g_models_on = (int)GetPrivateProfileIntA("Debug", "Models", 1, ini);
        { extern int g_view_cull; g_view_cull = (int)GetPrivateProfileIntA("Debug", "ViewCulling", 1, ini); }
        g_vsync = (int)GetPrivateProfileIntA("Display", "VSync", 1, ini);
        g_frame_cap = (int)GetPrivateProfileIntA("Display", "FrameCap", 0, ini);
        g_late_clear = (int)GetPrivateProfileIntA("Display", "LateClear", 1, ini) != 0;
        logf_("window clear: %s", g_late_clear ? "late" : "right after the swap");
        { extern int g_weapon_fov; g_weapon_fov = (int)GetPrivateProfileIntA("Display", "WeaponFOV", 0, ini); }
        { extern int g_chrome_fallback; g_chrome_fallback = (int)GetPrivateProfileIntA("Display", "ChromeFallback", 1, ini); }
        if (g_frame_cap < 0 || g_frame_cap > 1000) g_frame_cap = 0;
        {
            const char *mf = cvar_string("MaxFPS");
            logf_("frame cap: Ringmaster %d%s; engine MaxFPS %s%s", g_frame_cap, g_frame_cap ? " fps" : " (off)",
                  mf ? mf : "(not readable)",
                  g_frame_cap && mf && atof(mf) != 0 ? " - set MaxFPS 0 so the engine's cap doesn't add its own late frames" : "");
        }
        {
            char spec[32];
            GetPrivateProfileStringA("Display", "Resolution3D", "100", spec, sizeof spec, ini);
            os_init(spec, (int)GetPrivateProfileIntA("Display", "Filter3D", 1, ini),
                    (int)GetPrivateProfileIntA("Display", "Antialiasing", 2, ini),
                    GetPrivateProfileIntA("Display", "Dithering", 1, ini) != 0, logf_);
        }
        apply_vsync();
        w3d_init(g_rs, logf_, hp);
        g_blit_hole = KEY565; g_blit_hole_on = 1;
        { static int added; if (!added) { added = 1; AddVectoredExceptionHandler(1, crash_filter); } }
        logf_("settings: HorPlus=%d Snapshot=%d DoorTransform=%d Models=%d", hp, g_snapshotOn, g_door_xform, g_models_on);
    }
    fill16(g_screen, g_w * 2, g_w, g_h, 0, 0, g_w, g_h, KEY565);
    glClearColor(0, 0, 0, 1);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    in->mode.is_hardware = 1;
    return 0;
}

static void __cdecl r_Term(void)
{
    CALL_LOG("Term", "");
    unhook_window();
    gl_teardown();
    fakedd_set_screen(NULL, 0, 0);
    free(g_screen); g_screen = NULL;
}

static void __cdecl r_SetSoftSky(void *p)             { CALL_LOG("SetSoftSky", "%p", p); }
static void __cdecl r_BindTexture(void *t, int b)
{
    static int n;
    CALL_LOG("BindTexture", "%p %d", t, b);
    if (n++ < 1) hexdump("SharedTexture", t, 0x60);
    w3d_bind_texture(t, b);
}
static void __cdecl r_UnbindTexture(void *t)          { CALL_LOG("UnbindTexture", "%p", t); w3d_unbind_texture(t); }
static int  __cdecl r_QueryDeletePalette(void *p)     { CALL_LOG("QueryDeletePalette", "%p", p); return 1; }
static int  __cdecl r_SetMasterPalette(void *t)       { CALL_LOG("SetMasterPalette", "%p", t); return 1; }

static void *__cdecl r_CreateContext(void *init)
{
    CALL_LOG("CreateContext", "%p", init);
    hexdump("RenderContextInit", init, 0x100);
    void *c = calloc(1, 0x448);
    if (c && init) *(void **)c = *(void **)init;     /* main world (the original keeps init[0]) */
    logf_("CreateContext -> our context %p, world %p", c, c ? *(void **)c : NULL);
    g_scenesSinceContext = 0;
    return c;
}
static void __cdecl r_DeleteContext(void *c)          { CALL_LOG("DeleteContext", "%p", c); w3d_forget_world(); g_shot_ok = 0; free(c); }

static void __cdecl r_Clear(LTRect *r, uint32_t flags, const float *rgb)     /* rgb: 0..1, NULL = black */
{
    CALL_LOG("Clear", "rect %p (%d,%d,%d,%d) flags %u", (void *)r,
             r ? r->x1 : 0, r ? r->y1 : 0, r ? r->x2 : 0, r ? r->y2 : 0, flags);
    {
        static unsigned seen;
        if (flags < 32 && !(seen & (1u << flags))) { seen |= 1u << flags; logf_("Clear: first use of flags %u", flags); }
    }
    if (!(flags & 1) || !g_screen) return;
    {
        float c[3] = { 0, 0, 0 };
        if (rgb) for (int k = 0; k < 3; k++) { int v = (int)(rgb[k] * 255.0f); c[k] = (v < 0 ? 0 : v > 255 ? 255 : v) / 255.0f; }
        static int logged;
        if (memcmp(c, w3d_clear_rgb, sizeof c) && logged < 40) { logged++; logf_("Clear: colour %.0f %.0f %.0f", c[0] * 255, c[1] * 255, c[2] * 255); }
        memcpy(w3d_clear_rgb, c, sizeof c); w3d_clear_due = 1;
    }
    g_drawn2d = 1;
    int x1 = 0, y1 = 0, x2 = g_w, y2 = g_h;
    if (r) { x1 = r->x1; y1 = r->y1; x2 = r->x2; y2 = r->y2; }
    fill16(g_screen, g_w * 2, g_w, g_h, x1, y1, x2, y2, KEY565);
}

static int __cdecl r_Start3D(void)          { CALL_LOG("Start3D", ""); g_in3d = 1; return 1; }
static int __cdecl r_End3D(void)            { CALL_LOG("End3D", ""); g_in3d = 0; return 1; }
static int __cdecl r_IsIn3D(void)           { return g_in3d; }
static int __cdecl r_StartOptimized2D(void) { CALL_LOG("StartOptimized2D", ""); g_inOpt2d = 1; return 1; }
static void __cdecl r_EndOptimized2D(void)  { CALL_LOG("EndOptimized2D", ""); g_inOpt2d = 0; }

/* ---- diagnostic: who deletes splat sprites? Wraps the client interface's DeleteObject
   (cshell's interface pointer at cshell+0x1c8dfc, slot 0x260) and logs the caller for flat
   sprites (flags 0xc set). [Debug] TraceDeletes=1 (default on in this test). */
typedef int (__cdecl *PFN_DelObj)(void *obj);
static PFN_DelObj g_real_del;
static int g_trace_deletes = 1;
static int __cdecl hook_del(void *obj)
{
    static int logged;
    const uint8_t *o = (const uint8_t *)obj;
    if (o && logged < 30) {
        MEMORY_BASIC_INFORMATION mi;
        if (VirtualQuery(o, &mi, sizeof mi) && mi.State == MEM_COMMIT && o[118] == 3 &&
            (*(const uint32_t *)(o + 40) & 0xc) == 0xc) {
            logged++;
            void *ra = __builtin_return_address(0);
            HMODULE m = NULL; char name[64] = "?";
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)ra, &m))
                GetModuleFileNameA(m, name, sizeof name);
            const char *b = strrchr(name, '\\');
            logf_("splat delete: object %p flags %x, called from %p (%s+0x%x)", obj, *(const uint32_t *)(o + 40), ra,
                  b ? b + 1 : name, m ? (unsigned)((const uint8_t *)ra - (const uint8_t *)m) : 0u);
        }
    }
    return g_real_del(obj);
}
static void install_delete_trace(void)
{
    static int done;
    if (done || !g_trace_deletes) return;
    HMODULE cs = GetModuleHandleA("cshell.dll");
    if (!cs) return;
    done = 1;
    void ***pif = (void ***)((uint8_t *)cs + 0x1c8dfc);
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(pif, &mi, sizeof mi) || mi.State != MEM_COMMIT || !*pif) { logf_("delete trace: no client interface"); return; }
    void **slot = (void **)((uint8_t *)*pif + 0x260);
    DWORD old;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) { logf_("delete trace: can't write slot"); return; }
    g_real_del = (PFN_DelObj)*slot;
    *slot = (void *)hook_del;
    VirtualProtect(slot, 4, old, &old);
    logf_("delete trace: DeleteObject %p wrapped", (void *)g_real_del);
}
static int __cdecl r_IsInOptimized2D(void)  { return g_inOpt2d; }
static int __cdecl r_RenderScene(void *desc)
{
    static int dumped_descs;
    CALL_LOG("RenderScene", "%p", desc);
    install_delete_trace();
    g_scenesSinceContext++;
    if (dumped_descs < 1) { dumped_descs++; hexdump("SceneDesc", desc, 0x120); }
    if (g_glrc && g_screen) {
        RECT cr; GetClientRect(g_hwnd, &cr);
        /* The 3D view replaces whatever 2D was drawn under it earlier in the frame
           (in the original it was drawn straight over the back buffer). Without this,
           a frame where the game skips its Clear - e.g. after leaving the menu or
           loading a save - keeps the old menu image on top of the 3D. */
        int *vr = (int *)((uint8_t *)desc + 0xa8), keep[4];
        memcpy(keep, vr, sizeof keep);
        int menu = ui_mode() == UI_MENU, gw = menu ? UI_MENU_W : g_w, gh = menu ? UI_MENU_H : g_h;
        if (menu && (vr[2] > gw || vr[3] > gh)) {
            /* The engine's own "full screen" cameras know the real size: same share of the menu's. */
            vr[0] = vr[0] * gw / g_w; vr[2] = vr[2] * gw / g_w; vr[1] = vr[1] * gh / g_h; vr[3] = vr[3] * gh / g_h;
        }
        int x1 = vr[0], y1 = vr[1], x2 = vr[2], y2 = vr[3];
        if (x2 <= x1 || y2 <= y1) { x1 = 0; y1 = 0; x2 = gw; y2 = gh; }
        int rw, rh;             /* the size to draw at: the window's, or [Display] Resolution3D */
        {   /* object-list scenes: 2D behind them. Not for the first-person weapon (a full-screen
               object list over a level), which follows the level's own view every frame. */
            const uint8_t *d8 = (const uint8_t *)desc;
            int full = x1 <= 0 && y1 <= 0 && x2 >= gw && y2 >= gh;
            int part = *(const uint32_t *)d8 == 2 && !(full && *(void *const *)(d8 + 0x34));
            /* Views with a skybox (character select) bring their whole background with them, so they follow
               the 3D resolution like a level; others lie over the page's artwork and stay as sharp as it. */
            int ww = cr.right - cr.left, wh = cr.bottom - cr.top;
            os_begin(ww, wh, part && !w3d_skybox_is_on(), &rw, &rh);
            /* in a smaller picture, the page around the view too: enlarging mixes in the pixels next to it */
            if (part && rw < ww) draw_2d_under(0, 0, gw, gh, rw, rh);
            else if (part) draw_2d_under(x1, y1, x2, y2, rw, rh);
        }
        fill16(g_screen, g_w * 2, g_w, g_h, x1, y1, x2, y2, KEY565);
        double t0 = now_ms();
        {   /* main 3D view (a level, not an object list): note the camera turn for the monitor */
            const uint8_t *d8 = (const uint8_t *)desc;
            if (*(const uint32_t *)d8 == 1 && *(void *const *)(d8 + 0x34)) { pm_camera((const float *)(d8 + 0xd0), (const float *)(d8 + 0xc4)); g_level_frame = 1; }
        }
        g_aa_samples = os_samples();
        w3d_render_scene(desc, gw, gh, rw, rh);
        memcpy(vr, keep, sizeof keep);
        g_drawn2d = 1;
        double d3 = now_ms() - t0;
        g_perf.t3d += d3; g_f3d += d3;
    }
    /* (Removed 19 Dec: the automatic snapshot at the first splat, a test-48 diagnostic. With
       [Debug] Snapshot=1 it wrote ~200 MB the first time blood appeared: a hitch.) */
    if (g_snapshotOn && (GetAsyncKeyState(VK_F11) & 1)) {
        hexdump("SceneDesc at snapshot", desc, 0x120);
        write_snapshot("F11");
    }
    return 1;
}

static void __cdecl r_RenderCommand(int argc, const char **argv)
{
    CALL_LOG("RenderCommand", "argc %d first '%s'", argc, argc > 0 && argv && argv[0] ? argv[0] : "");
}

/* The video player asks for DirectDraw objects; it gets our stand-ins. */
static void *__cdecl r_GetHook(const char *name)
{
    void *r = NULL;
    if (name && strcmp(name, "LPDIRECTDRAW") == 0) r = fakedd_ddraw();
    else if (name && strcmp(name, "BACKBUFFER") == 0) r = fakedd_backbuffer();
    CALL_LOG("GetHook", "'%s' -> %p", name ? name : "(null)", r);
    return r;
}

static void __cdecl r_SwapBuffers(void)
{
    CALL_LOG("SwapBuffers", "");
    present();
}

static int __cdecl r_GetInfoFlags(void)   { CALL_LOG("GetInfoFlags", ""); return 0; }
static int __cdecl r_GetBufferFormat(void){ CALL_LOG("GetBufferFormat", "-> 565"); return 0; }

static void *__cdecl r_CreateSurface(int w, int h)
{
    CALL_LOG("CreateSurface", "%dx%d", w, h);
    if (w <= 0 || h <= 0) return NULL;
    Surface *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->w = w; s->h = h; s->pitch = ((w * 2) + 3) & ~3;
    s->px = calloc((size_t)s->pitch * h, 1);
    if (!s->px) { free(s); return NULL; }
    return s;
}

static void __cdecl r_DeleteSurface(Surface *s)
{
    CALL_LOG("DeleteSurface", "%p", (void *)s);
    if (s) { free(s->px); free(s); }
}

static void __cdecl r_GetSurfaceInfo(Surface *s, int *w, int *h, int *pitch)
{
    CALL_LOG("GetSurfaceInfo", "%p -> %dx%d pitch %d", (void *)s, s ? s->w : 0, s ? s->h : 0, s ? s->pitch : 0);
    if (!s) return;
    if (w) *w = s->w;
    if (h) *h = s->h;
    if (pitch) *pitch = s->pitch;
}

static void *__cdecl r_LockSurface(Surface *s)  { CALL_LOG("LockSurface", "%p", (void *)s); return s ? s->px : NULL; }
static void __cdecl r_UnlockSurface(Surface *s) { (void)s; }
static int  __cdecl r_OptimizeSurface(void *s, uint32_t k) { CALL_LOG("OptimizeSurface", "%p key %u -> 0", s, k); return 0; }
static void __cdecl r_UnoptimizeSurface(void *s) { CALL_LOG("UnoptimizeSurface", "%p", s); }

static int __cdecl r_LockScreen(int l, int t, int r, int b, void **ptr, long *pitch)
{
    CALL_LOG("LockScreen", "(%d,%d)-(%d,%d)", l, t, r, b);
    if (!g_screen || l < 0 || t < 0 || r > g_w || b > g_h || r <= l || b <= t) return 0;
    if (ptr) *ptr = (uint8_t *)g_screen + (size_t)t * g_w * 2 + l * 2;
    if (pitch) *pitch = g_w * 2;
    note_draw(r - l, b - t);
    return 1;
}
static void __cdecl r_UnlockScreen(void) { }

/* Log each new combination of flags and alpha once (research). */
static void note_blit_kind(uint32_t flags, float a)
{
    static uint32_t seen[32];
    static int n;
    for (int i = 0; i < n; i++) if (seen[i] == flags) return;
    if (n >= 32) return;
    seen[n++] = flags;
    logf_("BlitToScreen: first use of flags %u (alpha %.3f)", flags, a);
}

static void __cdecl r_BlitToScreen(BlitRequest *q)
{
    CALL_LOG("BlitToScreen", "surf %p flags %u key %04x src %p dst %p", q ? q->surface : NULL,
             q ? q->flags : 0, q ? q->colour_key : 0, q ? (void *)q->src : NULL, q ? (void *)q->dst : NULL);
    if (!q || !q->surface || !g_screen) return;
    Surface *s = q->surface;
    LTRect sr = { 0, 0, s->w, s->h }, dr = { 0, 0, s->w, s->h };
    if (q->src) sr = *q->src;
    if (q->dst) dr = *q->dst;
    float a = q->alpha;
    if (!(a >= 0.0f && a <= 1.0f)) a = 1.0f;           /* also catches NaN */
    int blend = (q->flags & 4) ? BLEND_ADD : BLEND_ALPHA;
    note_blit_kind(q->flags, a);
    blit16x(s->px, s->pitch, s->w, s->h, sr.x1, sr.y1, sr.x2, sr.y2,
            g_screen, g_w * 2, g_w, g_h, dr.x1, dr.y1, dr.x2, dr.y2,
            (q->flags & 1) != 0, q->colour_key, blend, (int)(a * 256.0f + 0.5f));
    note_draw(dr.x2 - dr.x1, dr.y2 - dr.y1);
}

static void __cdecl r_MakeScreenShot(const char *f) { CALL_LOG("MakeScreenShot", "'%s'", f ? f : ""); }
static void __cdecl r_ReadConsoleVariables(void)    { CALL_LOG("ReadConsoleVariables", ""); }
/* +0xe4: back-buffer count. The original (0x1002278e) writes the primary surface's
   dwBackBufferCount (1 fullscreen, 0 windowed) to *p. cshell (0x200e2770) prints it as
   "BackBufferCount" and sizes a loop with it; leaving *p unwritten gave it stack garbage, which
   crashed the game after a mid-game resolution change (profile select, 18 Dec). */
static void __cdecl r_GetBackBufferCount(uint32_t *p)
{
    CALL_LOG("GetBackBufferCount", "%p", (void *)p);
    if (p) *p = g_windowed ? 0 : 1;
}
static void __cdecl r_LevelReset(void)              { CALL_LOG("LevelReset", ""); w3d_level_reset(); }
/* The engine passes the game's ShadowTexture (textures\\shadow.dtx, a SharedTexture*) here:
   the original uses it only for the blob shadow under flag-0x2 models (world3d.c). */
static void __cdecl r_SetEnvMap(void *p)
{
    extern void *g_shadow_tex;
    if (p != g_shadow_tex) logf_("SetEnvironmentMap (shadow texture) %p", p);
    g_shadow_tex = p;
}
/* +0xf4 / +0xf8 were thought to be a "global pan" and an init flag. The original (d3d.ren
   0x10020a00 copies six dwords; 0x10020a20 stores a byte read by RenderSceneBody 0x1001c270)
   uses them as the skybox: six textures, and on / off (character select: SKY_DN, LF, FR, RT,
   BK, UP). See world3d.c draw_skybox. */
static void __cdecl r_SetSkyBox(void *const *tex6) { CALL_LOG("SetSkyBox", "%p", (void *)tex6); w3d_set_skybox(tex6); }
static void __cdecl r_EnableSkyBox(int b)          { CALL_LOG("EnableSkyBox", "%d", b & 0xff); w3d_skybox_enable(b & 0xff); }

/* ------------------------------------------------------------ exports */
static void add_mode(RMode **head, int w, int h, uint32_t depth)
{
    for (RMode *m = *head; m; m = m->next)
        if (m->width == w && m->height == h && m->depth == depth) return;
    RMode *m = calloc(1, sizeof *m);
    if (!m) return;
    m->is_hardware = 1;
    strcpy(m->driver_name, "display");      /* what the original renderer calls its device */
    strcpy(m->display_name, "Ringmaster OpenGL");
    m->width = w; m->height = h; m->depth = depth;
    m->next = *head; *head = m;
}

__declspec(dllexport) RMode *__cdecl GetSupportedModes(void)
{
    RMode *head = NULL;
    static const int std[][2] = { {640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024},
                                  {1600, 900}, {1920, 1080} };
    for (unsigned i = 0; i < sizeof std / sizeof std[0]; i++) {
        add_mode(&head, std[i][0], std[i][1], 16);
        add_mode(&head, std[i][0], std[i][1], 32);
    }
    DEVMODEA dm; dm.dmSize = sizeof dm;
    MONITORINFOEXA mi; chosen_monitor(&mi);          /* the chosen monitor's own modes */
    for (DWORD i = 0; EnumDisplaySettingsA(mi.szDevice, i, &dm); i++) {
        if (dm.dmPelsWidth < 640 || dm.dmPelsHeight < 480 || dm.dmPelsWidth > 4999 || dm.dmPelsHeight > 4999) continue;
        add_mode(&head, (int)dm.dmPelsWidth, (int)dm.dmPelsHeight, 16);
        add_mode(&head, (int)dm.dmPelsWidth, (int)dm.dmPelsHeight, 32);
    }
    int n = 0; for (RMode *m = head; m; m = m->next) n++;
    logf_("GetSupportedModes: %d modes", n);
    return head;
}

__declspec(dllexport) void __cdecl FreeModeList(RMode *m)
{
    while (m) { RMode *n = m->next; free(m); m = n; }
}

#define SET(off, fn) (*(void **)(g_rs + (off)) = (void *)(fn))

__declspec(dllexport) void *__cdecl RenderDLLSetup(void *rs)
{
    g_rs = rs;
    logf_("RenderDLLSetup(%p)", rs);
    SET(0x5c, r_Init);            SET(0x60, r_Term);
    SET(0x64, r_SetSoftSky);      SET(0x68, r_BindTexture);
    SET(0x6c, r_UnbindTexture);   SET(0x70, r_QueryDeletePalette);
    SET(0x74, r_SetMasterPalette);SET(0x78, r_CreateContext);
    SET(0x7c, r_DeleteContext);   SET(0x80, r_Clear);
    SET(0x84, r_Start3D);         SET(0x88, r_End3D);
    SET(0x8c, r_IsIn3D);          SET(0x90, r_StartOptimized2D);
    SET(0x94, r_EndOptimized2D);  SET(0x98, r_IsInOptimized2D);
    SET(0x9c, r_RenderScene);     SET(0xa0, r_RenderCommand);
    SET(0xa4, r_GetHook);         SET(0xa8, r_SwapBuffers);
    SET(0xac, r_GetInfoFlags);    SET(0xb0, r_GetBufferFormat);
    SET(0xb4, r_CreateSurface);   SET(0xb8, r_DeleteSurface);
    SET(0xbc, r_GetSurfaceInfo);  SET(0xc0, r_LockSurface);
    SET(0xc4, r_UnlockSurface);   SET(0xc8, r_OptimizeSurface);
    SET(0xcc, r_UnoptimizeSurface); SET(0xd0, r_LockScreen);
    SET(0xd4, r_UnlockScreen);    SET(0xd8, r_BlitToScreen);
    SET(0xdc, r_MakeScreenShot);  SET(0xe0, r_ReadConsoleVariables);
    SET(0xe4, r_GetBackBufferCount);       SET(0xe8, r_LevelReset);
    SET(0xec, r_ScreenToPCX);       SET(0xf0, r_SetEnvMap);
    SET(0xf4, r_SetSkyBox);       SET(0xf8, r_EnableSkyBox);
    return rs;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        /* Stay loaded for the whole run. The engine unloads the renderer from inside the
           window message that tells it the player switched away, which returned into freed
           code (test 60 crash); our window hook and focus watcher also live here. */
        {
            HMODULE self;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                               (LPCSTR)(void *)DllMain, &self);
        }
        QueryPerformanceFrequency(&g_qf); QueryPerformanceCounter(&g_q0);
        char p[MAX_PATH]; GetModuleFileNameA(NULL, p, MAX_PATH);
        char *s = strrchr(p, '\\'); if (s) s[1] = 0; else p[0] = 0;
        strncat(p, "ringmaster_ren.log", MAX_PATH - strlen(p) - 1);
        /* The engine unloads and reloads the renderer on every alt-tab and resolution change:
           keep one log for the whole game run (an environment variable marks a reload). */
        char seen[8];
        int reload = GetEnvironmentVariableA("RINGMASTER_REN_LOADED", seen, sizeof seen) > 0;
        SetEnvironmentVariableA("RINGMASTER_REN_LOADED", "1");
        g_log = fopen(p, reload ? "a" : "w");
        InitializeCriticalSection(&g_log_cs); g_log_cs_ready = 1;
        logf_("%s %s", REN_VERSION, reload ? "reloaded by the engine" : "loaded");
        fakedd_init(logf_);
    } else if (reason == DLL_PROCESS_DETACH) {
        logf_("unloading");
        /* Stop the focus watcher: its code is about to go away. It cannot be waited for here
           (the loader lock is held), so take the log lock to be sure it is not mid-write and
           stop it outright. */
        if (g_watch_thread) {
            if (g_log_cs_ready) EnterCriticalSection(&g_log_cs);
            TerminateThread(g_watch_thread, 0);
            CloseHandle(g_watch_thread); g_watch_thread = NULL;
            if (g_log_cs_ready) LeaveCriticalSection(&g_log_cs);
        }
        g_log_cs_ready = 0;
        if (g_log) fclose(g_log);
        g_log = NULL;
    }
    return TRUE;
}
