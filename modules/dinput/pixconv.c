#include "pixconv.h"
#include <string.h>

static int mask_shift8(uint32_t m, int *shift)
{
    if (m == 0) return 0;
    int s = 0;
    while (!(m & 1u)) { m >>= 1; s++; }
    if (m != 0xFFu) return 0;          /* must be exactly 8 contiguous bits */
    *shift = s;
    return 1;
}

int pix32_layout_from_masks(uint32_t rmask, uint32_t gmask, uint32_t bmask,
                            pix32_layout *out)
{
    pix32_layout l;
    if (!mask_shift8(rmask, &l.rshift)) return 0;
    if (!mask_shift8(gmask, &l.gshift)) return 0;
    if (!mask_shift8(bmask, &l.bshift)) return 0;
    *out = l;
    return 1;
}

void conv_565_to_32(const uint8_t *src, int src_pitch,
                    uint8_t *dst, int dst_pitch,
                    int width, int height, const pix32_layout *lay)
{
    const int rs = lay->rshift, gs = lay->gshift, bs = lay->bshift;
    for (int y = 0; y < height; y++) {
        const uint16_t *s = (const uint16_t *)(src + (intptr_t)y * src_pitch);
        uint32_t *d = (uint32_t *)(dst + (intptr_t)y * dst_pitch);
        for (int x = 0; x < width; x++) {
            uint32_t p = s[x];
            uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
            r = (r << 3) | (r >> 2);
            g = (g << 2) | (g >> 4);
            b = (b << 3) | (b >> 2);
            d[x] = (r << rs) | (g << gs) | (b << bs);
        }
    }
}

void conv_32_to_565(const uint8_t *src, int src_pitch,
                    uint8_t *dst, int dst_pitch,
                    int width, int height, const pix32_layout *lay)
{
    const int rs = lay->rshift, gs = lay->gshift, bs = lay->bshift;
    for (int y = 0; y < height; y++) {
        const uint32_t *s = (const uint32_t *)(src + (intptr_t)y * src_pitch);
        uint16_t *d = (uint16_t *)(dst + (intptr_t)y * dst_pitch);
        for (int x = 0; x < width; x++) {
            uint32_t p = s[x];
            uint32_t r = (p >> rs) & 0xFF, g = (p >> gs) & 0xFF, b = (p >> bs) & 0xFF;
            d[x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
    }
}

void blit_565_to_32(const uint8_t *src, int src_pitch, int src_w, int src_h,
                    uint8_t *dst, int dst_pitch, int dst_w, int dst_h,
                    int dst_x0, int dst_y0, int dst_cw, int dst_ch,
                    const pix32_layout *lay, int use_key, uint16_t key)
{
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) return;
    const int rs = lay->rshift, gs = lay->gshift, bs = lay->bshift;
    for (int y = dst_y0; y < dst_y0 + dst_ch; y++) {
        int sy = (int)((int64_t)y * src_h / dst_h);
        const uint16_t *s = (const uint16_t *)(src + (intptr_t)sy * src_pitch);
        uint32_t *d = (uint32_t *)(dst + (intptr_t)(y - dst_y0) * dst_pitch);
        for (int x = dst_x0; x < dst_x0 + dst_cw; x++) {
            uint32_t p = s[(int64_t)x * src_w / dst_w];
            if (use_key && p == key) continue;
            uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
            r = (r << 3) | (r >> 2);
            g = (g << 2) | (g >> 4);
            b = (b << 3) | (b >> 2);
            d[x - dst_x0] = (r << rs) | (g << gs) | (b << bs);
        }
    }
}
