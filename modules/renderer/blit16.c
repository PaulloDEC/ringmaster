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

static inline uint16_t mix565(uint16_t s, uint16_t d, int blend, int a)
{
    int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
    int r, g, b;
    if (blend == BLEND_ADD) {
        r = dr + ((sr * a) >> 8); g = dg + ((sg * a) >> 8); b = db + ((sb * a) >> 8);
        if (r > 31) r = 31;
        if (g > 63) g = 63;
        if (b > 31) b = 31;
    } else {
        r = dr + (((sr - dr) * a) >> 8); g = dg + (((sg - dg) * a) >> 8); b = db + (((sb - db) * a) >> 8);
    }
    return (uint16_t)((r << 11) | (g << 5) | b);
}

uint16_t g_blit_hole = 0xF81F;
int g_blit_hole_on = 0;

void blit16x(const uint16_t *src, int spitch, int sw, int sh, int sx1, int sy1, int sx2, int sy2,
             uint16_t *dst, int dpitch, int dw, int dh, int dx1, int dy1, int dx2, int dy2,
             int use_key, uint16_t key, int blend, int alpha)
{
    if (alpha < 0) alpha = 0;
    if (alpha > 256) alpha = 256;
    if (blend == BLEND_COPY || (blend == BLEND_ALPHA && alpha == 256)) {
        blit16(src, spitch, sw, sh, sx1, sy1, sx2, sy2, dst, dpitch, dw, dh, dx1, dy1, dx2, dy2, use_key, key);
        return;
    }
    int srw = sx2 - sx1, srh = sy2 - sy1, drw = dx2 - dx1, drh = dy2 - dy1;
    if (srw <= 0 || srh <= 0 || drw <= 0 || drh <= 0 || alpha == 0) return;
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
            if (g_blit_hole_on && d[x] == g_blit_hole) {
                /* Nothing 2D here yet (the 3D view shows through). Blending with the marker
                   colour gave magenta fringes; keep it see-through unless the pixel is strong. */
                uint16_t q = mix565(p, 0, blend, alpha);
                int r = q >> 11, g = (q >> 6) & 31, bl = q & 31;
                if (blend == BLEND_ALPHA ? alpha >= 128 : (r + g + bl) >= 24) d[x] = (blend == BLEND_ALPHA) ? p : q;
                continue;
            }
            d[x] = mix565(p, d[x], blend, alpha);
        }
    }
}
