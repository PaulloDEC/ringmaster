/* Raw Input mouse source.
 *
 * A background thread owns a hidden message-only window registered for raw
 * mouse input (RIDEV_INPUTSINK). Each WM_INPUT report is appended to a ring
 * buffer as small records; the game's input thread takes them all once per
 * frame. Input is only recorded while the game's window is the foreground
 * window, matching the engine's DISCL_FOREGROUND cooperative level.
 */
#ifndef KPC_RAWMOUSE_H
#define KPC_RAWMOUSE_H

#include <stdint.h>

/* Record kinds */
enum { RM_DX = 0, RM_DY = 1, RM_WHEEL = 2, RM_BUTTON0 = 3 /* RM_BUTTON0 + n for button n, n = 0..4 */ };

typedef struct { uint8_t kind; int32_t value; } rm_record;   /* value: delta, or 0x80/0 for buttons */

int  rm_start(void);                 /* start the thread once; returns 1 if raw input is registered */
void rm_set_foreground_window(void *hwnd);
int  rm_take(rm_record *out, int cap);   /* move up to cap records out; returns count */
void rm_clear(void);
unsigned long rm_total_reports(void);
unsigned long rm_dropped(void);

/* Pure helper (unit tested): turn one raw mouse report into records.
 * flags/buttonFlags/buttonData/lastX/lastY are RAWMOUSE fields. */
int rm_decode(uint16_t flags, uint16_t buttonFlags, uint16_t buttonData,
              int32_t lastX, int32_t lastY, rm_record *out, int cap);

#endif
