/* See thumb.h, and docs/findings.md, "Save-game thumbnails". */
#include "thumb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- 256 colours by median cut, on 5 bits per channel */
typedef struct { int lo[3], hi[3]; long n; } Box;
#define CELL(r, g, b) (((r) << 10) | ((g) << 5) | (b))
static void shrink(Box *b, const uint32_t *hist)
{
    int lo[3] = { 31, 31, 31 }, hi[3] = { 0, 0, 0 }; long n = 0;
    for (int r = b->lo[0]; r <= b->hi[0]; r++) for (int g = b->lo[1]; g <= b->hi[1]; g++) for (int c = b->lo[2]; c <= b->hi[2]; c++) {
        uint32_t k = hist[CELL(r, g, c)]; if (!k) continue;
        int v[3] = { r, g, c }; n += k;
        for (int i = 0; i < 3; i++) { if (v[i] < lo[i]) lo[i] = v[i]; if (v[i] > hi[i]) hi[i] = v[i]; }
    }
    memcpy(b->lo, lo, sizeof lo); memcpy(b->hi, hi, sizeof hi); b->n = n;
}
static void quantize(const uint8_t *px, int count, uint8_t *out, uint8_t pal[768])
{
    uint32_t *hist = calloc(32768, sizeof *hist); uint8_t *cell = calloc(32768, 1); double (*sum)[4] = calloc(256, sizeof *sum);
    if (!hist || !cell || !sum) { free(hist); free(cell); free(sum); memset(out, 0, (size_t)count); return; }
    for (int i = 0; i < count; i++) hist[CELL(px[i * 3] >> 3, px[i * 3 + 1] >> 3, px[i * 3 + 2] >> 3)]++;
    Box box[256]; int nb = 1; memset(box, 0, sizeof box);
    for (int i = 0; i < 3; i++) box[0].hi[i] = 31;
    shrink(&box[0], hist);
    while (nb < 256) {
        int best = -1, axis = 0; double score = 0;
        for (int i = 0; i < nb; i++) for (int a = 0; a < 3; a++) {
            int span = box[i].hi[a] - box[i].lo[a]; double s = (double)span * span * box[i].n;
            if (span > 0 && s > score) { score = s; best = i; axis = a; }
        }
        if (best < 0) break;                                    /* fewer than 256 colours in it */
        Box *b = &box[best]; long half = b->n / 2, run = 0; int cut = b->lo[axis];
        for (; cut < b->hi[axis]; cut++) {
            int lo[3], hi[3]; memcpy(lo, b->lo, sizeof lo); memcpy(hi, b->hi, sizeof hi); lo[axis] = hi[axis] = cut;
            for (int r = lo[0]; r <= hi[0]; r++) for (int g = lo[1]; g <= hi[1]; g++) for (int c = lo[2]; c <= hi[2]; c++) run += hist[CELL(r, g, c)];
            if (run >= half) break;
        }
        if (cut >= b->hi[axis]) cut = b->hi[axis] - 1;
        Box two = *b; two.lo[axis] = cut + 1; b->hi[axis] = cut;
        shrink(b, hist); shrink(&two, hist); box[nb++] = two;
    }
    for (int i = 0; i < nb; i++)
        for (int r = box[i].lo[0]; r <= box[i].hi[0]; r++) for (int g = box[i].lo[1]; g <= box[i].hi[1]; g++) for (int c = box[i].lo[2]; c <= box[i].hi[2]; c++)
            if (hist[CELL(r, g, c)]) cell[CELL(r, g, c)] = (uint8_t)i;
    for (int i = 0; i < count; i++) {
        int k = cell[CELL(px[i * 3] >> 3, px[i * 3 + 1] >> 3, px[i * 3 + 2] >> 3)];
        out[i] = (uint8_t)k; for (int a = 0; a < 3; a++) sum[k][a] += px[i * 3 + a];
        sum[k][3]++;
    }
    memset(pal, 0, 768);
    for (int i = 0; i < nb; i++) if (sum[i][3] > 0) for (int a = 0; a < 3; a++) pal[i * 3 + a] = (uint8_t)(sum[i][a] / sum[i][3] + 0.5);
    free(hist); free(cell); free(sum);
}

int thumb_write_pcx(const char *file, const uint8_t *rgb, int sw, int sh, int w, int h)
{
    if (!file || !*file || !rgb || sw < 1 || sh < 1 || w < 1 || h < 1 || w > 2048 || h > 2048) return 0;
    uint8_t *small = malloc((size_t)w * h * 3), *idx = malloc((size_t)w * h), pal[768];
    if (!small || !idx) { free(small); free(idx); return 0; }
    for (int y = 0; y < h; y++) {                               /* average of the pixels each one covers */
        int y0 = (int)((long long)y * sh / h), y1 = (int)((long long)(y + 1) * sh / h); if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < w; x++) {
            int x0 = (int)((long long)x * sw / w), x1 = (int)((long long)(x + 1) * sw / w); if (x1 <= x0) x1 = x0 + 1;
            unsigned long s[3] = { 0, 0, 0 }, n = (unsigned long)(x1 - x0) * (unsigned long)(y1 - y0);
            for (int v = y0; v < y1; v++) {
                const uint8_t *p = rgb + ((size_t)(sh - 1 - v) * sw + x0) * 3;
                for (int u = x0; u < x1; u++, p += 3) { s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; }
            }
            for (int a = 0; a < 3; a++) small[((size_t)y * w + x) * 3 + a] = (uint8_t)((s[a] + n / 2) / n);
        }
    }
    quantize(small, w * h, idx, pal);
    int ok = 0, line = (w + 1) & ~1;
    FILE *f = fopen(file, "wb");
    if (f) {                                                    /* the header fields the original fills in (0x10015e20) */
        uint8_t hd[128] = { 10, 5, 1, 8 };
        hd[8] = (uint8_t)(w - 1); hd[9] = (uint8_t)((w - 1) >> 8); hd[10] = (uint8_t)(h - 1); hd[11] = (uint8_t)((h - 1) >> 8);
        hd[12] = (uint8_t)w; hd[13] = (uint8_t)(w >> 8); hd[14] = (uint8_t)h; hd[15] = (uint8_t)(h >> 8);
        hd[65] = 1; hd[66] = (uint8_t)line; hd[67] = (uint8_t)(line >> 8); hd[68] = 2;
        fwrite(hd, 1, sizeof hd, f);
        for (int y = 0; y < h; y++) for (int x = 0; x < line; ) {
            const uint8_t *r = idx + (size_t)y * w; uint8_t c = r[x < w ? x : w - 1]; int n = 1;
            while (x + n < line && n < 63 && r[x + n < w ? x + n : w - 1] == c) n++;
            if (n > 1 || c >= 0xC0) fputc(0xC0 | n, f);
            fputc(c, f); x += n;
        }
        fputc(12, f); fwrite(pal, 1, sizeof pal, f);
        ok = !ferror(f); if (fclose(f)) ok = 0;
    }
    free(small); free(idx);
    return ok;
}
