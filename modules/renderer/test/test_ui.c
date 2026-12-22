#include "../ui.h"
#include <stdio.h>
#include <math.h>
static int bad, n;
#define T(c) do { n++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void layer(int mw, int mh, int s, int W, int H)
{
    int w, h; ui_layer_size(mw, mh, s, &w, &h); n++;
    if (w != W || h != H) { bad++; printf("FAIL %dx%d at %d%%: %dx%d, wanted %dx%d\n", mw, mh, s, w, h, W, H); }
}
int main(void)
{
    layer(3440, 1440, 100, 1720, 720);
    layer(3840, 2160, 100, 1280, 720);
    layer(1280, 800, 100, 1152, 720);        /* Steam Deck */
    layer(1600, 1200, 100, 960, 720);
    layer(1280, 1024, 100, 960, 768);
    layer(640, 480, 150, 640, 480);
    layer(3840, 2160, 150, 854, 480);
    layer(5120, 1440, 50, 4096, 1152);
    layer(1080, 1920, 100, 960, 720);
    layer(1920, 1080, 999, 854, 480);
    layer(1920, 1080, 0, 2560, 1440);
    for (int s = 50; s <= 150; s++) {
        static const int m[][2] = { {3440,1440}, {2560,1080}, {3840,2160}, {1366,768}, {1280,800}, {1920,1200}, {5120,1440}, {1280,1024} };
        for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) {
            int w, h; ui_layer_size(m[i][0], m[i][1], s, &w, &h);
            T(w >= 640 && h >= 480 && !(w & 1) && !(h & 1));
            UiRect r = ui_fit((double)w / h, m[i][0], m[i][1]);
            T(r.x == 0 && r.y == 0 && r.w == m[i][0] && r.h == m[i][1]);      /* no bars at any size */
        }
    }
    UiRect r = ui_fit(4.0 / 3.0, 3440, 1440);
    T(r.x == 760 && r.y == 0 && r.w == 1920 && r.h == 1440);
    T(ui_margin(1720, 720) == 220);
    T(ui_margin(1280, 720) == 0 && ui_margin(854, 480) == 0 && ui_margin(960, 720) == 0);
    {   /* picture shapes */
        int a = 3440, b = 1440, w, h; ui_shape("16:9", &a, &b); ui_layer_size(a, b, 100, &w, &h); T(w == 1280 && h == 720);
        r = ui_fit((double)w / h, 3440, 1440); T(r.x == 440 && r.w == 2560 && r.y == 0 && r.h == 1440); T(ui_margin(w, h) == 0);
        a = 1920; b = 1200; ui_shape("16:9", &a, &b); ui_layer_size(a, b, 100, &w, &h); r = ui_fit((double)w / h, 1920, 1200); T(r.y == 60 && r.h == 1080 && r.x == 0);
        a = 3440; b = 1440; ui_shape("4:3", &a, &b); ui_layer_size(a, b, 100, &w, &h); T(w == 960 && h == 720);
        static const char *none[] = { "0", "", "16:0", "9:16", "wide", "0:0", "99:1" };
        for (int i = 0; i < 7; i++) { a = 3440; b = 1440; ui_shape(none[i], &a, &b); T(a == 3440 && b == 1440); }
        a = 3440; b = 1440; ui_shape(NULL, &a, &b); T(a == 3440);
    }
    {   /* whole-number enlargement: monitor, HUD size, wanted 2D screen, times */
        static const int c[][6] = { {1280,800,100,1280,800,1}, {3440,1440,100,1720,720,2}, {3840,2160,100,1280,720,3}, {2560,1600,100,1280,800,2}, {1366,768,100,1366,768,1},
            {1920,1080,100,1280,720,0}, {1920,1080,133,960,540,2}, {1920,1080,67,1920,1080,1}, {1280,720,100,1280,720,1}, {1280,800,150,768,480,0}, {640,480,150,640,480,1}, {2560,1440,150,854,480,0} };
        for (unsigned i = 0; i < sizeof c / sizeof c[0]; i++) {
            int w, h; ui_layer_size(c[i][0], c[i][1], c[i][2], &w, &h); int k = ui_whole(c[i][0], c[i][1], &w, &h); n++;
            if (w != c[i][3] || h != c[i][4] || k != c[i][5]) { bad++; printf("FAIL whole %dx%d at %d%%: %dx%d times %d\n", c[i][0], c[i][1], c[i][2], w, h, k); }
            if (k) { UiRect q = ui_fit((double)w / h, c[i][0], c[i][1]); T(q.w == w * k && q.h == h * k); }
        }
        int w = 1280, h = 720; T(ui_whole(1920, 1200, &w, &h) == 0 && h == 720);      /* 16:9 with bars: 1.5 times */
        w = 1280; h = 720; T(ui_whole(3440, 1440, &w, &h) == 2 && w == 1280);
    }
    float x = 1.5707963f, y = 0.9f; ui_true_fov(1280, 720, &x, &y);
    T(fabsf(tanf(x / 2) - 4.0f / 3.0f) < 1e-3f && fabsf(tanf(y / 2) - 0.75f) < 1e-3f);
    x = 1.5707963f; ui_true_fov(960, 720, &x, &y); T(fabsf(x - 1.5707963f) < 1e-3f);
    printf("ui: %d checks, %d failed\n", n, bad);
    return bad != 0;
}
