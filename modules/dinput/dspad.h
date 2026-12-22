/* PlayStation 4 / 5 controller reports -> the same layout as an XInput pad. Pure, unit tested.
 * Report layouts checked against Sony's Linux driver (hid-playstation.c) and SDL; code is our own. */
#ifndef RM_DSPAD_H
#define RM_DSPAD_H
#include <stdint.h>
#include "padlogic.h"

typedef enum { DS_NONE, DS_PS4, DS_PS4_DONGLE, DS_PS5 } ds_model;
ds_model ds_model_of(unsigned vid, unsigned pid);
/* One report as Windows hands it over (first byte = report number, padded to the longest report).
 * 1: *out is the new state; 0: not a state report, ignore; -1: the adapter has no controller. */
int ds_decode(ds_model m, const uint8_t *r, int n, pad_raw *out);
#endif
