/* Menus and HUD on any screen shape: the real d3d.ren and the hooks of uiscale.c in the real cshell.dll,
 * with a stand-in for the rest of the game. 32-bit, in a folder with d3d.ren, a dinput.dll made of
 * uiscale.c alone, cshell.dll and menu.raw (640 x 480, RGB565):
 * Build: i686-w64-mingw32-gcc -O1 -static-libgcc wideui_test.c -lopengl32 -lgdi32 -luser32, and uiscale.c with a
 * printing logf_ as dinput.dll (-shared -Wl,--export-all-symbols).
 *   wideui_test.exe <expected w> <expected h> [windowed]
 * The pictures are the renderer's own F12 screenshots. Leaves play.bmp, menu.bmp, movie.bmp .... */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#define THISCALL_FN __attribute__((thiscall))
static int fails;
#define CHECK(c, ...) do { int ok_ = (c); printf("%s  ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); if (!ok_) fails++; } while (0)
typedef struct { int x1, y1, x2, y2; } R;
typedef struct { void *s; uint32_t flags; uint16_t key, pad; R *src, *dst; float a; } Blit;
static uint8_t rs[0x200]; static HWND wnd; static HDC dc;
static const char *g_windowed = "0";
static void *__cdecl getvar(const char *n) { return !strcmp(n, "windowed") ? (void *)g_windowed : NULL; }
static const char *__cdecl varstr(void *v) { return v; }
static float __cdecl varfloat(void *v) { return (float)atof(v); }
static void __cdecl noprint(const char *f, ...) { (void)f; }
#define RSF(off, ...) (*(__typeof__(__VA_ARGS__) *)(rs + (off)))
typedef void *(__cdecl *FCreate)(int, int); typedef void (__cdecl *FnVoid)(void); typedef void (__cdecl *FBlit)(Blit *);
typedef void (__cdecl *FClear)(R *, uint32_t); typedef void *(__cdecl *FLock)(void *); typedef int (__cdecl *FScene)(void *);
typedef void *(__cdecl *FHook)(const char *);
/* ---- the game */
static int other_surface; static BYTE *cs, lt[0x400], shell[0x1400], scr[0x300], menu[0x1000]; static int token;
static void *__cdecl eng_screen(void) { return &token; }
static void __cdecl eng_dims(void *s, uint32_t *w, uint32_t *h) { (void)s; if (w) *w = *(int *)(rs + 0x40); if (h) *h = *(int *)(rs + 0x44); }
static void __cdecl eng_fov(void *c, float *x, float *y) { (void)c; *x = 1.5707963f; *y = 1.5707963f * *(int *)(rs + 0x44) / *(int *)(rs + 0x40); }
static void stub(DWORD rva, const char *code, int n) { DWORD o; VirtualProtect(cs + rva, n, PAGE_EXECUTE_READWRITE, &o); memcpy(cs + rva, code, n); }
static void state(int s) { *(int *)(shell + 0x1398) = s; }
static uint32_t W(void) { return *(uint32_t *)(scr + 0x210); }
static uint32_t H(void) { return *(uint32_t *)(scr + 0x20C); }
static void frame(void) { ((uint32_t (THISCALL_FN *)(void *))(cs + 0xCD990))(shell); }
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }
static uint8_t *shot; static int sw, sh;
static void present(const char *name)
{
    RECT c; GetClientRect(wnd, &c); sw = c.right; sh = c.bottom;
    if (name) keybd_event(VK_F12, 0, 0, 0);          /* the renderer saves what it is about to show, too */
    pump(); RSF(0xa8, FnVoid)(); pump();
    if (name) keybd_event(VK_F12, 0, KEYEVENTF_KEYUP, 0);
    if (!name) return;
    static int n; char f[40]; sprintf(f, "ringmaster_shot%03d.bmp", n++); DeleteFileA(name); MoveFileA(f, name);
    BITMAPFILEHEADER h; BITMAPINFOHEADER b; FILE *o = fopen(name, "rb"); free(shot); shot = calloc((size_t)sw * (sh + 1), 4);
    if (!o) { printf("      no screenshot %s\n", f); return; }
    fread(&h, 14, 1, o); fread(&b, 40, 1, o); sw = b.biWidth; sh = b.biHeight; fseek(o, (long)h.bfOffBits, SEEK_SET);
    for (int y = 0, bpp = b.biBitCount / 8, pad = (4 - sw * bpp % 4) % 4; y < sh; y++, fseek(o, pad, SEEK_CUR))
        for (int x = 0; x < sw; x++) fread(shot + ((size_t)y * sw + x) * 4, bpp, 1, o);
    fclose(o);
}
static uint32_t px(int x, int y) { return ((uint32_t *)shot)[(size_t)(sh - 1 - y) * sw + x] & 0xFFFFFF; }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void *image(int w, int h, uint16_t c) { void *s = RSF(0xb4, FCreate)(w, h); uint16_t *p = RSF(0xc0, FLock)(s); for (int i = 0; i < w * h; i++) p[i] = c; return s; }
static void put(void *s, int x, int y, int w, int h) { R d = { x, y, x + w, y + h }; Blit b = { s, 0, 0, 0, NULL, &d, 1 }; RSF(0xd8, FBlit)(&b); }

static const struct { const char *name; int x, y; uint32_t anchor; int w, h; uint16_t c; } P[] = {      /* the real panels' places */
    { "score", 0x34, 8, 0x10, 90, 30, 0xFFE0 }, { "time", 0x24C, 8, 0x10, 50, 24, 0x07FF }, { "stats left", 0, 40, 0x10, 60, 60, 0xF81F },
    { "inventory", 0x140, 4, 0x10, 40, 24, 0xFD20 }, { "health", 40, 400, 0x40, 120, 70, 0xF800 }, { "weapons", 480, 400, 0x40, 120, 70, 0x001F },
    { "info", 0x27F, 0x160, 0x20, 1, 1, 0x07E0 } };
/* a font of 10 x 14 letters, and the engine's letter drawing: notes where they go, draws a block */
static int THISCALL_FN f_width(void *f, int c) { (void)f; (void)c; return 11; }
static R g_ink; static int g_letters, g_lw, g_lh; static void *g_ltr;
static void __cdecl eng_letter(void *to, void *from, R *d, R *s, uint32_t key)
{
    (void)to; (void)from; (void)key; (void)s;
    if (!g_letters) g_ink = *d;
    if (d->x1 < g_ink.x1) g_ink.x1 = d->x1;
    if (d->x2 > g_ink.x2) g_ink.x2 = d->x2;
    if (d->y1 < g_ink.y1) g_ink.y1 = d->y1;
    if (d->y2 > g_ink.y2) g_ink.y2 = d->y2;
    g_letters++; g_lw = d->x2 - d->x1; g_lh = d->y2 - d->y1; put(g_ltr, d->x1, d->y1, g_lw, g_lh);
}
static void __cdecl eng_alpha(void *s, float a, int k) { (void)s; (void)a; (void)k; }
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int ew = atoi(argv[1]), eh = atoi(argv[2]); if (argc > 3) g_windowed = "1";
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = wp; wc.lpszClassName = "kpc"; wc.style = CS_OWNDC; RegisterClassA(&wc);
    wnd = CreateWindowA("kpc", "test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL, NULL, NULL); pump();
    HMODULE di = LoadLibraryA(".\\dinput.dll"), ren = LoadLibraryA(".\\d3d.ren");
    CHECK(di && ren, "both DLLs loaded"); if (!di || !ren) return 1;
    int (__cdecl *put_hooks)(BYTE *) = (void *)GetProcAddress(di, "uiscale_cshell"), (__cdecl *mode)(void) = (void *)GetProcAddress(di, "RingmasterUiMode");
    cs = (BYTE *)LoadLibraryA(".\\cshell.dll"); CHECK(cs != NULL, "the real cshell.dll at %p", cs); if (!cs) return 1;
    CHECK(put_hooks(cs) == 1, "hooks in"); CHECK(put_hooks(cs) == 0, "not twice");
    /* the hooked functions' bodies need the whole game: return right after the moved instructions */
    stub(0xCD990 + 11, "\x5E\x59\xC3", 3); stub(0x2A6F0 + 6, "\xC2\x08\x00", 3); stub(0x2AD20 + 5, "\xC2\x04\x00", 3);
    stub(0xDD160 + 7, "\x83\xC4\x08\xC3", 4); stub(0xDD420 + 5, "\x5D\x5B\x83\xC4\x10\xC3", 6); stub(0xAD1B0 + 6, "\xC2\x04\x00", 3);
    *(void **)(lt + 0x148) = (void *)eng_screen; *(void **)(lt + 0x174) = (void *)eng_dims; *(void **)(lt + 0x2D4) = (void *)eng_fov;
    *(BYTE **)(shell + 0x1388) = scr; *(BYTE **)(shell + 0x1380) = menu; *(void **)(scr + 0x1F8) = &token;
    RSF(0x20, void *) = (void *)noprint; RSF(0x24, void *) = (void *)getvar; RSF(0x28, void *) = (void *)varfloat; RSF(0x2c, void *) = (void *)varstr;
    ((void *(__cdecl *)(void *))(void *)GetProcAddress(ren, "RenderDLLSetup"))(rs);
    static uint8_t init[0x200]; *(int *)(init + 0x194) = 1280; *(int *)(init + 0x198) = 720; *(int *)(init + 0x19c) = 16; *(HWND *)(init + 0x1a4) = wnd;
    int r = RSF(0x5c, int (__cdecl *)(void *))(init); CHECK(r == 0, "renderer starts (%d)", r); if (r) return 1;
    dc = wglGetCurrentDC(); (void)dc;
    int gw = *(int *)(rs + 0x40), gh = *(int *)(rs + 0x44);
    CHECK(gw == ew && gh == eh, "the engine gets a %dx%d screen", gw, gh);
    frame(); CHECK(mode() == 0, "no game yet: off");
    *(BYTE **)(cs + 0x1C8DFC) = lt; *(BYTE **)(cs + 0x1C8DE8) = shell; *(int *)(menu + 0xFD0) = 0;

    /* ---- playing */
    state(1); frame(); CHECK(mode() == 1 && (int)W() == gw && (int)H() == gh, "playing: %ux%u", (unsigned)W(), (unsigned)H());
    int margin = ((int (__cdecl *)(void))(void *)GetProcAddress(ren, "RingmasterHudMargin"))(); printf("      margin %d\n", margin);
    CHECK(getenv("EDGES") ? margin == 0 : margin == (gw * 9 > gh * 16 + 40 ? (gw - (int)(gh * 16 / 9.0 + .5)) / 2 : 0), "side panels' margin");
    RSF(0x80, FClear)(NULL, 1);
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
        BYTE pan[0x40] = { 0 }; int x, y; *(BYTE **)(pan + 0x28) = scr;
        ((void (THISCALL_FN *)(void *, int, int, uint32_t))(cs + 0xA0090))(pan, P[i].x, P[i].y, P[i].anchor);
        ((void (THISCALL_FN *)(void *, int *, int *))(cs + 0xA0110))(pan, &x, &y);
        printf("      %-10s (%d,%d)\n", P[i].name, x, y);
        CHECK(x >= margin && x + P[i].w <= gw - margin + (P[i].anchor == 0x20) && y >= 0 && y + P[i].h <= gh, "  inside the middle part");
        void *im = image(P[i].w, P[i].h, P[i].c);
        if (P[i].anchor == 0x20) { im = image(150, 90, P[i].c); put(im, x - 150, y - 45, 150, 90); } else put(im, x, y, P[i].w, P[i].h);
    }
    present("play.bmp");
    {   /* the information panel's slide: 255 wide, in from the right */
        BYTE pan[0x80] = { 0 }; int x, y, last = 0, ok = 1, peek = 0; *(BYTE **)(pan + 0x28) = scr; *(int *)(pan + 0x48) = 255;
        ((void (THISCALL_FN *)(void *, int, int, uint32_t))(cs + 0xA0090))(pan, 0x27F, 0x160, 0x20);
        for (int go = 255; go >= 0; go--) {
            *(float *)(pan + 0x68) = (float)go; ((void (THISCALL_FN *)(void *, int *, int *))(cs + 0xA0110))(pan, &x, &y);
            int edge = x + go; if (go == 255 && edge != gw - 1 + 255) ok = 0;
            if (go == 182) peek = edge - (gw - 1);
            if (go < 255 && edge > last) ok = 0;
            last = edge;
        }
        CHECK(ok && last == gw - 1 - margin && peek >= 180 && peek <= 182, "information panel: from the screen's edge (waits %d outside) to %d, never back", peek, last);
    }
    {   /* captions and messages, by the game's own code */
        static BYTE font[0x540], item[0x140], list[0x60]; static void *vt[4]; vt[2] = (void *)f_width; g_ltr = image(8, 14, 0xFFFF);
        *(void ***)font = vt; *(BYTE **)(font + 0x520) = lt; *(BYTE **)(font + 0x524) = scr; *(void **)(font + 0x528) = &other_surface; *(int *)(font + 0x534) = 14; *(int *)(font + 0x514) = 6; *(int *)(font + 0x51C) = 14;
        for (int i = 0; i < 128; i++) ((short *)(font + 0x104))[i] = 10;
        *(void **)(lt + 0x190) = (void *)eng_letter; *(void **)(lt + 0x1B4) = (void *)eng_alpha;
        strcpy((char *)item + 0x1A, "WELCOME TO THE SHOW"); *(int *)(item + 0x11C) = 1; for (int i = 5; i < 9; i++) *(BYTE **)(list + i * 4) = font;
        void (THISCALL_FN *mid)(void *, void *, void *, int, uint32_t, void *) = (void *)(cs + 0xD6330);
        mid(list, &token, item, 452 - 7, 480, font);
        printf("      caption (%d,%d)-(%d,%d), letters %dx%d\n", g_ink.x1, g_ink.y1, g_ink.x2, g_ink.y2, g_lw, g_lh);
        CHECK(g_letters == 16 && g_lw == 10 && g_lh == 14 && abs(g_ink.x1 + g_ink.x2 - gw) <= 4, "caption: letters unstretched, in the middle");
        CHECK(abs((g_ink.y1 + g_ink.y2) / 2 - gh * 452 / 480) <= 2 && (int)W() == gw && (int)H() == gh, "at its height; the screen's size is back");
        g_letters = 0; mid(list, &token, item, 172, 480, font); CHECK(g_letters && abs(g_ink.y1 - gh * 172 / 480) <= 1 && g_lw == 10, "message in the middle");
        *(int *)(list + 0x38) = 0; g_letters = 0; ((void (THISCALL_FN *)(void *, void *, void *, int, uint32_t))(cs + 0xD5FE0))(list, &token, item, 384, 226);
        printf("      list (%d,%d)-(%d,%d), letters %dx%d\n", g_ink.x1, g_ink.y1, g_ink.x2, g_ink.y2, g_lw, g_lh);
        CHECK(g_letters && g_ink.x1 == margin && g_ink.y1 == gh - 480 + 384 && g_lw == 10 && g_lh == 14, "message list: bottom left"); present("text.bmp");
    }
    float fx, fy; (*(void (__cdecl **)(void *, float *, float *))(lt + 0x2D4))(NULL, &fx, &fy);
    CHECK(fabsf(tanf(fy / 2) - .75f) < .001f && fabsf(tanf(fx / 2) - .75f * gw / gh) < .001f, "the marker's field of view: %.1f x %.1f degrees", fx * 57.296, fy * 57.296);

    /* ---- the menu */
    ((void (THISCALL_FN *)(void *, int, void *))(cs + 0x2A6F0))(menu, 0, NULL);          /* opening: the menu isn't marked open yet */
    *(int *)(menu + 0xFD0) = 2; frame();
    CHECK(mode() == 2 && W() == 640 && H() == 480 && *(uint32_t *)(menu + 0xFF8) == 640 && *(uint32_t *)(menu + 0xFE4) == 480, "menu: %ux%u", (unsigned)W(), (unsigned)H());
    uint32_t dw, dh; (*(void (__cdecl **)(void *, uint32_t *, uint32_t *))(lt + 0x174))(&token, &dw, &dh); CHECK(dw == 640 && dh == 480, "the engine says %ux%u for the screen", (unsigned)dw, (unsigned)dh);
    int other; *(int *)(rs + 0x40) += 0; (*(void (__cdecl **)(void *, uint32_t *, uint32_t *))(lt + 0x174))(&other, &dw, &dh); CHECK((int)dw == gw, "and the truth for other pictures");
    void *pic = image(640, 480, 0x1234); FILE *f = fopen("menu.raw", "rb"); if (f) { fread(RSF(0xc0, FLock)(pic), 2, 640 * 480, f); fclose(f); }
    put(image(gw, gh, 0x07E0), 0, 0, gw, gh); put(pic, 0, 0, 640, 480);          /* green outside: must not show */
    present("menu.bmp");
    static uint8_t menurow[4096 * 4]; memcpy(menurow, shot + (size_t)sw * 4 * (sh / 2), (size_t)sw * 4);
    int stray = 0, lit = 0; for (int i = 0; i < sw * sh; i++) { uint32_t p = ((uint32_t *)shot)[i] & 0xFFFFFF; if (((p >> 8) & 255) > 200 && (p >> 16) < 60 && (p & 255) < 60) stray++; if (p) lit++; }
    CHECK(stray == 0, "nothing from outside the menu's part (%d)", stray); CHECK(lit > sh * sh / 20, "the menu shows");
    int bar = (sw - sh * 4 / 3) / 2, top = sw * 3 < sh * 4 - 40 ? (sh - sw * 3 / 4) / 2 : 0; if (bar > 4) CHECK(px(bar - 3, sh / 2) == 0 && px(sw - bar + 2, sh / 2) == 0, "black at both sides");
    *(int *)(menu + 0xFD0) = 0; ((void (THISCALL_FN *)(void *, int))(cs + 0x2AD20))(menu, 0);
    CHECK(mode() == 1 && (int)W() == gw && scr[0x218] == 1, "menu closed: %ux%u, all drawn again", (unsigned)W(), (unsigned)H());

    /* ---- the other states */
    static const struct { int s, m; } st[] = { {3,2}, {4,2}, {5,2}, {6,1}, {7,1}, {8,2}, {0xE,2}, {0xF,2}, {2,2}, {1,1} };
    for (unsigned i = 0; i < sizeof st / sizeof st[0]; i++) { state(st[i].s); frame(); CHECK(mode() == st[i].m, "state %d: mode %d", st[i].s, mode()); }
    ((void (THISCALL_FN *)(void *))(cs + 0xDD160))(shell); CHECK(mode() == 1, "book opened, not marked open: back to play"); cs[0x1D7BB8] = 1; frame(); CHECK(mode() == 2, "book open");
    cs[0x1D7BB8] = 0; ((void (THISCALL_FN *)(void *))(cs + 0xDD420))(shell); CHECK(mode() == 1, "book closed");
    state(5); ((void (THISCALL_FN *)(void *, int))(cs + 0xAD1B0))(shell, 0); CHECK(mode() == 2, "loading screen opened");
    state(7); static int so[2] = { 0, 3 }; *(int **)(shell + 0x138C) = so; frame(); CHECK(mode() == 1, "multiplayer text over the game");
    ((void (THISCALL_FN *)(void *, int))(cs + 0xAD1B0))(so, 2); CHECK(mode() == 2, "deathmatch scores being opened"); so[1] = 2; frame(); CHECK(mode() == 2, "and open");
    so[1] = 5; state(1); frame(); CHECK(mode() == 2, "full-screen message"); so[1] = -1; frame(); CHECK(mode() == 1, "closed");

    /* ---- a movie, as the engine's player shows it: stretched over the whole screen, then centred */
    void **bb = RSF(0xa4, FHook)("BACKBUFFER"), **dd = RSF(0xa4, FHook)("LPDIRECTDRAW"); CHECK(bb && dd, "movie player's objects");
    if (bb && dd) {
        DWORD desc[31] = { 0 }; desc[0] = 0x7C; desc[1] = 7; desc[2] = 240; desc[3] = 320; desc[26] = 0x840; void **su = NULL;
        ((HRESULT (WINAPI *)(void *, void *, void ***, void *))((void **)*dd)[6])(dd, desc, &su, NULL); CHECK(su != NULL, "movie picture");
        if (su) {
            DWORD fxs[25] = { 100 }; fxs[20] = 0x07E0; ((HRESULT (WINAPI *)(void *, RECT *, void *, RECT *, DWORD, void *))((void **)*su)[5])(su, NULL, NULL, NULL, 0x400, fxs);
            state(3); frame(); RECT all = { 0, 0, gw, gh };
            ((HRESULT (WINAPI *)(void *, RECT *, void *, RECT *, DWORD, void *))((void **)*bb)[5])(bb, &all, su, NULL, 0, NULL); present("movie.bmp");
            CHECK(px(sw / 2, top + 2) == 0xFF00 && px(sw / 2, sh - top - 3) == 0xFF00 && (bar <= 4 || (px(bar + 3, sh / 2) == 0xFF00 && px(bar - 3, sh / 2) == 0)), "stretched movie: 4:3, as large as fits");
            RSF(0x80, FClear)(NULL, 1);
            ((HRESULT (WINAPI *)(void *, DWORD, DWORD, void *, RECT *, DWORD))((void **)*bb)[7])(bb, (gw - 320) / 2, (gh - 240) / 2, su, NULL, 0); present("movie2.bmp");
            CHECK(px(sw / 2, top + 2) == 0xFF00 && (bar <= 4 || px(bar - 3, sh / 2) == 0), "centred movie: the same");
            ((HRESULT (WINAPI *)(void *, RECT *, void *, RECT *, DWORD, void *))((void **)*bb)[5])(bb, &all, su, NULL, 0, NULL);
            put(pic, 0, 0, 640, 480); present("skipped.bmp"); CHECK(!memcmp(shot + (size_t)sw * 4 * (sh / 2), menurow, (size_t)sw * 4), "menu over a skipped movie: right shape at once");
            RSF(0x80, FClear)(NULL, 1); put(pic, 0, 0, 640, 480); present(NULL); present("after.bmp"); CHECK(px(sw / 2, sh / 2) != 0xFF00, "movie over: the menu's part again");
        }
    }
    /* ---- the information panel's scene: a black quad (line system) behind the ball must hide what is under it */
    {
        static BYTE scene[0x200], line[0x240], seg[0xC0]; static void *objs[1] = { line }; float *f = (float *)scene;
        state(1); frame(); RSF(0x80, FClear)(NULL, 1); put(image(100, 200, 0x07E0), 100, 100, 100, 200);
        put(image(40, 40, 0xF800), gw - 60, gh - 60, 40, 40);       /* HUD beside it: must still be there, and there only */
        *(int *)scene = 2; *(R *)(scene + 0xA8) = (R){ 100, 100, 200, 300 }; f[0xB8 / 4] = .8f; f[0xBC / 4] = 1.6f; f[0xC0 / 4] = 5000; f[0xDC / 4] = 1;
        *(void ***)(scene + 0xE0) = objs; *(int *)(scene + 0xE4) = 1;
        line[118] = 8; *(int *)(line + 40) = 0x40; memset(line + 56, 255, 4); *(void **)(line + 0x1F4) = seg; *(void **)(seg + 0xAC) = line + 0x148;
        *(int *)seg = 1; float *v = (float *)(seg + 4); static BYTE world[0x200]; static void *lvl[1] = { world }; *(void **)(scene + 0x34) = lvl;
        float qx = 100 * tanf(.4f), qy = 100 * tanf(.8f), at[4][2] = { { -qx, qy }, { qx, qy }, { -qx, -qy }, { qx, -qy } };     /* as large as the view, as the game makes it */
        for (int i = 0; i < 4; i++) { v[i * 10] = at[i][0]; v[i * 10 + 1] = at[i][1]; v[i * 10 + 2] = 100; v[i * 10 + 9] = 1; }
        RSF(0x9c, FScene)(scene); present("panel.bmp"); double s = (double)sh / gh, bar = fabs((double)gw / gh * sh / sw - 1) < .005 ? 0 : (sw - gw * s) / 2;       /* a picture shape leaves bars */
        CHECK(px((int)(bar + 150 * s), (int)(200 * s)) == 0 && px((int)(bar + 102 * s), (int)(200 * s)) == 0 && px((int)(bar + 198 * s), (int)(200 * s)) == 0 && px((int)(bar + 150 * s), (int)(102 * s)) == 0 && px((int)(bar + 150 * s), (int)(298 * s)) == 0, "panel backdrop: black to all four edges (%06x, %06x)", (unsigned)px((int)(bar + 150 * s), (int)(200 * s)), (unsigned)px((int)(bar + 103 * s), (int)(200 * s)));
        CHECK(px((int)(bar + (gw - 40) * s), (int)((gh - 40) * s)) == 0xFF0000 && px((int)(bar + (gw - 40) * s), (int)(40 * s)) == 0, "HUD beside a 3D view: there, the right way up (%06x), bars %.0f", (unsigned)px((int)(bar + (gw - 40) * s), (int)((gh - 40) * s)), bar);
    }
    /* ---- the same view, white, sliding out at the right edge of the picture: cut off there */
    {
        static BYTE scene[0x200], line[0x240], seg[0xC0]; static void *objs[1] = { line }; float *f = (float *)scene;
        RSF(0x80, FClear)(NULL, 1);
        *(int *)scene = 2; *(R *)(scene + 0xA8) = (R){ gw - 50, 100, gw + 50, 300 }; f[0xB8 / 4] = .8f; f[0xBC / 4] = 1.6f; f[0xC0 / 4] = 5000; f[0xDC / 4] = 1;
        *(void ***)(scene + 0xE0) = objs; *(int *)(scene + 0xE4) = 1;
        line[118] = 8; *(int *)(line + 40) = 0x40; memset(line + 56, 255, 4); *(void **)(line + 0x1F4) = seg; *(void **)(seg + 0xAC) = line + 0x148;
        *(int *)seg = 1; float *v = (float *)(seg + 4); static BYTE world[0x200]; static void *lvl[1] = { world }; *(void **)(scene + 0x34) = lvl;
        float qx = 100 * tanf(.4f), qy = 100 * tanf(.8f), at[4][2] = { { -qx, qy }, { qx, qy }, { -qx, -qy }, { qx, -qy } };
        for (int i = 0; i < 4; i++) { v[i * 10] = at[i][0]; v[i * 10 + 1] = at[i][1]; v[i * 10 + 2] = 100; for (int k = 3; k < 10; k++) v[i * 10 + k] = 1; }
        RSF(0x9c, FScene)(scene); present("slide.bmp"); double s = (double)sh / gh, bar = fabs((double)gw / gh * sh / sw - 1) < .005 ? 0 : (sw - gw * s) / 2;
        CHECK(px((int)(bar + (gw - 25) * s), (int)(200 * s)) != 0, "a view sliding out: shown inside (%06x)", (unsigned)px((int)(bar + (gw - 25) * s), (int)(200 * s)));
        if (bar > 10) CHECK(px((int)(sw - bar + 8), (int)(200 * s)) == 0 && px((int)(sw - bar + 25 * s), (int)(200 * s)) == 0, "  not on the black bar (%06x)", (unsigned)px((int)(sw - bar + 25 * s), (int)(200 * s)));
    }
    /* ---- save-game thumbnails: asked for before the level's first picture, then at once */
    {
        static BYTE scene[0x200], ctx[0x100]; *(int *)scene = 1; *(void **)(scene + 0x34) = ctx; *(int *)(scene + 0xB0) = gw; *(int *)(scene + 0xB4) = gh;
        void (__cdecl *thumb)(const char *, int, int) = RSF(0xec, void (__cdecl *)(const char *, int, int));
        DeleteFileA("auto.pcx"); DeleteFileA("savescreen.pcx"); state(1); frame();
        thumb("auto.pcx", 242, 182); CHECK(GetFileAttributesA("auto.pcx") == INVALID_FILE_ATTRIBUTES, "thumbnail asked for too early: waits");
        RSF(0x9c, FScene)(scene); put(pic, 0, 0, gw, gh); present(NULL); CHECK(GetFileAttributesA("auto.pcx") != INVALID_FILE_ATTRIBUTES, "saved with the level's first picture");
        *(int *)(menu + 0xFD0) = 2; frame(); put(image(640, 480, 0x07E0), 0, 0, 640, 480); present(NULL);
        thumb("savescreen.pcx", 242, 182); CHECK(GetFileAttributesA("savescreen.pcx") != INVALID_FILE_ATTRIBUTES, "saved at once from the menu (see the picture: no green)");
        *(int *)(menu + 0xFD0) = 0;
    }
    /* ---- the renderer restarts (a resolution change, alt-tab) */
    state(1); frame(); RSF(0x60, FnVoid)(); *(int *)(init + 0x194) = 1024; *(int *)(init + 0x198) = 768; r = RSF(0x5c, int (__cdecl *)(void *))(init); frame();
    CHECK(r == 0 && mode() == 1 && (int)W() == *(int *)(rs + 0x40), "after a restart: %ux%u", (unsigned)W(), (unsigned)H());
    if (argc <= 3) CHECK(*(int *)(rs + 0x40) == ew && *(int *)(rs + 0x44) == eh, "same screen whatever the mode");
    RSF(0x80, FClear)(NULL, 1); present(NULL);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails); fflush(stdout); ExitProcess(fails);
}
