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
    return SwapBuffers(dc);
}
#define SwapBuffers shown
#include "../../ren_main.c"
#undef SwapBuffers
#define g_log os_g_log
#define g_w os_g_w
#define g_h os_g_h
#define g_tex os_g_tex
#include "../../offscreen.c"
#undef g_log
#undef g_w
#undef g_h
#undef g_tex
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
static void newframe(const char *spec, int filter)
{
    os_init(spec, filter, tlog); os_new_frame();
    glViewport(0, 0, WW, WH); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
}
static GLenum APIENTRY refuse(GLenum t) { (void)t; GLint w; glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w); return w > 700 ? 0x8CDD : 0x8CD5; }

int main(void)
{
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
    os_last(&w, &h); check("size reported", w == WW && h == WH);
    fb_status = refuse; newframe("400", 1); os_begin(WW, WH, 0, &w, &h); printf("  %dx%d\n", w, h); check("refused sizes: steps down", w <= 700 && w > WW); os_end(WW, WH);
    fb_status = (PFN_Status)(void *)wglGetProcAddress("glCheckFramebufferStatus");
    os_gl_lost(); newframe("200", 1); os_begin(WW, WH, 0, &w, &h); check("works again after a restart", w == WW * 2); os_end(WW, WH);
    /* Whole frames through present(): a 3D view, with a HUD bar over it at the top left. Test 99 drew the
       3D picture a second time, upside down, in place of the 2D layer. */
    static const char *all[] = { "100", "50", "150", "200", "400" };
    g_shw = WW; g_shh = WH; g_w = WW; g_h = WH; g_screen = calloc(WW * WH, 2);
    for (int f = 0; f < 3; f++) for (int i = 0; i < 5; i++) for (int n = 0; n < 3; n++) {
        g_ui_filter = f; if (!n) newframe(all[i], 1);
        for (int k = 0; k < WW * WH; k++) g_screen[k] = KEY565;
        for (int y = 10; y < 40; y++) for (int x = 10; x < 90; x++) g_screen[y * WW + x] = n == 2 ? 0x07E0 : 0xFFFF;
        os_begin(WW, WH, 0, &w, &h); flat_state(w, h); flat(-1, 0, 1, 1, 0, 0, 1); flat(-1, -1, 1, 0, 1, 0, 0);
        present();
        char b[90]; snprintf(b, sizeof b, "whole frame at %s%%, 2D filter %d, frame %d: view upright, HUD on top", all[i], f, n + 1);
        check(b, px(g_shown, 200, 220, 0, 0, 255) && px(g_shown, 200, 20, 255, 0, 0) && px(g_shown, 50, WH - 1 - 25, n == 2 ? 0 : 255, 255, n == 2 ? 0 : 255));
    }
    /* character select: a view in part of the screen, with the page's own picture behind and around it */
    for (int i = 0; i < 5; i++) for (int n = 0; n < 2; n++) {
        newframe(all[i], 1);
        for (int y = 0; y < WH; y++) for (int x = 0; x < WW; x++) g_screen[y * WW + x] = y < WH / 2 ? 0xF800 : 0x001F;
        os_begin(WW, WH, 1, &w, &h); draw_2d_under(80, 60, 240, 180, w, h);
        fill16(g_screen, WW * 2, WW, WH, 80, 60, 240, 180, KEY565);
        flat_state(w, h); flat(-0.1f, -0.3f, 0.1f, -0.1f, 0, 1, 0);
        present();
        char b[90]; snprintf(b, sizeof b, "view on a menu page at %s%%, frame %d", all[i], n + 1);
        check(b, px(g_shown, 100, 160, 255, 0, 0) && px(g_shown, 100, 80, 0, 0, 255) && px(g_shown, 160, 96, 0, 255, 0) &&
                 px(g_shown, 20, 220, 255, 0, 0) && px(g_shown, 300, 20, 0, 0, 255));
    }
    g_shw = 0;
    g_pm_on = 1; for (int i = 0; i < 8; i++) { pm_gpu_begin(); busy(WW, WH); pm_gpu_end(); SwapBuffers(g_hdc); } pm_gpu_begin(); pm_gpu_end();
    pm_3d_size(640, 480); pm_draw(now_ms(), WW, WH, WW); check("frame monitor draws", glGetError() == 0);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
