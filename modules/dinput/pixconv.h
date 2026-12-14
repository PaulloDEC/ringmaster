/* Pixel conversion between the engine's 16-bit RGB565 and 32-bit screens. */
#ifndef PIXCONV_H
#define PIXCONV_H

#include <stdint.h>

/* How a 32-bit pixel is laid out: bit position of each 8-bit channel. */
typedef struct {
    int rshift, gshift, bshift;
} pix32_layout;

/* Work out the layout from DirectDraw-style channel masks.
   Returns 1 if each mask is a contiguous run of 8 bits, else 0. */
int pix32_layout_from_masks(uint32_t rmask, uint32_t gmask, uint32_t bmask,
                            pix32_layout *out);

/* Convert a rectangle. Pitches are in bytes. */
void conv_565_to_32(const uint8_t *src, int src_pitch,
                    uint8_t *dst, int dst_pitch,
                    int width, int height, const pix32_layout *lay);

void conv_32_to_565(const uint8_t *src, int src_pitch,
                    uint8_t *dst, int dst_pitch,
                    int width, int height, const pix32_layout *lay);



/* Scaled copy (nearest neighbour) of a 16-bit RGB565 rectangle onto a 32-bit
   one, like DirectDraw's software Blt. src/dst point at each rectangle's top
   left pixel. With use_key, source pixels equal to key are skipped.
   The destination may be clipped: dst_x0/dst_y0 and dst_cw/dst_ch give the
   visible part of a dst_w x dst_h rectangle; src mapping uses the full size. */
void blit_565_to_32(const uint8_t *src, int src_pitch, int src_w, int src_h,
                    uint8_t *dst, int dst_pitch, int dst_w, int dst_h,
                    int dst_x0, int dst_y0, int dst_cw, int dst_ch,
                    const pix32_layout *lay, int use_key, uint16_t key);
#endif
