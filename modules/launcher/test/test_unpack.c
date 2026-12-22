/* unpack.c: reads pairs from stdin, made by test_unpack.py: u32 packed, u32 raw, 32 bytes hash, packed data */
#include "../unpack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void)
{
    uint32_t h[2]; uint8_t want[32], got[32]; int n = 0, bad = 0, caught = 0, cut = 0;
    while (fread(h, 4, 2, stdin) == 2) {
        uint8_t *p = malloc(h[0] + 1), *o = malloc(h[1] + 1);
        if (fread(want, 1, 32, stdin) != 32 || fread(p, 1, h[0], stdin) != h[0]) return 2;
        n++;
        int ok = inflate_raw(p, h[0], o, h[1]);
        Sha256 s; sha256_init(&s); for (uint32_t i = 0; i < h[1]; ) { uint32_t k = (i * 7 + 1) % 200; if (k > h[1] - i) k = h[1] - i; if (!k) k = 1; sha256_add(&s, o + i, k); i += k; }
        sha256_end(&s, got);
        if (!ok || memcmp(got, want, 32)) { bad++; printf("FAIL %d: %u -> %u\n", n, h[0], h[1]); }
        if (h[1] > 100) {       /* damaged data: never past the ends (address sanitizer), and noticed */
            cut++; if (!inflate_raw(p, h[0] / 2, o, h[1])) caught++;
            for (int t = 0; t < 40; t++) { uint32_t at = (uint32_t)rand() % h[0]; p[at] ^= 1 << (t & 7); inflate_raw(p, h[0], o, h[1]); }
        }
        free(p); free(o);
    }
    printf("unpack: %d files, %d wrong; %d of %d cut-off ones refused\n", n, bad, caught, cut);
    return bad || caught != cut || !n;
}
