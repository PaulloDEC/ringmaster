/* Report decoding for PlayStation 4 / 5 controllers. */
#include "../dspad.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static uint8_t r[560];
static pad_raw p;
/* put a state at an offset: sticks, buttons at bo, triggers at to */
static void st(int id, int so, int bo, int to, int lx, int ly, int rx, int ry, int b0, int b1, int b2, int l2, int r2)
{ memset(r, 0, sizeof r); r[0] = id; r[so] = lx; r[so+1] = ly; r[so+2] = rx; r[so+3] = ry; r[bo] = b0; r[bo+1] = b1; r[bo+2] = b2; r[to] = l2; r[to+1] = r2; }
int main(void)
{
    CHECK(ds_model_of(0x54C, 0x5C4) == DS_PS4 && ds_model_of(0x54C, 0x9CC) == DS_PS4 && ds_model_of(0x54C, 0xCE6) == DS_PS5 && ds_model_of(0x54C, 0xDF2) == DS_PS5);
    CHECK(ds_model_of(0x54C, 0x268) == DS_NONE && ds_model_of(0x45E, 0x5C4) == DS_NONE);
    /* every form of both controllers: same press, same answer */
    static const struct { ds_model m; int id, n, so, bo, to, flag; } f[] = {
        { DS_PS4, 0x01, 64, 1, 5, 8, 0 }, { DS_PS4, 0x01, 547, 1, 5, 8, 0 }, { DS_PS4, 0x01, 10, 1, 5, 8, 0 }, { DS_PS4, 0x11, 547, 3, 7, 10, 0xC0 },
        { DS_PS4_DONGLE, 0x01, 64, 1, 5, 8, 0 },
        { DS_PS5, 0x01, 64, 1, 8, 5, 0 }, { DS_PS5, 0x01, 78, 1, 5, 8, 0 }, { DS_PS5, 0x01, 10, 1, 5, 8, 0 }, { DS_PS5, 0x31, 78, 2, 9, 6, 0 },
    };
    for (unsigned i = 0; i < sizeof f / sizeof f[0]; i++) {
        st(f[i].id, f[i].so, f[i].bo, f[i].to, 128, 0, 255, 128, 0x20 | 2, 0x01, 0, 0, 255);
        if (f[i].flag) r[1] = f[i].flag;
        CHECK(ds_decode(f[i].m, r, f[i].n, &p) == 1);
        CHECK(p.buttons == (0x1000 | 0x0008 | 0x0100));                 /* cross, d-pad right, L1 */
        CHECK(p.lt == 0 && p.rt == 255 && p.ly == 32767 && p.rx == 32767 && p.lx > -300 && p.lx < 300 && p.ry > -300 && p.ry < 300);
        pad_cfg c; pad_cfg_defaults(&c);
        uint32_t b = pad_buttons(&c, &p, 0);
        CHECK(b == (PBIT(PB_A) | PBIT(PB_DRIGHT) | PBIT(PB_LB) | PBIT(PB_RT) | PBIT(PB_LUP) | PBIT(PB_RRIGHT)));
        float vx, vy; pad_look(&c, &p, &vx, &vy); CHECK(vx > 200 && vy > -5 && vy < 5);
        st(f[i].id, f[i].so, f[i].bo, f[i].to, 128, 128, 127, 129, 8, 0, 0, 0, 0); if (f[i].flag) r[1] = f[i].flag;
        CHECK(ds_decode(f[i].m, r, f[i].n, &p) == 1 && pad_buttons(&c, &p, 0) == 0);     /* at rest: nothing */
        pad_look(&c, &p, &vx, &vy); CHECK(vx == 0 && vy == 0);
    }
    /* each button */
    static const struct { int b0, b1, b2, x; } k[] = { {0x18,0,0,0x4000},{0x28,0,0,0x1000},{0x48,0,0,0x2000},{0x88,0,0,0x8000},
        {8,1,0,0x100},{8,2,0,0x200},{8,0x10,0,0x20},{8,0x20,0,0x10},{8,0x40,0,0x40},{8,0x80,0,0x80},{8,0,2,0x20},{8,0,1,0},
        {0,0,0,1},{1,0,0,9},{2,0,0,8},{3,0,0,10},{4,0,0,2},{5,0,0,6},{6,0,0,4},{7,0,0,5} };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) { st(1, 1, 5, 8, 128, 128, 128, 128, k[i].b0, k[i].b1, k[i].b2, 0, 0); CHECK(ds_decode(DS_PS4, r, 64, &p) == 1 && p.buttons == k[i].x); }
    /* the L2 / R2 bits alone don't count twice, other reports and sound-only packets are ignored, an empty adapter says so */
    st(1, 1, 5, 8, 128, 128, 128, 128, 8, 0x0C, 0, 0, 0); CHECK(ds_decode(DS_PS4, r, 64, &p) == 1 && p.buttons == 0);
    r[0] = 0x11; r[1] = 0x40; CHECK(ds_decode(DS_PS4, r, 547, &p) == 0);
    r[0] = 0x02; CHECK(ds_decode(DS_PS4, r, 64, &p) == 0 && ds_decode(DS_PS5, r, 64, &p) == 0);
    CHECK(ds_decode(DS_PS5, r, 5, &p) == 0);
    st(1, 1, 5, 8, 128, 128, 128, 128, 8, 0, 0, 0, 0); r[31] = 4; CHECK(ds_decode(DS_PS4_DONGLE, r, 64, &p) == -1);
    printf(fails ? "dspad: %d failed\n" : "dspad: all passed\n", fails);
    return fails != 0;
}
