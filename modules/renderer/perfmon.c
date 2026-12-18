/* Ringmaster renderer: on-screen frame-health monitor.
 *
 * Every frame present() reports how long the frame took overall (time between successive
 * SwapBuffers returns) and how that splits up:
 *   3D    - Ringmaster's 3D work inside RenderScene
 *   2D    - converting / uploading the game's 2D layer and compositing (includes this monitor)
 *   wait  - inside SwapBuffers: waiting for the display (vsync) and the graphics card
 *   game  - everything else: the game's own work and its frame limiter (MaxFPS)
 * The panel shows frame rate, average / worst frame time, the 1% low, hitches (frames much
 * slower than the typical one) and a graph of recent frame times. Toggle with a key (F10 by
 * default). It is drawn after the F12 screenshot is taken, so it never appears in those.
 *
 * Font: our own 5x7 pixel font (below), drawn into a small texture when the text changes.
 */
#include <windows.h>
#include <GL/gl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "perfmon.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#define RING 8192                      /* frames kept (over 40 s at 200 fps) */
typedef struct { double t, dt, t3d, t2d, tw; } Rec;
static Rec g_ring[RING];
static unsigned g_head, g_count;       /* g_head = next slot */
static double g_last_end;
int g_pm_on = 0;                       /* [Display] FrameMonitor */
int g_pm_key = VK_F10;                 /* [Display] FrameMonitorKey (virtual-key code) */

/* ---- statistics (also used for the log line) ---- */
static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}
static double g_sort[RING];

/* frames within the last `span` ms (newest first through *out, up to max) */
static unsigned recent(double now, double span, const Rec **out, unsigned max)
{
    unsigned n = 0;
    for (unsigned i = 0; i < g_count && n < max; i++) {
        const Rec *r = &g_ring[(g_head + RING - 1 - i) % RING];
        if (now - r->t > span) break;
        out[n++] = r;
    }
    return n;
}

void pm_stats(double now, double span, PmStats *s)
{
    static const Rec *rs[RING];
    memset(s, 0, sizeof *s);
    unsigned n = recent(now, span, rs, RING);
    if (n < 2) return;
    double sum = 0, s3 = 0, s2 = 0, sw = 0;
    for (unsigned i = 0; i < n; i++) {
        g_sort[i] = rs[i]->dt; sum += rs[i]->dt;
        s3 += rs[i]->t3d; s2 += rs[i]->t2d; sw += rs[i]->tw;
        if (rs[i]->dt > s->worst) s->worst = rs[i]->dt;
    }
    qsort(g_sort, n, sizeof g_sort[0], cmp_d);
    s->frames = n;
    s->avg = sum / n;
    s->fps = 1000.0 / s->avg;
    s->median = g_sort[n / 2];
    s->p99 = g_sort[n - 1 - n / 100];            /* frame time the slowest 1% exceed */
    s->low1 = s->p99 > 0 ? 1000.0 / s->p99 : 0;
    s->t3d = s3 / n; s->t2d = s2 / n; s->wait = sw / n;
    s->game = s->avg - s->t3d - s->t2d - s->wait;
    if (s->game < 0) s->game = 0;
    s->busy = s->avg - s->wait;
    /* jitter: average change from one frame to the next */
    double j = 0;
    for (unsigned i = 1; i < n; i++) j += fabs(rs[i]->dt - rs[i - 1]->dt);
    s->jitter = j / (n - 1);
}

/* hitch: a frame over twice the typical (median) one and at least 4 ms over it */
unsigned pm_hitches(double now, double span, double median)
{
    static const Rec *rs[RING];
    unsigned n = recent(now, span, rs, RING), h = 0;
    for (unsigned i = 0; i < n; i++)
        if (rs[i]->dt > median * 2.0 && rs[i]->dt > median + 4.0) h++;
    return h;
}

void pm_frame(double end, double t3d, double t2d, double tw)
{
    if (g_last_end > 0) {
        double dt = end - g_last_end;
        if (dt < 1000.0) {                       /* skip pauses (loading, alt-tab) */
            Rec *r = &g_ring[g_head];
            r->t = end; r->dt = dt; r->t3d = t3d; r->t2d = t2d; r->tw = tw;
            g_head = (g_head + 1) % RING;
            if (g_count < RING) g_count++;
        }
    }
    g_last_end = end;
}

/* ---- font: 5x7, rows top to bottom, '#' = on ---- */
static const char FONT_CH[] = " 0123456789.%():/-ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char *const FONT[][7] = {
    { ".....", ".....", ".....", ".....", ".....", ".....", "....." },   /* space */
    { ".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###." },   /* 0 */
    { "..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###." },   /* 1 */
    { ".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####" },   /* 2 */
    { "#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###." },   /* 3 */
    { "...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#." },   /* 4 */
    { "#####", "#....", "####.", "....#", "....#", "#...#", ".###." },   /* 5 */
    { "..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###." },   /* 6 */
    { "#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..." },   /* 7 */
    { ".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###." },   /* 8 */
    { ".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.." },   /* 9 */
    { ".....", ".....", ".....", ".....", ".....", ".##..", ".##.." },   /* . */
    { "##...", "##..#", "...#.", "..#..", ".#...", "#..##", "...##" },   /* % */
    { "...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#." },   /* ( */
    { ".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..." },   /* ) */
    { ".....", ".##..", ".##..", ".....", ".##..", ".##..", "....." },   /* : */
    { ".....", "....#", "...#.", "..#..", ".#...", "#....", "....." },   /* / */
    { ".....", ".....", ".....", "#####", ".....", ".....", "....." },   /* - */
    { ".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" },   /* A */
    { "####.", "#...#", "#...#", "####.", "#...#", "#...#", "####." },   /* B */
    { ".###.", "#...#", "#....", "#....", "#....", "#...#", ".###." },   /* C */
    { "###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.." },   /* D */
    { "#####", "#....", "#....", "####.", "#....", "#....", "#####" },   /* E */
    { "#####", "#....", "#....", "####.", "#....", "#....", "#...." },   /* F */
    { ".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".####" },   /* G */
    { "#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" },   /* H */
    { ".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###." },   /* I */
    { "..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.." },   /* J */
    { "#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#" },   /* K */
    { "#....", "#....", "#....", "#....", "#....", "#....", "#####" },   /* L */
    { "#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#" },   /* M */
    { "#...#", "#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#" },   /* N */
    { ".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." },   /* O */
    { "####.", "#...#", "#...#", "####.", "#....", "#....", "#...." },   /* P */
    { ".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#" },   /* Q */
    { "####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#" },   /* R */
    { ".####", "#....", "#....", ".###.", "....#", "....#", "####." },   /* S */
    { "#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.." },   /* T */
    { "#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." },   /* U */
    { "#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.." },   /* V */
    { "#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#." },   /* W */
    { "#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#" },   /* X */
    { "#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.." },   /* Y */
    { "#####", "....#", "...#.", "..#..", ".#...", "#....", "#####" },   /* Z */
};

#define LINES 6
#define COLS 30
#define CW 6                  /* glyph cell, pixels (5 + 1 gap) */
#define CH 9                  /* line height */
#define TW (COLS * CW + 4)
#define TH (LINES * CH + 3)
static uint32_t g_pix[TW * TH];
static GLuint g_tex;
static uint32_t g_line_col[LINES];

static void put_text(int line, const char *s, uint32_t col)
{
    int x0 = 2, y0 = 2 + line * CH;
    for (int i = 0; s[i] && i < COLS; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        const char *f = strchr(FONT_CH, c);
        if (!f || !c) continue;
        int gi = (int)(f - FONT_CH);
        for (int y = 0; y < 7; y++)
            for (int x = 0; x < 5; x++)
                if (FONT[gi][y][x] == '#') {
                    int px = x0 + i * CW + x, py = y0 + y;
                    g_pix[py * TW + px] = col;
                    /* 1-pixel shadow for legibility */
                    if (py + 1 < TH && px + 1 < TW && !g_pix[(py + 1) * TW + px + 1]) g_pix[(py + 1) * TW + px + 1] = 0xFF000000u;
                }
    }
}

#define WHITE  0xFFFFFFFFu
#define GREEN  0xFF60FF60u    /* ABGR */
#define YELLOW 0xFF40E0FFu
#define RED    0xFF5050FFu

static void build_text(double now)
{
    PmStats s, l;
    pm_stats(now, 2000.0, &s);
    pm_stats(now, 10000.0, &l);
    unsigned hit = l.frames ? pm_hitches(now, 10000.0, l.median) : 0;
    char b[LINES][64];
    snprintf(b[0], 64, "FPS %5.1f   1%% LOW %5.1f", s.fps, s.low1);
    snprintf(b[1], 64, "FRAME %5.2f MS  WORST %5.1f", s.avg, s.worst);
    snprintf(b[2], 64, "JITTER %4.2f MS  HITCHES %u", s.jitter, hit);
    snprintf(b[3], 64, "BUSY %5.2f MS  (MAX %4.0f FPS)", s.busy, s.busy > 0.05 ? 1000.0 / s.busy : 0.0);
    snprintf(b[4], 64, "GAME %4.1f  3D %4.1f  2D %4.1f", s.game, s.t3d, s.t2d);
    snprintf(b[5], 64, "WAIT %4.1f MS (DISPLAY/GPU)", s.wait);
    memset(g_pix, 0, sizeof g_pix);
    /* colour cues: worst frame vs typical, hitches */
    g_line_col[0] = WHITE;
    g_line_col[1] = s.worst > s.median * 2.0 && s.worst > s.median + 4.0 ? YELLOW : WHITE;
    g_line_col[2] = hit ? (hit > 5 ? RED : YELLOW) : GREEN;
    g_line_col[3] = g_line_col[4] = g_line_col[5] = WHITE;
    for (int i = 0; i < LINES; i++) put_text(i, b[i], g_line_col[i]);
    if (!g_tex) {
        glGenTextures(1, &g_tex);
        glBindTexture(GL_TEXTURE_2D, g_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, g_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_pix);
}

/* Draws the panel in the window's top-right corner. game_x0 / game_x1: the game picture's
   horizontal extent in the window, used to keep clear of the score box when there's no
   black bar wide enough to hold the panel. */
void pm_draw(double now, int ww, int wh, int game_x1)
{
    if (GetAsyncKeyState(g_pm_key) & 1) g_pm_on = !g_pm_on;
    if (!g_pm_on || ww <= 0 || wh <= 0) return;
    static double last_text;
    if (!g_tex || now - last_text > 250.0) { last_text = now; build_text(now); }

    int sc = wh >= 2000 ? 4 : wh >= 1300 ? 3 : wh >= 900 ? 2 : 1;
    const int GW = 240;                               /* graph: frames shown */
    int pw = TW * sc, th = TH * sc, gh = 30 * sc;
    int ph = th + gh + 4 * sc;
    int x = ww - pw - 8 * sc, y = 8 * sc;             /* top-left corner, from the top */
    if (ww - game_x1 < pw + 16 * sc) y = (int)(wh * 0.06);   /* below the score box */

    glViewport(0, 0, ww, wh);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, ww, wh, 0, -1, 1);                     /* pixels, y down */
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_ALPHA_TEST); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    /* backing */
    glDisable(GL_TEXTURE_2D);
    glColor4f(0, 0, 0, 0.55f);
    glBegin(GL_QUADS);
    glVertex2i(x - 3 * sc, y - 3 * sc); glVertex2i(x + pw + 3 * sc, y - 3 * sc);
    glVertex2i(x + pw + 3 * sc, y + ph + 3 * sc); glVertex2i(x - 3 * sc, y + ph + 3 * sc);
    glEnd();

    /* text */
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_tex);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2i(x, y);
    glTexCoord2f(1, 0); glVertex2i(x + pw, y);
    glTexCoord2f(1, 1); glVertex2i(x + pw, y + th);
    glTexCoord2f(0, 1); glVertex2i(x, y + th);
    glEnd();
    glDisable(GL_TEXTURE_2D);

    /* graph: recent frame times, 0..50 ms; guide lines at the typical frame and 2x it */
    PmStats s; pm_stats(now, 2000.0, &s);
    int gy0 = y + th + 4 * sc, gy1 = gy0 + gh;
    const double top = 50.0;
    glColor4f(1, 1, 1, 0.12f);
    glBegin(GL_QUADS);
    glVertex2i(x, gy0); glVertex2i(x + pw, gy0); glVertex2i(x + pw, gy1); glVertex2i(x, gy1);
    glEnd();
    float bw = (float)pw / GW;
    glBegin(GL_QUADS);
    unsigned n = g_count < (unsigned)GW ? g_count : (unsigned)GW;
    for (unsigned i = 0; i < n; i++) {
        const Rec *r = &g_ring[(g_head + RING - 1 - i) % RING];
        double v = r->dt > top ? top : r->dt;
        float h = (float)(v / top * gh);
        if (r->dt > s.median * 2.0 && r->dt > s.median + 4.0) glColor4f(1, 0.3f, 0.3f, 1);
        else if (r->dt > s.median * 1.5) glColor4f(1, 0.85f, 0.25f, 1);
        else glColor4f(0.4f, 1, 0.4f, 0.9f);
        float bx = x + pw - (i + 1) * bw;
        glVertex2f(bx, gy1 - h); glVertex2f(bx + bw, gy1 - h);
        glVertex2f(bx + bw, (float)gy1); glVertex2f(bx, (float)gy1);
    }
    glEnd();
    if (s.median > 0) {
        float y1 = gy1 - (float)((s.median > top ? top : s.median) / top * gh);
        float y2 = gy1 - (float)((s.median * 2 > top ? top : s.median * 2) / top * gh);
        glColor4f(1, 1, 1, 0.5f);
        glBegin(GL_LINES);
        glVertex2f((float)x, y1); glVertex2f((float)(x + pw), y1);
        glColor4f(1, 0.4f, 0.4f, 0.5f);
        glVertex2f((float)x, y2); glVertex2f((float)(x + pw), y2);
        glEnd();
    }

    glDisable(GL_BLEND);
    glColor4f(1, 1, 1, 1);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}
