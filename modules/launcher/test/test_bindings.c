/* Unit tests for the bindings editor's file handling (bindings.c through settings.c), on made-up
 * configs in the game's own format. */
#include "winshim.h"
#include "../settings.h"
#include "../bindings.h"
#include "../../dinput/padlogic.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static char W[512];
static void put(const char *name, const char *text) { char p[1024]; snprintf(p, sizeof p, "%s/%s", W, name); FILE *f = fopen(p, "wb"); fputs(text, f); fclose(f); }
static char *get(const char *name) { static char b[4][65536]; static int k; char *o = b[k++ & 3]; char p[1024]; snprintf(p, sizeof p, "%s/%s", W, name); FILE *f = fopen(p, "rb"); if (!f) return NULL; size_t n = fread(o, 1, 65535, f); o[n] = 0; fclose(f); return o; }
static int act(const char *cmd) { for (int i = 0; i < k_nactions; i++) if (!strcmp(k_actions[i].cmd, cmd)) return i; return -1; }
static int count(const char *s, const char *w) { int n = 0; while ((s = strstr(s, w))) { n++; s += strlen(w); } return n; }
static const char *nm(int in) { static char b[4][64]; static int k; char *o = b[k++ & 3]; input_name(in, o, 64); return o; }
static void save(void) { char err[256] = ""; settings_new_session(); CHECK(settings_save(err, sizeof err), "save: %s", err); }
static void fresh(const char *ae, const char *dc, const char *prof, int pad)
{
    char c[1200]; snprintf(c, sizeof c, "rm -rf '%s' && mkdir -p '%s/profiles'", W, W); if (system(c)) exit(2);
    if (ae) put("autoexec.cfg", ae);
    if (dc) put("default.cfg", dc);
    if (prof) put("profiles/Tester.cfg", prof);
    put("dinput_proxy.ini", pad ? "[Controller]\r\nEnabled=1\r\n" : "[Controller]\r\nEnabled=0\r\n");
    settings_load();
}

/* default.cfg by hand, with the plain "bind" form; autoexec.cfg as the engine writes it */
static const char DC[] =
    "AddAction Forward 0\r\nAddAction Fire 31\r\nAddAction AxisYaw -10001\r\nAddAction AxisPitch -10002\r\n"
    "enabledevice \"##keyboard\"\r\n"
    "bind \"##keyboard\" \"W\" \"Forward\"\r\n"
    "rangebind \"##keyboard\" \"Space\" 0 0 \"Jump\" 0 0 \"MoveUp\"\r\n"
    "rangebind \"##keyboard\" \"F\" 0 0 \"Use\"\r\n"
    "// rangebind \"##joystick\" \"##joybutton 0\" 0 0 \"Fire\"\r\n"
    "enabledevice \"##mouse\"\r\n"
    "rangebind \"##mouse\" \"##x-axis\" 0 0 \"Axis1\"\r\nscale \"##mouse\" \"##x-axis\" 0.04\r\n"
    "bind \"##mouse\" \"Button 0\" \"Fire\"\r\n";
static const char AE[] =
    "\"c_FOV\" \"90\"\r\n\"c_ProfileName\" \"Tester\"\r\n"
    "AddAction Forward 0\r\nAddAction Fire 31\r\n\r\n"
    "enabledevice \"##keyboard\"\r\n"
    "rangebind \"##keyboard\" \"W\" 0.000000 0.000000 \"Forward\" \r\n"
    "rangebind \"##keyboard\" \"Space\" 0.000000 0.000000 \"Jump\" 0.000000 0.000000 \"MoveUp\" \r\n"
    "rangebind \"##keyboard\" \"##18\" 0.000000 0.000000 \"Use\" \r\n"
    "rangebind \"##keyboard\" \"Hiragana\" 0.000000 0.000000 \"Help\" \r\n"
    "enabledevice \"##mouse\"\r\n"
    "rangebind \"##mouse\" \"##x-axis\" 0.000000 0.000000 \"Axis1\" \r\n"
    "scale \"##mouse\" \"##x-axis\" 0.046250\r\n"
    "rangebind \"##mouse\" \"Button 0\" 0.000000 0.000000 \"Fire\" \r\n";

int main(int argc, char **argv)
{
    snprintf(W, sizeof W, "%s", argc > 1 ? argv[1] : "build/bindgame"); snprintf(g_game, sizeof g_game, "%s", W);
    char *s; int x[8];
    int fwd = act("Forward"), jump = act("Jump"), up = act("MoveUp"), use = act("Use"), fire = act("Fire"), next = act("NextWeapon"), prev = act("PrevWeapon"), help = act("Help");

    /* 1. reading */
    fresh(AE, DC, NULL, 0);
    CHECK(bindings_get(fwd, 0) == 0x11, "W read (%s)", nm(bindings_get(fwd, 0)));
    CHECK(bindings_get(jump, 0) == 0x39 && bindings_get(up, 0) == 0x39, "Space does two things");
    CHECK(bindings_get(use, 0) == 0x12, "##18 is E (%s)", nm(bindings_get(use, 0)));
    CHECK(bindings_get(fire, 0) == IN_MOUSE && !strcmp(nm(bindings_get(fire, 0)), "Left mouse"), "left mouse read");
    CHECK(bindings_get(help, 0) >= IN_OTHER && !strcmp(nm(bindings_get(help, 0)), "Hiragana"), "an unknown key keeps its name");
    CHECK(bindings_get(fwd, 2) == IN_NONE && !settings_dirty(), "controller off: nothing there, nothing to save");

    /* 2. default.cfg's F (Use) isn't in autoexec.cfg: the player cleared it, and it must stay cleared */
    CHECK(settings_upkeep(), "a cleared default key needs saying again");
    save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "rangebind \"##keyboard\" \"F\" 0.000000 0.000000 \"\"\r\n"), "F cleared explicitly");
    CHECK(count(s, "\n") == count(AE, "\n") + 1, "and nothing else changed");
    CHECK(!settings_upkeep(), "once is enough");
    CHECK(strstr(s, "\"F\"") < strstr(s, "enabledevice \"##mouse\""), "it went into the keyboard's block");

    /* 3. the wheel: both directions, in the game's own ranges */
    bindings_set(next, 0, IN_WHEEL_UP); bindings_set(prev, 0, IN_WHEEL_DOWN);
    CHECK(settings_dirty(), "dirty after a change");
    save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "rangebind \"##mouse\" \"Wheel\" 10.000000 120.000000 \"NextWeapon\" -120.000000 -10.000000 \"PrevWeapon\"\r\n"), "wheel line:\n%s", s);
    CHECK(!settings_dirty() && bindings_get(next, 0) == IN_WHEEL_UP && bindings_get(prev, 0) == IN_WHEEL_DOWN, "and reads back");
    bindings_set(next, 0, IN_NONE); save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "\"Wheel\" -120.000000 -10.000000 \"PrevWeapon\"\r\n") && bindings_get(prev, 0) == IN_WHEEL_DOWN, "clearing one direction leaves the other");

    /* 4. moving a key from one action to another */
    CHECK(bindings_owner(0x11, use) == fwd, "W belongs to Move forward");
    bindings_set(use, 1, 0x11);
    CHECK(bindings_get(fwd, 0) == IN_NONE && bindings_get(use, 0) == 0x12 && bindings_get(use, 1) == 0x11, "W moved to Use's second column");
    bindings_set(fwd, 0, 0xC8); save(); s = get("autoexec.cfg");
    CHECK(count(s, "\"##keyboard\" \"W\"") == 1 && strstr(s, "\"W\" 0.000000 0.000000 \"Use\""), "one line for W, now Use");
    CHECK(strstr(s, "\"##200\" 0.000000 0.000000 \"Forward\""), "up arrow by number");
    CHECK(strstr(s, "scale \"##mouse\" \"##x-axis\" 0.046250") && strstr(s, "\"##x-axis\" 0.000000 0.000000 \"Axis1\""), "mouse look untouched");
    { int second = bindings_get(use, 1);        /* the columns follow the file's order after a reload */
    CHECK(second != IN_NONE, "Use still has two keys");
    bindings_set(use, 0, IN_NONE);
    CHECK(bindings_get(use, 0) == second && bindings_get(use, 1) == IN_NONE, "clearing the first column moves the second up"); }
    bindings_set(fwd, 0, IN_MOUSE + 4); save();
    CHECK(strstr(get("autoexec.cfg"), "\"Button 4\" 0.000000 0.000000 \"Forward\""), "side button");
    CHECK(strstr(get("autoexec.cfg"), "\"##200\" 0.000000 0.000000 \"\""), "the up arrow it replaced is cleared");

    /* 5. back to the game's keys */
    bindings_reset_keys(1); save();
    CHECK(bindings_get(fwd, 0) == 0x11 && bindings_get(use, 0) == 0x21 && bindings_get(jump, 0) == 0x39 && bindings_get(prev, 0) == IN_NONE && bindings_get(fire, 0) == IN_MOUSE, "keys as in default.cfg");
    CHECK(strstr(get("autoexec.cfg"), "\"##x-axis\" 0.000000 0.000000 \"Axis1\""), "mouse look still there");

    /* 6. the controller, first time */
    fresh(AE, DC, NULL, 1);
    CHECK(!settings_dirty() && bindings_pending() && settings_upkeep(), "first layout: waiting, but not the player's change");
    CHECK(bindings_get(fire, 2) == IN_PAD + PB_RT && bindings_get(fwd, 2) == IN_PAD + PB_LUP && bindings_get(up, 2) == IN_PAD + PB_A && bindings_get(jump, 2) == IN_PAD + PB_A, "default layout shown");
    save(); s = get("autoexec.cfg");
    CHECK(count(s, "enabledevice \"##joystick\"") == 1, "joystick switched on");
    CHECK(strstr(s, "AddAction AxisYaw -10001\r\n") && strstr(s, "AddAction AxisPitch -10002\r\n") && strstr(s, "AddAction AxisPitch") < strstr(s, "enabledevice"), "look actions declared before use");
    char *ax = strstr(s, "rangebind \"##joystick\" \"Pad Look X\" 0.000000 0.000000 \"AxisYaw\"\r\nscale \"##joystick\" \"Pad Look X\" 0.001000\r\n");
    CHECK(ax && strstr(s, "enabledevice \"##joystick\"") < ax && strstr(s, "scale \"##joystick\" \"Pad Look Y\" 0.001000"), "look axes and their scale, in order:\n%s", s);
    CHECK(strstr(s, "\"Pad A\" 0.000000 0.000000 \"Jump\" 0.000000 0.000000 \"MoveUp\""), "A: jump and swim up");
    CHECK(strstr(s, "\"W\" 0.000000 0.000000 \"Forward\"") && strstr(s, "\"Hiragana\""), "keys kept");
    CHECK(!settings_upkeep() && !settings_dirty() && !bindings_pending(), "nothing left to do");
    char *ini = get("ringmaster.ini"); CHECK(ini && strstr(ini, "[Controller]") && strstr(ini, "Layout=") && strstr(ini, "11=Fire"), "own copy kept: %s", ini ? ini : "none");

    /* 7. a changed controller button; the look stick can't be lost */
    bindings_set(use, 2, IN_PAD + PB_LT); save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "\"Pad LT\" 0.000000 0.000000 \"Use\"") && strstr(s, "\"Pad X\" 0.000000 0.000000 \"\""), "LT is Use, X is free");
    CHECK(bindings_get(act("UseRageOrb"), 2) == IN_PAD + PB_LB && bindings_get(fwd, 0) == 0x11, "LT was free; keys untouched");
    /* the game writes the file itself on exit: its own order and spelling */
    { char b[65536], *o = b; char *q = s; while (*q) { char *e = strchr(q, '\n'); size_t l = (size_t)(e - q); char ln[512]; memcpy(ln, q, l - 1); ln[l - 1] = 0; q = e + 1; if (strstr(ln, "\"\"")) continue; o += sprintf(o, "%s%s\r\n", ln, !strncmp(ln, "rangebind", 9) ? " " : ""); } put("autoexec.cfg", b); }
    settings_load();
    CHECK(!settings_dirty() && !bindings_pending() && bindings_get(use, 2) == IN_PAD + PB_LT, "after the game rewrote it: same layout, nothing pending");
    /* the controller was off for a while and the game dropped its lines */
    put("autoexec.cfg", AE); settings_load();
    CHECK(bindings_get(use, 2) == IN_PAD + PB_LT && bindings_pending(), "layout remembered, to be put back");
    save(); CHECK(strstr(get("autoexec.cfg"), "\"Pad LT\" 0.000000 0.000000 \"Use\""), "and put back");
    bindings_reset_pad(); CHECK(bindings_get(use, 2) == IN_PAD + PB_X && settings_dirty(), "back to Ringmaster's layout");

    /* 8. with a player profile, which the game replays over autoexec.cfg: both are written */
    { char prof[8192]; snprintf(prof, sizeof prof, "%s", AE); char *w = strstr(prof, "\"W\""); w[1] = 'R'; fresh(AE, DC, prof, 1); }
    CHECK(bindings_get(fwd, 0) == 0x13, "the profile's key is shown (R)");
    bindings_set(fire, 1, 0x1D); save();
    CHECK(strstr(get("autoexec.cfg"), "\"##29\" 0.000000 0.000000 \"Fire\"") && strstr(get("profiles/Tester.cfg"), "\"##29\" 0.000000 0.000000 \"Fire\""), "both files get the new key");
    CHECK(strstr(get("autoexec.cfg"), "\"Pad RT\"") && strstr(get("profiles/Tester.cfg"), "\"Pad RT\""), "and the controller");
    CHECK(strstr(get("profiles/Tester.cfg"), "\"F\" 0.000000 0.000000 \"\""), "cleared default key in the profile too");
    CHECK(!settings_upkeep(), "both up to date");
    { char d[1100]; snprintf(d, sizeof d, "%s/Ringmaster backups", W); struct stat st; CHECK(stat(d, &st) == 0, "backed up"); }

    /* 9. an autoexec.cfg with no key lines at all: default.cfg's apply, and the controller mustn't clear them */
    fresh("\"c_FOV\" \"90\"\r\n", DC, NULL, 1);
    CHECK(bindings_get(fwd, 0) == 0x11 && bindings_get(use, 0) == 0x21, "default.cfg's keys shown");
    save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "\"Pad RT\"") && !strstr(s, "\"##keyboard\""), "only the controller added");
    CHECK(!settings_upkeep(), "the default keys don't count as cleared");
    bindings_set(use, 0, 0x12); save(); s = get("autoexec.cfg");
    CHECK(strstr(s, "\"W\" 0.000000 0.000000 \"Forward\"") && strstr(s, "\"##18\" 0.000000 0.000000 \"Use\"") && strstr(s, "\"F\" 0.000000 0.000000 \"\"") && strstr(s, "\"Button 0\" 0.000000 0.000000 \"Fire\""), "first key change writes them all:\n%s", s);
    settings_load(); CHECK(bindings_get(fwd, 0) == 0x11 && bindings_get(use, 0) == 0x12 && !settings_upkeep(), "and reads back the same");

    /* 10. three keys on one action */
    fresh(AE, DC, NULL, 0);
    { char b[8192]; snprintf(b, sizeof b, "%srangebind \"##keyboard\" \"Up\" 0 0 \"Forward\"\r\nrangebind \"##keyboard\" \"I\" 0 0 \"Forward\"\r\n", AE); put("autoexec.cfg", b); settings_load(); }
    CHECK(bindings_extra(fwd, x, 8) == 1 && x[0] == 0x17, "third key reported");
    bindings_set(fwd, 0, IN_NONE); CHECK(bindings_get(fwd, 0) == 0xC8 && bindings_get(fwd, 1) == 0x17, "columns move up");

    /* 10b. spelling: autoexec.cfg says "W", the profile hasn't got the key. "##17" there wouldn't replace "W" */
    { char prof[8192]; snprintf(prof, sizeof prof, "%s", AE); char *w = strstr(prof, "rangebind \"##keyboard\" \"W\""), *e = strchr(w, '\n') + 1; memmove(w, e, strlen(e) + 1);
      char dc[8192]; snprintf(dc, sizeof dc, "%srangebind \"##keyboard\" \"##17\" 0 0 \"UseHawkEyes\"\r\n", DC); char *b = strstr(dc, "bind \"##keyboard\" \"W\""); memset(b, ' ', (size_t)(strchr(b, '\r') - b));
      char ae[8192]; snprintf(ae, sizeof ae, "%s", AE); fresh(ae, dc, prof, 0); }
    save(); s = get("profiles/Tester.cfg");
    CHECK(strstr(s, "\"W\" 0.000000 0.000000 \"\"") && !strstr(s, "\"##17\""), "cleared under the name it has:\n%s", s);
    bindings_set(use, 1, 0x11); save(); s = get("profiles/Tester.cfg");
    CHECK(strstr(s, "\"W\" 0.000000 0.000000 \"Use\"") && !strstr(s, "\"##17\"") && !strstr(get("autoexec.cfg"), "\"##17\""), "and set under it");

    /* 10c. the game's own default.cfg has joystick lines of its own: not ours, never copied */
    { char dc[8192]; snprintf(dc, sizeof dc, "%senabledevice \"##joystick\"\r\nrangebind \"##joystick\" \"##x-axis\" 0.0 0.0 \"AxisLeftRight\" 0.1 1.0 \"StrafeRight\" -0.1 -1.0 \"StrafeLeft\"\r\nrangescale \"##joystick\" \"##x-axis\" 1.0 -1.0 1.0\r\n", DC); fresh(AE, dc, NULL, 1); }
    save(); s = get("autoexec.cfg");
    CHECK(!strstr(s, "\"##x-axis\" 0.000000 0.000000 \"AxisLeft") && count(s, "\"##x-axis\"") == 2 && strstr(s, "\"Pad RT\""), "old joystick lines left where they are");

    /* 11. switching the controller on in the window and saving in one go */
    fresh(AE, DC, NULL, 0);
    for (int i = 0; i < g_nsettings; i++) if (g_settings[i].src == SRC_PROXY && !strcmp(g_settings[i].key, "Enabled")) strcpy(g_settings[i].cur, "1");
    save(); CHECK(strstr(get("autoexec.cfg"), "\"Pad RT\"") && strstr(get("dinput_proxy.ini"), "Enabled=1"), "layout written with the switch");
    /* a game that never ran: autoexec.cfg has no key lines, default.cfg has them all */
    { int len; char *dc = NULL; FILE *f = fopen("test/data/default_113_mouse.cfg", "rb"); static char b[4096]; if (f) { len = (int)fread(b, 1, sizeof b - 1, f); b[len] = 0; dc = b; fclose(f); }
    CHECK(dc, "test data");
    fresh("\"c_FOV\" \"90\"\r\n", dc, NULL, 0);
    bindings_set(next, 0, IN_WHEEL_UP); save(); s = get("autoexec.cfg");
    char *x = strstr(s, "rangebind \"##mouse\" \"##x-axis\""), *xs = strstr(s, "scale \"##mouse\" \"##x-axis\" 0.046250"), *y = strstr(s, "rangebind \"##mouse\" \"##y-axis\""), *ys = strstr(s, "scale \"##mouse\" \"##y-axis\" 0.046250");
    CHECK(x && y && xs > x && ys > y, "first key change on a new game: the mouse keeps its scale:\n%s", s);
    CHECK(!settings_upkeep(), "and that is all");
    /* a file that already lost it (builds 56-58) is repaired without a change by the player */
    fresh("enabledevice \"##mouse\"\r\nscale \"##mouse\" \"##y-axis\" 0.046250\r\nrangebind \"##mouse\" \"##y-axis\" 0.000000 0.000000 \"Axis2\" \r\nrangebind \"##mouse\" \"##x-axis\" 0.000000 0.000000 \"Axis1\" \r\nrangebind \"##mouse\" \"button 0\" 0.000000 0.000000 \"Fire\" \r\nrangebind \"##mouse\" \"button 1\" 0.000000 0.000000 \"Use\" \r\n", dc, NULL, 0);
    CHECK(settings_upkeep(), "a lost mouse scale needs repair"); save(); s = get("autoexec.cfg");
    x = strstr(s, "rangebind \"##mouse\" \"##x-axis\""); xs = strstr(s, "scale \"##mouse\" \"##x-axis\" 0.046250"); y = strstr(s, "rangebind \"##mouse\" \"##y-axis\"");
    CHECK(x && xs > x && y && strstr(y, "scale \"##mouse\" \"##y-axis\" 0.046250"), "repaired:\n%s", s);
    CHECK(!settings_upkeep(), "once"); }
    /* Ringmaster's keys on a new game, with the official default.cfg if it is here */
    { static char b[16384]; const char *p = getenv("KPC_DEFAULT_CFG"); FILE *f = p ? fopen(p, "rb") : NULL; if (f) { b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f);
    fresh("\"c_FOV\" \"90\"\r\n", b, NULL, 1); bindings_reset_keys(0); save(); settings_load();
    static int got[64][3]; for (int a = 0; a < k_nactions; a++) for (int c = 0; c < 3; c++) got[a][c] = bindings_get(a, c);
    CHECK(!settings_upkeep(), "stable");
    for (int a = 0; a < k_nactions; a++) printf("  %-28s %-14s %-14s %s\n", k_actions[a].label, nm(bindings_get(a, 0)), nm(bindings_get(a, 1)), nm(bindings_get(a, 2)));
    for (int a = 0; a < k_nactions; a++) for (int c = 0; c < 2; c++) for (int a2 = a + 1; a2 < k_nactions; a2++) for (int c2 = 0; c2 < 2; c2++) CHECK(bindings_get(a, c) == IN_NONE || bindings_get(a, c) != bindings_get(a2, c2), "%s does both %s and %s", nm(bindings_get(a, c)), k_actions[a].label, k_actions[a2].label);
    /* the layout it was made from: PaulloDEC's saved file */
    static char pb[32768]; f = fopen("test/data/layout_default.cfg", "rb"); CHECK(f, "layout file"); pb[fread(pb, 1, sizeof pb - 1, f)] = 0; fclose(f);
    fresh(pb, b, NULL, 1);
    for (int a = 0; a < k_nactions; a++) { int p0 = bindings_get(a, 0), p1 = bindings_get(a, 1);
        CHECK(((got[a][0] == p0 && got[a][1] == p1) || (got[a][0] == p1 && got[a][1] == p0)) && got[a][2] == bindings_get(a, 2), "%s: ours %s, %s, %s; PaulloDEC's %s, %s, %s", k_actions[a].label, nm(got[a][0]), nm(got[a][1]), nm(got[a][2]), nm(p0), nm(p1), nm(bindings_get(a, 2))); }
    } }
    printf("bindings: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
