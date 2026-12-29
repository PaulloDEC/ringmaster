/* See bindings.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "bindings.h"
#include "../dinput/keynames.h"
#include "../dinput/padlogic.h"

/* The game's own list (cshell 0x20118c88) and groups (0x20119cf0), without the ones its menu hides
   (SpecialMove, Pose) and the cheat / debug commands. */
const BindAction k_actions[] = {
    { "Forward", "Move forward", "Movement" }, { "Backward", "Move back", "Movement" },
    { "StrafeLeft", "Step left", "Movement" }, { "StrafeRight", "Step right", "Movement" },
    { "Left", "Turn left", "Movement" }, { "Right", "Turn right", "Movement" },
    { "Jump", "Jump", "Movement" }, { "Duck", "Crouch / swim down", "Movement" }, { "MoveUp", "Swim up", "Movement" },
    { "Slow", "Walk (hold)", "Movement" }, { "WalkRunToggle", "Walk / run switch", "Movement" },
    { "Strafe", "Strafe (hold)", "Movement" }, { "LookUp", "Look up", "Movement" }, { "LookDown", "Look down", "Movement" },
    { "Fire", "Attack", "Actions" }, { "Use", "Use / open", "Actions" },
    { "Use_Inventory_Item", "Use selected item", "Actions" },
    { "NextInv", "Next item", "Actions" }, { "PrevInv", "Previous item", "Actions" },
    { "UseJackInTheBox", "Use Jack-in-the-box", "Actions" }, { "UseHawkEyes", "Use Hawk Eyes", "Actions" },
    { "UseRageOrb", "Use Rage Orb", "Actions" }, { "UseCrystalBall", "Use Crystal Ball", "Actions" },
    { "NextWeapon", "Next weapon", "Weapons" }, { "PrevWeapon", "Previous weapon", "Weapons" },
    { "Weapon_1", "Weapon 1", "Weapons" }, { "Weapon_2", "Weapon 2", "Weapons" }, { "Weapon_3", "Weapon 3", "Weapons" },
    { "Weapon_4", "Weapon 4", "Weapons" }, { "Weapon_5", "Weapon 5", "Weapons" }, { "Weapon_6", "Weapon 6", "Weapons" },
    { "QuickSave", "Quick save", "Game" }, { "QuickLoad", "Quick load", "Game" },
    { "SaveGame", "Save game", "Game" }, { "LoadGame", "Load game", "Game" }, { "Help", "Help", "Game" },
    { "IncreaseHudDisplayLevel", "More HUD", "Display" }, { "DecreaseHudDisplayLevel", "Less HUD", "Display" },
    { "Toggle_Inventory_Display", "Inventory", "Display" }, { "Toggle_Health_Display", "Health", "Display" },
    { "Toggle_Ammo_Display", "Ammo", "Display" }, { "Toggle_Armor_Display", "Armour", "Display" },
    { "Toggle_Weapons_Display", "Weapons", "Display" }, { "Toggle_State_Display", "Player state", "Display" },
    { "Toggle_Clue_Display", "Clues", "Display" }, { "Toggle_Score_Display", "Score", "Display" },
    { "Toggle_Time_Display", "Time", "Display" }, { "Toggle_Stats_Display", "Stats", "Display" },
};
const int k_nactions = sizeof k_actions / sizeof k_actions[0];

static const struct { int pb; const char *cmd; } k_pad_default[] = {
    { PB_LUP, "Forward" }, { PB_LDOWN, "Backward" }, { PB_LLEFT, "StrafeLeft" }, { PB_LRIGHT, "StrafeRight" },
    { PB_LTILT, "Slow" },
    { PB_RT, "Fire" }, { PB_A, "Jump" }, { PB_A, "MoveUp" }, { PB_B, "Duck" }, { PB_X, "Use" }, { PB_Y, "Use_Inventory_Item" },
    { PB_RB, "UseJackInTheBox" }, { PB_LB, "UseRageOrb" }, { PB_LS, "WalkRunToggle" },
    { PB_DLEFT, "PrevWeapon" }, { PB_DRIGHT, "NextWeapon" }, { PB_DUP, "UseHawkEyes" }, { PB_DDOWN, "UseCrystalBall" },
    { PB_BACK, "Toggle_Clue_Display" },                                    /* LT is free (PaulloDEC, 22 Dec) */
};

/* Ringmaster's keys, on top of default.cfg's (PaulloDEC, 22 Dec): WASD instead of the original's ESDF, and what that moves.
   NULL = the key does nothing. PaulloDEC's own layout. */
static const struct { int in; const char *cmd; } k_key_default[] = {
    { 0x11, "Forward" }, { 0x1F, "Backward" }, { 0x1E, "StrafeLeft" }, { 0x20, "StrafeRight" },           /* W S A D */
    { 0x12, "MoveUp" }, { 0x10, "UseHawkEyes" }, { 0x13, "UseRageOrb" }, { 0x22, "UseJackInTheBox" },     /* E Q R G */
    { IN_WHEEL_DOWN, "NextWeapon" }, { IN_WHEEL_UP, "PrevWeapon" }, { IN_MOUSE + 2, "Use_Inventory_Item" },
    { 0x21, "Use" }, { 0x1D, "Duck" }, { 0x23, "Help" },                                                  /* F, Left Ctrl, H */
    { 201, "LookUp" }, { 209, "LookDown" }, { 13, "IncreaseHudDisplayLevel" }, { 12, "DecreaseHudDisplayLevel" },  /* PgUp PgDn = - */
    { 0x2D, NULL }, { 0x2C, NULL }, { 200, NULL }, { 208, NULL }, { 78, NULL }, { 74, NULL },             /* X Z up down num+ num- */
};

/* ------------------------------------------------------------ the table */
enum { D_KEY, D_MOUSE, D_PAD, D_NDEV };
static const char *const k_dev[D_NDEV] = { "##keyboard", "##mouse", "##joystick" };
enum { ID_UNKNOWN = -1, ID_WHEEL = 5, ID_MOUSE_AXIS = 6, ID_AXIS = 100 };

#define MAX_E 6
typedef struct {
    int dev, id; char name[64];                         /* name as the file spells it */
    int n; struct { float lo, hi; char act[32]; } e[MAX_E];
    int dirty;
} Trig;
static Trig *g_t; static int g_nt, g_ct;
static Trig *g_def; static int g_ndef;                  /* default.cfg's */
static Trig *g_also; static int g_nalso, g_calso;     /* spellings in autoexec.cfg when g_t is a profile's */
static int g_ps;                                      /* show PlayStation button names */
static int (*g_cell)[BIND_COLS];
static int g_dirty, g_pend;

static int ieq(const char *a, const char *b)
{
    while (*a && *b) if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    return *a == *b;
}
static int ibegins(const char *s, const char *p) { while (*p) if (tolower((unsigned char)*s++) != tolower((unsigned char)*p++)) return 0; return 1; }

/* "a" b "c d" -> words; quotes removed */
static int words(const char *s, char w[][96], int max)
{
    int n = 0;
    while (n < max) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || (s[0] == '/' && s[1] == '/')) break;
        int k = 0;
        if (*s == '"') { s++; while (*s && *s != '"') { if (k < 95) w[n][k++] = *s; s++; } if (*s) s++; }
        else while (*s && *s != ' ' && *s != '\t') { if (k < 95) w[n][k++] = *s; s++; }
        w[n++][k] = 0;
    }
    return n;
}

static int dev_of(const char *s)
{
    if (ieq(s, "##keyboard") || ieq(s, "Keyboard")) return D_KEY;
    if (ieq(s, "##mouse") || ieq(s, "Mouse")) return D_MOUSE;
    if (ieq(s, "##joystick") || ieq(s, "Ringmaster Controller")) return D_PAD;
    return -1;
}

static int all_digits(const char *s) { if (!*s) return 0; for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0; return 1; }

static int id_of(int dev, const char *nm)
{
    int num = nm[0] == '#' && nm[1] == '#' && all_digits(nm + 2) ? atoi(nm + 2) : -1;
    const char *s = nm[0] == '#' && nm[1] == '#' ? nm + 2 : nm;
    if (dev == D_KEY) {
        if (num >= 0) return num;
        for (int i = 0; i < N_KEY_NAMES; i++) if (ieq(k_key_names[i].name, nm)) return k_key_names[i].dik;
        return ID_UNKNOWN;
    }
    if (dev == D_MOUSE) {
        if (num >= 3 && num <= 7) return num - 3;                     /* DirectInput mouse objects: 0-2 axes, 3.. buttons */
        if (num == 2 || ieq(s, "z-axis") || ieq(s, "Z axis") || ieq(s, "Wheel")) return ID_WHEEL;
        if (num == 0 || ieq(s, "x-axis") || ieq(s, "X axis")) return ID_MOUSE_AXIS;
        if (num == 1 || ieq(s, "y-axis") || ieq(s, "Y axis")) return ID_MOUSE_AXIS + 1;
        if (ibegins(s, "button ") && all_digits(s + 7)) { int b = atoi(s + 7); return b < 5 ? b : ID_UNKNOWN; }
        if (ieq(s, "Left Mouse Button")) return 0;
        if (ieq(s, "Right Mouse Button")) return 1;
        if (ieq(s, "Middle Mouse Button")) return 2;
        return ID_UNKNOWN;
    }
    if (ieq(nm, PAD_AXIS_X)) return ID_AXIS;
    if (ieq(nm, PAD_AXIS_Y)) return ID_AXIS + 1;
    for (int i = 0; i < PB_COUNT; i++) if (ieq(nm, pad_button_name[i])) return i;
    return ID_UNKNOWN;
}

/* a line that sets a trigger's bindings? */
static int parse_line(const char *line, Trig *t)
{
    static char w[64][96];
    const char *p = line; while (*p == ' ' || *p == '\t') p++;
    if (tolower((unsigned char)*p) != 'r' && tolower((unsigned char)*p) != 'b' && *p != '"') return 0;
    int n = words(line, w, 64);
    if (n < 3) return 0;
    int range = ieq(w[0], "rangebind");
    if (!range && !ieq(w[0], "bind")) return 0;
    int dev = dev_of(w[1]);
    if (dev < 0) return 0;
    memset(t, 0, sizeof *t);
    t->dev = dev; snprintf(t->name, sizeof t->name, "%.63s", w[2]); t->id = id_of(dev, w[2]);
    if (range) {
        for (int i = 3; i + 2 < n && t->n < MAX_E; i += 3) {
            if (!w[i + 2][0]) continue;
            t->e[t->n].lo = (float)atof(w[i]); t->e[t->n].hi = (float)atof(w[i + 1]);
            snprintf(t->e[t->n++].act, 32, "%.31s", w[i + 2]);
        }
    } else for (int i = 3; i < n && t->n < MAX_E; i++) if (w[i][0]) snprintf(t->e[t->n++].act, 32, "%.31s", w[i]);
    return 1;
}

static int same_trig(const Trig *a, const Trig *b)
{
    return a->dev == b->dev && (a->id != ID_UNKNOWN || b->id != ID_UNKNOWN ? a->id == b->id : ieq(a->name, b->name));
}

static void parse_file(const TextFile *f, Trig **arr, int *n, int *cap)
{
    for (int i = 0; f && i < f->n; i++) {
        Trig t;
        if (!parse_line(f->line[i], &t)) continue;
        int k; for (k = 0; k < *n; k++) if (same_trig(&(*arr)[k], &t)) break;
        if (k == *n) {
            if (*n == *cap) { *cap = *cap ? *cap * 2 : 128; *arr = realloc(*arr, sizeof(Trig) * *cap); }
            (*n)++;
        }
        (*arr)[k] = t;
    }
}

int bindings_in_file(const TextFile *f)
{
    int c = 0; Trig t;
    for (int i = 0; f && i < f->n; i++) c += parse_line(f->line[i], &t) && t.dev != D_PAD;
    return c;
}

static Trig *find_trig(int dev, int id)
{
    for (int i = 0; i < g_nt; i++) if (g_t[i].dev == dev && g_t[i].id == id) return &g_t[i];
    return NULL;
}

static Trig *get_trig(int dev, int id)
{
    Trig *t = find_trig(dev, id);
    if (t) return t;
    if (g_nt == g_ct) { g_ct = g_ct ? g_ct * 2 : 128; g_t = realloc(g_t, sizeof(Trig) * g_ct); }
    t = &g_t[g_nt++]; memset(t, 0, sizeof *t);
    t->dev = dev; t->id = id;
    /* spelling. The engine finds an existing trigger by the name it was typed with or by its
       DirectInput name (client.exe 0x1cd5220), so "W" replaces an earlier "##17" but "##17" doesn't
       replace an earlier "W": the key would do both. So: as the last file read before this one has
       it (autoexec.cfg, when a profile is in use), then as default.cfg has it, then the key's
       number, which works in any language */
    for (int i = 0; i < g_nalso; i++) if (g_also[i].dev == dev && g_also[i].id == id) { snprintf(t->name, sizeof t->name, "%s", g_also[i].name); return t; }
    for (int i = 0; i < g_ndef; i++) if (g_def[i].dev == dev && g_def[i].id == id) { snprintf(t->name, sizeof t->name, "%s", g_def[i].name); return t; }
    if (dev == D_KEY) snprintf(t->name, sizeof t->name, "##%d", id);
    else if (dev == D_MOUSE) { if (id == ID_WHEEL) strcpy(t->name, "Wheel"); else snprintf(t->name, sizeof t->name, "Button %d", id); }
    else snprintf(t->name, sizeof t->name, "%s", id >= ID_AXIS ? (id == ID_AXIS ? PAD_AXIS_X : PAD_AXIS_Y) : pad_button_name[id]);
    return t;
}

/* ------------------------------------------------------------ inputs <-> triggers */
static int input_trig(int in, int *dev, int *id)
{
    if (in >= 0 && in < IN_MOUSE) { *dev = D_KEY; *id = in; return 1; }
    if (in >= IN_MOUSE && in < IN_MOUSE + 5) { *dev = D_MOUSE; *id = in - IN_MOUSE; return 1; }
    if (in == IN_WHEEL_UP || in == IN_WHEEL_DOWN) { *dev = D_MOUSE; *id = ID_WHEEL; return 1; }
    if (in >= IN_PAD && in < IN_PAD + PB_COUNT) { *dev = D_PAD; *id = in - IN_PAD; return 1; }
    return 0;
}
static int entry_input(const Trig *t, int e)
{
    if (t->id == ID_UNKNOWN) return IN_OTHER + (int)(t - g_t);
    if (t->dev == D_KEY) return t->id;
    if (t->dev == D_MOUSE) {
        if (t->id < 5) return IN_MOUSE + t->id;
        if (t->id == ID_WHEEL) return t->e[e].lo + t->e[e].hi >= 0 ? IN_WHEEL_UP : IN_WHEEL_DOWN;
        return IN_NONE;                                                /* the look axes */
    }
    return t->id < PB_COUNT ? IN_PAD + t->id : IN_NONE;
}

void bindings_ps_names(int on) { g_ps = on; }

void input_name(int in, char *out, int len)
{
    static const char *const mouse[] = { "Left mouse", "Right mouse", "Middle mouse", "Mouse 4 (side)", "Mouse 5 (side)" };
    static const char *const pad[PB_COUNT] = { "A", "B", "X", "Y", "LB", "RB", "Back", "Start", "Left stick click", "Right stick click",
        "LT", "RT", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Move stick up", "Move stick down", "Move stick left",
        "Move stick right", "Move stick, gentle tilt", "Look stick up", "Look stick down", "Look stick left", "Look stick right" };
    static const char *const ps[12] = { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "Share / Create", "Options", "L3", "R3", "L2", "R2" };
    out[0] = 0;
    if (in == IN_NONE) return;
    if (in >= IN_OTHER) { if (in - IN_OTHER < g_nt) snprintf(out, len, "%s", g_t[in - IN_OTHER].name); return; }
    if (in == IN_WHEEL_UP) { snprintf(out, len, "Wheel up"); return; }
    if (in == IN_WHEEL_DOWN) { snprintf(out, len, "Wheel down"); return; }
    if (g_ps && in >= IN_PAD && in < IN_PAD + 12) { snprintf(out, len, "%s", ps[in - IN_PAD]); return; }
    if (in >= IN_PAD) { snprintf(out, len, "%s", pad[in - IN_PAD]); return; }
    if (in >= IN_MOUSE) { snprintf(out, len, "%s", mouse[in - IN_MOUSE]); return; }
    for (int i = 0; i < N_KEY_NAMES; i++) if (k_key_names[i].dik == in) { snprintf(out, len, "%s", k_key_names[i].name); return; }
    snprintf(out, len, "Key %d", in);
}

/* ------------------------------------------------------------ cells */
static int find_action(const char *cmd) { for (int i = 0; i < k_nactions; i++) if (ieq(k_actions[i].cmd, cmd)) return i; return -1; }

static void fill_cells(void)
{
    if (!g_cell) g_cell = malloc(sizeof *g_cell * (size_t)k_nactions);
    for (int a = 0; a < k_nactions; a++) for (int c = 0; c < BIND_COLS; c++) g_cell[a][c] = IN_NONE;
    for (int i = 0; i < g_nt; i++) for (int e = 0; e < g_t[i].n; e++) {
        int a = find_action(g_t[i].e[e].act), in = entry_input(&g_t[i], e);
        if (a < 0 || in == IN_NONE) continue;
        if (g_t[i].dev == D_PAD) { if (g_cell[a][2] == IN_NONE) g_cell[a][2] = in; }
        else if (g_cell[a][0] == IN_NONE) g_cell[a][0] = in;
        else if (g_cell[a][1] == IN_NONE) g_cell[a][1] = in;
    }
}

int bindings_get(int a, int col) { return g_cell[a][col]; }

int bindings_extra(int a, int *out, int max)
{
    int n = 0;
    for (int i = 0; i < g_nt; i++) for (int e = 0; e < g_t[i].n; e++) {
        int in = entry_input(&g_t[i], e);
        if (in == IN_NONE || find_action(g_t[i].e[e].act) != a) continue;
        if (in == g_cell[a][0] || in == g_cell[a][1] || in == g_cell[a][2]) continue;
        if (n < max) out[n++] = in;
    }
    return n;
}

int bindings_owner(int in, int except)
{
    for (int i = 0; i < g_nt; i++) for (int e = 0; e < g_t[i].n; e++) {
        int a = find_action(g_t[i].e[e].act);
        if (entry_input(&g_t[i], e) == in && a >= 0 && a != except) return a;
    }
    return -1;
}

/* take an input away from one action (or from every action: a = -1) */
static void unbind(int in, int a)
{
    for (int i = 0; i < g_nt; i++) for (int e = 0; e < g_t[i].n; e++) {
        if (entry_input(&g_t[i], e) != in || (a >= 0 && find_action(g_t[i].e[e].act) != a)) continue;
        memmove(&g_t[i].e[e], &g_t[i].e[e + 1], sizeof g_t[i].e[0] * (size_t)(g_t[i].n - e - 1));
        g_t[i].n--; e--; g_t[i].dirty = 1;
    }
    for (int k = 0; k < k_nactions; k++) if (a < 0 || a == k) for (int c = 0; c < BIND_COLS; c++) if (g_cell[k][c] == in) g_cell[k][c] = IN_NONE;
}

static void bind_input(int in, const char *cmd)
{
    int dev, id;
    if (!input_trig(in, &dev, &id)) return;
    Trig *t = get_trig(dev, id);
    if (t->n >= MAX_E) return;
    /* the ranges the game's own wheel option uses (cshell 0x20024826) */
    t->e[t->n].lo = in == IN_WHEEL_UP ? 10.0f : in == IN_WHEEL_DOWN ? -120.0f : 0;
    t->e[t->n].hi = in == IN_WHEEL_UP ? 120.0f : in == IN_WHEEL_DOWN ? -10.0f : 0;
    snprintf(t->e[t->n++].act, 32, "%s", cmd);
    t->dirty = 1;
}

void bindings_set(int a, int col, int in)
{
    int old = g_cell[a][col];
    if (old == in) return;
    if (old != IN_NONE) unbind(old, a);
    if (in != IN_NONE) { unbind(in, -1); bind_input(in, k_actions[a].cmd); }
    g_cell[a][col] = in;
    if (col < 2 && g_cell[a][0] == IN_NONE) {             /* keep the first column filled */
        g_cell[a][0] = g_cell[a][1]; g_cell[a][1] = IN_NONE;
        int x; if (bindings_extra(a, &x, 1)) { if (g_cell[a][0] == IN_NONE) g_cell[a][0] = x; else g_cell[a][1] = x; }
    }
    g_dirty = 1;
}

/* ------------------------------------------------------------ whole layouts */
int bindings_have_defaults(void) { for (int i = 0; i < g_ndef; i++) if (g_def[i].dev != D_PAD && g_def[i].n) return 1; return 0; }

void bindings_reset_keys(int original)
{
    if (!bindings_have_defaults()) return;
    for (int i = 0; i < g_nt; i++) {
        if (g_t[i].dev == D_PAD || (g_t[i].dev == D_MOUSE && g_t[i].id >= ID_MOUSE_AXIS)) continue;    /* look axes stay */
        g_t[i].n = 0; g_t[i].dirty = 1;
    }
    for (int i = 0; i < g_ndef; i++) {
        const Trig *d = &g_def[i];
        if (d->dev == D_PAD || (d->dev == D_MOUSE && d->id >= ID_MOUSE_AXIS) || d->id == ID_UNKNOWN) continue;
        Trig *t = get_trig(d->dev, d->id);
        t->n = d->n; memcpy(t->e, d->e, sizeof t->e); t->dirty = 1;
    }
    const int nk = sizeof k_key_default / sizeof k_key_default[0];
    for (int i = 0; !original && i < nk; i++) { int dev, id; if (input_trig(k_key_default[i].in, &dev, &id)) { Trig *t = get_trig(dev, id); t->n = 0; t->dirty = 1; } }
    for (int i = 0; !original && i < nk; i++) if (k_key_default[i].cmd) bind_input(k_key_default[i].in, k_key_default[i].cmd);
    fill_cells();
    g_dirty = 1;
}

static void pad_clear(void) { for (int i = 0; i < g_nt; i++) if (g_t[i].dev == D_PAD) { g_t[i].n = 0; g_t[i].dirty = 1; } }
static void pad_axes(void)
{
    static const char *const act[2] = { "AxisYaw", "AxisPitch" };
    for (int a = 0; a < 2; a++) {
        Trig *t = get_trig(D_PAD, ID_AXIS + a);
        if (t->n == 1 && ieq(t->e[0].act, act[a])) continue;
        t->n = 1; t->e[0].lo = t->e[0].hi = 0; strcpy(t->e[0].act, act[a]); t->dirty = 1;
    }
}

void bindings_reset_pad(void)
{
    pad_clear(); pad_axes();
    for (unsigned i = 0; i < sizeof k_pad_default / sizeof k_pad_default[0]; i++) bind_input(IN_PAD + k_pad_default[i].pb, k_pad_default[i].cmd);
    fill_cells();
    g_dirty = 1;
}

void bindings_pad_layout(char *out, int len)
{
    int n = 0; out[0] = 0;
    for (int b = 0; b < PB_COUNT; b++) {
        Trig *t = find_trig(D_PAD, b);
        for (int e = 0; t && e < t->n && n < len - 48; e++) n += snprintf(out + n, (size_t)(len - n), "%s%d=%s", n ? "," : "", b, t->e[e].act);
    }
    if (!n) snprintf(out, (size_t)len, "none");
}

/* does the table's controller part equal this saved layout? if not, make it so */
static int pad_from_layout(const char *s)
{
    char now[1024]; bindings_pad_layout(now, sizeof now);
    if (!strcmp(now, s)) return 0;
    pad_clear();
    while (*s) {
        int b = atoi(s); const char *eq = strchr(s, '='); if (!eq) break;
        const char *e = strchr(eq, ','); size_t l = e ? (size_t)(e - eq - 1) : strlen(eq + 1);
        char cmd[32]; if (l > 31) l = 31;
        memcpy(cmd, eq + 1, l); cmd[l] = 0;
        if (b >= 0 && b < PB_COUNT && find_action(cmd) >= 0) bind_input(IN_PAD + b, cmd);
        if (!e) break;
        s = e + 1;
    }
    return 1;
}

/* ------------------------------------------------------------ load */
/* The launcher keeps its own copy of the controller layout and puts it back if the game lost it: the
   game drops the lines of a device that wasn't there (controller switched off for a while), and its
   own key menu clears every binding of an action it changes. No copy and no lines: the first time. */
void bindings_pad_on(const char *layout)
{
    int have = 0, was = g_dirty;
    for (int i = 0; i < g_nt; i++) if (g_t[i].dev == D_PAD && g_t[i].id != ID_UNKNOWN && g_t[i].id < ID_AXIS && g_t[i].n) have = 1;
    if (layout && layout[0]) pad_from_layout(layout);
    else if (!have) bindings_reset_pad();
    pad_axes();
    fill_cells();
    g_dirty = was;
    for (int i = 0; i < g_nt; i++) if (g_t[i].dev == D_PAD && g_t[i].dirty) g_pend = 1;
}

void bindings_load(const TextFile *mainf, const TextFile *def, const char *padlayout, int pad_on)
{
    int cd = 0;
    g_nt = 0; free(g_def); g_def = NULL; g_ndef = 0; g_dirty = g_pend = 0;
    parse_file(def, &g_def, &g_ndef, &cd);
    if (!bindings_in_file(mainf)) parse_file(def, &g_t, &g_nt, &g_ct);
    parse_file(mainf, &g_t, &g_nt, &g_ct);
    for (int i = 0; i < g_nt; i++) g_t[i].dirty = 0;
    fill_cells();
    if (pad_on) bindings_pad_on(padlayout);
}

void bindings_also(const TextFile *t)
{
    free(g_also); g_also = NULL; g_nalso = g_calso = 0;
    if (t) parse_file(t, &g_also, &g_nalso, &g_calso);
}

int bindings_dirty(void) { return g_dirty; }
int bindings_pending(void) { return g_pend; }

/* ------------------------------------------------------------ write */
static void compose(const Trig *t, char *out, int len)
{
    int n = snprintf(out, (size_t)len, "rangebind \"%s\" \"%s\"", k_dev[t->dev], t->name);
    if (!t->n) snprintf(out + n, (size_t)(len - n), " 0.000000 0.000000 \"\"");       /* cleared, but remembered */
    for (int e = 0; e < t->n; e++) n += snprintf(out + n, (size_t)(len - n), " %f %f \"%s\"", t->e[e].lo, t->e[e].hi, t->e[e].act);
}

static int line_dev(const char *line, int *enable)
{
    static char w[4][96];
    int n = words(line, w, 3);
    if (n < 2) return -1;
    *enable = ieq(w[0], "enabledevice");
    if (!*enable && !ieq(w[0], "rangebind") && !ieq(w[0], "bind") && !ieq(w[0], "scale") && !ieq(w[0], "rangescale")) return -1;
    return dev_of(w[1]);
}

/* put a line into the device's block, making the block if the file has none */
static void add_to_block(TextFile *f, int dev, const char *s)
{
    int at = -1, en;
    for (int i = 0; i < f->n; i++) if (line_dev(f->line[i], &en) == dev) at = i;
    if (at < 0) {
        char b[64]; snprintf(b, sizeof b, "enabledevice \"%s\"", k_dev[dev]);
        at = f->n;
        while (at > 0 && !f->line[at - 1][0]) at--;
        tf_insert(f, at, b);
    }
    tf_insert(f, at + 1, s);
}

static int same_words(const char *a, const char *b)
{
    static char x[64][96], y[64][96];
    int n = words(a, x, 64), m = words(b, y, 64);
    if (n != m) return 0;
    for (int i = 0; i < n; i++) {
        char *ex, *ey; double dx = strtod(x[i], &ex), dy = strtod(y[i], &ey);
        if (ex != x[i] && !*ex && ey != y[i] && !*ey) { if (dx != dy) return 0; }
        else if (!ieq(x[i], y[i])) return 0;
    }
    return 1;
}

static int put_trig(TextFile *f, const Trig *t, int dry)
{
    char want[1024]; compose(t, want, sizeof want);
    int last = -1, n = 0; Trig o;
    for (int i = 0; i < f->n; i++) if (parse_line(f->line[i], &o) && same_trig(&o, t)) last = i;
    if (last >= 0) {
        /* keep this file's own spelling of the key */
        Trig k = *t; parse_line(f->line[last], &o); snprintf(k.name, sizeof k.name, "%s", o.name);
        compose(&k, want, sizeof want);
        if (!same_words(f->line[last], want)) { n++; if (!dry) tf_replace(f, last, want); }
    } else if (t->n || t->dev != D_PAD) { n++; if (!dry) add_to_block(f, t->dev, want); }
    return n;
}

static int put_axes(TextFile *f, int dry)
{
    static const char *const act[2] = { "AxisYaw", "AxisPitch" }, *const nm[2] = { PAD_AXIS_X, PAD_AXIS_Y };
    static char w[8][96];
    int n = 0;
    for (int a = 0; a < 2; a++) {
        /* actions with numbers of -10000 and below set a console variable of the action's name
           (client.exe 0x1cd534b), which is how the game reads these two */
        int found = 0, last = -1;
        for (int i = 0; i < f->n; i++) if (words(f->line[i], w, 3) >= 3 && ieq(w[0], "AddAction")) {
            last = i;
            if (ieq(w[1], act[a])) { found = 1; if (atoi(w[2]) > -10000) { n++; if (!dry) { char b[64]; snprintf(b, sizeof b, "AddAction %s %d", act[a], -10001 - a); tf_replace(f, i, b); } } }
        }
        if (!found) {
            n++;
            if (!dry) {
                if (last < 0) {      /* no actions in this file: before the first device */
                    int en, i; for (i = 0; i < f->n; i++) if (line_dev(f->line[i], &en) >= 0) break;
                    last = i - 1;
                }
                char b[64]; snprintf(b, sizeof b, "AddAction %s %d", act[a], -10001 - a);
                tf_insert(f, last + 1, b);
            }
        }
    }
    for (int a = 0; a < 2; a++) {
        Trig *t = find_trig(D_PAD, ID_AXIS + a);
        if (!t) continue;
        n += put_trig(f, t, dry);
        char want[96]; snprintf(want, sizeof want, "scale \"##joystick\" \"%s\" 0.001000", nm[a]);
        int at = -1, line = -1; Trig o;
        for (int i = 0; i < f->n; i++) {
            if (parse_line(f->line[i], &o) && o.dev == D_PAD && o.id == ID_AXIS + a) at = i;
            if (words(f->line[i], w, 4) >= 3 && ieq(w[0], "scale") && dev_of(w[1]) == D_PAD && ieq(w[2], nm[a])) line = i;
        }
        if (line >= 0 && line > at) { if (!same_words(f->line[line], want)) { n++; if (!dry) tf_replace(f, line, want); } }
        else { n++; if (!dry) tf_insert(f, at + 1, want); }
    }
    return n;
}

/* "rangebind" throws a trigger's old record away and starts a new one at scale 1 (client.exe 0x1cbd020, 0x1cd5550),
   so a mouse axis line here also undoes default.cfg's "scale" for it: the mouse is then 21.6 times too fast, menus
   too. The engine leaves the scale line out when it saves a scale of 1, so the loss stays. Each axis line must have
   its scale after it. */
static int put_mouse_scale(TextFile *f, int dry)
{
    static char w[8][96];
    int n = 0;
    for (int a = 0; a < 2; a++) {
        int at = -1, sc = -1; Trig o; char name[96] = "";
        for (int i = 0; i < f->n; i++) {
            if (parse_line(f->line[i], &o)) { if (o.dev == D_MOUSE && o.id == ID_MOUSE_AXIS + a && o.n) { at = i; snprintf(name, sizeof name, "%s", o.name); } }
            else if (words(f->line[i], w, 8) >= 4 && (ieq(w[0], "scale") || ieq(w[0], "rangescale")) && dev_of(w[1]) == D_MOUSE && id_of(D_MOUSE, w[2]) == ID_MOUSE_AXIS + a) sc = i;
        }
        if (at < 0 || sc > at) continue;
        n++;
        if (!dry) { char b[160]; snprintf(b, sizeof b, "scale \"##mouse\" \"%s\" 0.046250", name); tf_insert(f, at + 1, b); }
    }
    return n;
}

static int apply(TextFile *f, int dry)
{
    int n = 0, pad = 0;
    int had = bindings_in_file(f), keys = 0;
    for (int i = 0; i < g_nt; i++) if (g_t[i].dev != D_PAD && g_t[i].dirty) keys = 1;
    for (int i = 0; i < g_nt; i++) {
        const Trig *t = &g_t[i];
        if (t->dev == D_PAD) { pad = 1; continue; }
        /* the file's first key lines: write them all, since from then on a key it doesn't mention
           counts as cleared (below) */
        if (t->dirty || (keys && !had)) n += put_trig(f, t, dry);
    }
    if (pad && (g_dirty || g_pend)) {
        n += put_axes(f, dry);
        for (int i = 0; i < g_nt; i++) if (g_t[i].dev == D_PAD && g_t[i].id < ID_AXIS && g_t[i].dirty) n += put_trig(f, &g_t[i], dry);
    }
    /* A key that default.cfg binds but this file doesn't mention was cleared by the player: the game
       saves every binding it has. But default.cfg runs first at the next start and would bring it back
       (the game writes a cleared key once, then forgets it), so say so again. */
    if (had) {
        for (int i = 0; i < g_ndef; i++) {
            if (g_def[i].dev == D_PAD || !g_def[i].n || (g_def[i].dev == D_MOUSE && g_def[i].id >= ID_MOUSE_AXIS)) continue;
            Trig o; int there = 0;
            for (int k = 0; k < f->n && !there; k++) if (parse_line(f->line[k], &o) && same_trig(&o, &g_def[i])) there = 1;
            if (there) continue;
            Trig c = g_def[i]; c.n = 0;
            for (int k = 0; k < g_nalso; k++) if (same_trig(&g_also[k], &c)) snprintf(c.name, sizeof c.name, "%s", g_also[k].name);    /* spelling: see get_trig */
            n++; if (!dry) { char b[256]; compose(&c, b, sizeof b); add_to_block(f, c.dev, b); }
        }
    }
    n += put_mouse_scale(f, dry);
    return n;
}
int bindings_needs(const TextFile *f) { return apply((TextFile *)f, 1) > 0; }
int bindings_apply(TextFile *f) { return apply(f, 0); }
