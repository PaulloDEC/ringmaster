/* Ringmaster renderer: on-screen frame-health monitor (see perfmon.c). */
#ifndef RINGMASTER_PERFMON_H
#define RINGMASTER_PERFMON_H

typedef struct {
    unsigned frames;
    double fps, avg, median, worst, p99, low1, jitter;
    double t3d, t2d, wait, game, busy;     /* ms per frame, averages */
} PmStats;

extern int g_pm_on, g_pm_key;
void pm_frame(double end, double t3d, double t2d, double tw);   /* once per presented frame */
void pm_stats(double now, double span, PmStats *s);
unsigned pm_hitches(double now, double span, double median);
void pm_draw(double now, int ww, int wh, int game_x1);

#endif
