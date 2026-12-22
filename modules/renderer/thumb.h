/* Save-game thumbnails: a picture shrunk to w x h and written as the 256-colour PCX the game reads.
 * No Windows or OpenGL here (test/test_thumb.c). */
#ifndef KPC_THUMB_H
#define KPC_THUMB_H
#include <stdint.h>
/* rgb: sw x sh, 3 bytes a pixel, no padding, bottom row first (as OpenGL gives it). 1 = written. */
int thumb_write_pcx(const char *file, const uint8_t *rgb, int sw, int sh, int w, int h);
#endif
