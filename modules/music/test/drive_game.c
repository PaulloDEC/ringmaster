/* Test builds only: 12 seconds after the menu music starts, calls the game's own playlist functions the way levels do. Add this file to
 * the DLL's sources (see run_game.sh); it starts by itself. */
#include <windows.h>
extern void logf_(const char *, ...);
typedef int (__attribute__((thiscall)) *F1)(void *, int); typedef int (__attribute__((thiscall)) *F2)(void *, const char *, int); typedef void (__attribute__((thiscall)) *F0)(void *);
static DWORD WINAPI go(void *u)
{
    (void)u; BYTE *c; void *list; while (!(c = (BYTE *)GetModuleHandleA("cshell.dll")) || !(list = *(void **)(c + 0x1D2788)) || !*(int *)((BYTE *)list + 0x18)) Sleep(100);
    F2 load = (F2)(c + 0xD9550); F1 play = (F1)(c + 0xD9880), level = (F1)(c + 0xD99A0), next = (F1)(c + 0xD9960), unload = (F1)(c + 0xD9660), vol = (F1)(c + 0xD9A90); F0 pause = (F0)(c + 0xD9AD0), on = (F0)(c + 0xD9B00); (void)play;
    ((F1)(c + 0xD9A50))(list, 2);                         /* changes wait for the bar, as in the levels */
#define STEP(ms, what) Sleep(ms); logf_("[test] " #what); what
    STEP(8000, load(list, "song2", 1)); STEP(100, next(list, (int)"song2")); STEP(100, level(list, 1)); STEP(12000, level(list, 2)); STEP(12000, level(list, 3)); STEP(12000, level(list, 2));
    STEP(100, level(list, 3)); STEP(6000, vol(list, 30)); STEP(3000, vol(list, 100)); STEP(6000, pause(list)); STEP(2000, on(list)); STEP(6000, load(list, "boss1", 1)); STEP(100, next(list, (int)"boss1")); STEP(10, level(list, 1));
    STEP(14000, level(list, 2)); STEP(8000, unload(list, (int)"song2")); STEP(4000, level(list, 0)); STEP(6000, ExitProcess(0)); return 0;
}
static void __attribute__((constructor)) start(void) { DWORD id; CreateThread(NULL, 0, go, NULL, 0, &id); }
