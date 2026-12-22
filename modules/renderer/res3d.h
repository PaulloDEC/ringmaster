/* [Display] Resolution3D: the size the 3D view is drawn at. "150" = percent of the screen; "480p" = that many
   lines. Shared with the launcher, which shows the sizes. No Windows or OpenGL here. */
#ifndef RINGMASTER_RES3D_H
#define RINGMASTER_RES3D_H
#include <stdlib.h>

/* ww x wh: the window. 100% (also for anything unreadable) gives exactly that. */
static inline void res3d_size(const char *spec, int ww, int wh, int *w, int *h)
{
    char *e = NULL;
    double v = spec ? strtod(spec, &e) : 0, s = 1.0;
    if (spec && e != spec && v > 0) {
        if (*e == 'p' || *e == 'P') {
            /* lines of the picture itself: on a monitor on its side that is 4:3 across the width */
            double pic = ww >= wh ? wh : ww * 0.75;
            if (v < 120) v = 120;
            s = v / pic;
        } else s = v / 100.0;
    }
    if (s < 0.05) s = 0.05;
    if (s > 4.0) s = 4.0;
    *w = (int)(ww * s + 0.5); *h = (int)(wh * s + 0.5);
    if (*w < 16) *w = 16;
    if (*h < 16) *h = 16;
}
#endif
