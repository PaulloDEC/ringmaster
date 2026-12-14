/* Raw mouse report -> records. No Windows headers so it can be unit tested. */
#include "rawmouse.h"

#define F_MOVE_ABSOLUTE 0x0001          /* RAWMOUSE.usFlags: MOUSE_MOVE_ABSOLUTE */
#define B_WHEEL         0x0400          /* RI_MOUSE_WHEEL */

int rm_decode(uint16_t flags, uint16_t bf, uint16_t bdata,
              int32_t lastX, int32_t lastY, rm_record *out, int cap)
{
    int n = 0;
    /* Absolute reports (tablets, remote desktop) can't be turned into
     * relative motion reliably here; movement from them is ignored. */
    if (!(flags & F_MOVE_ABSOLUTE)) {
        if (lastX && n < cap) { out[n].kind = RM_DX; out[n].value = lastX; n++; }
        if (lastY && n < cap) { out[n].kind = RM_DY; out[n].value = lastY; n++; }
    }
    /* Buttons 0..4: down flag is bit 2n, up flag is bit 2n+1 */
    for (int b = 0; b < 5; b++) {
        if ((bf & (1u << (2 * b))) && n < cap)     { out[n].kind = (uint8_t)(RM_BUTTON0 + b); out[n].value = 0x80; n++; }
        if ((bf & (1u << (2 * b + 1))) && n < cap) { out[n].kind = (uint8_t)(RM_BUTTON0 + b); out[n].value = 0;    n++; }
    }
    if ((bf & B_WHEEL) && n < cap) { out[n].kind = RM_WHEEL; out[n].value = (int16_t)bdata; n++; }
    return n;
}
