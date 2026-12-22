/* Where controller readings come from: XInput, or a PlayStation 4 / 5 controller read directly.
 * Shared by dinput.dll (its controller thread) and the launcher (Bindings tab). Call from one
 * thread only. Never waits for a controller. */
#ifndef RM_PADSRC_H
#define RM_PADSRC_H
#include "padlogic.h"
typedef enum { PAD_NONE, PAD_XBOX, PAD_PS } pad_kind;
extern void (*padsrc_log)(const char *fmt, ...);      /* may stay NULL */
/* The controller in use and its state. With several connected, the last one touched. */
pad_kind padsrc_read(pad_raw *out);
#endif
