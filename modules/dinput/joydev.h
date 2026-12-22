/* The engine's one joystick (type 4, "##joystick"): a DirectInput device made up by the proxy,
 * fed by pad.c. Always present while controllers are enabled, so one can be plugged in later. */
#ifndef KPC_JOYDEV_H
#define KPC_JOYDEV_H
#include "proxy.h"
extern const GUID kGUID_RmPad;
#define RMPAD_NAME "Ringmaster Controller"
LPDIRECTINPUTDEVICEA joydev_create(void);
void joydev_info(DIDEVICEINSTANCEA *d);
#endif
