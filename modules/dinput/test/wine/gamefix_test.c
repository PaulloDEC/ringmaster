/* gamefix.c against the real files: gamefix_test.exe <client.exe> <cshell.dll> [install] (32-bit only;
 * the music part needs a sound device, a PulseAudio null sink will do). */
#include <windows.h>
#include <ole2.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include "gamefix.h"
#include "pad.h"
static int fails; static char logs[8192];
#define CHECK(c, ...) do { int ok_ = (c); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "PASS" : "FAIL"); if (!ok_) fails++; } while (0)
void logf_(const char *f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); printf("   log: %s\n", b); strncat(logs, b, sizeof logs - strlen(logs) - 1); }
double now_ms(void) { return GetTickCount(); }
/* the game's own music start-up: creates the loader, the performance and the port */
static int start_music(BYTE *cs, BYTE *me) { int r; void *f = cs + 0xCE646; memset(me, 0, 0x1000); __asm__ volatile("call *%1" : "=a"(r) : "r"(f), "c"(me) : "edx", "memory", "cc"); return r & 0xFF; }
/* A character turning a little on every server update, through the engine's own smoothing (0x1cf2390 and
 * 0x1cf2500 in the real client.exe), at 30 updates and 100 frames a second. */
static void __cdecl nop4(void *a, void *b, int c, void *d) { (void)a; (void)b; (void)c; (void)d; }
static float yaw_of(const BYTE *o) { const float *q = (const float *)(o + 0x4C); return 2 * atan2f(q[1], q[3]) * 57.29578f; }
static void turns(BYTE *cl, int type, float step, int flags, float *most, int *still, float *end, float *uneven)
{
    static BYTE net[0x100], shell[0x1100], obj[0x200]; static void *iface[0x20];
    typedef void (__cdecl *Set)(void *, void *, const float *, int, int); typedef void (__cdecl *Step)(void *);
    LONG rel; memcpy(&rel, cl + 0x6B0CB, 4); Set set = (Set)(void *)(cl + 0x6B0CF + rel); Step frame = (Step)(void *)(cl + 0x52500);     /* what the update code calls */
    memset(net, 0, sizeof net); memset(shell, 0, sizeof shell); memset(obj, 0, sizeof obj);
    for (int i = 0; i < 0x20; i++) iface[i] = (void *)nop4;
    *(void **)(net + 0x9C) = shell; *(void **)(shell + 300) = iface; *(float *)(net + 0x34) = 1 / 30.0f;
    *(void **)(net + 0x64) = *(void **)(net + 0x68) = net + 0x64; *(void **)(net + 0x70) = *(void **)(net + 0x74) = net + 0x70;
    *(void **)(obj + 0x108) = *(void **)(obj + 0x10C) = obj + 0x108; *(void **)(obj + 0x128) = *(void **)(obj + 0x12C) = obj + 0x128;
    *(void **)(obj + 0x110) = *(void **)(obj + 0x130) = obj; obj[0x76] = (BYTE)type; *(float *)(obj + 0x58) = 1; *(int *)(cl + 0xAB68C) = 1;
    void (__cdecl *enc)(const float *, char *) = (void *)(cl + 0x31E60), (__cdecl *dec)(const char *, float *) = (void *)(cl + 0x326F0);     /* how the engine sends it */
    double s2 = 0; int n = 0;
    float last = 0, now = 0; int sent = 0; *most = 0; *still = 0;
    for (int f = 1; f <= 200; f++) {
        *(float *)(shell + 0xD98) = f * 0.01f;
        if ((int)(f * 0.3f) > sent && sent < 45) { sent++; now += step; float a = now / 114.59156f, q[4] = { 0, sinf(a), 0, cosf(a) }; char b[8]; enc(q, b); dec(b, q); set(net, obj, q, 0, flags & 0x204); }
        frame(net); float y = yaw_of(obj), d = fabsf(remainderf(y - last, 360)); last = y;
        if (f > 30 && f < 150) { s2 += (d - step * 0.3) * (d - step * 0.3); n++; } if (f > 10 && f < 150) { if (d > *most) *most = d; if (d < 0.001f) ++*still; }
    }
    *uneven = (float)(100 * sqrt(s2 / n) / fabs(step * 0.3)); *end = fabsf(remainderf(last - now, 360));
}

int main(int argc, char **argv)
{
    static BYTE me[0x1000]; if (argc < 3) return 2; setvbuf(stdout, NULL, _IONBF, 0);
    BYTE *cl = (BYTE *)LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(cl != NULL, "client.exe mapped at %p", cl);
    CHECK(cl && gamefix_client(cl) == 1 && cl[0x73C2D] == 10 && cl[0x73C2C] == 0xC7, "sound refresh now every %d ms", cl ? cl[0x73C2D] : 0);
    CHECK(cl && gamefix_client(cl) == 0, "not applied twice");
    if (cl == (BYTE *)0x1CA0000) {
        float m, e, m0, u; int s; DWORD o; VirtualProtect(cl, 0x100000, PAGE_EXECUTE_READWRITE, &o);
        turns(cl, 1, 3, 4, &m0, &s, &e, &u); printf("as the original: a 90 degree a second turn moves up to %.2f degrees in a frame, %d of 139 frames without any\n", m0, s);
        CHECK(m0 > 2.4f && s > 80, "  that is the fault");
        CHECK(gamefix_turns(cl) == 1, "turning changed"); CHECK(gamefix_turns(cl) == 0, "not twice");
        turns(cl, 1, 3, 4, &m, &s, &e, &u); printf("now: up to %.2f, %d without any, speed uneven by %.0f%%, %.2f off at the end\n", m, s, u, e); CHECK(m < 1.1f && s == 0 && u < 6 && e < 1, "  smooth, and it arrives");
        turns(cl, 1, 1, 4, &m, &s, &e, &u); CHECK(s == 0 && u < 12 && e < 1, "a slow turn, 30 degrees a second: uneven by %.0f%%", u);
        turns(cl, 1, 20, 4, &m, &s, &e, &u); CHECK(m < 7 && s == 0 && e < 1, "a very fast one, 600 a second, never jumps (%.1f)", m);
        turns(cl, 1, 60, 4, &m, &s, &e, &u); CHECK(m > 59 && e < 1, "a 60 degree jump stays a jump (%.1f)", m);
        turns(cl, 1, 3, 0x204, &m, &s, &e, &u); CHECK(m > 2.4f && e < 1, "a teleport stays a jump (%.1f)", m);
        turns(cl, 2, 3, 4, &m, &s, &e, &u); CHECK(m > 2.4f && e < 1, "doors and fans as before (%.1f)", m);
    } else printf("client.exe not at its own address: turning not run\n");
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
