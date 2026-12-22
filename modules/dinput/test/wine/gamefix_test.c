/* gamefix.c against the real files: gamefix_test.exe <client.exe> <cshell.dll> [install] (32-bit only;
 * the music part needs a sound device, a PulseAudio null sink will do). */
#include <windows.h>
#include <ole2.h>
#include <stdio.h>
#include <stdarg.h>
#include "gamefix.h"
#include "pad.h"
static int fails; static char logs[8192];
#define CHECK(c, ...) do { int ok_ = (c); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
void logf_(const char *f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); printf("   log: %s\n", b); strncat(logs, b, sizeof logs - strlen(logs) - 1); }
double now_ms(void) { return GetTickCount(); }
/* the game's own music start-up: creates the loader, the performance and the port */
static int start_music(BYTE *cs, BYTE *me) { int r; void *f = cs + 0xCE646; memset(me, 0, 0x1000); __asm__ volatile("call *%1" : "=a"(r) : "r"(f), "c"(me) : "edx", "memory", "cc"); return r & 0xFF; }
int main(int argc, char **argv)
{
    static BYTE me[0x1000]; if (argc < 3) return 2; setvbuf(stdout, NULL, _IONBF, 0);
    BYTE *cl = (BYTE *)LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(cl != NULL, "client.exe mapped at %p", cl);
    CHECK(cl && gamefix_client(cl) == 1 && cl[0x73C2D] == 10 && cl[0x73C2C] == 0xC7, "sound refresh now every %d ms", cl ? cl[0x73C2D] : 0);
    CHECK(cl && gamefix_client(cl) == 0, "not applied twice");
    if (argc > 3) {                                                          /* the way the game gets it: LoadLibraryA patches by itself */
        gamefix_install(".\\no.ini"); BYTE *m = (BYTE *)LoadLibraryA(argv[2]);
        CHECK(m && strstr(logs, "synthesizer request changed"), "patched on loading"); CHECK(m && gamefix_cshell(m, 44100) == 0, "really");
        CHECK(LoadLibraryA("version.dll") != NULL && GetLastError() != 12345, "other DLLs load as usual");
        printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout); ExitProcess(fails);
    }
    CoInitialize(NULL);
    HMODULE plain = LoadLibraryExA(argv[2], NULL, DONT_RESOLVE_DLL_REFERENCES); CHECK(plain && is_cshell((BYTE *)plain), "cshell.dll recognised"); if (plain) FreeLibrary(plain);
    BYTE *cs = (BYTE *)LoadLibraryA(argv[2]);
    CHECK(cs != NULL, "cshell.dll loaded for real at %p (error %lu)", cs, cs ? 0 : GetLastError());
    if (cs) {
        { DWORD o; VirtualProtect(cs + 0xDAB00, 1, PAGE_EXECUTE_READWRITE, &o); cs[0xDAB00] = 0xC3; }     /* its log function needs the engine */
        int r = start_music(cs, me); printf("music start-up, unpatched: %d, hr 0x%08lx, port %p\n", r, *(DWORD *)(me + 0x414), *(void **)(me + 0x428));
        CHECK(gamefix_cshell(cs, 44100) == 1, "request changed"); CHECK(gamefix_cshell(cs, 44100) == 0, "not twice");
        int q = start_music(cs, me); printf("music start-up, patched: %d, hr 0x%08lx\n", q, *(DWORD *)(me + 0x414));
        CHECK(q == r && strstr(logs, "0x00000000, got 44100 Hz") != NULL, "same outcome as before, with 44100 Hz");
        CHECK(*(void **)(me + 0x41C) && *(void **)(me + 0x420), "its objects are there");
    }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout);
    ExitProcess(fails);
}
