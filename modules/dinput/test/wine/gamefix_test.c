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
    if (cs) {                                                                /* the changed piece of character select, run on its own */
        typedef struct { DWORD a[2]; int on; float len, at; } Light; static BYTE page[0x100];
        CHECK(gamefix_charselect(cs) == 1, "character select changed"); CHECK(gamefix_charselect(cs) == 0, "not twice");
        BYTE *run = VirtualAlloc(NULL, 256, MEM_COMMIT, PAGE_EXECUTE_READWRITE); memcpy(run, cs + 0x8BCE, 0x56); run[0x56] = 0xC3;
        for (int on = 0; on < 2; on++) {
            Light l = { { 0, 0 }, on, 2.0f, 1.0f }; *(Light **)(page + 0x88) = &l; void *si = page;
            __asm__ volatile("call *%1" : "+S"(si) : "r"(run) : "eax", "memory", "cc");
            CHECK(si == page && l.on == 0 && l.len == 1.5f && l.at == (on ? 0.75f : 0.0f), "fade set up (%d): %g of %g", on, l.at, l.len);
        }
        CHECK(cs[0x8C24] == 0x80 && cs[0x8C25] == 0xBE, "normal drawing follows");
    }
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
