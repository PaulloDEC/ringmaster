#ifndef FAKEDD_H
#define FAKEDD_H
#include <stdint.h>
/* Stand-in DirectDraw objects for the engine's video player. See fakedd.c. */
void  fakedd_init(void (*log)(const char *fmt, ...));
void  fakedd_set_screen(uint16_t *px, int w, int h);  /* the renderer's RGB565 screen */
void *fakedd_ddraw(void);                              /* "LPDIRECTDRAW" */
void *fakedd_backbuffer(void);                         /* "BACKBUFFER" */
/* The game has covered the screen since: that was no movie frame after all. */
void fakedd_drop_movie(void);
/* 1 if a movie frame was drawn since the last call: x1, y1, x2, y2 on the screen, then its own width, height */
int fakedd_take_movie(int out[6]);
#endif
