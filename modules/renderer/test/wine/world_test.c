/* Draws a small made-up level through world3d.c in a real OpenGL window and checks pixels:
   surfaces whose texture coordinates or texture change after the mesh was made (Pan, Rotate,
   Warble; sprite surfaces), darkening lights, particle systems, one-sided surfaces, mirrors. No game files needed.
     i686-w64-mingw32-gcc -O1 -Wall -I../.. -Wl,--image-base,0x70000000 -o world_test.exe world_test.c ../../ui.c -lopengl32 -lgdi32 -luser32
   then run under Wine (or Windows) with a display; any argument = without vertex buffers. */
#include "../../world3d.c"
#include <stdio.h>
#include <stdarg.h>

static void tlog(const char *f, ...) { va_list a; va_start(a, f); printf("  log: "); vprintf(f, a); printf("\n"); va_end(a); }
static int fails;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) fails++; }

static uint8_t rs[0x400], world[0x200], bsp[0x100], desc[0x200];
static uint8_t poly[4][0x48 + 24 * 4], surf[4][0x60], shared[4][0x40], lmap[2 + 4 * 4 * 2];
static float pts[4][4][3];
static uint8_t *polys[4];

static void mktex(int i, const uint8_t l[3], const uint8_t r[3])       /* left half l, right half r */
{
    static uint8_t px[64 * 64 * 4];
    for (int k = 0; k < 64 * 64; k++) { memcpy(px + k * 4, (k & 63) < 32 ? l : r, 3); px[k * 4 + 3] = 255; }
    Tex *t = calloc(1, sizeof *t); t->w = t->h = 64;
    glGenTextures(1, &t->id); glBindTexture(GL_TEXTURE_2D, t->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    *(Tex **)(shared[i] + 0x10) = t;
}
/* a 40 x 40 square at (x, y, 100), facing the camera at the origin */
static void mkpoly(int i, float x, float y, int tex)
{
    static const float c[4][2] = { { -20, 20 }, { 20, 20 }, { 20, -20 }, { -20, -20 } };
    for (int k = 0; k < 4; k++) {
        pts[i][k][0] = x + c[k][0]; pts[i][k][1] = y + c[k][1]; pts[i][k][2] = 100;
        uint8_t *v = poly[i] + 0x48 + 24 * k;
        *(float **)v = pts[i][k];
        ((float *)(v + 4))[0] = (c[k][0] + 20) * 0.8f; ((float *)(v + 4))[1] = (20 - c[k][1]) * 0.8f;   /* 0..32: the left half */
        v[20] = v[21] = v[22] = 255;
    }
    memcpy(poly[i] + 0x24, pts[i][0], 12);
    *(uint8_t **)(poly[i] + 0x14) = surf[i];
    *(uint8_t **)(poly[i] + 0x38) = lmap;
    *(uint16_t *)(poly[i] + 0x44) = 4;
    *(uint8_t **)(surf[i] + 0x44) = shared[tex];
    ((float *)(surf[i] + 0x24))[0] = 1; ((float *)(surf[i] + 0x30))[1] = -1;
    *(uint16_t *)(surf[i] + 0x58) = 0x7fff;
    polys[i] = poly[i];
}
static uint8_t px[3];
/* "aa": everything into an antialiased picture; reads go through its average */
static GLuint g_ms, g_res;
static void (APIENTRY *t_bind)(GLenum, GLuint); static void (APIENTRY *t_blit)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
static void average(void) { if (g_ms) { glDisable(GL_SCISSOR_TEST); t_bind(0x8CA8, g_ms); t_bind(0x8CA9, g_res); t_blit(0, 0, 512, 512, 0, 0, 512, 512, GL_COLOR_BUFFER_BIT, GL_NEAREST); t_bind(0x8CA8, g_res); } }
static void averaged(void) { if (g_ms) t_bind(0x8D40, g_ms); }
static void at(float x, float y) { float s = 256.0f / 100.0f; average(); glReadPixels((int)(256 + x * s), (int)(256 + y * s), 1, 1, GL_RGB, GL_UNSIGNED_BYTE, px); averaged(); }
static int is(int r, int g, int b) { int ok = abs(px[0] - r) < 6 && abs(px[1] - g) < 6 && abs(px[2] - b) < 6; if (!ok) printf("  got %d %d %d\n", px[0], px[1], px[2]); return ok; }
/* the engine's console variables, as far as fog goes */
static float t_fog[3];
static void *__cdecl t_getvar(const char *n)
{
    static const struct { const char *n; float v; } k[] = { { "FogNearZ", 0 }, { "FogR", 0 }, { "FogG", 200 }, { "FogB", 0 }, { "SkyFogNearZ", 0 }, { "SkyFogFarZ", 200 } };
    if (!strcmp(n, "FogEnable")) return &t_fog[0];
    if (!strcmp(n, "SkyFog")) return &t_fog[1];
    if (!strcmp(n, "FogFarZ")) return &t_fog[2];
    for (int i = 0; i < 6; i++) if (!strcmp(n, k[i].n)) return (void *)&k[i].v;
    return NULL;
}
static float __cdecl t_value(void *v) { return *(float *)v; }
static void frame(void)
{
    unsigned a = 0, b = 0;
    g_frame_stamp++;
    glViewport(0, 0, 512, 512); glClearColor(0, 0, 0, 0); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set_camera(desc, 1.0f);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glColor4f(1, 1, 1, 1);
    draw_bsp(world, bsp, &a, &b);
}

/* world_test.exe snap <snapshot> <level BSP> <mirror BSP> <x y z> ...: asks the renderer what a mirror in
   a game snapshot (tools/snapshot.py) shows from each position, looking at the mirror */
static int snap(int argc, char **argv)
{
    FILE *f = fopen(argv[2], "rb"); uint32_t h[4]; char mg[8]; unsigned bad = 0, n = 0;
    if (!f || fread(mg, 1, 8, f) != 8) return 1;
    while (fread(h, 1, 16, f) == 16 && h[1]) {
        /* reserve the 64 KB blocks the region touches, commit its pages */
        for (uint32_t a = h[0] & ~0xffffu; a < h[0] + h[1]; a += 0x10000) VirtualAlloc((void *)(uintptr_t)a, 0x10000, MEM_RESERVE, PAGE_READWRITE);
        int ok = 1;
        for (uint32_t a = h[0]; a < h[0] + h[1]; a += 0x1000) if (!VirtualAlloc((void *)(uintptr_t)a, 0x1000, MEM_COMMIT, PAGE_READWRITE)) ok = 0;
        n++;
        if (ok) { if (fread((void *)(uintptr_t)h[0], 1, h[1], f) != h[1]) return 1; }
        else { bad++; fseek(f, h[1], SEEK_CUR); }
    }
    printf("%u regions, %u not placed\n", n, bad);
    ok_ptr_flush();
    const uint8_t *lev = (const uint8_t *)(uintptr_t)strtoul(argv[3], 0, 16), *mb = (const uint8_t *)(uintptr_t)strtoul(argv[4], 0, 16);
    const MirrorCache *c = mirror_scan(mb);
    if (!c || !c->n) { printf("no mirror there\n"); return 1; }
    Mirror m = { 0 }; m.poly = (*(uint8_t *const *const *)(mb + 0x4c))[c->idx[0]];
    float mid[3] = { 0 }; unsigned nv = *(const uint16_t *)(m.poly + 0x44); int sky = 0, tot = 0;
    for (unsigned k = 0; k < nv; k++) for (int j = 0; j < 3; j++) mid[j] += (*(const float *const *)(m.poly + 0x48 + 24 * k))[j] / nv;
    *(float *)(desc + 0xb8) = 1.5707963f; *(float *)(desc + 0xbc) = 1.287f; *(float *)(desc + 0xc0) = 5000;
    for (int i = 5; i + 2 < argc; i += 3) {
        float e[3] = { atof(argv[i]), atof(argv[i + 1]), atof(argv[i + 2]) }, d[3];
        for (int j = 0; j < 3; j++) d[j] = mid[j] - e[j];
        float yaw = atan2f(d[0], d[2]) / 2, pit = -atan2f(d[1], sqrtf(d[0] * d[0] + d[2] * d[2])) / 2;
        memcpy(desc + 0xc4, e, 12);
        float *q = (float *)(desc + 0xd0);
        q[0] = cosf(yaw) * sinf(pit); q[1] = sinf(yaw) * cosf(pit); q[2] = -sinf(yaw) * sinf(pit); q[3] = cosf(yaw) * cosf(pit);
        set_camera(desc, 4.0f / 3.0f);
        int r = mirror_shows_sky(&m, lev);
        float mv[16], w[64][3], G[4] = { 9, 9, -9, -9 }; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
        for (unsigned k = 0; k < nv; k++) memcpy(w[k], *(const float *const *)(m.poly + 0x48 + 24 * k), 12);
        int seen = screen_rect((const float (*)[3])w, nv, mv, G);
        printf("  from %.0f %.0f %.0f: %s, %d sky surfaces in reach%s\n", e[0], e[1], e[2], r ? "sky" : "reflection", g_vsky.n, seen ? "" : " (mirror not in view)");
        sky += r; tot++;
    }
    printf("sky from %d of %d positions\n", sky, tot);
    return 0;
}

static uint8_t *whole(void) { uint8_t *p = malloc(512 * 512 * 3); average(); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, 512, 512, GL_RGB, GL_UNSIGNED_BYTE, p); averaged(); return p; }
static void aa_tests(void)
{
    static uint8_t im[64 * 64 * 4];
    Tex *t = *(Tex **)(shared[2] + 0x10); memset(surf, 0, sizeof surf); glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
    /* lightmaps: a dark one next to white ones on the page; no light pixel may show along its surface's edges,
       seen at a shallow angle */
    memset(im, 255, sizeof im); glBindTexture(GL_TEXTURE_2D, t->id); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, im);
    static uint8_t dark[2 + 3 * 3 * 2]; dark[0] = dark[1] = 3;      /* 40 / 20 + 1 texels, all black */
    *(uint32_t *)(bsp + 0x50) = 3; int worst = 0;
    for (int turn = 0; turn < 40; turn++) {
        memset(surf, 0, sizeof surf);
        for (int i = 0; i < 3; i++) mkpoly(i, 0, 0, 2);
        for (int k = 0; k < 4; k++) pts[0][k][2] = pts[2][k][2] = -500;         /* the white neighbours: behind the camera */
        float a = 1.5f + turn * 0.0015f, cs = cosf(a), sn = sinf(a);
        for (int k = 0; k < 4; k++) { float x = pts[1][k][0], y = pts[1][k][1]; pts[1][k][0] = x + y * 0.13f; pts[1][k][1] = -8 + y * cs; pts[1][k][2] = 100 + y * sn * 3; }
        float *ax = (float *)(surf[1] + 0x24), *ay = (float *)(surf[1] + 0x30);
        ax[0] = 1; ax[1] = 0; ax[2] = -0.13f / (3 * sn); ay[0] = 0; ay[1] = 0; ay[2] = -1 / (3 * sn);
        memcpy(poly[1] + 0x24, pts[1][0], 12); *(uint8_t **)(poly[1] + 0x38) = dark;
        lm_free(); ok_ptr_flush(); frame(); uint8_t *p = whole();
        for (int k = 0; k < 512 * 512; k++) if (p[k * 3] > worst) worst = p[k * 3];
        free(p);
    }
    printf("  brightest pixel of a black surface between white ones: %d\n", worst);
    check("no neighbouring light along the edges", worst == 0);
}

static void *__cdecl t_get(void *shared, void *out) { (void)out; return *(void **)((uint8_t *)shared + 0xc); }
static uint8_t *__cdecl t_pal(void *p) { return p; }
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "wt"; RegisterClassA(&wc);
    HWND w = CreateWindowA("wt", "wt", WS_POPUP | WS_VISIBLE, 0, 0, 512, 512, NULL, NULL, NULL, NULL);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = { sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, 0, 32 };
    pf.cDepthBits = 24; pf.cStencilBits = 8;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    wglMakeCurrent(dc, wglCreateContext(dc));
    w3d_init(rs, tlog, 0);
    if (argc > 5 && !strcmp(argv[1], "snap")) return snap(argc, argv);
    if (argc > 1 && (!strcmp(argv[1], "fbo") || !strcmp(argv[1], "aa"))) {      /* everything into an off-screen picture, as with [Display] Resolution3D */
#define F(r, n, a) r (APIENTRY *n) a = (void *)wglGetProcAddress(#n)
        F(void, glGenFramebuffers, (GLsizei, GLuint *)); F(void, glBindFramebuffer, (GLenum, GLuint)); F(void, glGenRenderbuffers, (GLsizei, GLuint *));
        F(void, glBindRenderbuffer, (GLenum, GLuint)); F(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei));
        F(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)); F(GLenum, glCheckFramebufferStatus, (GLenum));
        GLuint fb, rb[2]; glGenFramebuffers(1, &fb); glGenRenderbuffers(2, rb); glBindFramebuffer(0x8D40, fb);
        glBindRenderbuffer(0x8D41, rb[0]); glRenderbufferStorage(0x8D41, GL_RGBA8, 512, 512); glFramebufferRenderbuffer(0x8D40, 0x8CE0, 0x8D41, rb[0]);
        glBindRenderbuffer(0x8D41, rb[1]); glRenderbufferStorage(0x8D41, 0x88F0, 512, 512); glFramebufferRenderbuffer(0x8D40, 0x821A, 0x8D41, rb[1]);
        printf("(off-screen picture, status %x)\n", glCheckFramebufferStatus(0x8D40));
        if (argv[1][0] == 'a') {
            F(void, glRenderbufferStorageMultisample, (GLenum, GLsizei, GLenum, GLsizei, GLsizei)); t_blit = (void *)wglGetProcAddress("glBlitFramebuffer"); t_bind = glBindFramebuffer;
            g_res = fb; glGenFramebuffers(1, &g_ms); glGenRenderbuffers(2, rb); glBindFramebuffer(0x8D40, g_ms);
            glBindRenderbuffer(0x8D41, rb[0]); glRenderbufferStorageMultisample(0x8D41, 4, GL_RGBA8, 512, 512); glFramebufferRenderbuffer(0x8D40, 0x8CE0, 0x8D41, rb[0]);
            glBindRenderbuffer(0x8D41, rb[1]); glRenderbufferStorageMultisample(0x8D41, 4, 0x88F0, 512, 512); glFramebufferRenderbuffer(0x8D40, 0x821A, 0x8D41, rb[1]);
            glGetIntegerv(0x80A9, &g_aa_samples); printf("(antialiased, status %x, %d samples)\n", glCheckFramebufferStatus(0x8D40), g_aa_samples);
        }
    } else if (argc > 1) { glGenBuffers_ = NULL; printf("(no vertex buffers)\n"); }
    const uint8_t R[3] = { 200, 0, 0 }, G[3] = { 0, 200, 0 }, B[3] = { 0, 0, 200 }, W[3] = { 200, 200, 200 };
    mktex(0, R, G); mktex(1, B, B); mktex(2, W, W); mktex(3, W, W);
    lmap[0] = lmap[1] = 4; for (int i = 0; i < 16; i++) ((uint16_t *)(lmap + 2))[i] = 0xffff;
    mkpoly(0, -50, 50, 0); mkpoly(1, 0, 50, 0); mkpoly(2, 50, 50, 0); mkpoly(3, -50, -30, 2);
    *(float *)(world + 4) = 20; *(uint8_t **)(world + 8) = bsp;
    *(uint8_t ***)(bsp + 0x4c) = polys; *(uint32_t *)(bsp + 0x50) = 4;
    *(float *)(desc + 0xb8) = *(float *)(desc + 0xbc) = 1.5707963f; *(float *)(desc + 0xc0) = 5000; *(float *)(desc + 0xdc) = 1;
    for (int k = 0; k < 3; k++) *(float *)(desc + 0x50 + 4 * k) = 1;
    g_cur_desc = desc;

    frame(); at(-50, 50); check("fixed surface", is(200, 0, 0)); at(0, 50); check("panning surface before it moves", is(200, 0, 0));
    for (int f = 0; f < 6; f++) {      /* slide surface 1 half a texture, swap surface 2's picture */
        for (int k = 0; k < 4; k++) ((float *)(poly[1] + 0x48 + 24 * k + 4))[0] += 32.0f / 6;
        *(uint8_t **)(surf[2] + 0x44) = shared[1];
        frame();
    }
    at(-50, 50); check("fixed surface stays", is(200, 0, 0));
    at(0, 50); check("panning surface moved half its texture", is(0, 200, 0));
    at(50, 50); check("sprite surface shows its next picture", is(0, 0, 200));
    for (int k = 0; k < 4; k++) ((float *)(poly[1] + 0x48 + 24 * k + 4))[0] += 32.0f;
    *(uint8_t **)(surf[2] + 0x44) = shared[0];
    frame(); at(0, 50); check("panning surface moves every frame", is(200, 0, 0));
    at(50, 50); check("sprite surface goes back", is(200, 0, 0));

    /* a black light 10 in front of surface 3 (radius 40), and a mixed one */
    memset(g_dl, 0, sizeof g_dl); g_ndl = 1;
    g_dl[0].p[0] = -50; g_dl[0].p[1] = -30; g_dl[0].p[2] = 90; g_dl[0].r = 40;
    for (int k = 0; k < 3; k++) g_dl[0].c[k] = -1;
    check("a darkening light is drawn", dlights_world(bsp) > 0);
    at(-50, -30); printf("  middle %d %d %d (200 x (1 - 0.7 x 0.75) = 95)\n", px[0], px[1], px[2]);
    check("darker in the middle", px[0] > 80 && px[0] < 115 && px[0] == px[2]);
    at(-68, -48); check("falls off to the corner (164)", abs(px[0] - 164) < 6);
    g_dl[0].c[0] = 0.2f; g_dl[0].c[1] = 0; g_dl[0].c[2] = -0.5f;
    frame(); dlights_world(bsp); at(-50, -30); check("mixed light: red up, green same, blue down", px[0] > 210 && abs(px[1] - 200) < 4 && px[2] < 160);
    g_ndl = 0; frame();
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glDisable(GL_BLEND);

    /* particle system: two squares, 3 half size x 2 */
    static uint8_t ob[0x200], pa[2][0x30];
    ob[56] = ob[57] = ob[58] = ob[59] = 255; ob[118] = 6; *(uint32_t *)(ob + 40) = 1;
    float *op = (float *)(ob + 64); op[0] = 40; op[1] = -30; op[2] = 80; *(float *)(ob + 76 + 12) = 1;
    for (int k = 0; k < 3; k++) ((float *)(ob + 92))[k] = 1;
    *(void **)(ob + 0x174) = shared[3]; *(float *)(ob + 0x1d8) = 3; *(int *)(ob + 0x1b4) = 2;
    *(uint8_t **)(ob + 0x158) = pa[0]; *(uint8_t **)(pa[0] + 0x18) = pa[1]; *(uint8_t **)(pa[1] + 0x18) = ob + 0x140;
    ((float *)(pa[0] + 0x0c))[0] = 255; ((float *)(pa[1] + 0x0c))[2] = 255;
    ((float *)(pa[1] + 0x1c))[1] = -20;
    g_psys[0] = ob; g_npsys = 1;
    check("two particles drawn", draw_particle_systems() == 2);
    float q = 100.0f / 80;
    at(40 * q, -30 * q); check("first particle, its own colour x texture", is(200, 0, 0));
    at(40 * q, -50 * q); check("second particle", is(0, 0, 200));
    at((40 + 5) * q, -30 * q); check("half side is 6", is(200, 0, 0));
    at((40 + 7) * q, -30 * q); check("and no more", is(0, 0, 0));

    /* one-sided surfaces: turn surface 0 round (swap two corners) */
    for (int f = 0; f < 2; f++) { frame(); }
    lm_free(); g_lm.world = NULL;
    uint8_t t24[24]; memcpy(t24, poly[0] + 0x48 + 24, 24); memcpy(poly[0] + 0x48 + 24, poly[0] + 0x48 + 72, 24); memcpy(poly[0] + 0x48 + 72, t24, 24);
    frame(); at(-50, 50); check("a surface seen from behind is not drawn", is(0, 0, 0)); at(50, 50); check("one seen from the front is", is(200, 0, 0));

    /* a mirror (surface 1, moved to the middle) and, behind the camera, a blue wall facing it (surface 2);
       surface 3 is a sky surface round the mirror. No sky pieces: the sky itself is not under test. */
    mkpoly(0, 500, 500, 2); mkpoly(1, 0, 0, 3); mkpoly(2, 0, 0, 1); mkpoly(3, 0, 0, 2);
    *(uint16_t *)(surf[1] + 0x58) = 0x7ffe; *(uint16_t *)(surf[1] + 0x5a) = 0;
    static const float bk[4][3] = { { 60, 60, -50 }, { -60, 60, -50 }, { -60, -60, -50 }, { 60, -60, -50 } };
    static const float sk[4][3] = { { -60, 60, 150 }, { 60, 60, 150 }, { 60, -60, 150 }, { -60, -60, 150 } };
    memcpy(pts[2], bk, sizeof bk); memcpy(pts[3], sk, sizeof sk);
    *(uint32_t *)(surf[3] + 0x4c) = 0x10;
    static float pln[4] = { 0, 0, -1, -150 }; *(float **)(surf[3] + 0x48) = pln;
    g_cur_desc = desc; g_mirrors_on = 1;
    for (int sky = 0; sky < 3; sky++) {
        if (sky == 2) for (int k = 0; k < 4; k++) pts[3][k][0] = sk[k][0] + 60;       /* half over the mirror */
        lm_free(); mirror_forget();
        *(uint32_t *)(surf[3] + 0x4c) = sky ? 0x10 : 0x14;
        frame(); g_nmirrors = 0; mirror_collect(bsp, NULL); check("mirror found", g_nmirrors == 1);
        {   static uint8_t others[1000][0x80]; mirror_forget(); int same = 1;
            for (int q = 0; q < 1000; q++) same &= mirror_scan(others[q])->n == 0;
            g_nmirrors = 0; mirror_collect(bsp, NULL); check("and after a thousand other pieces of level", same && g_nmirrors == 1 && mirror_scan(bsp) == mirror_scan(bsp)); }
        draw_mirrors(world, bsp);
        at(0, 0);
        if (sky == 1) check("inside the sky rectangle: not the room", !is(0, 0, 200));
        else check(sky ? "half inside: still the room" : "no sky surface in reach: reflects the wall behind the camera", is(0, 0, 200));
    }
    /* the "rotate" kind: the reflection turns, the glass doesn't */
    pts[2][0][0] = pts[2][3][0] = 5;           /* the wall's edge near the middle */
    *(uint32_t *)(surf[3] + 0x4c) = 0x14; *(uint16_t *)(surf[1] + 0x5a) = 2;
    lm_free(); mirror_forget(); *(float *)(desc + 0x68) = 0.5f;
    frame(); mirror_collect(bsp, NULL); draw_mirrors(world, bsp); at(15, 0); int before = px[2]; at(-15, 0); int left = px[2];
    for (int k = 0; k < 15; k++) { frame(); mirror_collect(bsp, NULL); draw_mirrors(world, bsp); }     /* 8 s: half a turn */
    at(15, 0); int after = px[2]; at(-15, 0);
    printf("  blue right / left: %d / %d, half a turn later %d / %d\n", before, left, after, px[2]);
    check("a rotating mirror has turned half round", before != left && after == left && px[2] == before);
    at(0, 25); check("nothing outside the glass", is(0, 0, 0));
    {   /* the reflected eye: a wall mirror at z = 10, then the same turned a little */
        const float e[3] = { 1, 2, 3 }; float o[3];
        const float R[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 20, 1 };
        mirror_eye(R, e, o); check("reflected eye", fabsf(o[0] - 1) + fabsf(o[1] - 2) + fabsf(o[2] - 17) < 1e-4f);
        const float c = cosf(.3f), q = sinf(.3f), T[16] = { c, q, 0, 0, -q, c, 0, 0, 0, 0, 1, 0, 4, 5, 6, 1 }; float M[16], b[3];
        mat_mul(M, T, R); mirror_eye(M, e, o);
        for (int k = 0; k < 3; k++) b[k] = M[k] * o[0] + M[4 + k] * o[1] + M[8 + k] * o[2] + M[12 + k];
        check("and of a turned mirror", fabsf(b[0] - 1) + fabsf(b[1] - 2) + fabsf(b[2] - 3) < 1e-4f);
        check("the main eye is back after a mirror", !g_in_mirror && !memcmp(g_cam_pos, desc + 0xc4, 12));
    }
    {   /* loading a save in the same level: the level stays at its address */
        g_decal_world = world; g_ndecal = 7; g_decal_next = 7; g_env_frames = 31;
        w3d_level_reset(); check("a save in the same level starts without decals", g_ndecal == 0 && g_decal_next == 0 && g_decal_world != world);
    }
    {   /* see-through world models: a fence (holes, soft edge, solid), glass, a window with lead; a red square behind them,
           drawn afterwards as a sprite would be. Whole pipeline: the fence drawn in its two parts, nearest first */
        static const struct { const char *what; int n[4]; int cutout; } kind[] = {      /* alpha (0-15) of the texture's four quarters */
            { "fence", { 0, 4, 12, 15 }, 1 }, { "glass", { 7, 7, 10, 10 }, 0 }, { "leaded window", { 7, 7, 7, 15 }, 0 }, { "cobweb", { 0, 3, 5, 9 }, 0 } };
        static uint8_t data[0x100], idx[64 * 64], am[64 * 32], pal[1024], sh[0x40];
        for (int i = 0; i < 256; i++) { pal[i * 4 + 1] = 0; pal[i * 4 + 2] = 255; pal[i * 4 + 3] = 0; }
        *(uint32_t *)(data + 0x14) = 2; *(int *)(data + 0xc8) = *(int *)(data + 0xcc) = 64; *(void **)(data + 0xd4) = idx; *(void **)(data + 0xd8) = am; *(void **)(data + 0xb8) = pal;
        *(void **)(sh + 0xc) = data;
        *(void **)(rs + 0x04) = (void *)t_get; *(void **)(rs + 0x08) = NULL; *(void **)(rs + 0x10) = (void *)t_pal;
        const uint8_t *keep = *(uint8_t **)(surf[0] + 0x44);
        int tf = g_tex_filter; g_tex_filter = 0; g_mirrors_on = 0;
        for (int k = 0; k < 4; k++) {
            for (int i = 0; i < 64 * 64; i++) { int v = kind[k].n[(i & 63) / 16]; am[i >> 1] = (uint8_t)((i & 1) ? (am[i >> 1] & 15) | v << 4 : (am[i >> 1] & 0xf0) | v); }
            w3d_bind_texture(sh, 1);
            Tex *t = *(Tex **)(sh + 0x10);
            char b[96]; snprintf(b, sizeof b, "%s: %s", kind[k].what, kind[k].cutout ? "a cut-out" : "not a cut-out"); check(b, (t->solid == 0.5f) == kind[k].cutout);
            mkpoly(0, 0, 0, 0); *(uint8_t **)(surf[0] + 0x44) = sh; *(uint32_t *)(surf[0] + 0x4c) = 8;
            uint8_t *v = poly[0] + 0x48; for (int c = 0; c < 4; c++) ((float *)(v + 24 * c + 4))[0] *= 2;                   /* the whole texture across the square */
            *(uint32_t *)(bsp + 0x50) = 1; lm_free();
            int got[2][4][3];
            for (int two = 0; two < 2; two++) {          /* 0: the fence alone; 1: with the red square behind it, afterwards */
                *(uint32_t *)(bsp + 0x50) = 0; frame(); *(uint32_t *)(bsp + 0x50) = 1;
                glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
                unsigned a = 0, l = 0; static uint8_t obj[0x200];
                g_ndecal = 1; draw_decals(); g_ndecal = 0;          /* a splat just before (test 116) */
                if (!two && !k) check("splats leave the drawing state alone", glIsEnabled(GL_ALPHA_TEST) && !glIsEnabled(GL_BLEND));
                g_wm_phase = 5; draw_see_through(obj, world, bsp, &a, &l); g_wm_phase = 4; draw_see_through(obj, world, bsp, &a, &l); g_wm_phase = 0;
                glDisable(GL_ALPHA_TEST);
                if (two) { glDisable(GL_TEXTURE_2D); glColor4f(1, 0, 0, 1); glBegin(GL_QUADS); glVertex3f(-30, -30, 150); glVertex3f(30, -30, 150); glVertex3f(30, 30, 150); glVertex3f(-30, 30, 150); glEnd(); glColor4f(1, 1, 1, 1); }
                for (int q = 0; q < 4; q++) { at(-15 + 10 * q, 0); for (int c = 0; c < 3; c++) got[two][q][c] = px[c]; }
            }
            int blend = 1, hide = 1, show = 1;
            for (int q = 0; q < 4; q++) {
                int n = kind[k].n[q], solid = kind[k].cutout ? n >= 8 : n == 15;
                if (abs(got[0][q][1] - n * 17) > 8) { blend = 0; printf("  quarter %d alone: %d, want %d\n", q, got[0][q][1], n * 17); }
                if (solid && got[1][q][0]) hide = 0;
                if (!solid && got[1][q][0] < 250) show = 0;
            }
            snprintf(b, sizeof b, "%s: blended by its texture as before", kind[k].what); check(b, blend);
            snprintf(b, sizeof b, "%s: solid parts hide what comes later behind them", kind[k].what); check(b, hide);
            snprintf(b, sizeof b, "%s: holes and glass don't", kind[k].what); check(b, show);
        }
        g_tex_filter = tf; g_mirrors_on = 1; *(const uint8_t **)(surf[0] + 0x44) = keep; *(uint32_t *)(surf[0] + 0x4c) = 0; *(uint32_t *)(bsp + 0x50) = 4;
        mkpoly(0, 0, 0, 0); lm_free();
    }
    /* sprites in the air whose texture has no alpha mask, left half black, right half red, on green: blood loses its black (Celestial's last boss, SPLAT2.DTX); other pictures, added ones and [Display] KeyFlatSprites=0 stay as they were */
    {
        static uint8_t data[0x100], idx[32 * 32], pal[1024], sh[2][0x40], rec[2][0x20], ob[0x200], sd[0x20], raw[0x40]; static void *fr[1];
        static const char *const nm[2] = { "SPRITETEXTURES\\SPLATS\\SPLAT2.DTX", "SPRITETEXTURES\\SIGN.DTX" };
        pal[5] = 200; for (int i = 0; i < 1024; i++) idx[i] = (i & 31) >= 16;
        *(int *)(data + 0xc8) = *(int *)(data + 0xcc) = 32; *(void **)(data + 0xd4) = idx; *(void **)(data + 0xb8) = pal;
        *(void **)(rs + 0x04) = (void *)t_get; *(void **)(rs + 0x08) = NULL; *(void **)(rs + 0x10) = (void *)t_pal;
        *(void **)(ob + 0x140) = sd; *(void **)(sd + 12) = raw; *(void **)(raw + 0x20) = fr; *(uint32_t *)(raw + 0x24) = 1; *(uint32_t *)(ob + 0x154) = 0xffffffffu;
        ob[118] = 3; ob[56] = ob[57] = ob[58] = ob[59] = 255; *(float *)(ob + 64 + 8) = 100; *(float *)(ob + 76 + 12) = 1; for (int i = 0; i < 3; i++) ((float *)(ob + 92))[i] = 1;
        int tf = g_tex_filter; g_tex_filter = 0;
        for (int i = 0; i < 2; i++) { *(void **)(sh[i] + 0xc) = data; *(void **)(sh[i] + 0x2c) = rec[i]; *(const char **)(rec[i] + 0x1c) = nm[i]; }
        for (int i = 0; i < 4; i++) {
            static const char *const what[] = { "blood in the air: no black card", "another picture without a mask: whole, as in the original", "added blood: black adds nothing anyway", "blood with KeyFlatSprites=0: the card, as in the original" };
            fr[0] = sh[i == 1]; *(uint32_t *)(ob + 40) = i == 2 ? 0x211 : 0x203; g_key_flat = i != 3;
            *(uint32_t *)(bsp + 0x50) = 0; frame(); *(uint32_t *)(bsp + 0x50) = 4;
            glDisable(GL_TEXTURE_2D); glColor4f(0, 100 / 255.0f, 0, 1); glBegin(GL_QUADS); glVertex3f(-60, -60, 150); glVertex3f(60, -60, 150); glVertex3f(60, 60, 150); glVertex3f(-60, 60, 150); glEnd(); glColor4f(1, 1, 1, 1);
            g_spr_first = 0; g_sprites[0] = ob; g_nsprites = 1; unsigned n = draw_sprites();
            at(-8, 0); int l = i == 1 || i == 3 ? is(0, 0, 0) : is(0, 100, 0); at(8, 0); int r = i == 2 ? is(200, 100, 0) : is(200, 0, 0);
            check(what[i], n == 1 && l && r);
        }
        g_key_flat = 1; g_tex_filter = tf; frame();
    }
    /* a texture with holes on a surface that isn't a see-through world model: opaque, as in the original */
    {
        static uint8_t im[64 * 64 * 4]; for (int q = 0; q < 4096; q++) { im[q * 4] = 40; im[q * 4 + 1] = 0; im[q * 4 + 2] = 160; im[q * 4 + 3] = 0; }
        Tex *t = *(Tex **)(shared[2] + 0x10); GLuint keep = t->id; glGenTextures(1, &t->id); glBindTexture(GL_TEXTURE_2D, t->id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, im);
        memset(surf[0], 0, sizeof surf[0]); mkpoly(0, 0, 0, 2); *(uint32_t *)(bsp + 0x50) = 1; g_ndl = 0; lm_free();
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
        frame(); at(0, 0); check("holes don't show on a solid surface", is(40, 0, 160)); check("alpha test back on for the models", glIsEnabled(GL_ALPHA_TEST));
        *(uint32_t *)(surf[0] + 0x4c) = 8; lm_free(); frame(); at(0, 0); check("nor by the surface's own flag", is(40, 0, 160));
        *(uint32_t *)(surf[0] + 0x4c) = 0; glDeleteTextures(1, &t->id); t->id = keep; *(uint32_t *)(bsp + 0x50) = 4; lm_free();
    }
    /* the sky's fog, through a whole scene: a white sky square 100 away, sky fog from 0 to 200 */
    {
        static uint8_t ob[0x200], wd[8], ctx[4], sky_bsp[0x100], world2[0x200], bsp2[0x100]; static uint8_t *list[1], *sp[1];
        mkpoly(0, 5000, 5000, 2); mkpoly(1, 0, 0, 2); sp[0] = polys[1];
        *(uint8_t ***)(sky_bsp + 0x4c) = sp; *(uint32_t *)(sky_bsp + 0x50) = 1; *(uint32_t *)(surf[1] + 0x4c) = 0; *(uint16_t *)(surf[1] + 0x58) = 0x7fff;
        *(float *)(world2 + 4) = 20; *(uint8_t **)(world2 + 8) = bsp2; *(uint8_t ***)(bsp2 + 0x4c) = polys; *(uint32_t *)(bsp2 + 0x50) = 1;
        *(uint8_t **)(wd + 4) = sky_bsp; *(uint8_t **)(ob + 320) = wd; ob[118] = 2; *(uint32_t *)(ob + 40) = 1; list[0] = ob;
        *(uint8_t **)ctx = world2; *(uint8_t **)(desc + 0x34) = ctx; *(uint32_t *)desc = 1;
        *(void **)(desc + 0xa0) = list; *(uint32_t *)(desc + 0xa4) = 1; *(uint32_t *)(desc + 0xe4) = 0;
        for (int k = 0; k < 3; k++) { ((float *)(desc + 0x70))[k] = -10; ((float *)(desc + 0x7c))[k] = 10; }
        int r[4] = { 0, 0, 512, 512 }; memcpy(desc + 0xa8, r, sizeof r);
        *(void **)(rs + 0x24) = (void *)t_getvar; *(void **)(rs + 0x28) = (void *)t_value;
        lm_free();
        static const struct { const char *what; float on, sky, far_; int r, g, b; } c[] = {
            { "sky fog: at its own distances", 1, 1, 4000, 100, 200, 100 },
            { "a script turns SkyFog off: the sky keeps its fog, as in the original", 1, 0, 4000, 100, 200, 100 },
            { "no fog in the level: none on the sky", 0, 1, 4000, 200, 200, 200 },
            { "near = far: no fog at all", 1, 1, 0, 200, 200, 200 } };
        for (int i = 0; i < 4; i++) {
            t_fog[0] = c[i].on; t_fog[1] = c[i].sky; t_fog[2] = c[i].far_;
            averaged(); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); w3d_render_scene(desc, 512, 512, 512, 512);
            at(0, 0); check(c[i].what, is(c[i].r, c[i].g, c[i].b));
        }
        /* no sky at all: black, or the colour the game has the screen cleared to; once a frame */
        *(uint32_t *)(desc + 0xa4) = 0; t_fog[0] = 1; t_fog[1] = 1; t_fog[2] = 4000;
#define SCENE averaged(); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); w3d_render_scene(desc, 512, 512, 512, 512); at(0, 0)
        w3d_clear_rgb[0] = w3d_clear_rgb[1] = 100 / 255.0f; w3d_clear_rgb[2] = 200 / 255.0f;
        w3d_clear_due = 1; SCENE; check("no sky: the colour the game clears to (the fog's)", is(100, 100, 200) && !w3d_clear_due);
        SCENE; check("not again for a second view in the frame", is(0, 0, 0));
        g_fog_setting = 0; w3d_clear_due = 1; SCENE; check("no sky and [Display] Fog=0: black", is(0, 0, 0)); g_fog_setting = 1;
        *(uint32_t *)(desc + 0xa4) = 1; w3d_clear_due = 1; t_fog[0] = 0; SCENE; check("a sky covers the clear colour", is(200, 200, 200));
    }
    if (g_ms) aa_tests();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
