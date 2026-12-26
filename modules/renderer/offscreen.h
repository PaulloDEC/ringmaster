/* The 3D view's own picture, larger or smaller than the window, and how it gets onto the window.
   See offscreen.c. */
#ifndef RINGMASTER_OFFSCREEN_H
#define RINGMASTER_OFFSCREEN_H
/* spec: [Display] Resolution3D (res3d.h). filter: [Display] Filter3D, for enlarging: 1 smooth, 2 crisp pixels.
   aa: [Display] Antialiasing: 0 off, 2, 4 or 8 samples a pixel
   dither: [Display] Dithering: a picture of finer colours, dithered on its way to the window */
void os_init(const char *spec, int filter, int aa, int dither, void (*log)(const char *, ...));
/* Before each 3D view: where to draw it. Returns the size to draw at in place of the window's.
   full = at least the window's own size (views laid over a menu page's or panel's artwork). */
void os_begin(int ww, int wh, int full, int *rw, int *rh);
/* Puts the picture on the window, if one is being drawn; drawing goes to the window again. */
void os_end(int ww, int wh);
int  os_samples(void);                      /* antialiasing where drawing goes now: samples a pixel, 0 = none */
void os_new_frame(void);                    /* after the swap */
/* The window still holds an old frame and must be black (or covered) before anything is drawn into it. */
void os_black_due(void);
void os_black_now(void);                    /* makes it black, if that is still due */
void os_gl_lost(void);                      /* before the GL context goes */
void os_last(int *w, int *h, int *aa);      /* the last level's 3D size and antialiasing, for the frame monitor */
#endif
