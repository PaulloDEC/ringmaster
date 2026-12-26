/* Draws the scene of a game snapshot (F11: ringmaster_snapshotN.bin) again with this world3d.c and saves it as a BMP,
   to compare two versions of the renderer on a real place in a level. Textures come from the snapshot too.
     i686-w64-mingw32-gcc -O1 -Wall -I../.. -Wl,--image-base,0x70000000 -o scene_replay.exe scene_replay.c ../../ui.c -lopengl32 -lgdi32 -luser32
     scene_replay.exe <snapshot> <SceneDesc address, from ringmaster_ren.log> <out.bmp> [width height [x y z yaw-in-degrees]]   (another place to look from) */
#include <windows.h>
#include <stdint.h>
static uint8_t g_page[1 << 20];                /* pages of the snapshot that are in place */
/* the snapshot's pages in one piece, however they were allocated: ok_ptr doesn't read across a join */
static SIZE_T WINAPI page_query(LPCVOID p, PMEMORY_BASIC_INFORMATION mi, SIZE_T n)
{
    uint32_t a = (uint32_t)(uintptr_t)p >> 12, e = a;
    if (!g_page[a]) return VirtualQuery(p, mi, n);
    while (e < (1u << 20) && g_page[e]) e++;
    memset(mi, 0, sizeof *mi); mi->BaseAddress = (void *)(uintptr_t)(a << 12); mi->RegionSize = (SIZE_T)(e - a) << 12; mi->State = MEM_COMMIT;
    return sizeof *mi;
}
#define VirtualQuery page_query
#include "../../world3d.c"
#undef VirtualQuery
#include <stdio.h>
#include <stdarg.h>
static void tlog(const char *f, ...) { va_list a; va_start(a, f); printf("  log: "); vprintf(f, a); printf("\n"); va_end(a); }
typedef struct { uint32_t at, n; uint8_t *p; int placed; } Region;
static Region g_r[4096]; static int g_nr;
static const uint8_t *copy_of(uint32_t a, uint32_t n) { for (int i = 0; i < g_nr; i++) if (a >= g_r[i].at && a + n <= g_r[i].at + g_r[i].n) return g_r[i].p + (a - g_r[i].at); return NULL; }
static void *__cdecl get_tex(void *shared, void *out) { (void)out; return *(void **)((uint8_t *)shared + 0xc); }
static void __cdecl free_tex(void *shared) { (void)shared; }
static uint8_t *__cdecl pal_colours(void *pal) { return (uint8_t *)pal + 0x18; }
static void *__cdecl nothing(void) { return NULL; }
/* the level's fog isn't in the scene: a file fog.txt here, "near far red green blue skynear skyfar", from the log's "fog: on" line */
static float g_ft[8];
static void *__cdecl fog_var(const char *n)
{
    static const char *const k[8] = { "FogNearZ", "FogFarZ", "FogR", "FogG", "FogB", "SkyFogNearZ", "SkyFogFarZ", "FogEnable" };
    for (int i = 0; i < 8; i++) if (g_ft[7] && !strcmp(n, k[i])) return &g_ft[i];
    return NULL;
}
static float __cdecl fog_value(void *v) { return *(float *)v; }
static int here(uint32_t a, uint32_t n) { return !(a & 3) && a + n > a && g_page[a >> 12] && g_page[(a + n - 1) >> 12]; }
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 4) return 2;
    int W = argc > 5 ? atoi(argv[4]) : 1280, H = argc > 5 ? atoi(argv[5]) : 720;
    /* first, before OpenGL and its driver take the low addresses the game used */
    FILE *f = fopen(argv[1], "rb"); uint32_t h[4]; char mg[8]; int bad = 0;
    if (!f || fread(mg, 1, 8, f) != 8) return 1;
    while (fread(h, 1, 16, f) == 16 && h[1] && g_nr < 4096) {
        Region *r = &g_r[g_nr++]; r->at = h[0]; r->n = h[1]; r->placed = 1;
        MEMORY_BASIC_INFORMATION mi;
        for (uint32_t a = h[0] & ~0xffffu; a < h[0] + h[1]; a += 0x10000) VirtualAlloc((void *)(uintptr_t)a, 0x10000, MEM_RESERVE, PAGE_READWRITE);
        for (uint32_t a = h[0]; a < h[0] + h[1]; a += 0x1000)
            if ((VirtualQuery((void *)(uintptr_t)a, &mi, sizeof mi) && mi.State == MEM_COMMIT) || !VirtualAlloc((void *)(uintptr_t)a, 0x1000, MEM_COMMIT, PAGE_READWRITE)) r->placed = 0;
        r->p = r->placed ? (uint8_t *)(uintptr_t)h[0] : malloc(h[1]); bad += !r->placed;
        if (!r->p || fread(r->p, 1, h[1], f) != h[1]) { printf("short read\n"); return 1; }
        if (r->placed) for (uint32_t a = h[0] >> 12; a <= (h[0] + h[1] - 1) >> 12; a++) g_page[a] = 1;
        if (!r->placed && h[0] < 0x50000000) printf("  not placed: %08x + %x\n", (unsigned)h[0], (unsigned)h[1]);
    }
    printf("%d regions, %d not placed\n", g_nr, bad);
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "sr"; RegisterClassA(&wc);
    HWND w = CreateWindowA("sr", "sr", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, NULL, NULL);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = { sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, 0, 32 };
    pf.cDepthBits = 24; pf.cStencilBits = 8;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf); wglMakeCurrent(dc, wglCreateContext(dc));
    static uint8_t rs[0x400], desc[0x120]; static uint32_t sky[256];
    *(void **)(rs + 0x04) = (void *)get_tex; *(void **)(rs + 0x08) = (void *)free_tex; *(void **)(rs + 0x10) = (void *)pal_colours;
    *(void **)(rs + 0x1c) = (void *)nothing; *(void **)(rs + 0x24) = (void *)fog_var; *(void **)(rs + 0x28) = (void *)fog_value;
    { FILE *ff = fopen("fog.txt", "r"); if (ff) { int n = 0; while (n < 7 && fscanf(ff, "%f", &g_ft[n]) == 1) n++; g_ft[7] = n == 7; fclose(ff); printf("fog: %s\n", n == 7 ? "yes" : "can't read fog.txt"); } }
    w3d_init(rs, tlog, 1);
    const uint8_t *d = copy_of(strtoul(argv[2], 0, 16), sizeof desc); if (!d) { printf("no SceneDesc there\n"); return 1; }
    memcpy(desc, d, sizeof desc);
    uint32_t ns = *(uint32_t *)(desc + 0xa4); const uint8_t *sl = ns <= 256 ? copy_of(*(uint32_t *)(desc + 0xa0), ns * 4) : NULL;
    if (sl) { memcpy(sky, sl, ns * 4); *(void **)(desc + 0xa0) = sky; } else *(uint32_t *)(desc + 0xa4) = 0;
    /* every texture the game had bound (+0x10, the old renderer's Tex: id, width, height, alpha 0/1). The engine keeps the
       pixels (+0xc) of a few only; the others become plain grey, or grey and violet squares where the violet ones are holes if the real one has holes */
    unsigned nt = 0, ng = 0; ok_ptr_flush();
    for (int i = 0; i < g_nr; i++) if (g_r[i].placed) for (uint32_t k = 0; k + 0x14 <= g_r[i].n; k += 4) {
        uint8_t *s = g_r[i].p + k; uint32_t td = *(uint32_t *)(s + 0xc), ta = *(uint32_t *)(s + 0x10);
        if ((td && !here(td, 0xe0)) || !here(ta, 24)) continue;
        const Tex *t = (const Tex *)(uintptr_t)ta;
        if (t->w < 1 || t->w > 1024 || t->h < 1 || t->h > 1024 || (t->w & (t->w - 1)) || (t->h & (t->h - 1)) || (t->alpha | t->cut) & ~1 || !t->id || t->id > 20000 || (t->kid && t->kid > 20000)) continue;
        int tw = t->w, th = t->h, holes = t->cut;
        *(void **)(s + 0x10) = NULL;
        if (td && *(const int *)((uint8_t *)(uintptr_t)td + 0xc8) == tw && *(const int *)((uint8_t *)(uintptr_t)td + 0xcc) == th) { w3d_bind_texture(s, 0); if (*(void **)(s + 0x10)) { nt++; continue; } }
        Tex *g = calloc(1, sizeof *g); g->w = tw; g->h = th; static uint8_t grey[4] = { 96, 96, 96, 255 };
        glGenTextures(1, &g->id); glBindTexture(GL_TEXTURE_2D, g->id); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
        if (holes) {
            static uint8_t sq[8 * 8 * 4]; for (int q = 0; q < 64; q++) { int o = (q ^ q >> 3) & 1; uint8_t c[4] = { o ? 150 : 110, o ? 150 : 40, o ? 150 : 220, o ? 255 : 0 }; memcpy(sq + q * 4, c, 4); }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, sq); g->alpha = g->cut = 1; g->solid = 0.5f;
        }
        *(Tex **)(s + 0x10) = g; ng++;
    }
    printf("%u textures, %u grey ones\n", nt, ng);
    {   /* canvases (type 10) are drawn by the game's own code: not here */
        const uint8_t *lev = *(const uint8_t *const *)(*(const uint8_t *const *)(desc + 0x34)), *b = *(const uint8_t *const *)(lev + 8), *nd = *(const uint8_t *const *)(b + 0x10);
        for (uint32_t i = 0; i < *(const uint32_t *)(b + 0x14); i++) {
            const uint8_t *head = *(const uint8_t *const *)(nd + i * 0x34 + 0x28); if (!head) continue;
            for (const uint8_t *cur = *(const uint8_t *const *)head; cur && cur != head; cur = *(const uint8_t *const *)cur) { uint8_t *o = *(uint8_t *const *)(cur + 8); if (o && o[118] == 10) o[40] &= (uint8_t)~1; }
        }
    }
    if (argc > 9) {
        for (int k = 0; k < 3; k++) *(float *)(desc + 0xc4 + 4 * k) = (float)atof(argv[6 + k]);
        float y = (float)atof(argv[9]) * 0.00872665f, *q = (float *)(desc + 0xd0); q[0] = q[2] = 0; q[1] = sinf(y); q[3] = cosf(y);
    }
    int ok = 0;
    for (int fr = 0; fr < 3; fr++) { glViewport(0, 0, W, H); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); ok = w3d_render_scene(desc, *(int *)(desc + 0xb0), *(int *)(desc + 0xb4), W, H); }
    printf("drawn: %d, GL error %x\n", ok, glGetError());
    int row = (W * 3 + 3) & ~3; uint8_t *px = malloc(row * H); glReadPixels(0, 0, W, H, 0x80E0 /* BGR */, GL_UNSIGNED_BYTE, px);
    BITMAPFILEHEADER bf = { 0x4d42, 54 + row * H, 0, 0, 54 }; BITMAPINFOHEADER bi = { 40, W, H, 1, 24, 0, row * H, 0, 0, 0, 0 };
    f = fopen(argv[3], "wb"); fwrite(&bf, 1, 14, f); fwrite(&bi, 1, 40, f); fwrite(px, 1, row * H, f); fclose(f);
    return 0;
}
