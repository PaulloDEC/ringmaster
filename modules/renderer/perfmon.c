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
typedef struct { double t, dt, t3d, t2d, tw, ang, mov; int view; } Rec;   /* ang: view turn, degrees; mov: camera travel, units */
static Rec g_ring[RING];
static unsigned g_head, g_count;       /* g_head = next slot */
static double g_last_end;
int g_pm_on = 0;                       /* [Display] FrameMonitor */
int g_pm_key = VK_F10;                 /* [Display] FrameMonitorKey (virtual-key code) */
int g_pm_trace_key = VK_SCROLL;        /* [Display] FrameTraceKey: log 600 frames in detail */
void (*g_pm_log)(const char *fmt, ...);
static double g_view_ang, g_view_mov; static int g_view_seen;   /* this frame's camera turn and travel */
static int g_trace_left;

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
            r->ang = g_view_ang; r->mov = g_view_mov; r->view = g_view_seen;
            g_head = (g_head + 1) % RING;
            if (g_count < RING) g_count++;
            if (g_trace_left > 0 && g_pm_log) {
                g_trace_left--;
                g_pm_log("trace: frame %7.2f ms  view turn %7.4f deg  move %7.3f (%s)  3D %5.2f  2D %5.2f  wait %5.2f",
                         dt, g_view_ang, g_view_mov, g_view_seen ? "3D view" : "no 3D view", t3d, t2d, tw);
                if (!g_trace_left) g_pm_log("trace: end");
            }
        }
    }
    g_last_end = end;
    g_view_ang = 0; g_view_mov = 0; g_view_seen = 0;
    if (GetAsyncKeyState(g_pm_trace_key) & 1) {
        g_trace_left = 600;
        if (g_pm_log) g_pm_log("trace: start (600 frames; turn the view with the mouse at a steady speed)");
    }
}

/* Camera orientation of the frame's main 3D view (quaternion x, y, z, w). Records how far the
   view turned since the previous frame, to show how often mouse look actually updates it. */
/* The camera of the frame's main 3D view (draw mode 1 with a level): rotation and position.
   Only the first such view of a frame counts (a second camera in the same frame would make the
   deltas jump back and forth). A jump over 30 degrees or 500 units is a cut, not motion. */
void pm_camera(const float *q, const float *p)
{
    static float pq[4], pp[3]; static int have;
    if (g_view_seen) return;
    g_view_seen = 1;
    float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    float np = sqrtf(pq[0] * pq[0] + pq[1] * pq[1] + pq[2] * pq[2] + pq[3] * pq[3]);
    if (have && n > 0.5f && np > 0.5f) {
        double cs = fabs(q[0] * pq[0] + q[1] * pq[1] + q[2] * pq[2] + q[3] * pq[3]) / (n * np);
        if (cs > 1.0) cs = 1.0;
        double ang = 2.0 * acos(cs) * (180.0 / 3.14159265358979);
        float d[3] = { p[0] - pp[0], p[1] - pp[1], p[2] - pp[2] };
        double mov = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (ang < 30.0 && mov < 500.0) { g_view_ang = ang; g_view_mov = mov; }
    }
    memcpy(pq, q, sizeof pq); memcpy(pp, p, sizeof pp); have = 1;
}

/* Camera motion over the last `span` ms. A frame "updated" the camera if it turned or moved at all.
   Moving = over 1 degree/s turning or 2 units/s travel (slow cutscene pans count). Returns 0 when
   still. rate = camera updates per second; still = % of frames, while moving, where the camera did
   not change (a game that moves its camera at 30/s shows ~75% at 120 fps); uneven_t / uneven_m =
   frame-to-frame variation of turn speed / travel speed, % of the average (-1 = not doing that). */
static int camera_stats(double now, double span, double *rate, double *still, double *uneven_t, double *uneven_m)
{
    static const Rec *rs[RING];
    unsigned n = recent(now, span, rs, RING), seen = 0, changed = 0;
    double ta = 0, tm = 0, t_first = 0, t_last = 0;
    double st = 0, dst = 0, sm = 0, dsm = 0, pst = -1, psm = -1; unsigned nd = 0;
    for (unsigned i = 0; i < n; i++) {
        const Rec *r = rs[i];
        if (!r->view) continue;
        if (!seen) t_last = r->t;
        t_first = r->t - r->dt;
        seen++;
        ta += r->ang; tm += r->mov;
        if (r->ang > 1e-4 || r->mov > 1e-3) changed++;
        double dt = r->dt > 0.1 ? r->dt : 0.1;
        double vt = r->ang / dt, vm = r->mov / dt;
        st += vt; sm += vm;
        if (pst >= 0) { dst += fabs(vt - pst); dsm += fabs(vm - psm); nd++; }
        pst = vt; psm = vm;
    }
    double secs = span / 1000.0;
    int turning = ta >= 1.0 * secs, moving = tm >= 2.0 * secs;
    if (seen < 10 || (!turning && !moving)) return 0;
    *rate = changed * 1000.0 / (t_last - t_first > 1 ? t_last - t_first : 1);
    *still = 100.0 * (seen - changed) / seen;
    *uneven_t = turning && st > 0 && nd ? 100.0 * (dst / nd) / (st / seen) : -1;
    *uneven_m = moving && sm > 0 && nd ? 100.0 * (dsm / nd) / (sm / seen) : -1;
    return 1;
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

#define LINES 10
#define COLS 32
#define CW 6                  /* glyph cell, pixels (5 + 1 gap) */
#define CH 9                  /* line height */
#define TW (COLS * CW + 4)
#define TH (LINES * CH + 3)
static uint32_t g_pix[TW * TH];
static GLuint g_tex;
static void gpu_lost(void);
void pm_gl_lost(void) { g_tex = 0; gpu_lost(); }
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

/* Mouse counters from Ringmaster's input proxy (dinput.dll), if it's the one loaded:
   frames the game read the mouse, frames that got movement, raw mouse reports from Windows. */
typedef void (__cdecl *PFN_MouseCounters)(unsigned long *, unsigned long *, unsigned long *);
static int mouse_rates(double now, double *moving, double *reports)
{
    static PFN_MouseCounters fn; static int looked;
    static double t0; static unsigned long m0, r0;
    static double last_m, last_r; static int have;
    if (!looked) {
        looked = 1;
        HMODULE h = GetModuleHandleA("dinput.dll");
        if (h) fn = (PFN_MouseCounters)(void *)GetProcAddress(h, "RingmasterMouseCounters");
    }
    if (!fn) return 0;
    unsigned long d, m, r;
    fn(&d, &m, &r);
    if (!t0) { t0 = now; m0 = m; r0 = r; return 0; }
    if (now - t0 >= 1000.0) {
        last_m = (m - m0) * 1000.0 / (now - t0);
        last_r = (r - r0) * 1000.0 / (now - t0);
        t0 = now; m0 = m; r0 = r; have = 1;
    }
    *moving = last_m; *reports = last_r;
    return have;
}

/* ---- the graphics card's own time for a frame (GL timer queries), and the 3D view's size */
static int g_3dw, g_3dh, g_3daa;
void pm_3d_size(int w, int h, int aa) { g_3dw = w; g_3dh = h; g_3daa = aa; }
typedef void (APIENTRY *PFN_GenQ)(GLsizei, GLuint *);
typedef void (APIENTRY *PFN_BeginQ)(GLenum, GLuint);
typedef void (APIENTRY *PFN_EndQ)(GLenum);
typedef void (APIENTRY *PFN_GetQi)(GLuint, GLenum, GLuint *);
typedef void (APIENTRY *PFN_GetQ64)(GLuint, GLenum, uint64_t *);
static PFN_GenQ q_gen; static PFN_BeginQ q_begin; static PFN_EndQ q_end; static PFN_GetQi q_geti; static PFN_GetQ64 q_get64;
#define NQ 6
static GLuint g_q[NQ]; static unsigned g_qi, g_qread; static int g_qstate, g_qopen;    /* 0 not looked, 1 ready, -1 none */
static double g_gpu_ms = -1;
void pm_gpu_begin(void)
{
    if (!g_pm_on) { g_gpu_ms = -1; return; }
    if (!g_qstate) {
        q_gen = (PFN_GenQ)(void *)wglGetProcAddress("glGenQueries"); q_begin = (PFN_BeginQ)(void *)wglGetProcAddress("glBeginQuery");
        q_end = (PFN_EndQ)(void *)wglGetProcAddress("glEndQuery"); q_geti = (PFN_GetQi)(void *)wglGetProcAddress("glGetQueryObjectuiv");
        q_get64 = (PFN_GetQ64)(void *)wglGetProcAddress("glGetQueryObjectui64v");
        g_qstate = q_gen && q_begin && q_end && q_geti && q_get64 ? 1 : -1;
        if (g_qstate > 0) q_gen(NQ, g_q);
        g_qi = g_qread = 0;
    }
    if (g_qstate < 0) return;
    while (g_qread < g_qi) {                    /* results arrive a frame or more later */
        GLuint ok = 0; uint64_t ns = 0;
        q_geti(g_q[g_qread % NQ], 0x8867 /* available */, &ok);
        if (!ok) break;
        q_get64(g_q[g_qread % NQ], 0x8866 /* result */, &ns);
        g_qread++;
        double ms = ns / 1e6;
        g_gpu_ms = g_gpu_ms < 0 ? ms : g_gpu_ms * 0.95 + ms * 0.05;
    }
    if (g_qi - g_qread >= NQ) return;
    q_begin(0x88BF /* GL_TIME_ELAPSED */, g_q[g_qi % NQ]); g_qopen = 1;
}
static void gpu_lost(void) { g_qstate = 0; g_qopen = 0; g_gpu_ms = -1; }
void pm_gpu_end(void) { if (g_qopen) { q_end(0x88BF); g_qopen = 0; g_qi++; } }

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
    if (g_gpu_ms >= 0) snprintf(b[5], 64, "WAIT %4.1f  GRAPHICS CARD %4.1f", s.wait, g_gpu_ms);
    else snprintf(b[5], 64, "WAIT %4.1f MS (DISPLAY/GPU)", s.wait);
    if (g_3dw > 0 && g_3daa) snprintf(b[9], 64, "3D SIZE %d X %d  AA %dX", g_3dw, g_3dh, g_3daa);
    else if (g_3dw > 0) snprintf(b[9], 64, "3D SIZE %d X %d  NO AA", g_3dw, g_3dh);
    else snprintf(b[9], 64, "3D SIZE: NO LEVEL YET");
    g_line_col[9] = WHITE;
    double cr_ = 0, cs_ = 0, cut = 0, cum = 0;
    int moving = camera_stats(now, 1000.0, &cr_, &cs_, &cut, &cum);
    if (moving) snprintf(b[6], 64, "CAMERA %3.0f/S  STILL %2.0f%%", cr_, cs_);
    else snprintf(b[6], 64, "CAMERA: STILL");
    double mm = 0, mr = 0;
    int have_mouse = mouse_rates(now, &mm, &mr);
    if (have_mouse) snprintf(b[7], 64, "MOUSE IN %3.0f/S  REPORTS %4.0f/S", mm, mr);
    else snprintf(b[7], 64, "MOUSE: NO RINGMASTER PROXY");
    if (moving) {
        char tu[16], mu[16];
        if (cut >= 0) snprintf(tu, sizeof tu, "%3.0f%%", cut); else snprintf(tu, sizeof tu, "  -");
        if (cum >= 0) snprintf(mu, sizeof mu, "%3.0f%%", cum); else snprintf(mu, sizeof mu, "  -");
        snprintf(b[8], 64, "UNEVEN TURN %s  MOVE %s", tu, mu);
    } else snprintf(b[8], 64, "UNEVEN: CAMERA STILL");
    memset(g_pix, 0, sizeof g_pix);
    /* colour cues: worst frame vs typical, hitches */
    g_line_col[0] = WHITE;
    g_line_col[1] = s.worst > s.median * 2.0 && s.worst > s.median + 4.0 ? YELLOW : WHITE;
    g_line_col[2] = hit ? (hit > 5 ? RED : YELLOW) : GREEN;
    g_line_col[3] = g_line_col[4] = g_line_col[5] = WHITE;
    g_line_col[7] = 0xFFC0C0C0u;
    g_line_col[6] = !moving ? 0xFFA0A0A0u : cs_ > 10 ? RED : cs_ > 2 ? YELLOW : GREEN;
    {
        double w = cut > cum ? cut : cum;
        g_line_col[8] = !moving ? 0xFFA0A0A0u : w > 50 ? RED : w > 25 ? YELLOW : GREEN;
    }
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
