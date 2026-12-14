#include "../blit16.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    uint16_t src[4 * 4], dst[8 * 8];
    for (int i = 0; i < 16; i++) src[i] = (uint16_t)(i + 1);
    src[5] = 0;                                      /* key colour */

    /* 1:1 copy at an offset */
    memset(dst, 0xff, sizeof dst);
    blit16(src, 8, 4, 4, 0, 0, 4, 4, dst, 16, 8, 8, 2, 3, 6, 7, 0, 0);
    CHECK(dst[3 * 8 + 2] == 1 && dst[6 * 8 + 5] == 16 && dst[0] == 0xffff && dst[3 * 8 + 6] == 0xffff);

    /* colour key leaves the destination alone */
    memset(dst, 0xff, sizeof dst);
    blit16(src, 8, 4, 4, 0, 0, 4, 4, dst, 16, 8, 8, 0, 0, 4, 4, 1, 0);
    CHECK(dst[1 * 8 + 1] == 0xffff && dst[0] == 1);

    /* 2x stretch */
    memset(dst, 0, sizeof dst);
    blit16(src, 8, 4, 4, 0, 0, 4, 4, dst, 16, 8, 8, 0, 0, 8, 8, 0, 0);
    CHECK(dst[0] == 1 && dst[1] == 1 && dst[2] == 2 && dst[8] == 1 && dst[7 * 8 + 7] == 16);

    /* clipping: partly off the left/top edge, nothing written outside */
    memset(dst, 0, sizeof dst);
    blit16(src, 8, 4, 4, 0, 0, 4, 4, dst, 16, 8, 8, -2, -2, 2, 2, 0, 0);
    CHECK(dst[0] == 11 && dst[1] == 12 && dst[8] == 15 && dst[2] == 0);

    /* sub-rectangle of the source */
    memset(dst, 0, sizeof dst);
    blit16(src, 8, 4, 4, 1, 1, 3, 3, dst, 16, 8, 8, 0, 0, 2, 2, 0, 0);
    CHECK(dst[0] == 0 && dst[1] == 7 && dst[8] == 10 && dst[9] == 11);

    /* fill, clipped */
    memset(dst, 0, sizeof dst);
    fill16(dst, 16, 8, 8, -5, 6, 3, 99, 0xABCD);
    CHECK(dst[6 * 8] == 0xABCD && dst[7 * 8 + 2] == 0xABCD && dst[7 * 8 + 3] == 0 && dst[5 * 8] == 0);

    /* blending */
    {
        uint16_t s1[1] = { 0xF800 }, d1[1];          /* pure red onto pure blue */
        d1[0] = 0x001F;
        blit16x(s1, 2, 1, 1, 0, 0, 1, 1, d1, 2, 1, 1, 0, 0, 1, 1, 0, 0, BLEND_ALPHA, 128);
        CHECK((d1[0] >> 11) >= 15 && (d1[0] >> 11) <= 16 && (d1[0] & 31) >= 15 && (d1[0] & 31) <= 16);
        d1[0] = 0x001F;
        blit16x(s1, 2, 1, 1, 0, 0, 1, 1, d1, 2, 1, 1, 0, 0, 1, 1, 0, 0, BLEND_ADD, 256);
        CHECK(d1[0] == 0xF81F);                     /* red + blue */
        d1[0] = 0xFFFF;                              /* additive saturates */
        blit16x(s1, 2, 1, 1, 0, 0, 1, 1, d1, 2, 1, 1, 0, 0, 1, 1, 0, 0, BLEND_ADD, 256);
        CHECK(d1[0] == 0xFFFF);
        d1[0] = 0x1234;                              /* full alpha = copy */
        blit16x(s1, 2, 1, 1, 0, 0, 1, 1, d1, 2, 1, 1, 0, 0, 1, 1, 0, 0, BLEND_ALPHA, 256);
        CHECK(d1[0] == 0xF800);
        d1[0] = 0x1234;                              /* key still skips */
        blit16x(s1, 2, 1, 1, 0, 0, 1, 1, d1, 2, 1, 1, 0, 0, 1, 1, 1, 0xF800, BLEND_ADD, 256);
        CHECK(d1[0] == 0x1234);
    }

    printf(fails ? "blit16: %d failures\n" : "blit16: all tests passed\n", fails);
    return fails != 0;
}
