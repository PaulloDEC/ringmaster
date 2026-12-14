#include "blit16.h"

void fill16(uint16_t *dst, int pitch, int w, int h, int x1, int y1, int x2, int y2, uint16_t colour)
{
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > w) x2 = w;
    if (y2 > h) y2 = h;
    for (int y = y1; y < y2; y++) {
        uint16_t *row = (uint16_t *)((uint8_t *)dst + (intptr_t)y * pitch);
        for (int x = x1; x < x2; x++) row[x] = colour;
    }
}

void blit16(const uint16_t *src, int spitch, int sw, int sh, int sx1, int sy1, int sx2, int sy2,
            uint16_t *dst, int dpitch, int dw, int dh, int dx1, int dy1, int dx2, int dy2,
            int use_key, uint16_t key)
{
    int srw = sx2 - sx1, srh = sy2 - sy1, drw = dx2 - dx1, drh = dy2 - dy1;
    if (srw <= 0 || srh <= 0 || drw <= 0 || drh <= 0) return;
    /* destination clip; the source position follows the unclipped mapping */
    int cx1 = dx1 < 0 ? 0 : dx1, cy1 = dy1 < 0 ? 0 : dy1;
    int cx2 = dx2 > dw ? dw : dx2, cy2 = dy2 > dh ? dh : dy2;
    for (int y = cy1; y < cy2; y++) {
        int sy = sy1 + (int)((int64_t)(y - dy1) * srh / drh);
        if (sy < 0 || sy >= sh) continue;
        const uint16_t *s = (const uint16_t *)((const uint8_t *)src + (intptr_t)sy * spitch);
        uint16_t *d = (uint16_t *)((uint8_t *)dst + (intptr_t)y * dpitch);
        for (int x = cx1; x < cx2; x++) {
            int sx = sx1 + (int)((int64_t)(x - dx1) * srw / drw);
            if (sx < 0 || sx >= sw) continue;
            uint16_t p = s[sx];
            if (use_key && p == key) continue;
            d[x] = p;
        }
    }
}
