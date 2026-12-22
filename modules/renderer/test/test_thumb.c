/* Writes a picture and reads it back the way the engine does (client 0x1cdd390). */
#include "../thumb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int bad;
#define T(c) do { if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static uint8_t *engine_read(const char *p, int *w, int *h, uint8_t pal[768])
{
    FILE *f = fopen(p, "rb"); uint8_t hd[128]; if (!f) return NULL;
    if (fread(hd, 1, 128, f) != 128 || hd[3] != 8 || hd[65] != 1) { fclose(f); return NULL; }
    *w = (hd[8] | hd[9] << 8) - (hd[4] | hd[5] << 8) + 1; *h = (hd[10] | hd[11] << 8) - (hd[6] | hd[7] << 8) + 1; int bpl = hd[66] | hd[67] << 8;
    fseek(f, -768, SEEK_END); T(fread(pal, 1, 768, f) == 768); fseek(f, 128, SEEK_SET);
    uint8_t *px = calloc((size_t)*w * *h + 64, 1);
    for (int y = 0; y < *h; y++) { uint8_t *d = px + (size_t)y * *w; int left = bpl;
        while (left > 0) { int c = fgetc(f); if ((c & 0xC0) == 0xC0) { int n = c & 63, v = fgetc(f); left -= n; while (n--) *d++ = (uint8_t)v; } else { *d++ = (uint8_t)c; left--; } }
        T(left == 0); }
    T(fgetc(f) == 12); { long at = ftell(f); fseek(f, 0, SEEK_END); T(at + 768 == ftell(f)); } fclose(f); return px;
}
int main(void)
{
    int sw = 1920, sh = 1440, w, h; uint8_t *s = malloc((size_t)sw * sh * 3), pal[768];
    for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) { uint8_t *p = s + ((size_t)y * sw + x) * 3;      /* y up */
        p[0] = (uint8_t)(x * 255 / sw); p[1] = (uint8_t)(y * 255 / sh); p[2] = (uint8_t)(128 + 100 * sin(x / 90.0) * cos(y / 70.0)); }
    T(thumb_write_pcx("build/t.pcx", s, sw, sh, 242, 182)); uint8_t *g = engine_read("build/t.pcx", &w, &h, pal);
    T(g && w == 242 && h == 182);
    if (g) { double e = 0; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const uint8_t *q = s + ((size_t)(sh - 1 - (y * 2 + 1) * sh / h / 2) * sw + (x * 2 + 1) * sw / w / 2) * 3, *c = pal + g[y * w + x] * 3;
        for (int a = 0; a < 3; a++) e += abs(q[a] - c[a]); }
        e /= w * h * 3.0; printf("thumb: mean error %.1f of 255\n", e); T(e < 12); free(g); }
    memset(s, 200, (size_t)sw * sh * 3); T(thumb_write_pcx("build/t.pcx", s, sw, sh, 242, 182)); g = engine_read("build/t.pcx", &w, &h, pal); T(g && pal[g[0] * 3] == 200); free(g);
    T(thumb_write_pcx("build/t.pcx", s, 100, 60, 241, 181)); T(!thumb_write_pcx("no/such/dir/t.pcx", s, 100, 60, 242, 182)); free(s);
    printf(bad ? "thumb: %d FAILED\n" : "thumb: all passed\n", bad); return bad != 0;
}
