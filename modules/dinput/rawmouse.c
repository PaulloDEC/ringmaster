/* Raw Input mouse thread and ring buffer. See rawmouse.h. */
#include "proxy.h"
#include "rawmouse.h"

#define RING_CAP 16384

static rm_record g_ring[RING_CAP];
static int g_head, g_len;                 /* guarded by g_lock */
static CRITICAL_SECTION g_lock;
static volatile LONG g_started;
static volatile LONG g_registered;
static volatile HWND g_fg;                /* game's top-level window */
static volatile LONG g_reports, g_dropped;

static void push(const rm_record *r, int n)
{
    EnterCriticalSection(&g_lock);
    for (int i = 0; i < n; i++) {
        if (g_len == RING_CAP) { g_head = (g_head + 1) % RING_CAP; g_len--; InterlockedIncrement(&g_dropped); }
        g_ring[(g_head + g_len) % RING_CAP] = r[i];
        g_len++;
    }
    LeaveCriticalSection(&g_lock);
}

int rm_take(rm_record *out, int cap)
{
    int n = 0;
    EnterCriticalSection(&g_lock);
    while (n < cap && g_len > 0) { out[n++] = g_ring[g_head]; g_head = (g_head + 1) % RING_CAP; g_len--; }
    LeaveCriticalSection(&g_lock);
    return n;
}

void rm_clear(void)
{
    if (!g_started) return;
    EnterCriticalSection(&g_lock); g_head = g_len = 0; LeaveCriticalSection(&g_lock);
}

unsigned long rm_total_reports(void) { return (unsigned long)g_reports; }
unsigned long rm_dropped(void) { return (unsigned long)g_dropped; }

void rm_set_foreground_window(void *hwnd)
{
    HWND h = (HWND)hwnd;
    if (h) { HWND root = GetAncestor(h, GA_ROOT); if (root) h = root; }
    g_fg = h;
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INPUT) {
        RAWINPUT ri; UINT sz = sizeof ri;
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            ri.header.dwType == RIM_TYPEMOUSE) {
            InterlockedIncrement(&g_reports);
            HWND fg = GetForegroundWindow();
            if (g_fg && fg == g_fg) {
                rm_record recs[16];
                const RAWMOUSE *m = &ri.data.mouse;
                int n = rm_decode(m->usFlags, m->usButtonFlags, m->usButtonData, m->lLastX, m->lLastY, recs, 16);
                if (n) push(recs, n);
            }
        }
        return DefWindowProcA(h, msg, wp, lp);   /* lets the system clean up the input */
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static DWORD WINAPI thread_main(LPVOID unused)
{
    (void)unused;
    WNDCLASSA wc; ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "kpc_dinput_rawmouse";
    RegisterClassA(&wc);
    HWND w = CreateWindowExA(0, wc.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    if (!w) { logf_("[raw] could not create message window (err %lu)", (unsigned long)GetLastError()); return 0; }
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01; rid.usUsage = 0x02;      /* generic desktop / mouse */
    rid.dwFlags = RIDEV_INPUTSINK;                    /* receive input even though this window never has focus */
    rid.hwndTarget = w;
    if (!RegisterRawInputDevices(&rid, 1, sizeof rid)) {
        logf_("[raw] RegisterRawInputDevices failed (err %lu); staying on DirectInput", (unsigned long)GetLastError());
        return 0;
    }
    InterlockedExchange(&g_registered, 1);
    logf_("[raw] raw mouse input registered");
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}

int rm_start(void)
{
    if (InterlockedCompareExchange(&g_started, 1, 0) == 0) {
        InitializeCriticalSection(&g_lock);
        HANDLE t = CreateThread(NULL, 0, thread_main, NULL, 0, NULL);
        if (!t) { logf_("[raw] could not start thread (err %lu)", (unsigned long)GetLastError()); return 0; }
        SetThreadPriority(t, THREAD_PRIORITY_ABOVE_NORMAL);
        CloseHandle(t);
        /* Give registration a moment so the first frames already have data. */
        for (int i = 0; i < 50 && !g_registered; i++) Sleep(2);
    }
    return g_registered != 0;
}
