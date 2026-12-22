/* Draws a small made-up level through world3d.c in a real OpenGL window and checks pixels:
   surfaces whose texture coordinates or texture change after the mesh was made (Pan, Rotate,
   Warble; sprite surfaces), darkening lights, particle systems. No game files needed.
     i686-w64-mingw32-gcc -O1 -Wall -I../.. -o world_test.exe world_test.c ../../ui.c -lopengl32 -lgdi32 -luser32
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
static void at(float x, float y) { float s = 256.0f / 100.0f; glReadPixels((int)(256 + x * s), (int)(256 + y * s), 1, 1, GL_RGB, GL_UNSIGNED_BYTE, px); }
static int is(int r, int g, int b) { int ok = abs(px[0] - r) < 6 && abs(px[1] - g) < 6 && abs(px[2] - b) < 6; if (!ok) printf("  got %d %d %d\n", px[0], px[1], px[2]); return ok; }
static void frame(void)
{
    unsigned a = 0, b = 0;
    g_frame_stamp++;
    glViewport(0, 0, 512, 512); glClearColor(0, 0, 0, 0); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set_camera(desc, 1.0f);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glColor4f(1, 1, 1, 1);
    draw_bsp(world, bsp, &a, &b);
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "wt"; RegisterClassA(&wc);
    HWND w = CreateWindowA("wt", "wt", WS_POPUP | WS_VISIBLE, 0, 0, 512, 512, NULL, NULL, NULL, NULL);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = { sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, 0, 32 };
    pf.cDepthBits = 24; pf.cStencilBits = 8;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    wglMakeCurrent(dc, wglCreateContext(dc));
    w3d_init(rs, tlog, 0, 0);
    if (argc > 1) { glGenBuffers_ = NULL; printf("(no vertex buffers)\n"); }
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
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
