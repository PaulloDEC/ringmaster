/* The 2D screen's size and where it goes on the monitor: menus and HUD on any screen shape.
 * No Windows or OpenGL here, so it can be tested on its own (test/test_ui.c).
 * The game's half is modules/dinput/uiscale.c; the reasoning is in docs/findings.md, "HUD and menus". */
#ifndef KPC_UI_H
#define KPC_UI_H

enum { UI_OFF = 0, UI_PLAY = 1, UI_MENU = 2 };      /* what the game is told; same numbers as uiscale.h */
#define UI_MENU_W 640
#define UI_MENU_H 480

typedef struct { int x, y, w, h; } UiRect;          /* y counts down from the top */

/* The 2D screen for a monitor (or window) of mw x mh. size: percent, 100 = 720 lines, 150 = the
   original's 480. Never smaller than the 640 x 480 a menu needs. */
void ui_layer_size(int mw, int mh, int size, int *w, int *h);

/* Crisp pixels: if the 2D screen is within 15% of a size that is enlarged a whole number of times on a monitor of
   mw x mh, take that size, so every pixel of the artwork is the same clean block. Steam Deck at 100%: 1152 x 720
   enlarged 1.11 times becomes 1280 x 800, not enlarged at all. Returns the number of times, 0 = left alone. */
int ui_whole(int mw, int mh, int *w, int *h);

/* [Display] PictureShape, "16:9": changes a monitor's (or window's) size to a picture of that shape, for
   ui_layer_size; everything then leaves bars by itself (ui_fit). "0" or nonsense: unchanged. */
void ui_shape(const char *spec, int *mw, int *mh);

/* Largest rectangle of the given shape in the window, centred. A shape within half a percent of the
   window's fills it, so rounding the 2D screen to whole pixels leaves no thin bar at the edge. */
UiRect ui_fit(double shape, int ww, int wh);

/* Free space left and right of a 16:9 middle part, in 2D pixels; 0 up to 16:9. */
int ui_margin(int w, int h);

/* The game's horizontal field of view (radians) -> the picture's, with Hor+ on a view w x h. */
void ui_true_fov(int w, int h, float *x, float *y);

#endif
