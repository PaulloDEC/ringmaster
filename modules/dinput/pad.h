/* Controller source: a background thread reads the controller (padsrc.c), works out what
 * the game is showing, and presses menu keys. joydev.c hands its state to the engine. */
#ifndef KPC_PAD_H
#define KPC_PAD_H
#include "proxy.h"
#include "padlogic.h"

extern int g_padEnabled;
void pad_load_settings(const char *ini);
void pad_start(void);                    /* once; safe to call again */
void pad_set_window(HWND h);
BOOL is_cshell(const BYTE *module);     /* the US 1.13 game code? */
/* Held buttons and look speed (deg/s) for the engine, and what was tapped since the last call.
 * All zero while the game isn't being played (menus, movies, another window in front), and a
 * button held over from a menu counts only after it has been released. */
void pad_take(uint32_t *now, uint32_t *tapped, float *vx, float *vy);
/* the game's c_JoySensitivity (1 if unknown) and whether its mouse look is inverted */
void pad_game_look(float *sensitivity, int *inverted);
#endif
