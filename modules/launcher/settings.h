/* Ringmaster launcher: the settings table and the files behind it.
 * See docs/launcher-spec.md and docs/settings-audit.md. */
#ifndef RM_SETTINGS_H
#define RM_SETTINGS_H

#define RM_VAL 96

typedef enum { TAB_DISPLAY, TAB_GRAPHICS, TAB_SOUND, TAB_CONTROLS, TAB_BINDINGS, TAB_GAME, TAB_CHECK, TAB_TESTING, TAB_COUNT,
               TAB_HIDDEN = -1 } Tab;

typedef enum {
    ST_CHECK,   /* choices "on|off" (values written for checked / unchecked) */
    ST_COMBO,   /* choices "value=Label|value=Label..." */
    ST_NUMBER,  /* edit box; minv..maxv */
    ST_RES,     /* resolution: key = width variable, key2 = height variable */
    ST_MONITOR, /* monitor: Windows device name ("\\\\.\\DISPLAY2"), "" = the primary monitor */
    ST_NOTE     /* text only */
} SType;

typedef enum { SRC_NONE, SRC_AUTOEXEC, SRC_REN, SRC_PROXY, SRC_SELF } Src;

enum {
    F_LATER    = 1,   /* shown disabled: needs renderer work first */
    F_REQUIRED = 2,   /* must have its default value: listed as a problem otherwise */
    F_STALE    = 4,   /* hidden setting that should be at its default (dead or duplicated) */
    F_FLOAT    = 8,   /* number with decimals */
    F_3DSIZE   = 16,  /* a 3D resolution: the list shows the size each choice gives */
    F_ADVANCED = 32,  /* only shown with "Show advanced options"; the Testing tab only with -testing */
};

typedef struct {
    int tab;
    const char *group;      /* group box title; a new title starts a new group */
    const char *label;
    const char *help;       /* tooltip and Check-tab explanation */
    Src src;
    const char *section;    /* ini section */
    const char *key;        /* variable or ini key */
    const char *key2;       /* second key (resolution height) */
    SType type;
    const char *def;        /* default; NULL for ST_RES = the monitor's resolution */
    const char *choices;
    double minv, maxv;
    int flags;
    /* runtime */
    char file_val[RM_VAL];  /* as found in the file ("" if absent) */
    char file_val2[RM_VAL];
    int present;
    char ae_val[RM_VAL];    /* autoexec.cfg's value when a profile file is in use */
    char ae_val2[RM_VAL];
    int ae_present;
    int sync;               /* write autoexec.cfg too even if unchanged (Check tab fix) */
    char cur[RM_VAL];       /* current value, maybe not saved yet */
    char cur2[RM_VAL];
    char defbuf[RM_VAL], defbuf2[RM_VAL];
} Setting;

extern Setting g_settings[];
extern int g_nsettings;

/* game folder (no trailing backslash) */
extern char g_game[260];

const char *src_file(Src s);                 /* file name for a source */
void settings_set_monitor_default(int w, int h);
int  settings_load(void);                    /* read all files; returns 0 if autoexec.cfg is missing */
int  settings_new_autoexec(void);            /* a game that never ran has no autoexec.cfg: make one with every default */
int  settings_dirty(void);                   /* unsaved changes? */
int  settings_save(char *err, int errlen);   /* back up and write changed values; 1 on success */
int  controller_on(void);
int  settings_upkeep(void);                  /* bindings to bring up to date before the game starts (see settings.c) */
void settings_new_session(void);             /* next save gets a new backup folder */
int  val_equal(const char *a, const char *b);
const char *setting_default(const Setting *s);
const char *setting_default2(const Setting *s);
#define CROSSHAIR_KEY "Crosshair"           /* dinput_proxy.ini [Game]: a folder in interface\\crosshairs, used when c_Crosshair is 2 */
Setting *crosshair_folder(void);
int  setting_differs(const Setting *s);      /* current value differs from the default */
void setting_reset(Setting *s);

/* Check tab */
typedef struct {
    int kind;               /* 0 changed from default, 1 problem (fixable), 2 problem (not fixable), 3 info */
    char what[160], file[48], cur[RM_VAL], want[RM_VAL];
    char why[256];
    int setting;            /* index into g_settings, or -1 */
    int sync_fix;           /* the fix copies the profile's value into autoexec.cfg */
    int cfg_line;           /* default.cfg line to remove, or -1 */
    int bin_fix;            /* the fix applies the binary patch (binpatches/) */
} CheckRow;
int  checks_run(CheckRow *rows, int max);
void checks_fix(const CheckRow *r);          /* fix or reset one row (pending until saved) */
extern int g_cfg_fix_pending;                /* default.cfg lines to comment out at the next save */
extern int g_bin_fix_pending;                /* binary patch to apply at the next save */

/* the active profile (c_ProfileName): the game replays profiles\<name>.cfg over autoexec.cfg
   when the profile is picked, so the launcher reads its values and writes both files */
extern char g_profile[64];
int profile_in_use(void);

/* launching */
int  build_command_line(char *out, int len);
int  missing_game_file(char *name, int len); /* 1 if a required game file is missing */
void module_versions(char *ren, int rlen, char *proxy, int plen);

/* the launcher's own settings (ringmaster.ini) */
int  self_get_int(const char *key, int def);
void self_set_int(const char *key, int v);

#endif
