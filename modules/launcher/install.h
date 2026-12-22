/* Ringmaster's installer: what is in a game folder, bringing it to 1.13 + Ringmaster, and undoing that.
 * No windows here; setup.c is the window. Reasoning: docs/installer.md.
 *
 * The files travel in a pack added to the end of Ringmaster.exe by tools/make_release.py. Without one
 * (test builds) Ringmaster.exe is only the launcher. */
#ifndef RM_INSTALL_H
#define RM_INSTALL_H
#include <windows.h>
#include <stdint.h>

typedef struct {
    char path[64];              /* in the game folder */
    uint32_t kind, size, packed, off;
    uint8_t sha[32];            /* as installed */
    uint8_t sha10[32];          /* the file of US 1.0; zeros = 1.0 has none */
    uint8_t alt[32];            /* also official 1.13 (CLIENT.EXE without the frame-time fix, the original d3d.ren) */
} PackFile;
enum { PK_OFFICIAL = 1, PK_RINGMASTER, PK_INI /* only if there is none */, PK_BASE /* must be there already; no data */ };

typedef enum {
    GS_NONE,        /* no game here */
    GS_NODATA,      /* the game without psycho.rez, its main data */
    GS_FOREIGN,     /* psycho.rez isn't the US one */
    GS_BROKEN,      /* files missing that the update doesn't contain (list) */
    GS_10,          /* US 1.0 */
    GS_MIXED,       /* the right data, program files that are neither all 1.0 nor all 1.13 (1.1, fan patches, a stopped update) */
    GS_113,         /* US 1.13, Ringmaster absent or another version */
    GS_READY        /* nothing to do */
} GameState;

typedef enum { DO_ADD, DO_REPLACE, DO_MOVE } Action;
typedef struct { char path[MAX_PATH]; int act; const PackFile *f; /* NULL for DO_MOVE and Ringmaster.exe */ } Step;
#define MAX_STEPS 128
typedef struct {
    GameState st;
    int nsteps; Step step[MAX_STEPS];
    int unknown;                /* program files of no known version */
    int had_rm;                 /* Ringmaster's renderer is there */
    int missing_media;          /* music and movie files missing or of another size */
    char list[2048];            /* files the state is about, one a line */
} Scan;

typedef void (*Progress)(int percent, const char *what);

extern const PackFile *g_pack; extern int g_npack; extern uint32_t g_pack_build; extern char g_pack_version[32];
int  pack_open(const char *exe);                       /* 1 if this exe carries a pack */

void inst_scan(const char *dir, Scan *s, Progress pr);
int  inst_find(char *dir, int len);                    /* the game anywhere usual: the original launcher's registry entry, common folders */
int  inst_is_game(const char *dir);                    /* looks like the game's folder */
int  inst_writable(const char *dir);
int  inst_apply(const char *dir, const Scan *s, Progress pr, char *err, int errlen);   /* all of it, or nothing */
int  inst_can_undo(const char *dir);
int  inst_undo(const char *dir, char *err, int errlen);
int  inst_done_build(const char *dir);                 /* pack build this folder was last brought to; 0 = never */
void inst_set_done(const char *dir);
int  inst_virtualstore(const char *dir, char *err, int errlen);  /* brings back files Windows kept elsewhere for an unwritable folder: how many */
extern int inst_test_fail;                             /* tests: fail at this step */
#endif
