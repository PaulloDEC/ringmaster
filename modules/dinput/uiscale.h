/* Menus and HUD on wide screens: the game-side half (the renderer's half is ui.c in modules/renderer).
 *
 * The renderer gives the game a 2D screen with the monitor's shape, which suits the HUD: it places
 * itself by the screen's edges. Menus, loading screens and movies are made for 640 x 480 and stretch,
 * so while one is up the game is told that the screen is 640 x 480. It then draws them, unscaled, in the
 * top left corner of the 2D screen, and the renderer shows only that part, enlarged, in 4:3.
 *
 * Lives here and not in d3d.ren because the engine unloads the renderer when it restarts it, and these
 * hooks must not point into code that is gone. Does nothing unless the renderer asks for it. */
#ifndef KPC_UISCALE_H
#define KPC_UISCALE_H
#include "proxy.h"
enum { UI_OFF = 0, UI_PLAY = 1, UI_MENU = 2 };
#define UI_MENU_W 640
#define UI_MENU_H 480
int uiscale_cshell(BYTE *cshell);        /* put the hooks in; 1 = done, 0 = other code there (nothing changed) */
#endif
