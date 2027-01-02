/* Small fixes to the 1.13 game code, made in memory when it is loaded; no file is changed. Each one
 * checks the exact bytes it expects first and does nothing if they differ. */
#ifndef KPC_GAMEFIX_H
#define KPC_GAMEFIX_H
#include "proxy.h"
/* smoothPan: refresh playing sounds every 10 ms instead of 100. musicRate: Hz for the music
 * synthesizer, 0 = leave the game's request alone. */
void gamefix_install(const char *ini);
int  gamefix_client(BYTE *client);        /* 1 = applied, 0 = other code there */
int  gamefix_cshell(BYTE *cshell, int rate);
int  gamefix_turns(BYTE *client);         /* 1 = characters' turns are smoothed like their movement */
int gamefix_charselect(BYTE *cshell);      /* 1 = character select no longer skips a frame */
int gamefix_fonts(void);                   /* text drawn by Windows without smoothing; 1 = done */
int gamefix_quit(BYTE *cshell);            /* 1 = closing the menus no longer writes to freed memory */
int gamefix_flares(BYTE *cshell);          /* 1 = a flare behind a wall no longer shows through it */
int gamefix_twice(BYTE *client);           /* 1 = the engine no longer stops the program when an object is taken away twice */
int gamefix_spawner(BYTE *object);         /* 1 = a spawner's top no longer spins wildly after loading a game */
int gamefix_lightning(BYTE *cshell);       /* 1 = no lightning to the middle of the level when its target is missing */
int gamefix_crosshair(BYTE *cshell, const char *game, const char *name);   /* pictures of set 2 from interface\crosshairs\<name>; 0 = left as it is */
int gamefix_triangle(BYTE *cshell, const char *game);      /* the triangle's missing picture; 0 = left as it is */
int gamefix_menus(BYTE *cshell, const char *crosshair);     /* the option pages: 1 texts + 2 mouse wheel + 4 joystick page + 8 crosshair list; 15 = all */
int gamefix_nomusic(BYTE *cshell);         /* 1 = the game starts without music (Wine, Proton) */
#endif
