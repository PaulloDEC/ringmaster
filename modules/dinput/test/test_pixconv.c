#include "../pixconv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    pix32_layout xrgb, xbgr, bad;
    CHECK(pix32_layout_from_masks(0xFF0000, 0xFF00, 0xFF, &xrgb));
    CHECK(xrgb.rshift == 16 && xrgb.gshift == 8 && xrgb.bshift == 0);
    CHECK(pix32_layout_from_masks(0xFF, 0xFF00, 0xFF0000, &xbgr));
    CHECK(xbgr.rshift == 0 && xbgr.bshift == 16);
    CHECK(!pix32_layout_from_masks(0xF800, 0x7E0, 0x1F, &bad));   /* a 16-bit layout */
    CHECK(!pix32_layout_from_masks(0, 0xFF00, 0xFF, &bad));

    /* Known values: white, black, pure channels. */
    uint16_t s[4] = { 0xFFFF, 0x0000, 0xF800, 0x07E0 };
    uint32_t d[4];
    conv_565_to_32((uint8_t *)s, 8, (uint8_t *)d, 16, 4, 1, &xrgb);
    CHECK(d[0] == 0xFFFFFF && d[1] == 0 && d[2] == 0xFF0000 && d[3] == 0x00FF00);

    /* Every 565 value survives 565 -> 32 -> 565, in both layouts, with pitch padding. */
    const int W = 256, H = 256, SP = W * 2 + 6, DP = W * 4 + 12;
    uint8_t *a = calloc(SP * H, 1), *b = calloc(DP * H, 1), *c = calloc(SP * H, 1);
    for (int i = 0; i < 65536; i++) {
        int y = i / W, x = i % W;
        ((uint16_t *)(a + y * SP))[x] = (uint16_t)i;
    }
    const pix32_layout *lays[2] = { &xrgb, &xbgr };
    for (int k = 0; k < 2; k++) {
        memset(c, 0, SP * H);
        conv_565_to_32(a, SP, b, DP, W, H, lays[k]);
        conv_32_to_565(b, DP, c, SP, W, H, lays[k]);
        int bad_n = 0;
        for (int y = 0; y < H; y++)
            if (memcmp(a + y * SP, c + y * SP, W * 2)) bad_n++;
        CHECK(bad_n == 0);
    }
    /* Padding bytes past the row are never written. */
    memset(b, 0xAB, DP * H);
    conv_565_to_32(a, SP, b, DP, W, H, &xrgb);
    CHECK(b[W * 4] == 0xAB && b[DP - 1] == 0xAB);
    free(a); free(b); free(c);

    /* blit: 1:1 copy equals the plain conversion */
    {
        uint16_t sp[6] = { 0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000, 0x1234 };
        uint32_t dp[6], ref[6];
        conv_565_to_32((uint8_t *)sp, 12, (uint8_t *)ref, 24, 6, 1, &xrgb);
        memset(dp, 0, sizeof dp);
        blit_565_to_32((uint8_t *)sp, 12, 6, 1, (uint8_t *)dp, 24, 6, 1, 0, 0, 6, 1, &xrgb, 0, 0);
        CHECK(memcmp(dp, ref, sizeof dp) == 0);
        /* colour key: black pixels leave the destination alone */
        for (int i = 0; i < 6; i++) dp[i] = 0xDEADBEEF;
        blit_565_to_32((uint8_t *)sp, 12, 6, 1, (uint8_t *)dp, 24, 6, 1, 0, 0, 6, 1, &xrgb, 1, 0x0000);
        CHECK(dp[4] == 0xDEADBEEF && dp[0] == 0xFF0000);
    }
    /* blit: 2x stretch duplicates pixels; a clipped part lines up with the full one */
    {
        uint16_t sp[2 * 2] = { 0xF800, 0x07E0, 0x001F, 0xFFFF };
        uint32_t full[4 * 4], part[2 * 2];
        blit_565_to_32((uint8_t *)sp, 4, 2, 2, (uint8_t *)full, 16, 4, 4, 0, 0, 4, 4, &xrgb, 0, 0);
        CHECK(full[0] == 0xFF0000 && full[1] == 0xFF0000 && full[2] == 0x00FF00);
        CHECK(full[4] == 0xFF0000 && full[8] == 0x0000FF && full[15] == 0xFFFFFF);
        blit_565_to_32((uint8_t *)sp, 4, 2, 2, (uint8_t *)part, 8, 4, 4, 1, 1, 2, 2, &xrgb, 0, 0);
        CHECK(part[0] == full[5] && part[1] == full[6] && part[2] == full[9] && part[3] == full[10]);
    }

    printf(fails ? "pixconv: %d failures\n" : "pixconv: all tests passed\n", fails);
    return fails != 0;
}
