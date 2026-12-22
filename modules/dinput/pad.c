/* See pad.h. */
#include "pad.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int g_padEnabled = 1;
static int g_menuKeys = 1;
static pad_cfg g_cfg;

/* ---------------------------------------------------------------- settings */
static float ini_pct(const char *ini, const char *key, int def, int lo, int hi)
{
    int v = (int)GetPrivateProfileIntA("Controller", key, def, ini);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v / 100.0f;
}

void pad_load_settings(const char *ini)
{
    pad_cfg_defaults(&g_cfg);
    g_padEnabled = GetPrivateProfileIntA("Controller", "Enabled", 1, ini) != 0;
    g_menuKeys = GetPrivateProfileIntA("Controller", "MenuControl", 1, ini) != 0;
    g_cfg.dz_move = ini_pct(ini, "MoveDeadZone", 24, 0, 90);
    g_cfg.dz_look = ini_pct(ini, "LookDeadZone", 15, 0, 90);
    g_cfg.trigger = ini_pct(ini, "TriggerPoint", 25, 1, 95);
    g_cfg.walk    = ini_pct(ini, "GentleTilt", 50, 0, 95);
    g_cfg.speed_x = ini_pct(ini, "LookSpeedX", 220, 10, 1000) * 100;
    g_cfg.speed_y = ini_pct(ini, "LookSpeedY", 140, 10, 1000) * 100;
    g_cfg.curve   = ini_pct(ini, "LookCurve", 200, 100, 400);
    g_cfg.invert  = GetPrivateProfileIntA("Controller", "InvertLook", 0, ini) != 0;
    g_cfg.swap    = GetPrivateProfileIntA("Controller", "SwapSticks", 0, ini) != 0;
    logf_("[pad] controller %s, menu control %s, look %.0f x %.0f deg/s curve %.2f, dead zones move %.2f look %.2f, trigger %.2f, gentle tilt %.2f%s%s",
          g_padEnabled ? "on" : "off", g_menuKeys ? "on" : "off", g_cfg.speed_x, g_cfg.speed_y, g_cfg.curve,
          g_cfg.dz_move, g_cfg.dz_look, g_cfg.trigger, g_cfg.walk, g_cfg.invert ? ", inverted" : "", g_cfg.swap ? ", sticks swapped" : "");
}

/* ------------------------------------------------- what the game is showing */
/* cshell.dll US 1.13, found by its build stamp: the engine loads it from a temporary copy, so
 * its file name varies. Offsets from its preferred base 0x20000000:
 *   0x1c8de8  the client shell object; its +0x1398 is the game state (key handler 0x200ccab0):
 *             1 playing, 2 menus, 3 opening movies, 0xf end movie; others are loading / leaving
 *   0x1d7bb8  byte: an in-game window with its own keys is open (0x200ccb5c)
 *   0x1c4824  byte: a cutscene that Space can skip is running (0x200a7cb0)
 *   0x1d30e4  the options object: +0x418 c_JoySensitivity, +0x7c c_MouseInvert
 * All reads go through ReadProcessMemory, so an unload in between can't crash this thread. */
#define CSHELL_STAMP 0x3A8486D3u
#define CSHELL_SIZE  0x001EB000u

static BOOL rd(const void *p, void *out, SIZE_T n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}

static BOOL is_cshell(const BYTE *m)
{
    IMAGE_DOS_HEADER dh; IMAGE_NT_HEADERS32 nh;
    return rd(m, &dh, sizeof dh) && dh.e_magic == IMAGE_DOS_SIGNATURE && rd(m + dh.e_lfanew, &nh, sizeof nh) &&
           nh.Signature == IMAGE_NT_SIGNATURE && nh.FileHeader.TimeDateStamp == CSHELL_STAMP &&
           nh.OptionalHeader.SizeOfImage == CSHELL_SIZE;
}

typedef BOOL (WINAPI *PFN_EnumMods)(HANDLE, HMODULE *, DWORD, LPDWORD);
static const BYTE *find_cshell(void)
{
    static const BYTE *cur; static double nextLook;
    if (cur) { if (is_cshell(cur)) return cur; cur = NULL; }
    double t = now_ms();
    if (t < nextLook) return NULL;
    nextLook = t + 500;
    static PFN_EnumMods en; static int tried;
    if (!tried) {
        tried = 1;
        en = (PFN_EnumMods)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32EnumProcessModules");
        if (!en) { HMODULE ps = LoadLibraryA("psapi.dll"); if (ps) en = (PFN_EnumMods)(void *)GetProcAddress(ps, "EnumProcessModules"); }
    }
    HMODULE mods[512]; DWORD need = 0;
    if (!en || !en(GetCurrentProcess(), mods, sizeof mods, &need)) return NULL;
    int n = (int)(need / sizeof mods[0]); if (n > 512) n = 512;
    for (int i = 0; i < n; i++) if (is_cshell((const BYTE *)mods[i])) {
        cur = (const BYTE *)mods[i];
        logf_("[pad] game code found at %p (US 1.13)", (const void *)cur);
        return cur;
    }
    return NULL;
}

static int g_known;      /* the game code was recognised, so the mode means something */
static pad_mode game_mode(void)
{
    const BYTE *b = find_cshell(); const BYTE *shell = NULL; int st = 0; BYTE panel = 0, cut = 0;
    g_known = b != NULL;
    if (!b || !rd(b + 0x1c8de8, &shell, 4) || !shell || !rd(shell + 0x1398, &st, 4)) return PM_UNKNOWN;
    if (st == 2) return PM_MENU;
    if (st == 3 || st == 0xf) return PM_MOVIE;
    if (st != 1) return PM_UNKNOWN;
    rd(b + 0x1d7bb8, &panel, 1); rd(b + 0x1c4824, &cut, 1);
    return panel ? PM_MENU : cut ? PM_CUTSCENE : PM_PLAY;
}

void pad_game_look(float *sens, int *inv)
{
    const BYTE *b = find_cshell(); const BYTE *o = NULL; float s = 1, i = 0;
    *sens = 1; *inv = 0;
    if (!b || !rd(b + 0x1d30e4, &o, 4) || !o) return;
    if (rd(o + 0x418, &s, 4) && s > 0.01f && s < 100.0f) *sens = s;
    if (rd(o + 0x7c, &i, 4) && i != 0.0f) *inv = 1;
}

/* ------------------------------------------------------------------ XInput */
typedef struct { DWORD packet; pad_raw g; } xi_state;         /* layout of XINPUT_STATE */
typedef DWORD (WINAPI *PFN_XGet)(DWORD, xi_state *);
static PFN_XGet g_xget;

static BOOL load_xinput(void)
{
    static const char *dll[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3 && !g_xget; i++) {
        HMODULE m = LoadLibraryA(dll[i]);
        if (m) g_xget = (PFN_XGet)(void *)GetProcAddress(m, "XInputGetState");
        if (g_xget) logf_("[pad] using %s", dll[i]);
    }
    if (!g_xget) logf_("[pad] no XInput on this PC; controllers are not available");
    return g_xget != NULL;
}

/* ------------------------------------------------------------------ thread */
static CRITICAL_SECTION g_lock;
static volatile LONG g_started;
static volatile HWND g_wnd;
static uint32_t g_now, g_tapped, g_block;     /* guarded by g_lock */
static float g_vx, g_vy;

void pad_set_window(HWND h)
{
    if (h) { HWND r = GetAncestor(h, GA_ROOT); g_wnd = r ? r : h; }
}

static void press_key(int vk)
{
    HWND w = g_wnd; if (!w) return;
    UINT sc = MapVirtualKeyA((UINT)vk, 0 /* MAPVK_VK_TO_VSC */);
    LPARAM ext = (vk >= 0x25 && vk <= 0x28) ? 1 << 24 : 0;
    PostMessageA(w, WM_KEYDOWN, (WPARAM)vk, (LPARAM)(1 | (sc << 16)) | ext);
    PostMessageA(w, WM_KEYUP, (WPARAM)vk, (LPARAM)(1u | (sc << 16) | 0xC0000000u) | ext);
}

static const char *mode_name(pad_mode m)
{
    return m == PM_PLAY ? "playing" : m == PM_MENU ? "menu" : m == PM_CUTSCENE ? "cutscene" : m == PM_MOVIE ? "movie" : "other";
}

static DWORD WINAPI pad_thread(LPVOID unused)
{
    (void)unused;
    int idx = -1; double nextScan = 0;
    uint32_t prev = 0; pad_menu menu; ZeroMemory(&menu, sizeof menu);
    pad_mode lastMode = PM_UNKNOWN; int modeLogs = 0;
    HMODULE mm = LoadLibraryA("winmm.dll");
    if (mm) { UINT (WINAPI *tb)(UINT) = (void *)GetProcAddress(mm, "timeBeginPeriod"); if (tb) tb(1); }
    for (;;) {
        xi_state s; ZeroMemory(&s, sizeof s);
        int have = 0;
        if (idx >= 0) {
            if (g_xget((DWORD)idx, &s) == 0) have = 1;
            else { logf_("[pad] controller %d disconnected", idx + 1); idx = -1; nextScan = 0; }
        }
        if (idx < 0 && now_ms() >= nextScan) {       /* asking about empty slots is slow: once a second */
            nextScan = now_ms() + 1000;
            for (int i = 0; i < 4 && !have; i++) if (g_xget((DWORD)i, &s) == 0) { idx = i; have = 1; logf_("[pad] controller %d connected", i + 1); }
        }
        HWND w = g_wnd;
        int front = w && GetForegroundWindow() == w;
        if (!have) ZeroMemory(&s, sizeof s);          /* unplugged: everything let go */
        uint32_t b = pad_buttons(&g_cfg, &s.g, prev);
        float vx = 0, vy = 0; pad_look(&g_cfg, &s.g, &vx, &vy);
        pad_mode mode = game_mode();
        if (mode != lastMode) { if (modeLogs++ < 200) logf_("[pad] game is now: %s", mode_name(mode)); lastMode = mode; }
        /* unrecognised game code: buttons still work, menu keys don't */
        int playing = mode == PM_PLAY || mode == PM_CUTSCENE || !g_known;
        EnterCriticalSection(&g_lock);
        if (mode == PM_CUTSCENE) g_block |= b & PBIT(PB_A);      /* skipping mustn't end in a jump */
        if (!playing || !front) { g_block |= b | prev; g_now = g_tapped = 0; g_vx = g_vy = 0; }
        else {
            g_block &= b;                            /* released: counts again */
            uint32_t use = b & ~g_block;
            g_tapped |= use & ~g_now;
            g_now = use; g_vx = vx; g_vy = vy;
        }
        LeaveCriticalSection(&g_lock);
        if (g_menuKeys) {
            int k[4], n = pad_menu_keys(&menu, front ? mode : PM_UNKNOWN, b, now_ms(), k);
            for (int i = 0; i < n; i++) press_key(k[i]);
        }
        prev = b;
        Sleep(have ? 4 : 50);
    }
    return 0;
}

void pad_start(void)
{
    if (!g_padEnabled || InterlockedCompareExchange(&g_started, 1, 0) != 0) return;
    InitializeCriticalSection(&g_lock);
    if (!load_xinput()) { g_started = 2; return; }
    HANDLE t = CreateThread(NULL, 0, pad_thread, NULL, 0, NULL);
    if (t) { SetThreadPriority(t, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(t); }
    else g_started = 2;
}

void pad_take(uint32_t *now, uint32_t *tapped, float *vx, float *vy)
{
    *now = *tapped = 0; *vx = *vy = 0;
    if (g_started != 1) return;
    EnterCriticalSection(&g_lock);
    *now = g_now; *tapped = g_tapped; *vx = g_vx; *vy = g_vy;
    g_tapped = 0;
    LeaveCriticalSection(&g_lock);
}
