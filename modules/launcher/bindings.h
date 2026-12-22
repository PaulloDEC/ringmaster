/* Ringmaster launcher: key, mouse and controller bindings.
 *
 * The game keeps its bindings as console commands at the end of autoexec.cfg (and of the player
 * profile, which it replays over autoexec.cfg):
 *     AddAction Forward 0
 *     enabledevice "##keyboard"
 *     rangebind "##keyboard" "W" 0.000000 0.000000 "Forward"
 * rangebind clears the key first and then adds what follows (client.exe 0x1cbd020), so the last
 * line for a key wins. See docs/findings.md, "Bindings" and "Controllers". */
#ifndef RM_BINDINGS_H
#define RM_BINDINGS_H
#include "textfile.h"

/* an input: one key, mouse button, wheel direction or controller button */
enum { IN_NONE = -1, IN_MOUSE = 0x100, IN_WHEEL_UP = 0x110, IN_WHEEL_DOWN = 0x111, IN_PAD = 0x200, IN_OTHER = 0x1000 };
/* keys are their DirectInput code; IN_MOUSE + 0..4; IN_PAD + PB_*; IN_OTHER + n: a name in the
   file that this launcher doesn't know (kept, shown, and replaceable) */

typedef struct { const char *cmd, *label, *group; } BindAction;
extern const BindAction k_actions[];
extern const int k_nactions;
#define BIND_COLS 3          /* 0, 1 = keyboard / mouse, 2 = controller */

/* main = the file whose bindings apply in play; def = default.cfg; ini = the launcher's own copy
   of the controller layout as "n=Command" pairs, or NULL (see bindings_pad_layout) */
void bindings_load(const TextFile *main, const TextFile *def, const char *padlayout, int pad_on);
void bindings_also(const TextFile *t);                 /* a file the game reads between default.cfg and main, or NULL; call before bindings_load */
void bindings_ps_names(int on);                        /* input_name: Cross, Circle... instead of A, B... */
void bindings_pad_on(const char *layout);              /* controller switched on: make sure it has a layout */
int  bindings_get(int action, int col);              /* the input in a cell, or IN_NONE */
int  bindings_extra(int action, int *out, int max);  /* further keys beyond the two shown */
int  bindings_owner(int input, int except);          /* the action using this input, or -1 */
void bindings_set(int action, int col, int input);   /* moves the input here; IN_NONE clears */
void bindings_reset_keys(int original);              /* keyboard and mouse: Ringmaster's layout, or as default.cfg has them */
void bindings_reset_pad(void);                       /* Ringmaster's controller layout */
int  bindings_have_defaults(void);                   /* default.cfg has bindings to go back to */
int  bindings_dirty(void);                           /* the player changed something */
int  bindings_pending(void);                         /* first-time controller layout still to be written */
int  bindings_needs(const TextFile *t);              /* would bindings_apply change this file? */
int  bindings_apply(TextFile *t);                    /* write the changes into a file; lines changed */
void bindings_pad_layout(char *out, int len);
int  bindings_in_file(const TextFile *t);            /* number of keyboard / mouse binding lines */
void input_name(int input, char *out, int len);
#endif
