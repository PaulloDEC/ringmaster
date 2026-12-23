/* The installer's window (setup.c). */
#ifndef RM_SETUP_H
#define RM_SETUP_H
#include <windows.h>
/* Before the launcher opens. Returns 1: go on to the launcher (g_game is the game's folder); 0: this program is done. */
int setup_run(HINSTANCE inst, const char *cmd, const char *exe);
/* "Remove Ringmaster": asks, puts the original files back. 1 = done, close the launcher */
int setup_remove(HWND owner);
void ui_keep_edge(HWND h);                   /* a control with an outline or a scroll bar, for the Steam Deck (launcher.c) */
int ui_face(LOGFONTA *lf);                  /* face and smoothing for all of Ringmaster's windows (launcher.c) */
#endif
