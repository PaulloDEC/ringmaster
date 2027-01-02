/* Native unit tests for the launcher's settings code (settings.c), run on copies of real files.
 *   make test   (from modules/launcher)
 * Needs: test/data/ with autoexec.cfg, default.cfg (one with test leftovers), ringmaster_ren.ini,
 * dinput_proxy.ini; and the built d3d.ren / dinput.dll (copied in by the Makefile). */
#include "winshim.h"
#include "../settings.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int find(const char *key)
{
    for (int i = 0; i < g_nsettings; i++) if (g_settings[i].key && strcasecmp(g_settings[i].key, key) == 0) return i;
    return -1;
}

static char *slurp(const char *dir, const char *name)
{
    char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc(n + 1); n = (long)fread(b, 1, n, f); b[n] = 0; fclose(f);
    return b;
}

static int count_lines(const char *s) { int n = 0; for (; *s; s++) if (*s == '\n') n++; return n; }

/* number of lines that differ between two texts of the same line count (-1 if counts differ) */
static int diff_lines(const char *a, const char *b)
{
    if (count_lines(a) != count_lines(b)) return -1;
    int d = 0;
    while (*a && *b) {
        const char *ea = strchr(a, '\n'), *eb = strchr(b, '\n');
        size_t la = ea ? (size_t)(ea - a) : strlen(a), lb = eb ? (size_t)(eb - b) : strlen(b);
        if (la != lb || memcmp(a, b, la)) d++;
        if (!ea || !eb) break;
        a = ea + 1; b = eb + 1;
    }
    return d;
}

static int count_dirs(const char *path)
{
    DIR *d = opendir(path); if (!d) return 0;
    int n = 0; struct dirent *e;
    while ((e = readdir(d))) if (e->d_name[0] != '.') n++;
    closedir(d);
    return n;
}

int main(int argc, char **argv)
{
    const char *data = argc > 1 ? argv[1] : "test/data";
    const char *work = argc > 2 ? argv[2] : "build/testgame";
    char cmd[2048];
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s' && cp '%s'/* '%s'/ && touch '%s/CLIENT.EXE' '%s/psycho.rez' '%s/KPCPatch.rez' '%s/cshell.dll'",
             work, work, data, work, work, work, work, work);
    if (system(cmd) != 0) { printf("setup failed\n"); return 1; }
    /* Ringmaster's built modules, if the data folder doesn't have them */
    snprintf(cmd, sizeof cmd, "[ -f '%s/d3d.ren' ] || cp build/d3d.ren build/dinput.dll '%s'/ 2>/dev/null; true", work, work);
    if (system(cmd) != 0) return 1;
    snprintf(g_game, sizeof g_game, "%s", work);
    char *orig_ae = slurp(work, "autoexec.cfg"), *orig_ren = slurp(work, "ringmaster_ren.ini"), *orig_dc = slurp(work, "default.cfg");

    /* 1. load: nothing changed yet */
    settings_set_monitor_default(3440, 1440);
    CHECK(settings_load() == 1, "autoexec.cfg should load");
    CHECK(!settings_dirty(), "nothing should be dirty straight after loading");
    int sens = find("c_MouseSensitivity"), fov = find("c_FOV"), fog = find("SkySharp"), res = find("ScreenWidth");
    CHECK(sens >= 0 && val_equal(g_settings[sens].cur, "0.966184"), "mouse sensitivity read as %s", sens >= 0 ? g_settings[sens].cur : "?");
    CHECK(res >= 0 && !strcmp(g_settings[res].cur, "1920") && !strcmp(g_settings[res].cur2, "1080"), "resolution read");
    CHECK(fog >= 0 && !strcmp(g_settings[fog].cur, "1"), "sharp sky read from ringmaster_ren.ini");

    /* 2. checks on PaulloDEC's files: the old default.cfg's leftovers, two of his own changes */
    CheckRow rows[256];
    int n = checks_run(rows, 256), cfg = 0, changed_sens = 0, changed_res = 0, stale = 0, ren_ok = 0;
    for (int i = 0; i < n; i++) {
        printf("  [%d] %-44s %-18s now %-26s want %-22s %s\n", rows[i].kind, rows[i].what, rows[i].file, rows[i].cur, rows[i].want, rows[i].why);
        if (rows[i].cfg_line >= 0) cfg++;
        if (rows[i].kind == 0 && rows[i].setting == sens) changed_sens = 1;
        if (rows[i].kind == 0 && rows[i].setting == res) changed_res = 1;
        if (rows[i].kind == 1 && rows[i].setting >= 0) stale++;
        if (rows[i].kind == 3 && strstr(rows[i].cur, "Ringmaster renderer")) ren_ok = 1;
    }
    CHECK(cfg == 6, "6 default.cfg leftovers expected, got %d", cfg);
    CHECK(changed_sens && changed_res, "mouse sensitivity and resolution should show as changed");
    CHECK(stale == 0, "PaulloDEC's autoexec has no stale or wrong required values, got %d", stale);
    CHECK(ren_ok, "Ringmaster's d3d.ren should be recognised");

    /* 3. change two settings, fix all problems, save */
    snprintf(g_settings[fov].cur, RM_VAL, "100");
    snprintf(g_settings[fog].cur, RM_VAL, "0");
    for (int i = 0; i < n; i++) if (rows[i].kind == 1) checks_fix(&rows[i]);
    CHECK(settings_dirty(), "should be dirty after changes");
    char err[256] = "";
    CHECK(settings_save(err, sizeof err), "save failed: %s", err);
    char *ae = slurp(work, "autoexec.cfg"), *ren = slurp(work, "ringmaster_ren.ini"), *dc = slurp(work, "default.cfg");
    CHECK(diff_lines(orig_ae, ae) == 1, "autoexec.cfg: exactly one line should change, got %d", diff_lines(orig_ae, ae));
    CHECK(strstr(ae, "\"c_FOV\" \"100\"") != NULL, "c_FOV written");
    CHECK(strstr(ae, "rangebind \"##keyboard\" \"W\"") != NULL, "key bindings kept");
    CHECK((strstr(orig_ae, "\r\n") != NULL) == (strstr(ae, "\r\n") != NULL), "line endings kept");
    CHECK(diff_lines(orig_ren, ren) == 1 && strstr(ren, "SkySharp=0"), "ringmaster_ren.ini: only SkySharp changed, comments kept");
    CHECK(diff_lines(orig_dc, dc) == 6, "default.cfg: 6 lines commented out, got %d", diff_lines(orig_dc, dc));
    CHECK(strstr(dc, "// [Ringmaster: removed] \"c_DisableSound\" \"1\"") != NULL, "default.cfg line commented, not deleted");
    char bdir[1024]; snprintf(bdir, sizeof bdir, "%s/Ringmaster backups", work);
    CHECK(count_dirs(bdir) == 1, "one backup folder");
    {
        DIR *d = opendir(bdir); struct dirent *e; char sub[1024] = "";
        while (d && (e = readdir(d))) if (e->d_name[0] != '.') snprintf(sub, sizeof sub, "%s/%s", bdir, e->d_name);
        if (d) closedir(d);
        char *b1 = slurp(sub, "autoexec.cfg"), *b2 = slurp(sub, "default.cfg"), *b3 = slurp(sub, "ringmaster_ren.ini"), *b4 = slurp(sub, "dinput_proxy.ini");
        CHECK(b1 && !strcmp(b1, orig_ae), "backup of autoexec.cfg is the original");
        CHECK(b2 && !strcmp(b2, orig_dc), "backup of default.cfg is the original");
        CHECK(b3 && !strcmp(b3, orig_ren), "backup of ringmaster_ren.ini is the original");
        CHECK(!b4, "dinput_proxy.ini wasn't changed, so not backed up");
    }

    /* 4. reload: saved values stick, nothing dirty, leftovers gone */
    settings_load();
    CHECK(!settings_dirty(), "clean after reload");
    CHECK(!strcmp(g_settings[fov].cur, "100") && !strcmp(g_settings[fog].cur, "0"), "values persisted");
    n = checks_run(rows, 256); cfg = 0;
    for (int i = 0; i < n; i++) if (rows[i].cfg_line >= 0) cfg++;
    CHECK(cfg == 0, "default.cfg leftovers gone");

    /* 4b. fog, mirrors and chrome are the game's own switches now: an "off" in ringmaster_ren.ini (until 0.9.1) moves over, once */
    {
        char p[1024], v[8]; snprintf(p, sizeof p, "%s/ringmaster_ren.ini", work);
        WritePrivateProfileStringA("Display", "Mirrors", "0", p); settings_load(); int m = find("c_DrawPortals");
        CHECK(settings_dirty() && !strcmp(g_settings[m].cur, "0"), "Mirrors=0 shows as off, to be saved");
        CHECK(settings_save(err, sizeof err), "save: %s", err); settings_load();
        GetPrivateProfileStringA("Display", "Mirrors", "", v, sizeof v, p); char *a = slurp(work, "autoexec.cfg");
        CHECK(!settings_dirty() && !strcmp(v, "1") && strstr(a, "\"c_DrawPortals\" \"0\"") && val_equal(g_settings[m].cur, "0"), "moved: off in autoexec.cfg, 1 in the ini, and stays");
        snprintf(g_settings[m].cur, RM_VAL, "1"); CHECK(settings_save(err, sizeof err), "save: %s", err); settings_load();
        CHECK(!settings_dirty() && val_equal(g_settings[m].cur, "1"), "and can be switched on again"); free(a);
    }

    /* 5. a stale old-launcher value and a wrong required value are found and fixed */
    {
        char p[1024]; snprintf(p, sizeof p, "%s/autoexec.cfg", work);
        char *s = slurp(work, "autoexec.cfg");
        char *at = strstr(s, "\"c_EnableLines\" \"1\""); if (at) at[17] = '0';
        at = strstr(s, "\"RenderDLL\" \"d3d.ren\""); if (at) memcpy(at + 13, "old.ren", 7);
        FILE *f = fopen(p, "wb"); fputs(s, f); fclose(f); free(s);
        snprintf(p, sizeof p, "%s/dinput_proxy.ini", work);
        WritePrivateProfileStringA("Proxy", "Mode", "0", p);
        settings_load();
        n = checks_run(rows, 256); int probs = 0;
        for (int i = 0; i < n; i++) if (rows[i].kind == 1) { probs++; checks_fix(&rows[i]); }
        CHECK(probs == 3, "3 problems expected (c_EnableLines, RenderDLL, proxy Mode), got %d", probs);
        CHECK(settings_save(err, sizeof err), "save: %s", err);
        settings_load();
        n = checks_run(rows, 256); probs = 0;
        for (int i = 0; i < n; i++) if (rows[i].kind == 1) probs++;
        CHECK(probs == 0, "problems fixed");
    }

    /* 5b. MaxFPS: 0 is fine (PaulloDEC's default.cfg), a non-zero value is a problem; the client.exe
       frame-time patch: original bytes -> problem, fix writes both changes, patched -> no row,
       anything else -> left alone */
    {
        char p[1024];
        n = checks_run(rows, 256); int mf = 0;
        for (int i = 0; i < n; i++) if (strstr(rows[i].what, "MaxFPS")) mf++;
        CHECK(mf == 0, "MaxFPS 0 in default.cfg is not a problem");
        snprintf(p, sizeof p, "%s/default.cfg", work);
        FILE *f = fopen(p, "ab"); fputs("\"MaxFPS\" \"120\"\r\n", f); fclose(f);
        snprintf(p, sizeof p, "%s/CLIENT.EXE", work);
        static unsigned char exe[0x70000];
        memset(exe, 0x90, sizeof exe);
        static const unsigned char old[4] = { 0xc0, 0x78, 0xd3, 0x01 }, fix[4] = { 0xf4, 0x74, 0xd3, 0x01 };
        memcpy(exe + 0x664ba, old, 4); memcpy(exe + 0x664cf, old, 4);
        f = fopen(p, "wb"); fwrite(exe, 1, sizeof exe, f); fclose(f);
        settings_load();
        n = checks_run(rows, 256); int fixes = 0;
        for (int i = 0; i < n; i++)
            if (rows[i].kind == 1 && (strstr(rows[i].what, "MaxFPS") || rows[i].bin_fix)) { fixes++; checks_fix(&rows[i]); }
        CHECK(fixes == 2, "MaxFPS 120 and the frame-time fix should be fixable problems, got %d", fixes);
        CHECK(settings_dirty(), "dirty with the fixes pending");
        CHECK(settings_save(err, sizeof err), "save: %s", err);
        unsigned char got[0x70000];
        f = fopen(p, "rb"); size_t gl = fread(got, 1, sizeof got, f); fclose(f);
        CHECK(gl == sizeof exe && !memcmp(got + 0x664ba, fix, 4) && !memcmp(got + 0x664cf, fix, 4), "both bytes patched");
        memcpy(exe + 0x664ba, fix, 4); memcpy(exe + 0x664cf, fix, 4);
        CHECK(gl == sizeof exe && !memcmp(got, exe, sizeof exe), "nothing else in CLIENT.EXE changed");
        char *dc = slurp(work, "default.cfg");
        CHECK(dc && strstr(dc, "// [Ringmaster: removed] \"MaxFPS\" \"120\""), "MaxFPS 120 commented out");
        free(dc);
        settings_load();
        n = checks_run(rows, 256); int left = 0;
        for (int i = 0; i < n; i++) if (rows[i].bin_fix || strstr(rows[i].what, "Game time") || strstr(rows[i].what, "MaxFPS")) left++;
        CHECK(left == 0, "no frame-time or MaxFPS rows once fixed, got %d", left);
        exe[0x664ba] = 0x12;
        f = fopen(p, "wb"); fwrite(exe, 1, sizeof exe, f); fclose(f);
        n = checks_run(rows, 256); int unk = 0;
        for (int i = 0; i < n; i++) if (strstr(rows[i].what, "Game time fix") && rows[i].kind == 3) unk++;
        CHECK(unk == 1, "an unknown CLIENT.EXE is reported and left alone");
        unlink(p);
    }

    /* 6. no autoexec.cfg yet: the game's own defaults; Save creates it */
    {
        char p[1024]; snprintf(p, sizeof p, "%s/autoexec.cfg", work); unlink(p);
        CHECK(settings_load() == 0, "missing autoexec.cfg reported");
        CHECK(!strcmp(g_settings[res].cur, "640") && !strcmp(g_settings[res].cur2, "480"), "game default 640 x 480 when absent");
        CHECK(!settings_dirty(), "not dirty without autoexec.cfg");
        setting_reset(&g_settings[res]);
        CHECK(settings_dirty(), "dirty after choosing the monitor's resolution");
        CHECK(settings_save(err, sizeof err), "save: %s", err);
        char *s = slurp(work, "autoexec.cfg");
        CHECK(s && strstr(s, "\"ScreenWidth\" \"3440\"") && strstr(s, "\"ScreenHeight\" \"1440\""), "autoexec.cfg created with the resolution");
    }

    /* 7. backups: at most 20 kept */
    for (int k = 0; k < 25; k++) {
        shim_clock_offset = 10 + k;
        settings_load();
        snprintf(g_settings[fov].cur, RM_VAL, "%d", 80 + k);
        settings_new_session();
        settings_save(err, sizeof err);
    }
    CHECK(count_dirs(bdir) <= 21, "backups pruned to the last 20 (plus this session), got %d", count_dirs(bdir));

    /* 8. command line */
    char cl[2048];
    build_command_line(cl, sizeof cl);
    char want[2048];
    snprintf(want, sizeof want, "\"%s\\CLIENT.EXE\" -windowtitle \"The Nightmare Child\" -exedir \"%s\" -rez \"%s\\psycho.rez\" -rez \"%s\" -rez \"%s\\KPCPatch.rez\"",
             work, work, work, work, work);
    CHECK(!strcmp(cl, want), "command line:\n  %s", cl);

    /* 9. a profile file (18 Dec crash): autoexec.cfg 1280 x 720 and FOV 110, profile 1920 x 1080 and 90 */
    {
        snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/profiles' && cp '%s'/* '%s'/ 2>/dev/null; true", work, work, data, work);
        if (system(cmd) != 0) return 1;
        char p[1024];
        settings_new_session();
        snprintf(g_game, sizeof g_game, "%s", work);
        settings_load();
        int pn = find("c_ProfileName");
        (void)pn;
        /* autoexec: the launcher's values; profile: the old ones */
        snprintf(p, sizeof p, "%s/autoexec.cfg", work);
        char *s = slurp(work, "autoexec.cfg"); char *buf = malloc(strlen(s) + 256), *o = buf; const char *q = s;
        while (*q) {
            const char *e = strchr(q, '\n'); size_t l = e ? (size_t)(e - q + 1) : strlen(q);
            if (!strncmp(q, "\"ScreenWidth\"", 13)) o += sprintf(o, "\"ScreenWidth\" \"1280\"\r\n");
            else if (!strncmp(q, "\"ScreenHeight\"", 14)) o += sprintf(o, "\"ScreenHeight\" \"720\"\r\n");
            else if (!strncmp(q, "\"c_FOV\"", 7)) o += sprintf(o, "\"c_FOV\" \"110\"\r\n");
            else { memcpy(o, q, l); o += l; }
            q += l;
        }
        *o = 0;
        FILE *f = fopen(p, "wb"); fputs(buf, f); fclose(f);
        char *prof = malloc(strlen(s) + 256); o = prof; q = s;
        while (*q) {   /* the profile: the original values */
            const char *e = strchr(q, '\n'); size_t l = e ? (size_t)(e - q + 1) : strlen(q);
            memcpy(o, q, l); o += l; q += l;
        }
        *o = 0;
        char *name = strstr(s, "\"c_ProfileName\" \""); char pname[64] = "Tester";
        if (name) sscanf(name + 16, "\"%63[^\"]", pname);
        snprintf(p, sizeof p, "%s/profiles/%s.cfg", work, pname);
        f = fopen(p, "wb"); fputs(prof, f); fclose(f);
        free(buf); free(prof); free(s);

        settings_load();
        CHECK(profile_in_use(), "profile file found");
        CHECK(!strcmp(g_settings[fov].cur, "90") && !strcmp(g_settings[res].cur, "1920"), "profile values shown (FOV %s, width %s)", g_settings[fov].cur, g_settings[res].cur);
        CHECK(!settings_dirty(), "not dirty after load with a profile");
        n = checks_run(rows, 256); int mism = 0;
        for (int i = 0; i < n; i++) if (rows[i].sync_fix) { mism++; printf("  mismatch: %s (%s -> %s)\n", rows[i].what, rows[i].cur, rows[i].want); }
        CHECK(mism == 2, "2 mismatches expected (resolution, FOV), got %d", mism);
        for (int i = 0; i < n; i++) if (rows[i].sync_fix) checks_fix(&rows[i]);
        CHECK(settings_dirty(), "dirty after fixing mismatches");
        CHECK(settings_save(err, sizeof err), "save: %s", err);
        char *a2 = slurp(work, "autoexec.cfg");
        CHECK(strstr(a2, "\"c_FOV\" \"90\"") && strstr(a2, "\"ScreenWidth\" \"1920\"") && strstr(a2, "\"ScreenHeight\" \"1080\""), "autoexec.cfg now matches the profile");
        settings_load();
        n = checks_run(rows, 256); mism = 0;
        for (int i = 0; i < n; i++) if (rows[i].sync_fix) mism++;
        CHECK(mism == 0, "no mismatches after the fix");

        /* a change goes to both files */
        snprintf(g_settings[fov].cur, RM_VAL, "100");
        settings_new_session();
        CHECK(settings_save(err, sizeof err), "save: %s", err);
        char rel[128]; snprintf(rel, sizeof rel, "profiles/%s.cfg", pname);
        char *a3 = slurp(work, "autoexec.cfg"), *p3 = slurp(work, rel);
        CHECK(a3 && strstr(a3, "\"c_FOV\" \"100\""), "FOV 100 in autoexec.cfg");
        CHECK(p3 && strstr(p3, "\"c_FOV\" \"100\""), "FOV 100 in the profile");
        CHECK(diff_lines(slurp(work, "autoexec.cfg"), a3) == 0, "sanity");
        /* the profile was backed up */
        snprintf(cmd, sizeof cmd, "ls '%s/Ringmaster backups'/*/'profiles %s.cfg' >/dev/null 2>&1", work, pname);
        CHECK(system(cmd) == 0, "profile backed up");
    }

    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
