/* gamefix.c against the real files: gamefix_test.exe <client.exe> <cshell.dll> [install], or <client.exe> <object.lto> spawner, or <client.exe> - twice (32-bit only;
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

/* the game's own handler for a lightning message, with a pretend engine: how many effects does it make? */
static int g_words[4], g_nword, g_bytes, g_obj2;
#define TC __attribute__((thiscall))
static int TC m_byte(void *c, void *m) { (void)c; (void)m; g_bytes++; return 0; }
static int TC m_word(void *c, void *m) { (void)c; (void)m; return g_words[g_nword++ & 3]; }
static int TC m_obj(void *c, void *m) { (void)c; (void)m; return g_obj2; }
static void TC m_pos(void *c, void *m, float *p) { (void)c; (void)m; p[0] = 1; p[1] = 2; p[2] = 3; }
static int __cdecl any(void) { return 0; }
static int __attribute__((noinline)) lightning(BYTE *cs, int type, int obj1, int obj2, float end[3], void **who)
{
    static void *vt[0x100], *cl[0x200]; static char *names[2] = { "#Base3", "#Top4" }; static void *nl[3] = { names, 0, 0 }; static void *none[3];
    struct { DWORD a; int cap, n; BYTE **e; } mgr = { 0, 4, 0, NULL }; BYTE *made[4] = { 0 }; mgr.e = made;
    for (int i = 0; i < 0x200; i++) cl[i] = (void *)any;
    vt[0x44 / 4] = (void *)m_byte; vt[0x48 / 4] = (void *)m_word; vt[0x64 / 4] = (void *)m_obj; vt[0x5C / 4] = (void *)m_pos; cl[0] = vt;
    *(void **)(cs + 0x1C8DFC) = cl; *(void **)(cs + 0x1D1734) = nl; *(void **)(cs + 0x1D1714) = none;
    g_words[0] = g_words[1] = 0x244; g_nword = g_bytes = 0; g_obj2 = obj2;
    int objs[8] = { obj1 };
    ((void (TC *)(void *, int *, int, void *))(void *)(cs + 0x60C50))(&mgr, objs, type, &mgr);
    if (mgr.n) { memcpy(end, made[0] + 0x9C, 12); *who = *(void **)(made[0] + 0xC); }
    return mgr.n;
}

/* the engine's way with text (client.exe 0x1d199b0, 0x1d19be0): how many pixels of a tooltip come out solid? */
extern HFONT WINAPI gamefix_font(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR);
static int text_pixels(HFONT f, int *mixed, const char *out)
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), 160, -16, 1, 16, 0, 0, 0, 0, 0, 0 } }; WORD *px = NULL; int n = 0; HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bm = CreateDIBSection(dc, &bi, 0, (void **)&px, NULL, 0); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, f);
    SetTextColor(dc, 0xffffff); SetBkColor(dc, 0); TextOutA(dc, 0, 0, "Quit The Nightmare Child.", 25); GdiFlush(); *mixed = 0;
    FILE *o = out ? fopen(out, "wb") : NULL; if (o) fprintf(o, "P5 160 16 255\n");
    for (int i = 0; i < 160 * 16; i++) { n += px[i] != 0; *mixed += px[i] && px[i] != 0x7fff; if (o) fputc(px[i] ? 0 : 255, o); }
    if (o) fclose(o);
    SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); DeleteObject(f); return n;
}

/* The server's own spawner code with a stand-in for the engine: an awake spawner's step, its clock at 39.7 s. */
static float __cdecl ob_time(void) { return 39.7f; }
static void __cdecl ob_any(void) { }
static void __stdcall ob_vec(void *q, float *a, float *b, float *c) { (void)q; for (int i = 0; i < 3; i++) a[i] = b[i] = c[i] = 0; a[0] = b[1] = c[2] = 1; }
static void __cdecl ob_rot(void *o, float *q) { (void)o; q[0] = q[1] = q[2] = 0; q[3] = 1; }
static void spawner_step(BYTE *ob, float then, float *spin, float *wobble, int state)
{
    static void *srv[0x100], *vt[0x80]; static BYTE sp[0x400];
    for (int i = 0; i < 0x100; i++) srv[i] = (void *)ob_any;
    for (int i = 0; i < 0x80; i++) vt[i] = (void *)ob_any;
    vt[0xD0 / 4] = (void *)ob_vec; srv[0] = vt; srv[9] = (void *)ob_time; srv[0x1E8 / 4] = (void *)ob_rot;
    *(void **)(ob + 0x16DE80) = srv; memset(sp, 0, sizeof sp);
    *(void **)(sp + 0x2FC) = sp; *(int *)(sp + 0x2B8) = state; *(float *)(sp + 0x304) = then; *(float *)(sp + 0x308) = 1e9f; *(float *)(sp + 0x2D4) = *spin; *(float *)(sp + 0x2E4) = *wobble;
    __asm__ volatile("call *%0" : : "r"(ob + 0x9B060), "c"(sp) : "eax", "edx", "memory", "cc");
    *spin = *(float *)(sp + 0x2D4); *wobble = *(float *)(sp + 0x2E4);
}
static void spawner(BYTE *ob)
{
    float s = 0, w = 0, s1 = 1, w1 = 0.5f, s2 = 1, w2 = 0.5f, s3 = 3, w3 = 0, s4 = 3, w4 = 0;
    spawner_step(ob, 570.48f, &s, &w, 2); CHECK(s < -2400 && w > 200, "spawner waking after loading, unpatched: speed %g, wobble %g: that is the fault", s, w);
    spawner_step(ob, 39.69f, &s1, &w1, 2); spawner_step(ob, 39.69f, &s3, &w3, 3);
    CHECK(gamefix_spawner(ob) == 1, "spawner changed"); CHECK(gamefix_spawner(ob) == 0, "not twice");
    spawner_step(ob, 39.69f, &s, &w, 2); CHECK(s >= 0 && s < 0.1f && w < 0.01f, "one saved while spinning is put right: speed %g, wobble %g", s, w);
    s = w = 0; spawner_step(ob, 570.48f, &s, &w, 2); CHECK(s == 0 && w <= 0.001f, "waking after loading: speed %g, wobble %g", s, w);
    spawner_step(ob, 39.69f, &s2, &w2, 2); spawner_step(ob, 39.69f, &s4, &w4, 3); CHECK(s1 == s2 && w1 == w2 && s3 == s4 && s1 > 1 && s3 < 3, "an ordinary step is as before (speed %g, wobble %g; dying %g)", s2, w2, s4);
}
/* the engine's own "take this object away" (0x1cb4bd0) with one that is gone already */
static volatile int stops; static BYTE *stop_at;
static __attribute__((naked)) void leave(void) { __asm__("popl %edi\n\tpopl %esi\n\tpopl %ebp\n\tmovl $-1, %eax\n\tret"); }
static LONG WINAPI on_stop(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    stops++; stop_at = (BYTE *)(ULONG_PTR)e->ContextRecord->Eip; if (*stop_at != 0xCC) stop_at--;
    e->ContextRecord->Eip = (DWORD)(ULONG_PTR)leave; return EXCEPTION_CONTINUE_EXECUTION;
}
static int take(BYTE *cl, BYTE *o) { int r, b, s, d; __asm__ volatile("pushl %5\n\tpushl $0\n\tcall *%4\n\taddl $8, %%esp" : "=a"(r), "=b"(b), "=S"(s), "=D"(d) : "c"(cl + 0x14BD0), "d"(o), "b"(0x1111), "S"(0x2222), "D"(0x3333) : "memory", "cc"); return b == 0x1111 && s == 0x2222 && d == 0x3333 ? r : -99; }
static void twice(BYTE *cl)
{
    static BYTE o[0x200], was[0x200]; PVOID h = AddVectoredExceptionHandler(1, on_stop); memset(o, 0, sizeof o); o[0x76] = 3; *(DWORD *)(o + 0x2C) = 0x80000000;
    take(cl, o); CHECK(stops == 1 && stop_at == cl + 0x14BE1, "an object taken away twice, unpatched: stopped at +%x, as Windows reported", (unsigned)(stop_at - cl));
    CHECK(gamefix_twice(cl) == 1, "engine changed"); CHECK(gamefix_twice(cl) == 0, "not twice"); memcpy(was, o, sizeof o); stops = 0;
    int r = take(cl, o); CHECK(r == 0 && !stops && !memcmp(was, o, sizeof o), "now: nothing happens (%d), registers and object untouched", r);
    CHECK(strstr(logs, "taken away twice (type 3), asked by gft.exe+") != NULL, "the log says who asked");
    DWORD p; VirtualProtect(cl + 0x14BE2, 1, PAGE_EXECUTE_READWRITE, &p); BYTE k = cl[0x14BE2]; cl[0x14BE2] = 0xCC; *(DWORD *)(o + 0x2C) = 0x7FFFFFFF;       /* one that is still there goes on as before */
    take(cl, o); CHECK(stops == 1 && stop_at == cl + 0x14BE2, "one that is still there goes the usual way"); cl[0x14BE2] = k; RemoveVectoredExceptionHandler(h);
}
int main(int argc, char **argv)
{
    if (argc > 3 && !strcmp(argv[3], "twice")) {
        BYTE *cl = (BYTE *)LoadLibraryA(argv[1]); CHECK(cl != NULL, "client.exe loads"); if (cl) twice(cl);
        printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout); ExitProcess(fails);
    }
    if (argc > 3 && !strcmp(argv[3], "spawner")) {
        BYTE *ob = (BYTE *)LoadLibraryA(argv[2]); CHECK(ob != NULL, "object.lto loads"); if (ob) spawner(ob);
        printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout); ExitProcess(fails);
    }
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
        gamefix_install(".\\no.ini"); LoadLibraryA("imagehlp.dll"); LoadLibraryA("lz32.dll");      /* two before the game's code, as in the real game */
        BYTE *m = (BYTE *)LoadLibraryA(argv[2]);
        CHECK(m && strstr(logs, "own player: in DirectMusic's place"), "patched on loading"); CHECK(m && gamefix_quit(m) == 0, "really");
        CHECK(LoadLibraryA("version.dll") != NULL && GetLastError() != 12345, "other DLLs load as usual");
        if (m) {        /* build 86: every DLL loaded after the game's code, such as the renderer after alt-tab, sent the next lightning bolt into itself */
            float e[3]; void *w = NULL; static BYTE x[0x200], y[0x200]; int X = (int)(INT_PTR)x, Y = (int)(INT_PTR)y; const char *p = logs; int n = 0;
            if (argc > 4) CHECK(LoadLibraryA(argv[4]) != NULL, "the renderer loads after the game's code");
            while ((p = strstr(p, "lightning to a missing object"))) { n++; p++; }
            CHECK(n == 1, "the lightning fix ran for the game's code only (%d times)", n);
            CHECK(lightning(m, 0x19, X, Y, e, &w) == 1 && w == y, "lightning still works after other DLLs were loaded");
            CHECK(lightning(m, 0x19, X, 0, e, &w) == 0, "and still none to a missing object");
        }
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
    if (cs) {       /* the menus' end, run for real: the object with the pictures is closed, but may still be written to afterwards */
        static BYTE ui[0x1100]; void *(__cdecl *mk)(size_t) = NULL; for (int k = 0; k < 0x200000 && !mk; k++) if (cs[0x2A735 + k] == 0x68 && *(DWORD *)(cs + 0x2A736 + k) == 0xA4 && cs[0x2A73A + k] == 0xE8) mk = (void *)(cs + 0x2A73F + k + *(LONG *)(cs + 0x2A73B + k));
        void (__cdecl *rel)(void *) = (void *)(cs + 0xE541E);
        for (int fixed = 0; fixed < 2; fixed++) {
            if (fixed) { CHECK(gamefix_quit(cs) == 1, "crash on quitting: changed"); CHECK(gamefix_quit(cs) == 0, "not twice"); }
            BYTE *o = mk ? mk(0xA4) : NULL; if (!o) { CHECK(0, "the game's own operator new"); break; }
            memset(o, 0, 0xA4); memset(ui, 0, sizeof ui); *(BYTE **)(ui + 0x18) = o;
            __asm__ volatile("call *%0" : : "r"(cs + 0x2A560), "c"(ui) : "eax", "edx", "memory", "cc");
            BYTE *again = mk(0xA4);         /* freed memory comes straight back */
            CHECK(*(void **)(ui + 0x18) == NULL && (again == o) == !fixed, fixed ? "its memory is kept until the game is gone" : "unpatched: its memory is given back while a page still uses it: that is the fault");
            rel(again); if (fixed) rel(o);
        }
    }
    if (cs) {
        float e[3] = { 9, 9, 9 }; void *w = NULL; static BYTE a[0x200], b[0x200]; int A = (int)(INT_PTR)a, B = (int)(INT_PTR)b;
        int n = lightning(cs, 0x19, A, 0, e, &w), by = g_bytes; CHECK(n == 1 && !w && !e[0] && !e[1] && !e[2], "lightning to a missing object, unpatched: %d bolt, to %g %g %g: that is the fault", n, e[0], e[1], e[2]);
        CHECK(gamefix_menus(cs, "Triangle") == 15, "option pages: all four parts changed"); CHECK(gamefix_menus(cs, "Triangle") == 0, "not twice");
        CHECK(gamefix_flares(cs) == 1, "flares through walls: changed"); CHECK(gamefix_flares(cs) == 0, "not twice");
        CHECK(gamefix_lightning(cs) == 1, "lightning changed"); CHECK(gamefix_lightning(cs) == 0, "not twice");
        CHECK(lightning(cs, 0x19, A, 0, e, &w) == 0 && g_bytes == by, "now none, and the message is still read to its end (%d bytes)", g_bytes);
        CHECK(lightning(cs, 0x19, A, B, e, &w) == 1 && w == b, "between two objects as before");
        CHECK(lightning(cs, 0x19, 0, B, e, &w) == 0, "no first object: none, as before");
        CHECK(lightning(cs, 0x1A, 0, 0, e, &w) == 1, "from place to place as before"); CHECK(lightning(cs, 0x1B, A, 0, e, &w) == 1, "from an object to a place as before");
    }
    {
        /* a font Wine smooths at this size (its Arial says no smoothing there; Windows does it all the same) */
        int m0, m1, n0, n1; CHECK(gamefix_fonts() == 1, "CreateFontA caught"); CHECK(gamefix_fonts() == 1, "a second time does no harm");
        HFONT (WINAPI *plain)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR) = (void *)GetProcAddress(GetModuleHandleA("gdi32.dll"), "CreateFontA");
        n0 = text_pixels(plain(12, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, CLEARTYPE_QUALITY, 0, "DejaVu Sans"), &m0, "tip_before.pgm");
        n1 = text_pixels(CreateFontA(12, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, CLEARTYPE_QUALITY, 0, "DejaVu Sans"), &m1, "tip_after.pgm");
        CHECK(m0 > 0 && m1 == 0 && n1 < n0, "tooltip text: %d solid pixels smoothed (%d half ones), %d with hard edges (%d half)", n0, m0, n1, m1);
    }
    CHECK(cs != NULL, "cshell.dll loaded for real at %p (error %lu)", cs, cs ? 0 : GetLastError());
    if (cs) {
        { DWORD o; VirtualProtect(cs + 0xDAB00, 1, PAGE_EXECUTE_READWRITE, &o); cs[0xDAB00] = 0xC3; }     /* its log function needs the engine */
        int r = start_music(cs, me); printf("music start-up, unpatched: %d, hr 0x%08lx, port %p\n", r, *(DWORD *)(me + 0x414), *(void **)(me + 0x428));
        CHECK(gamefix_cshell(cs, 44100) == 1, "request changed"); CHECK(gamefix_cshell(cs, 44100) == 0, "not twice");
        int q = start_music(cs, me); printf("music start-up, patched: %d, hr 0x%08lx\n", q, *(DWORD *)(me + 0x414));
        CHECK(q == r && strstr(logs, "0x00000000, got 44100 Hz") != NULL, "same outcome as before, with 44100 Hz");
        CHECK(*(void **)(me + 0x41C) && *(void **)(me + 0x420), "its objects are there");
        CHECK(gamefix_nomusic(cs) == 1 && gamefix_nomusic(cs) == 0, "music left out, once");
        CHECK(!start_music(cs, me) && !*(void **)(me + 0x41c) && !*(void **)(me + 0x420) && !*(void **)(me + 0x424), "opening DirectMusic says no, touching nothing");
    }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout);
    ExitProcess(fails);
}
