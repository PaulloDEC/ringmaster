/* Test builds only: once the menu is up, has the game itself load its crosshair sets 1 and 2 (cshell 0x200e3020) and logs whether all
 * 8 pictures of each came. Add this file to the DLL's sources, as modules/music/test/run_game.sh does with drive_game.c. */
#include <windows.h>
extern void logf_(const char *, ...);
typedef unsigned (__attribute__((thiscall)) *LOAD)(void *, int);
static DWORD WINAPI go(void *u)
{
    (void)u; BYTE *c, *shell, *scr;
    while (!(c = (BYTE *)GetModuleHandleA("cshell.dll")) || !(shell = *(BYTE **)(c + 0x1C8DE8)) || !(scr = *(BYTE **)(shell + 0x1388))) Sleep(100);
    Sleep(9000);
    for (int set = 1; set < 3; set++) {
        unsigned r = ((LOAD)(c + 0xE3020))(scr, set) & 0xff; logf_("[cross] set %d: %s", set, r ? "loaded" : "NOT loaded");
        for (int i = 0; i < 8; i++) { DWORD *p = (DWORD *)(scr + set * 0xA0 + i * 0x14); logf_("[cross]   %s: surface %08lx, %lu x %lu", (char *)p[0], p[1], p[2], p[3]); }
    }
    Sleep(1500); ExitProcess(0); return 0;
}
static void __attribute__((constructor)) start(void) { DWORD id; CreateThread(NULL, 0, go, NULL, 0, &id); }
