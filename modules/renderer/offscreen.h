/* The 3D view's own picture, larger or smaller than the window, and how it gets onto the window.
   See offscreen.c. */
#ifndef RINGMASTER_OFFSCREEN_H
#define RINGMASTER_OFFSCREEN_H
/* spec: [Display] Resolution3D (res3d.h). filter: [Display] Filter3D, for enlarging: 1 smooth, 2 crisp pixels */
void os_init(const char *spec, int filter, void (*log)(const char *, ...));
/* Before each 3D view: where to draw it. Returns the size to draw at in place of the window's.
   full = at least the window's own size (views that are part of a menu page or panel). */
void os_begin(int ww, int wh, int full, int *rw, int *rh);
/* Puts the picture on the window, if one is being drawn; drawing goes to the window again. */
void os_end(int ww, int wh);
void os_new_frame(void);                    /* after the swap */
void os_gl_lost(void);                      /* before the GL context goes */
void os_last(int *w, int *h);               /* the last level's 3D size, for the frame monitor */
#endif
