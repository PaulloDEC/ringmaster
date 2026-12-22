/* Ringmaster renderer: on-screen frame-health monitor (see perfmon.c). */
#ifndef RINGMASTER_PERFMON_H
#define RINGMASTER_PERFMON_H

typedef struct {
    unsigned frames;
    double fps, avg, median, worst, p99, low1, jitter;
    double t3d, t2d, wait, game, busy;     /* ms per frame, averages */
} PmStats;

extern int g_pm_on, g_pm_key, g_pm_trace_key;
extern void (*g_pm_log)(const char *fmt, ...);
void pm_camera(const float *q, const float *p);   /* camera rotation and position of the frame's main 3D view */
void pm_frame(double end, double t3d, double t2d, double tw);   /* once per presented frame */
void pm_gl_lost(void);   /* the GL context is going away */
void pm_stats(double now, double span, PmStats *s);
unsigned pm_hitches(double now, double span, double median);
void pm_3d_size(int w, int h, int aa);      /* the level's 3D size, shown on the panel */
void pm_gpu_begin(void);            /* round each frame's drawing: the graphics card's time for it */
void pm_gpu_end(void);
void pm_draw(double now, int ww, int wh, int game_x1);

#endif
