/* 3D resolution (offscreen.c) with the renderer's own code, in a real OpenGL window.
     i686-w64-mingw32-gcc -O1 -I../.. -o offscreen_test.exe offscreen_test.c ../../{blit16,fakedd,world3d,perfmon,ui,thumb}.c -lopengl32 -lgdi32 -luser32 -lwinmm
   then run under Wine (or Windows) with a display. */
#include <windows.h>
#include <GL/gl.h>
#include <stdlib.h>
/* what present() is about to show, caught just before it is */
static unsigned char *g_shown; static int g_shw, g_shh;
static BOOL shown(HDC dc)
{
    if (g_shw) { free(g_shown); g_shown = malloc(g_shw * g_shh * 3); glPixelStorei(GL_PACK_ALIGNMENT, 1);
                 glReadBuffer(GL_BACK); glReadPixels(0, 0, g_shw, g_shh, GL_RGB, GL_UNSIGNED_BYTE, g_shown); }
    BOOL r = SwapBuffers(dc);
    /* what the window holds after a swap is anyone's guess: make sure it never shows */
    glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glClearColor(1, 0, 1, 1); glClear(GL_COLOR_BUFFER_BIT);
    return r;
}
#define SwapBuffers shown
#include "../../ren_main.c"
#undef SwapBuffers
#define g_log os_g_log
#include "../../offscreen.c"
#undef g_log
static int fails;
static void check(const char *w, int ok) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) fails++; }
static void tlog(const char *f, ...) { va_list a; va_start(a, f); printf("  log: "); vprintf(f, a); printf("\n"); va_end(a); }
#define WW 320
#define WH 240
static uint8_t *grab(int w, int h) { uint8_t *p = malloc(w * h * 3); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, p); return p; }
static void flat(float x0, float y0, float x1, float y1, float r, float g, float b)
{
    glDisable(GL_TEXTURE_2D); glColor3f(r, g, b);
    glBegin(GL_QUADS); glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1); glEnd();
}
/* fine lines, a disc and noise, one texel detail */
static void busy(int w, int h)
{
    uint8_t *p = malloc(w * h * 4); unsigned s = 1;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        s = s * 1103515245u + 12345u; uint8_t *q = p + (y * w + x) * 4; int v = (x * 7 + y * 3) % 5 < 2 ? 255 : 0;
        q[0] = v; q[1] = x & 1 ? 255 : 0; q[2] = s >> 24; q[3] = 255;
    }
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    flat_state(w, h); quad(1, 1); glDeleteTextures(1, &t); free(p);
}
static int px(const uint8_t *p, int x, int y, int r, int g, int b) { const uint8_t *q = p + (y * WW + x) * 3; int ok = abs(q[0] - r) < 4 && abs(q[1] - g) < 4 && abs(q[2] - b) < 4; if (!ok) printf("  at %d %d: %d %d %d\n", x, y, q[0], q[1], q[2]); return ok; }
static int t_aa, t_dither;
static void newframe(const char *spec, int filter)
{
    os_init(spec, filter, t_aa, t_dither, tlog); os_new_frame();
    glViewport(0, 0, WW, WH); glClearColor(g_late_clear, 0, g_late_clear, 1); glClear(GL_COLOR_BUFFER_BIT);
    if (g_late_clear) os_black_due();
}
/* a slanted edge: how many different greys along it */
static int greys(const uint8_t *p) { int seen[256] = { 0 }, n = 0; for (int i = 0; i < WW * WH; i++) seen[p[i * 3]] = 1; for (int i = 1; i < 255; i++) n += seen[i]; return n; }
static void slant(int w, int h) { flat_state(w, h); glDisable(GL_TEXTURE_2D); glColor3f(1, 1, 1); glBegin(GL_TRIANGLES); glVertex2f(-.9f, -.9f); glVertex2f(.9f, -.7f); glVertex2f(-.2f, .9f); glEnd(); }
static PFN_RbStoreMs real_ms; static int ms_limit;
static void APIENTRY few(GLenum t, GLsizei n, GLenum f, GLsizei w, GLsizei h) { real_ms(t, n > ms_limit ? 9999 : n, f, w, h); }
static GLenum APIENTRY refuse(GLenum t) { (void)t; GLint w; glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w); return w > 700 ? 0x8CDD : 0x8CD5; }
static GLenum APIENTRY refuse_fine(GLenum t) { (void)t; GLint f; glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &f); return f == 0x8059 ? 0x8CDD : 0x8CD5; }

int main(int argc, char **argv)
{
    g_late_clear = argc > 1;       /* any argument: [Display] LateClear=1 */
    printf("late clear %d\n", g_late_clear);
    setvbuf(stdout, NULL, _IONBF, 0);
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "ot"; RegisterClassA(&wc);
    g_hwnd = CreateWindowA("ot", "ot", WS_POPUP | WS_VISIBLE, 0, 0, WW, WH, NULL, NULL, NULL, NULL);
    if (!gl_setup(g_hwnd)) return 1;
    int w, h;
    res3d_size("100", 3840, 2161, &w, &h); check("100% is exactly the window", w == 3840 && h == 2161);
    res3d_size("480p", 1920, 1080, &w, &h); check("480 lines on 16:9: 853 x 480", w == 853 && h == 480);
    res3d_size("480p", 1080, 1920, &w, &h); check("480 lines on a monitor on its side: 640 across", w == 640);
    res3d_size("junk", 800, 600, &w, &h); check("nonsense = 100%", w == 800 && h == 600);
    static const char *up[] = { "125", "150", "175", "200", "300", "400" };
    for (int i = 0; i < 6; i++) {
        newframe(up[i], 1);
        os_begin(WW, WH, 0, &w, &h); busy(w, h);
        uint8_t *big = grab(w, h); os_end(WW, WH); glReadBuffer(GL_BACK); uint8_t *got = grab(WW, WH);
        double rx = (double)w / WW, ry = (double)h / WH; int worst = 0;
        for (int y = 0; y < WH; y++) for (int x = 0; x < WW; x++) for (int c = 0; c < 3; c++) {
            double s = 0, x0 = x * rx, x1 = x0 + rx, y0 = y * ry, y1 = y0 + ry;
            for (int v = (int)y0; v < h && v < y1; v++) for (int u = (int)x0; u < w && u < x1; u++)
                s += big[(v * w + u) * 3 + c] * (fmin(x1, u + 1) - fmax(x0, u)) * (fmin(y1, v + 1) - fmax(y0, v));
            int d = abs((int)(s / (rx * ry) + 0.5) - got[(y * WW + x) * 3 + c]); if (d > worst) worst = d;
        }
        char b[90]; snprintf(b, sizeof b, "%s%%: %dx%d, every pixel the exact average (worst difference %d of 255)", up[i], w, h, worst);
        check(b, worst <= 2 && glGetError() == 0);
        free(big); free(got);
    }
    /* enlarging */
    newframe("25", 2); os_begin(WW, WH, 0, &w, &h); busy(w, h); uint8_t *sm = grab(w, h); os_end(WW, WH); uint8_t *g = grab(WW, WH);
    int bad = 0; for (int y = 0; y < WH; y++) for (int x = 0; x < WW; x++) for (int c = 0; c < 3; c++) if (abs(g[(y * WW + x) * 3 + c] - sm[(y / 4 * w + x / 4) * 3 + c]) > 2) bad++;
    printf("  %dx%d\n", w, h); check("crisp pixels: clean 4 x 4 blocks", bad == 0); free(sm); free(g);
    newframe("50", 1); os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, -1, 1, 1, 0, 0, 1); flat(-1, -1, 0, 1, 1, 0, 0); os_end(WW, WH); g = grab(WW, WH);
    check("smooth: right picture, right way round", px(g, 20, 20, 255, 0, 0) && px(g, 300, 20, 0, 0, 255)); free(g);
    newframe("50", 1); os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, -1, 1, 0, 0, 1, 0); os_end(WW, WH); g = grab(WW, WH);
    check("not upside down", px(g, 20, 20, 0, 255, 0) && px(g, 20, 220, 0, 0, 0)); free(g);
    /* a level, then a panel's view over it; then the other order */
    newframe("50", 1); os_begin(WW, WH, 0, &w, &h); check("level at half size", w == WW / 2); flat_state(w, h); flat(-1, -1, 1, 1, 0, 0, 1);
    os_begin(WW, WH, 1, &w, &h); check("panel at full size", w == WW && h == WH); flat_state(w, h); flat(-1, -1, -0.5f, 1, 1, 1, 0); os_end(WW, WH); g = grab(WW, WH);
    check("panel over the level", px(g, 20, 100, 255, 255, 0) && px(g, 200, 100, 0, 0, 255)); free(g);
    newframe("50", 1); os_begin(WW, WH, 1, &w, &h); flat_state(w, h); flat(-1, -1, -0.5f, 1, 1, 1, 0);
    os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(0, -1, 1, 1, 0, 0, 1); os_end(WW, WH); g = grab(WW, WH);
    check("a level after a panel keeps the panel", px(g, 20, 100, 255, 255, 0) && px(g, 200, 100, 0, 0, 255)); free(g);
    newframe("200", 1); os_begin(WW, WH, 0, &w, &h); os_begin(WW, WH, 1, &w, &h); check("200%: a panel shares the larger picture", w == WW * 2); os_end(WW, WH);
    { GLint sb = 0; newframe("150", 1); os_begin(WW, WH, 0, &w, &h); glGetIntegerv(GL_STENCIL_BITS, &sb); check("the picture has a stencil (mirrors)", sb >= 8); os_end(WW, WH); }
    newframe("100", 1); os_begin(WW, WH, 0, &w, &h); GLint fb = 1; glGetIntegerv(0x8CA6, &fb); check("100% draws straight into the window", w == WW && fb == 0);
    { int a; os_last(&w, &h, &a); check("size reported", w == WW && h == WH && !a); }
    fb_status = refuse; newframe("400", 1); os_begin(WW, WH, 0, &w, &h); printf("  %dx%d\n", w, h); check("refused sizes: steps down", w <= 700 && w > WW); os_end(WW, WH);
    fb_status = (PFN_Status)(void *)wglGetProcAddress("glCheckFramebufferStatus");
    os_gl_lost(); newframe("200", 1); os_begin(WW, WH, 0, &w, &h); check("works again after a restart", w == WW * 2); os_end(WW, WH);
    /* Whole frames through present(): a 3D view, with a HUD bar over it at the top left. Test 99 drew the
       3D picture a second time, upside down, in place of the 2D layer. */
    /* antialiasing */
    {
        int got[3];
        for (int i = 0; i < 3; i++) {
            static const char *z[] = { "100", "150", "50" };
            t_aa = 0; os_gl_lost(); newframe(z[i], 1); os_begin(WW, WH, 0, &w, &h); check("no antialiasing asked: none", os_samples() == 0); slant(w, h); os_end(WW, WH); uint8_t *a = grab(WW, WH);
            t_aa = 4; newframe(z[i], 1); os_begin(WW, WH, 0, &w, &h); got[i] = os_samples(); slant(w, h); os_end(WW, WH); uint8_t *b2 = grab(WW, WH);
            printf("  %s%%: %d samples, greys along the edge %d -> %d\n", z[i], got[i], greys(a), greys(b2));
            check("antialiasing smooths the edge", got[i] >= 4 && greys(b2) > greys(a) && glGetError() == 0 && os_samples() == 0);
            int off = 0; for (int k = 0; k < WW * WH * 3; k++) if ((a[k] < 8 && b2[k] > 247) || (a[k] > 247 && b2[k] < 8)) off++;
            check("and changes nothing else", off == 0); free(a); free(b2);
        }
        /* at the window's own size the picture comes through exactly */
        t_aa = 0; newframe("100", 1); os_begin(WW, WH, 0, &w, &h); busy(WW, WH); uint8_t *a = grab(WW, WH);
        t_aa = 2; newframe("100", 1); os_begin(WW, WH, 0, &w, &h); busy(w, h); os_end(WW, WH); uint8_t *b2 = grab(WW, WH);
        int worst = 0; for (int k = 0; k < WW * WH * 3; k++) if (abs(a[k] - b2[k]) > worst) worst = abs(a[k] - b2[k]);
        printf("  worst %d\n", worst); check("100% with antialiasing: textures exactly as without", worst <= 1); free(a); free(b2);
        real_ms = rb_store_ms; rb_store_ms = few;
        ms_limit = 2; t_aa = 8; newframe("200", 1); os_begin(WW, WH, 0, &w, &h); check("too many samples refused: fewer, same size", w == WW * 2 && os_samples() > 0); os_end(WW, WH);
        ms_limit = 0; newframe("200", 1); os_begin(WW, WH, 0, &w, &h); check("all refused: same size without", w == WW * 2 && !os_samples()); os_end(WW, WH);
        newframe("100", 1); os_begin(WW, WH, 0, &w, &h); check("all refused at 100%: straight into the window", w == WW && !os_samples() && g_pic[0].direct);
        rb_store_ms = real_ms; os_gl_lost();
        t_aa = 2; newframe("50", 1); os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, -1, 1, 1, 0, 0, 1);
        os_begin(WW, WH, 1, &w, &h); int panel = w == WW && h == WH && os_samples() > 0; flat_state(w, h); flat(-1, -1, -0.5f, 1, 1, 1, 0); os_end(WW, WH); g = grab(WW, WH);
        check("the panel is antialiased, at the window's size", panel);
        check("panel over an antialiased low level", px(g, 20, 100, 255, 255, 0) && px(g, 200, 100, 0, 0, 255)); free(g);
    }
    {   /* the engine's clear: the colour is its third argument, or none = black */
        static uint16_t scr[64 * 48]; uint16_t *was = g_screen; int gw = g_w, gh = g_h; float c[3] = { 211 / 256.0f, 219 / 256.0f, 0 };
        g_screen = scr; g_w = 64; g_h = 48; w3d_clear_due = 0; r_Clear(NULL, 3, c);
        check("clear colour kept", w3d_clear_due && fabsf(w3d_clear_rgb[0] * 255 - 210) < .01f && fabsf(w3d_clear_rgb[1] * 255 - 218) < .01f && w3d_clear_rgb[2] == 0);
        r_Clear(NULL, 2, c); r_Clear(NULL, 1, NULL); check("no colour given: black", w3d_clear_rgb[0] == 0 && w3d_clear_rgb[1] == 0);
        g_screen = was; g_w = gw; g_h = gh;
    }
    /* dithering: a slope of 6 steps of brightness across the window, as dark fog, then colours 8 bits can hold
       (exact with a card that rounds to 10 bits; Mesa's software drawing cuts off below 1/4 brightness) */
    for (int i = 0; i < 4; i++) for (int aa = 0; aa <= 2; aa += 2) {
        static const char *z[] = { "100", "150", "50", "50" }; double worst[2] = { 0 }; char b[110]; int moved = 0, far_off = 0;
        for (t_dither = 0; t_dither < 2; t_dither++) {
            t_aa = aa; newframe(z[i], i == 3 ? 2 : 1); os_begin(WW, WH, 0, &w, &h); flat_state(w, h); glDisable(GL_TEXTURE_2D);
            glBegin(GL_QUADS); glColor3f(18 / 255.0f, 18 / 255.0f, 18 / 255.0f); glVertex2f(-1, -1); glVertex2f(-1, 1); glColor3f(24 / 255.0f, 24 / 255.0f, 24 / 255.0f); glVertex2f(1, 1); glVertex2f(1, -1); glEnd();
            os_end(WW, WH); g = grab(WW, WH);
            for (int x = 8; x + 24 < WW; x += 8) for (int c = 0; c < 3; c++) {       /* mean of 16 x 240 pixels against the true slope */
                double m = 0; for (int y = 0; y < WH; y++) for (int u = 0; u < 16; u++) m += g[(y * WW + x + u) * 3 + c];
                m = fabs(m / (16 * WH) - (18 + 6.0 * (x + 8) / WW)); if (m > worst[t_dither]) worst[t_dither] = m;
            }
            free(g);
        }
        t_dither = 1;
        for (int v = 0; v < 256; v += 5) {
            newframe(z[i], i == 3 ? 2 : 1); os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, -1, 1, 1, v / 255.0f, (255 - v) / 255.0f, v / 255.0f); os_end(WW, WH); g = grab(WW, WH);
            for (int k = 0; k < WW * WH; k++) moved += g[k * 3] != v || g[k * 3 + 1] != 255 - v || g[k * 3 + 2] != v, far_off += abs(g[k * 3] - v) > 1 || abs(g[k * 3 + 1] - 255 + v) > 1;
            free(g);
        }
        snprintf(b, sizeof b, "dithering at %s%% AA %d: slope off by %.2f of a step at most (%.2f without)", z[i], aa, worst[1], worst[0]); check(b, worst[1] < 0.22 && worst[0] > 0.3);
        snprintf(b, sizeof b, "and plain colours unchanged (%.1f%% of pixels one step off)", moved * 100.0 / (52.0 * WW * WH)); check(b, moved < 0.025 * 52 * WW * WH && !far_off && glGetError() == 0);
    }
    fb_status = refuse_fine; os_gl_lost(); t_aa = 0; newframe("100", 1); os_begin(WW, WH, 0, &w, &h);
    fb_status = refuse_fine; g_pic[0].forw = 0; os_new_frame(); os_begin(WW, WH, 0, &w, &h); check("10-bit refused at 100% without AA: straight into the window", g_pic[0].direct);
    t_aa = 2; newframe("100", 1); os_begin(WW, WH, 0, &w, &h); check("10-bit refused with AA: 8 bits, still antialiased", !g_pic[0].fine && os_samples() > 0); os_end(WW, WH);
    fb_status = (PFN_Status)(void *)wglGetProcAddress("glCheckFramebufferStatus"); os_gl_lost(); t_dither = 1;
    static const char *all[] = { "100", "50", "150", "200", "400" };
    g_shw = WW; g_shh = WH; g_w = WW; g_h = WH; g_screen = calloc(WW * WH, 2);
    for (t_aa = 0; t_aa <= 4; t_aa += 2) for (int f = 0; f < 3; f++) for (int i = 0; i < 5; i++) for (int n = 0; n < 3; n++) {
        g_ui_filter = f; if (!n) newframe(all[i], 1);
        for (int k = 0; k < WW * WH; k++) g_screen[k] = KEY565;
        for (int y = 10; y < 40; y++) for (int x = 10; x < 90; x++) g_screen[y * WW + x] = n == 2 ? 0x07E0 : 0xFFFF;
        os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, 0, 1, 1, 0, 0, 1); flat(-1, -1, 1, 0, 1, 0, 0);
        present();
        char b[90]; snprintf(b, sizeof b, "whole frame at %s%% AA %d, 2D filter %d, frame %d: view upright, HUD on top", all[i], t_aa, f, n + 1);
        check(b, px(g_shown, 200, 220, 0, 0, 255) && px(g_shown, 200, 20, 255, 0, 0) && px(g_shown, 50, WH - 1 - 25, n == 2 ? 0 : 255, 255, n == 2 ? 0 : 255));
    }
    /* character select: a view in part of the screen, with the page's own picture behind and around it */
    for (t_aa = 0; t_aa <= 4; t_aa += 2) for (int i = 0; i < 5; i++) for (int n = 0; n < 2; n++) {
        newframe(all[i], 1);
        for (int y = 0; y < WH; y++) for (int x = 0; x < WW; x++) g_screen[y * WW + x] = y < WH / 2 ? 0xF800 : 0x001F;
        os_begin(WW, WH, 1, &w, &h); draw_2d_under(80, 60, 240, 180, w, h);
        fill16(g_screen, WW * 2, WW, WH, 80, 60, 240, 180, KEY565);
        flat_state(w, h); flat(-0.1f, -0.3f, 0.1f, -0.1f, 0, 1, 0);
        present();
        char b[90]; snprintf(b, sizeof b, "view on a menu page at %s%% AA %d, frame %d", all[i], t_aa, n + 1);
        check(b, px(g_shown, 100, 160, 255, 0, 0) && px(g_shown, 100, 80, 0, 0, 255) && px(g_shown, 160, 96, 0, 255, 0) &&
                 px(g_shown, 20, 220, 255, 0, 0) && px(g_shown, 300, 20, 0, 0, 255));
    }
    /* character select: brings its own background, so it follows a low 3D resolution. Its edges must not darken. */
    {
        t_aa = 2; newframe("50", 1); g_ui_filter = 1;
        for (int k = 0; k < WW * WH; k++) g_screen[k] = 0xFFFF;
        os_begin(WW, WH, 0, &w, &h); check("character select at half size, antialiased", w == WW / 2 && os_samples() > 0);
        draw_2d_under(0, 0, WW, WH, w, h); fill16(g_screen, WW * 2, WW, WH, 80, 60, 240, 180, KEY565);
        glViewport(40, 30, 80, 60); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST);
        flat(-1, -1, 1, 1, 1, 1, 1); present();
        int dark = 0; for (int k = 0; k < WW * WH * 3; k++) dark += g_shown[k] < 250;
        printf("  %d dark\n", dark); check("no dark rim where the view meets the page", dark == 0);
    }
    /* frames with no 3D view, and a view straight into the window over part of it: black where nothing is drawn */
    for (int m = 0; m < 3; m++) {
        t_aa = 0; t_dither = 0; newframe("100", 1); g_ui_filter = 1;
        for (int n = 0; n < 3; n++) {
            fill16(g_screen, WW * 2, WW, WH, 0, 0, WW, WH, KEY565);
            if (m) fill16(g_screen, WW * 2, WW, WH, 0, 0, 80, 60, 0xFFFF);
            if (m == 2) { os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(0, -1, 1, 1, 0, 1, 0); }
            present();
            char b[90]; snprintf(b, sizeof b, "%s, frame %d", m == 0 ? "nothing drawn: black" : m == 1 ? "2D only: black round it" : "view straight into the window: black round it", n + 1);
            check(b, px(g_shown, 100, 20, 0, 0, 0) && px(g_shown, 300, 20, 0, m == 2 ? 255 : 0, 0) && px(g_shown, 20, 220, m ? 255 : 0, m ? 255 : 0, m ? 255 : 0));
        }
        uint8_t *after = grab(WW, WH);
        check(g_late_clear ? "after the swap the old frame stays" : "after the swap: black", px(after, 100, 20, 255 * g_late_clear, 0, 255 * g_late_clear)); free(after);
    }
    g_shw = 0;
    g_pm_on = 1; for (int i = 0; i < 8; i++) { pm_gpu_begin(); busy(WW, WH); pm_gpu_end(); SwapBuffers(g_hdc); } pm_gpu_begin(); pm_gpu_end();
    pm_3d_size(640, 480, 2); pm_draw(now_ms(), WW, WH, WW); check("frame monitor draws", glGetError() == 0);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
