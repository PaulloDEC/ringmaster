/* 16-bit (RGB565) 2D helpers for the renderer. Pure C, unit-tested natively. */
#ifndef BLIT16_H
#define BLIT16_H
#include <stdint.h>

/* Fill rectangle [x1,x2) x [y1,y2) of a w x h image (pitch in bytes), clipped. */
void fill16(uint16_t *dst, int pitch, int w, int h, int x1, int y1, int x2, int y2, uint16_t colour);

/* Copy source rectangle [sx1,sx2) x [sy1,sy2) onto destination rectangle
   [dx1,dx2) x [dy1,dy2), scaling (nearest neighbour) if the sizes differ.
   Both rectangles are clipped to their images; with use_key, source pixels
   equal to key are skipped. */
void blit16(const uint16_t *src, int spitch, int sw, int sh, int sx1, int sy1, int sx2, int sy2,
            uint16_t *dst, int dpitch, int dw, int dh, int dx1, int dy1, int dx2, int dy2,
            int use_key, uint16_t key);
/* Blend mode for blit16x: 0 = copy, 1 = alpha (src*a + dst*(1-a)), 2 = additive (dst + src*a). */
enum { BLEND_COPY = 0, BLEND_ALPHA = 1, BLEND_ADD = 2 };

/* As blit16, with blending; alpha 0..256 (256 = 1.0). */
/* When on, destination pixels equal to g_blit_hole count as empty (not blended with). */
extern uint16_t g_blit_hole;
extern int g_blit_hole_on;
void blit16x(const uint16_t *src, int spitch, int sw, int sh, int sx1, int sy1, int sx2, int sy2,
             uint16_t *dst, int dpitch, int dw, int dh, int dx1, int dy1, int dx2, int dy2,
             int use_key, uint16_t key, int blend, int alpha);
#endif
