/* If the game stops responding, note in dinput_proxy.log what it was doing. A few starts out of many have hung (Dec 2026) and left
 * nothing to go by. Only looks: nothing in the game is changed, and a game that is merely loading gets a line and carries on. */
#include "proxy.h"
#include "watchdog.h"
#include <string.h>
#include <stdio.h>

static DWORD g_main;                             /* the thread the game's window belongs to */
static HANDLE g_mainh;
static BOOL CALLBACK pick(HWND h, LPARAM p) { if (IsWindowVisible(h)) { *(HWND *)p = h; return FALSE; } return TRUE; }

/* "CLIENT.EXE+1a2b" for an address inside a module's code */
static int place(DWORD a, char *out, int n)
{
    MEMORY_BASIC_INFORMATION m; char f[MAX_PATH], *s;
    if (!VirtualQuery((void *)(ULONG_PTR)a, &m, sizeof m) || m.State != MEM_COMMIT || !(m.Protect & 0xF0) || m.Type != MEM_IMAGE) return 0;
    if (!GetModuleFileNameA((HMODULE)m.AllocationBase, f, sizeof f)) return 0;
    s = strrchr(f, '\\'); snprintf(out, n, "%s+%lx", s ? s + 1 : f, (unsigned long)(a - (DWORD)(ULONG_PTR)m.AllocationBase)); return 1;
}
static int called(DWORD a)                       /* is there a call just before this address? */
{
    BYTE b[7]; SIZE_T got;
    if (a < 0x10000 || !ReadProcessMemory(GetCurrentProcess(), (void *)(ULONG_PTR)(a - 7), b, 7, &got) || got != 7) return 0;
    return b[2] == 0xE8 || (b[5] == 0xFF && (b[6] & 0x38) == 0x10) || (b[4] == 0xFF && (b[5] & 0x38) == 0x10) || (b[1] == 0xFF && (b[2] & 0x38) == 0x10);
}
static void report(void)
{
    static DWORD st[2048]; CONTEXT c; SIZE_T got = 0; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    /* while it is held it may own a lock we'd need: copy, let it go, and only then look things up */
    if (SuspendThread(g_mainh) == (DWORD)-1) return;
    int ok = GetThreadContext(g_mainh, &c);
    if (ok) for (SIZE_T n = sizeof st; n >= 256 && !ReadProcessMemory(GetCurrentProcess(), (void *)(ULONG_PTR)c.Esp, st, n, &got); n /= 2) got = 0;
    ResumeThread(g_mainh);
    if (!ok) { logf_("[watch]   its place can't be read"); return; }
    char p[300], line[900]; int k = 0, n = 0; if (!place(c.Eip, p, sizeof p)) snprintf(p, sizeof p, "%08lx", c.Eip);
    logf_("[watch]   at %s", p); line[0] = 0;
    for (unsigned i = 0; i < got / 4 && n < 24; i++) if (called(st[i]) && place(st[i], p, sizeof p)) { k += snprintf(line + k, sizeof line - k, " %s", p); n++; if (k > 700) break; }
    logf_("[watch]   called from (nearest first, some may be left-overs):%s", line);
}
#ifdef WATCH_TEST                                /* 25 s in, hold the game up for 23 s (test build only) */
static LRESULT CALLBACK hold(int c, WPARAM w, LPARAM l) { static int once; if (!once++) Sleep(23000); return CallNextHookEx(NULL, c, w, l); }
#endif
static DWORD WINAPI watch(LPVOID u)
{
    (void)u;
#ifdef WATCH_TEST
    Sleep(25000); SetWindowsHookExA(WH_GETMESSAGE, hold, NULL, g_main);
#endif
    int told = 0; DWORD since = 0, start = GetTickCount();
    for (;;) {
        Sleep(1000); HWND w = NULL; DWORD_PTR r; EnumThreadWindows(g_main, pick, (LPARAM)&w); if (!w) { since = 0; continue; }
        DWORD t = GetTickCount();
        if (SendMessageTimeoutA(w, WM_NULL, 0, 0, SMTO_NORMAL, 1000, &r)) {
            if (told) logf_("[watch] responding again after %lu s", (unsigned long)((t - since) / 1000));
            since = 0; told = 0; continue;
        }
        if (!since) since = t ? t : 1;
        DWORD s = (GetTickCount() - since) / 1000;                /* a look at 3, 8, 20 and 60 s: the same place each time is a hang, a moving one is work */
        if ((told == 0 && s >= 3) || (told == 1 && s >= 8) || (told == 2 && s >= 20) || (told == 3 && s >= 60)) { told++; logf_("[watch] the game hasn't responded for %lu s (%lu s after it started)", (unsigned long)s, (unsigned long)((t - start) / 1000)); report(); }
    }
    return 0;
}
void watchdog_start(void)                        /* called on the game's own main thread */
{
    static int once; if (once++) return;
    g_main = GetCurrentThreadId();
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_mainh, 0, FALSE, DUPLICATE_SAME_ACCESS)) return;
    HANDLE t = CreateThread(NULL, 0, watch, NULL, 0, NULL); if (t) { SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(t); }
}
