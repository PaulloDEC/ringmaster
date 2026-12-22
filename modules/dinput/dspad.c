#include "dspad.h"
#include <string.h>

ds_model ds_model_of(unsigned vid, unsigned pid)
{
    if (vid != 0x054C) return DS_NONE;
    switch (pid) {
    case 0x05C4: case 0x09CC: return DS_PS4;
    case 0x0BA0: return DS_PS4_DONGLE;
    case 0x0CE6: case 0x0DF2: return DS_PS5;         /* DualSense, DualSense Edge */
    }
    return DS_NONE;
}

/* 0..255, 128 = centre, 0 = left / up -> XInput's -32768..32767, positive = right / up */
static int16_t ax(uint8_t v) { return (int16_t)((int)v * 257 - 32768); }
static int16_t ay(uint8_t v) { return (int16_t)(32767 - (int)v * 257); }

static void fill(pad_raw *o, const uint8_t *s, const uint8_t *b, uint8_t l2, uint8_t r2)
{
    /* d-pad: 0 = up, then clockwise in eighths; 8 = nothing */
    static const uint16_t hat[8] = { 0x1, 0x9, 0x8, 0xA, 0x2, 0x6, 0x4, 0x5 };
    memset(o, 0, sizeof *o);
    int h = b[0] & 15;
    if (h < 8) o->buttons |= hat[h];
    if (b[0] & 0x20) o->buttons |= 0x1000;           /* cross    = A */
    if (b[0] & 0x40) o->buttons |= 0x2000;           /* circle   = B */
    if (b[0] & 0x10) o->buttons |= 0x4000;           /* square   = X */
    if (b[0] & 0x80) o->buttons |= 0x8000;           /* triangle = Y */
    if (b[1] & 0x01) o->buttons |= 0x0100;           /* L1, R1 */
    if (b[1] & 0x02) o->buttons |= 0x0200;
    if (b[1] & 0x10) o->buttons |= 0x0020;           /* share / create = back */
    if (b[1] & 0x20) o->buttons |= 0x0010;           /* options = start */
    if (b[1] & 0x40) o->buttons |= 0x0040;           /* stick clicks */
    if (b[1] & 0x80) o->buttons |= 0x0080;
    if (b[2] & 0x02) o->buttons |= 0x0020;           /* touch pad click = back too */
    o->lt = l2; o->rt = r2;
    o->lx = ax(s[0]); o->ly = ay(s[1]); o->rx = ax(s[2]); o->ry = ay(s[3]);
}

int ds_decode(ds_model m, const uint8_t *r, int n, pad_raw *out)
{
    if (n < 10 || m == DS_NONE) return 0;
    if (m == DS_PS5) {
        if (r[0] == 0x01 && n == 64) { fill(out, r + 1, r + 8, r[5], r[6]); return 1; }         /* USB */
        if (r[0] == 0x01) { fill(out, r + 1, r + 5, r[8], r[9]); return 1; }                    /* Bluetooth, short form */
        if (r[0] == 0x31 && n >= 78) { fill(out, r + 2, r + 9, r[6], r[7]); return 1; }         /* Bluetooth, full form */
        return 0;
    }
    if (r[0] == 0x01) {                              /* USB, and Bluetooth's short form: same start */
        if (m == DS_PS4_DONGLE && n >= 64 && (r[31] & 0x04)) return -1;
        fill(out, r + 1, r + 5, r[8], r[9]); return 1;
    }
    if (r[0] >= 0x11 && r[0] <= 0x19 && n >= 78 && (r[1] & 0x80)) {   /* Bluetooth, full form (some may carry sound only) */
        fill(out, r + 3, r + 7, r[10], r[11]); return 1;
    }
    return 0;
}
