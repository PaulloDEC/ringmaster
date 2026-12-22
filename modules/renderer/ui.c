/* See ui.h. */
#include "ui.h"
#include <math.h>
#include <stdio.h>

void ui_layer_size(int mw, int mh, int size, int *w, int *h)
{
    if (mw <= 0 || mh <= 0) { mw = 4; mh = 3; }
    if (size < 50) size = 50;
    if (size > 150) size = 150;
    double lines = 72000.0 / size, shape = (double)mw / mh, W, H;
    if (shape < 1.0) shape = 4.0 / 3.0;              /* a monitor on its side: a 4:3 picture, bars above and below */
    if (shape >= 4.0 / 3.0) { H = lines; W = H * shape; }
    else {                                           /* narrower than 4:3: as wide as on 4:3, and taller */
        W = lines * 4.0 / 3.0; H = W / shape;
    }
    if (W > 4096) { H *= 4096 / W; W = 4096; }
    *w = (int)(W / 2 + 0.5) * 2; *h = (int)(H / 2 + 0.5) * 2;
    if (*w < UI_MENU_W) *w = UI_MENU_W;
    if (*h < UI_MENU_H) *h = UI_MENU_H;
}

void ui_shape(const char *spec, int *mw, int *mh)
{
    int a = 0, b = 0;
    if (!spec || sscanf(spec, "%d:%d", &a, &b) != 2 || a < 1 || b < 1 || a > 100 || b > 100 || a < b || a > 4 * b) return;
    *mw = a * 100; *mh = b * 100;
}

UiRect ui_fit(double shape, int ww, int wh)
{
    UiRect r = { 0, 0, ww, wh };
    double wa = (double)ww / wh;
    if (fabs(shape / wa - 1.0) < 0.005) return r;
    if (wa > shape) r.w = (int)(wh * shape + 0.5); else r.h = (int)(ww / shape + 0.5);
    r.x = (ww - r.w) / 2; r.y = (wh - r.h) / 2;
    return r;
}

int ui_whole(int mw, int mh, int *w, int *h)
{
    if (mw <= 0 || mh <= 0) return 0;
    UiRect r = ui_fit((double)*w / *h, mw, mh);
    int k = (int)((double)r.h / *h + 0.5);
    if (k < 1 || r.w % k || r.h % k) return 0;
    int W = r.w / k, H = r.h / k;
    if (W < UI_MENU_W || H < UI_MENU_H || W > 4096 || (W & 1) || (H & 1) || fabs((double)H / *h - 1.0) > 0.15) return 0;
    *w = W; *h = H;
    return k;
}

int ui_margin(int w, int h)
{
    int m = (w - (int)(h * 16.0 / 9.0 + 0.5)) / 2;
    return m > 2 ? m : 0;
}

void ui_true_fov(int w, int h, float *x, float *y)
{
    if (w <= 0 || h <= 0 || !(*x > 0.01f && *x < 3.1f)) return;
    float ty = tanf(*x * 0.5f) * 0.75f;              /* as set_camera in world3d.c */
    *y = 2.0f * atanf(ty);
    *x = 2.0f * atanf(ty * w / h);
}
