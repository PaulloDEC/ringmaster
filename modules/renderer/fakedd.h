#ifndef FAKEDD_H
#define FAKEDD_H
#include <stdint.h>
/* Stand-in DirectDraw objects for the engine's video player. See fakedd.c. */
void  fakedd_init(void (*log)(const char *fmt, ...));
void  fakedd_set_screen(uint16_t *px, int w, int h);  /* the renderer's RGB565 screen */
void *fakedd_ddraw(void);                              /* "LPDIRECTDRAW" */
void *fakedd_backbuffer(void);                         /* "BACKBUFFER" */
#endif
