/* Ringmaster launcher: the window. Plain Windows controls, per-monitor DPI aware.
 * Spec: docs/launcher-spec.md. */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "../renderer/res3d.h"
#include "bindings.h"
#include "../dinput/padlogic.h"
#include "../dinput/padsrc.h"
#include "setup.h"
#include "install.h"

#define RM_LAUNCHER_VERSION "Ringmaster launcher 0.9.2 (test 35)"

enum { ID_TAB = 100, ID_PLAY, ID_SAVE, ID_CLOSE, ID_DIRECT, ID_LIST, ID_FIX_SEL, ID_FIX_ALL, ID_RESET_ALL,
       ID_OPEN_GAME, ID_OPEN_BACKUPS, ID_BLIST, ID_BCHANGE, ID_BCLEAR, ID_BKEYS, ID_BPAD, ID_PADTIMER, ID_REMOVE, ID_ADVANCED, ID_HIDDEN, ID_SETTING0 = 1000 };

static const char *k_tab_names[TAB_COUNT] = { "Display", "Graphics", "Sound", "Controls", "Bindings", "Game", "Check", "Testing" };

static HINSTANCE g_inst;
static HWND g_main, g_tab, g_pages[TAB_COUNT], g_play, g_save, g_close, g_direct, g_status, g_tip, g_adv, g_hidden;
static int g_advanced, g_testing;     /* "Show advanced options" (remembered); started with -testing */
static HWND g_blist, g_bnote, g_bchange, g_bclear, g_bkeys, g_bpad;
static HWND g_list, g_fix_sel, g_fix_all, g_reset_all, g_open_game, g_open_backups, g_remove, g_check_note;
static HFONT g_font, g_font_bold;
static UINT g_dpi = 96;
static int g_page_scroll[TAB_COUNT], g_page_height[TAB_COUNT], g_wheel_rest[TAB_COUNT];

/* Section headings are drawn by the page itself (WM_PAINT), not group-box controls: a group box
   is a sibling window lying over the controls it frames, and with visual styles it doesn't paint
   its inside, so the page could not clip its children (WS_CLIPCHILDREN) and every repaint
   painted the page under all its controls first - the flicker. y is in content coordinates. */
typedef struct { const char *text; int y; } Heading;
#define MAX_HEADINGS 32
static Heading g_head[TAB_COUNT][MAX_HEADINGS];
static int g_nhead[TAB_COUNT];

typedef struct { HWND label, ctl; int y, h; } SCtl;   /* y, h: the row in content coordinates */
static SCtl *g_ctl;

static CheckRow g_rows[256];
static int g_nrows;

/* Is this setting on its page now? Advanced ones have to be asked for, the Testing tab needs -testing. */
static int shown(const Setting *s) { return s->tab == TAB_TESTING ? g_testing : s->tab >= 0 && (g_advanced || !(s->flags & F_ADVANCED)); }

static int S(int v) { return MulDiv(v, (int)g_dpi, 96); }

static UINT dpi_for(HWND h)
{
    typedef UINT (WINAPI *PFN)(HWND);
    static PFN f; static int tried;
    if (!tried) { tried = 1; f = (PFN)(void *)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow"); }
    if (f && h) { UINT d = f(h); if (d) return d; }
    HDC dc = GetDC(NULL); UINT d = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc);
    return d ? d : 96;
}

static int on_wine(void) { HMODULE nt = GetModuleHandleA("ntdll.dll"); return nt && GetProcAddress(nt, "wine_get_version") != NULL; }

/* Windows' own Segoe UI. Wine and Proton (Steam Deck) don't have it: they'd take a serif, and leave it jagged because that font asks
   for no smoothing at small sizes. Asking them for it is no good: Proton says it is there, and draws Times New Roman (its wine.inf,
   Fonts\\Replacements). There we use Selawik, carried in the exe (font/): Microsoft's open font with Segoe UI's letter
   widths, so the windows come out the same. */
static int CALLBACK have_face(const LOGFONTA *l, const TEXTMETRICA *t, DWORD k, LPARAM p) { (void)l; (void)t; (void)k; *(int *)p = 1; return 0; }
static int own_font(int id)
{
    HRSRC r = FindResourceA(NULL, MAKEINTRESOURCEA(id), (LPCSTR)RT_RCDATA); HGLOBAL g = r ? LoadResource(NULL, r) : NULL; DWORD n = 0;
    return g && AddFontMemResourceEx(LockResource(g), SizeofResource(NULL, r), NULL, &n) && n;
}
int ui_face(LOGFONTA *lf)
{
    static const char *face;
    if (!face) {
        LOGFONTA q; int have = 0; memset(&q, 0, sizeof q); q.lfCharSet = DEFAULT_CHARSET; strcpy(q.lfFaceName, "Segoe UI");
        HDC dc = GetDC(NULL); EnumFontFamiliesExA(dc, &q, (FONTENUMPROCA)have_face, (LPARAM)&have, 0); ReleaseDC(NULL, dc);
        face = have && !on_wine() ? "Segoe UI" : own_font(10) && own_font(11) ? "Selawik" : "Tahoma";
    }
    strcpy(lf->lfFaceName, face); lf->lfQuality = CLEARTYPE_QUALITY;
    return face[2] != 'g';                       /* 1 = not Windows' own: also tell the tooltips */
}

/* On the Steam Deck, in Game Mode, Proton leaves every window without its outer edge, controls inside a window too (its win32u,
   handle_nc_calc_size: "gamescope undecorated windows hack"). That edge is where the outline of a number box and all our scroll bars
   are. So: let the system work the edge out, and where it should have made one and didn't, make it. Windows never needs this. */
void ui_edge(HWND h, RECT *r, RECT was)
{
#ifdef TEST_NO_EDGE                              /* behave as Proton does there */
    *r = was;
#if TEST_NO_EDGE == 2
    return;
#endif
#endif
    LONG st = GetWindowLongA(h, GWL_STYLE), ex = GetWindowLongA(h, GWL_EXSTYLE);
    if (!EqualRect(r, &was) || (st & WS_MINIMIZE)) return;
    int x = GetSystemMetrics(SM_CXEDGE), y = GetSystemMetrics(SM_CYEDGE), vs = GetSystemMetrics(SM_CXVSCROLL), hs = GetSystemMetrics(SM_CYHSCROLL);
    if ((ex & WS_EX_CLIENTEDGE) && r->right - r->left > 2 * x && r->bottom - r->top > 2 * y) InflateRect(r, -x, -y);
    if ((st & WS_VSCROLL) && r->right - r->left >= vs) r->right -= vs;
    if ((st & WS_HSCROLL) && r->bottom - r->top > hs) r->bottom -= hs;
}
static LRESULT CALLBACK edge_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR d)
{
    (void)d;
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, edge_proc, id);
    if (msg != WM_NCCALCSIZE) return DefSubclassProc(h, msg, wp, lp);
    RECT was = *(RECT *)lp; LRESULT r = DefSubclassProc(h, msg, wp, lp);     /* the window's rectangle comes first in either form */
    ui_edge(h, (RECT *)lp, was);
    return r;
}
void ui_keep_edge(HWND h) { SetWindowSubclass(h, edge_proc, 1, 0); }

static void make_fonts(void)
{
    if (g_font) DeleteObject(g_font);
    if (g_font_bold) DeleteObject(g_font_bold);
    LOGFONTA lf; memset(&lf, 0, sizeof lf);
    lf.lfHeight = -MulDiv(9, (int)g_dpi, 72);
    lf.lfWeight = FW_NORMAL; ui_face(&lf);
    g_font = CreateFontIndirectA(&lf);
    lf.lfWeight = FW_BOLD;
    g_font_bold = CreateFontIndirectA(&lf);
}

static BOOL CALLBACK set_font_cb(HWND h, LPARAM f) { SendMessageA(h, WM_SETFONT, (WPARAM)f, TRUE); return TRUE; }

/* ------------------------------------------------------------ values <-> controls */
static void choice_value(const char *item, char *val, int vlen, char *label, int llen)
{
    const char *eq = strchr(item, '=');
    if (eq) { snprintf(val, vlen, "%.*s", (int)(eq - item), item); snprintf(label, llen, "%s", eq + 1); }
    else { snprintf(val, vlen, "%s", item); snprintf(label, llen, "%s", item); }
}

/* split "a|b|c" into a static array of items */
static int split(const char *s, char items[][160], int max)
{
    int n = 0;
    while (s && *s && n < max) {
        const char *bar = strchr(s, '|');
        snprintf(items[n++], 160, "%.*s", bar ? (int)(bar - s) : (int)strlen(s), s);
        s = bar ? bar + 1 : NULL;
    }
    return n;
}

/* ---- monitors. A monitor is saved by its Windows device name, which stays the same when the
   monitors are rearranged; "" means the primary monitor. */
typedef struct { char dev[32]; RECT r; int primary; } MonInfo;
static MonInfo g_mons[16];
static int g_nmons;
static BOOL CALLBACK mon_enum_cb(HMONITOR m, HDC dc, LPRECT rc, LPARAM lp)
{
    (void)dc; (void)rc; (void)lp;
    if (g_nmons >= 16) return FALSE;
    MONITORINFOEXA mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(m, (MONITORINFO *)&mi)) return TRUE;
    MonInfo *o = &g_mons[g_nmons++];
    snprintf(o->dev, sizeof o->dev, "%s", mi.szDevice);
    o->r = mi.rcMonitor; o->primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    return TRUE;
}
static void mon_list(void) { g_nmons = 0; EnumDisplayMonitors(NULL, NULL, mon_enum_cb, 0); }
/* the monitor a setting value names (NULL if "" or not connected: the primary is used) */
static const MonInfo *mon_find(const char *dev)
{
    if (!dev || !*dev) return NULL;
    for (int k = 0; k < g_nmons; k++) if (!_stricmp(g_mons[k].dev, dev)) return &g_mons[k];
    return NULL;
}
static const MonInfo *mon_primary(void)
{
    for (int k = 0; k < g_nmons; k++) if (g_mons[k].primary) return &g_mons[k];
    return g_nmons ? &g_mons[0] : NULL;
}
/* "Monitor 2: 1080 x 1920, portrait, left of the primary" */
static void mon_label(const MonInfo *m, char *out, size_t n)
{
    const char *d = m->dev; const char *num = d + strlen(d);
    while (num > d && num[-1] >= '0' && num[-1] <= '9') num--;
    int w = m->r.right - m->r.left, h = m->r.bottom - m->r.top;
    const MonInfo *p = mon_primary();
    const char *where = "";
    if (m->primary) where = ", primary";
    else if (p) {
        if (m->r.right <= p->r.left) where = ", left of the primary";
        else if (m->r.left >= p->r.right) where = ", right of the primary";
        else if (m->r.bottom <= p->r.top) where = ", above the primary";
        else if (m->r.top >= p->r.bottom) where = ", below the primary";
    }
    snprintf(out, n, "Monitor %s: %d x %d%s%s", *num ? num : d, w, h, h > w ? ", portrait" : "", where);
}
/* the device whose display modes the resolution list shows (NULL = primary) */
static const char *mon_current_dev(void)
{
    for (int k = 0; k < g_nsettings; k++)
        if (g_settings[k].type == ST_MONITOR) { const MonInfo *m = mon_find(g_settings[k].cur); return m ? m->dev : NULL; }
    return NULL;
}
static void mon_set_res_default(void)
{
    mon_list();
    const MonInfo *m = mon_find(mon_current_dev());
    if (!m) m = mon_primary();
    if (m) settings_set_monitor_default(m->r.right - m->r.left, m->r.bottom - m->r.top);
}

/* the window the game will have, as set now: the monitor, or the chosen window size */
static void game_window_size(int *w, int *h)
{
    int windowed = 0, rw = 0, rh = 0;
    for (int k = 0; k < g_nsettings; k++) {
        const Setting *s = &g_settings[k];
        if (s->type == ST_RES) { rw = atoi(s->cur); rh = atoi(s->cur2); }
        else if (s->src == SRC_AUTOEXEC && s->key && !strcmp(s->key, "Windowed")) windowed = atoi(s->cur) == 1;
    }
    const MonInfo *m = mon_find(mon_current_dev());
    if (!m) m = mon_primary();
    if (windowed && rw > 0 && rh > 0) { *w = rw; *h = rh; }
    else if (m) { *w = m->r.right - m->r.left; *h = m->r.bottom - m->r.top; }
    else { *w = 1920; *h = 1080; }
}

/* The player's crosshairs: folders in interface\crosshairs with a neutral.pcx (the game's own two are in psycho.rez). */
static char g_cross[64][64]; static int g_ncross;
static int cross_cmp(const void *a, const void *b) { return _stricmp(a, b); }
static void cross_list(void)
{
    char p[MAX_PATH + 160]; WIN32_FIND_DATAA d; g_ncross = 0;
    snprintf(p, sizeof p, "%s\\interface\\crosshairs\\*", g_game);
    HANDLE h = FindFirstFileA(p, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == '.' || strlen(d.cFileName) > 63 || !_stricmp(d.cFileName, "default") || !_stricmp(d.cFileName, "triangle")) continue;
        snprintf(p, sizeof p, "%s\\interface\\crosshairs\\%s\\neutral.pcx", g_game, d.cFileName);
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) strcpy(g_cross[g_ncross++], d.cFileName);
    } while (g_ncross < 64 && FindNextFileA(h, &d));
    FindClose(h);
    qsort(g_cross, g_ncross, sizeof g_cross[0], cross_cmp);
}
#define CROSS_ITEM 100      /* list entries from here on are g_cross[] */

static void fill_combo(int i)
{
    Setting *s = &g_settings[i];
    HWND c = g_ctl[i].ctl;
    SendMessageA(c, CB_RESETCONTENT, 0, 0);
    int sel = -1;
    if (s->type == ST_RES) {
        char seen[128][24]; int ns = 0;
        DEVMODEA dm; dm.dmSize = sizeof dm;
        int w[128], h[128];
        const char *dev = mon_current_dev();
        for (DWORD k = 0; EnumDisplaySettingsA(dev, k, &dm) && ns < 120; k++) {
            if (dm.dmPelsWidth < 640 || dm.dmPelsHeight < 480) continue;
            char b[24]; snprintf(b, sizeof b, "%lux%lu", dm.dmPelsWidth, dm.dmPelsHeight);
            int dup = 0; for (int q = 0; q < ns; q++) if (!strcmp(seen[q], b)) dup = 1;
            if (dup) continue;
            strcpy(seen[ns], b); w[ns] = (int)dm.dmPelsWidth; h[ns] = (int)dm.dmPelsHeight; ns++;
        }
        static const int std[][2] = { {640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1600, 900}, {1920, 1080} };
        for (unsigned k = 0; k < sizeof std / sizeof std[0] && ns < 127; k++) {
            char b[24]; snprintf(b, sizeof b, "%dx%d", std[k][0], std[k][1]);
            int dup = 0; for (int q = 0; q < ns; q++) if (!strcmp(seen[q], b)) dup = 1;
            if (!dup) { strcpy(seen[ns], b); w[ns] = std[k][0]; h[ns] = std[k][1]; ns++; }
        }
        int cw = atoi(s->cur), chh = atoi(s->cur2), found = 0;
        for (int q = 0; q < ns; q++) if (w[q] == cw && h[q] == chh) found = 1;
        if (!found && cw > 0 && chh > 0 && ns < 128) { w[ns] = cw; h[ns] = chh; ns++; }
        /* largest first */
        for (int a = 0; a < ns; a++) for (int b = a + 1; b < ns; b++)
            if (w[b] * 10000 + h[b] > w[a] * 10000 + h[a]) { int t = w[a]; w[a] = w[b]; w[b] = t; t = h[a]; h[a] = h[b]; h[b] = t; }
        for (int q = 0; q < ns; q++) {
            char b[48]; snprintf(b, sizeof b, "%d x %d", w[q], h[q]);
            int idx = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)b);
            SendMessageA(c, CB_SETITEMDATA, idx, (LPARAM)(w[q] * 10000 + h[q]));
            if (w[q] == cw && h[q] == chh) sel = idx;
        }
    } else if (s->type == ST_MONITOR) {
        mon_list();
        const MonInfo *p = mon_primary();
        char l[160], pl[120] = "";
        if (p) {
            mon_label(p, pl, sizeof pl);
            char *cut = strstr(pl, ", primary"); if (cut) *cut = 0;
        }
        snprintf(l, sizeof l, "Primary monitor%s%s%s", *pl ? " (currently " : "", pl, *pl ? ")" : "");
        sel = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
        SendMessageA(c, CB_SETITEMDATA, sel, (LPARAM)100);
        for (int k = 0; k < g_nmons; k++) {
            mon_label(&g_mons[k], l, sizeof l);
            int idx = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
            SendMessageA(c, CB_SETITEMDATA, idx, (LPARAM)k);
            if (*s->cur && !_stricmp(g_mons[k].dev, s->cur)) sel = idx;
        }
        if (*s->cur && !mon_find(s->cur)) {   /* saved, but not connected now */
            snprintf(l, sizeof l, "%s (not connected: the primary is used)", s->cur);
            sel = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
            SendMessageA(c, CB_SETITEMDATA, sel, (LPARAM)-1);
        }
    } else {
        char items[16][160]; int n = split(s->choices, items, 16), any = 0;
        for (int k = 0; k < n; k++) {
            char v[RM_VAL], l[160]; choice_value(items[k], v, sizeof v, l, sizeof l);
            if (s->flags & F_3DSIZE) {
                int ww, wh, rw, rh; size_t n0 = strlen(l);
                game_window_size(&ww, &wh); res3d_size(v, ww, wh, &rw, &rh);
                snprintf(l + n0, sizeof l - n0, " (%d x %d)", rw, rh);
            }
            int idx = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
            SendMessageA(c, CB_SETITEMDATA, idx, (LPARAM)k);
            if (!(s->flags & F_LATER) && val_equal(v, s->cur)) { sel = idx; any = 1; }
        }
        if (s->key && !strcmp(s->key, "c_Crosshair")) {
            const char *now = val_equal(s->cur, "2") ? crosshair_folder()->cur : ""; int found = !now[0];
            cross_list();
            for (int k = 0; k < g_ncross; k++) {
                int idx = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)g_cross[k]);
                SendMessageA(c, CB_SETITEMDATA, idx, (LPARAM)(CROSS_ITEM + k));
                if (now[0] && !_stricmp(now, g_cross[k])) { sel = idx; found = 1; }
            }
            if (!found) {
                char l[160]; snprintf(l, sizeof l, "%s (not found: the triangle is used)", now);
                sel = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
                SendMessageA(c, CB_SETITEMDATA, sel, (LPARAM)-1);
            }
        }
        if (s->flags & F_LATER) sel = 0;
        else if (!any) {   /* a value the list doesn't know: show it as it is */
            char l[160]; double g = atof(s->cur);
            if (s->key && !strcmp(s->key, "Gamma") && g > 0) snprintf(l, sizeof l, "%.0f (set in the game)", 100 - g * 50);      /* the slider in the game's options has every step */
            else if (s->key && !strcmp(s->key, "c_DetailParticles")) snprintf(l, sizeof l, "%.0f%% (set in the game)", g * 100);
            else snprintf(l, sizeof l, "%s (set elsewhere)", s->cur);
            sel = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)l);
            SendMessageA(c, CB_SETITEMDATA, sel, (LPARAM)-1);
        }
    }
    SendMessageA(c, CB_SETCURSEL, sel, 0);
}

static void update_label(int i)
{
    Setting *s = &g_settings[i];
    if (!g_ctl[i].label) return;
    char b[256];
    /* a bullet (Windows-1252) marks a value that differs from Ringmaster's default */
    if (setting_differs(s)) snprintf(b, sizeof b, "\x95 %s", s->label);
    else snprintf(b, sizeof b, "%s", s->label);
    SetWindowTextA(g_ctl[i].label, b);
}

static void show_values(void)
{
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (!g_ctl[i].ctl) continue;
        switch (s->type) {
        case ST_CHECK: {
            char items[2][160]; split(s->choices, items, 2);
            SendMessageA(g_ctl[i].ctl, BM_SETCHECK, val_equal(s->cur, items[0]) ? BST_CHECKED : BST_UNCHECKED, 0);
            break;
        }
        case ST_COMBO: case ST_RES: case ST_MONITOR: fill_combo(i); break;
        case ST_NUMBER: SetWindowTextA(g_ctl[i].ctl, s->cur); break;
        default: break;
        }
        update_label(i);
    }
}

static void update_status(void)
{
    char b[512];
    if (settings_dirty()) snprintf(b, sizeof b, "Unsaved changes. %s", g_game);
    else snprintf(b, sizeof b, "%s", g_game);
    SetWindowTextA(g_status, b);
    /* the window size does nothing in fullscreen */
    int windowed = 1;
    for (int i = 0; i < g_nsettings; i++) if (g_settings[i].key && !strcmp(g_settings[i].key, "Windowed")) windowed = val_equal(g_settings[i].cur, "1");
    for (int i = 0; i < g_nsettings; i++)
        if (g_settings[i].type == ST_RES && g_ctl[i].ctl) { EnableWindow(g_ctl[i].ctl, windowed); EnableWindow(g_ctl[i].label, windowed); }
    /* a changed setting that isn't on any page now would be easily forgotten */
    int n = 0;
    for (int i = 0; i < g_nsettings; i++) {
        const Setting *s = &g_settings[i];
        if (s->tab >= 0 && s->src != SRC_NONE && !shown(s) && setting_differs(s)) n++;
    }
    if (n) snprintf(b, sizeof b, "%d hidden option%s changed: see the Check tab", n, n == 1 ? "" : "s"); else b[0] = 0;
    char now[512]; GetWindowTextA(g_hidden, now, sizeof now);
    if (strcmp(now, b)) { SetWindowTextA(g_hidden, b); ShowWindow(g_hidden, n ? SW_SHOW : SW_HIDE); }
}

/* ------------------------------------------------------------ Check tab */
static void refresh_checks(void)
{
    g_nrows = checks_run(g_rows, 256);
    ListView_DeleteAllItems(g_list);
    int problems = 0;
    for (int r = 0; r < g_nrows; r++) {
        static const char *kinds[] = { "Changed", "Problem", "Problem", "OK" };
        const CheckRow *c = &g_rows[r];
        if (c->kind == 1 || c->kind == 2) problems++;
        LVITEMA it; memset(&it, 0, sizeof it);
        it.mask = LVIF_TEXT | LVIF_PARAM; it.iItem = r; it.lParam = r;
        it.pszText = (char *)kinds[c->kind];
        int idx = ListView_InsertItem(g_list, &it);
        ListView_SetItemText(g_list, idx, 1, (char *)c->what);
        ListView_SetItemText(g_list, idx, 2, (char *)c->file);
        ListView_SetItemText(g_list, idx, 3, (char *)c->cur);
        ListView_SetItemText(g_list, idx, 4, (char *)c->want);
        ListView_SetItemText(g_list, idx, 5, (char *)c->why);
    }
    char note[256];
    snprintf(note, sizeof note, problems ? "%d problem(s) found. \"Changed\" lines are your own choices; reset them only if you want Ringmaster's defaults."
                                        : "No problems found. \"Changed\" lines are your own choices; reset them only if you want Ringmaster's defaults.", problems);
    SetWindowTextA(g_check_note, note);
}

/* ------------------------------------------------------------ Bindings tab */
static int g_brow[256], g_nbrow;       /* list row -> action, or -1 for a heading */
static int g_bcol;                     /* the chosen cell's column: 0, 1 keyboard / mouse, 2 controller */

static void cell_text(int a, int col, char *out, int len)
{
    input_name(bindings_get(a, col), out, len);
    if (col == 1) {                    /* more keys than the two columns: listed after the second */
        int x[8], n = bindings_extra(a, x, 8);
        for (int k = 0; k < n; k++) {
            char b[64]; input_name(x[k], b, sizeof b);
            int l = (int)strlen(out); snprintf(out + l, (size_t)(len - l), ", %s", b);
        }
    }
}

static int bind_row(void) { return ListView_GetNextItem(g_blist, -1, LVNI_FOCUSED); }
static int bind_action(void) { int r = bind_row(); return r >= 0 && r < g_nbrow ? g_brow[r] : -1; }

static void bind_buttons(void)
{
    int a = bind_action();
    EnableWindow(g_bchange, a >= 0);
    EnableWindow(g_bclear, a >= 0 && bindings_get(a, g_bcol) != IN_NONE);
    EnableWindow(g_bkeys, bindings_have_defaults());
}

/* fill the list, or just refresh its texts once it has its rows */
static void show_bindings(void)
{
    SendMessageA(g_blist, WM_SETREDRAW, FALSE, 0);
    if (!g_nbrow) {
        const char *grp = NULL;
        for (int a = 0; a < k_nactions && g_nbrow < 250; a++) {
            LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_TEXT;
            if (!grp || strcmp(grp, k_actions[a].group)) {
                grp = k_actions[a].group;
                it.iItem = g_nbrow; it.pszText = (char *)grp; ListView_InsertItem(g_blist, &it);
                g_brow[g_nbrow++] = -1;
            }
            it.iItem = g_nbrow; it.pszText = (char *)k_actions[a].label; ListView_InsertItem(g_blist, &it);
            g_brow[g_nbrow++] = a;
        }
        ListView_SetItemState(g_blist, 1, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
    }
    for (int r = 0; r < g_nbrow; r++) if (g_brow[r] >= 0)
        for (int c = 0; c < BIND_COLS; c++) {
            char now[256], t[256]; cell_text(g_brow[r], c, t, sizeof t);
            now[0] = 0; ListView_GetItemText(g_blist, r, c + 1, now, sizeof now);
            if (strcmp(now, t)) ListView_SetItemText(g_blist, r, c + 1, t);
        }
    SendMessageA(g_blist, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_blist, NULL, FALSE);
    SetWindowTextA(g_bnote, controller_on()
        ? "Double-click a box to change it, or choose it and press Space; Delete clears it. The look stick always looks, and Start (Options) always opens the menu."
        : "Double-click a box to change it, or choose it and press Space; Delete clears it. The controller is switched off (Controls tab).");
    bind_buttons();
}

/* ---- the "press a key" box: a small window with its own message loop, so that Tab, Enter, the
   arrows and Alt arrive as keys instead of working the dialog */
typedef struct { int pad, action, result, done; char hint[160]; int wheel; uint32_t prev; int primed; } Capture;
static Capture g_cap;

/* the controller in use decides the button names shown: Cross or A */
static void pad_names(pad_kind k)
{
    static pad_kind shown = PAD_XBOX;
    if (k == PAD_NONE || k == shown) return;
    shown = k; bindings_ps_names(k == PAD_PS); show_bindings();
}

static void cap_finish(HWND h, int in) { g_cap.result = in; g_cap.done = 1; KillTimer(h, 1); }
static void cap_hint(HWND h, const char *t) { snprintf(g_cap.hint, sizeof g_cap.hint, "%s", t); InvalidateRect(h, NULL, TRUE); }

static LRESULT CALLBACK cap_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
        if (lp & 0x40000000) return 0;                       /* held since before the box opened */
        if (wp == VK_ESCAPE) { cap_finish(h, IN_NONE); return 0; }
        if (g_cap.pad) return 0;
        int sc = (int)(lp >> 16) & 0xFF, dik = sc | ((lp & 0x01000000) ? 0x80 : 0);
        if (wp == VK_PAUSE) dik = 0xC5;                      /* these two share a scan code with each other's */
        else if (wp == VK_NUMLOCK) dik = 0x45;
        else if (sc == 0x36) dik = 0x36;                     /* right shift, sometimes marked extended */
        if (dik == 0x29) { cap_hint(h, "That key opens the game's console. Press another."); return 0; }
        if (sc) cap_finish(h, dik);
        return 0;
    }
    case WM_KEYUP: case WM_SYSKEYUP: case WM_CHAR: case WM_SYSCHAR: return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: if (g_cap.pad) cap_finish(h, IN_NONE); else cap_finish(h, IN_MOUSE); return 0;
    case WM_RBUTTONDOWN: if (!g_cap.pad) cap_finish(h, IN_MOUSE + 1); return 0;
    case WM_MBUTTONDOWN: if (!g_cap.pad) cap_finish(h, IN_MOUSE + 2); return 0;
    case WM_XBUTTONDOWN: if (!g_cap.pad) cap_finish(h, IN_MOUSE + (HIWORD(wp) == XBUTTON1 ? 3 : 4)); return TRUE;
    case WM_MOUSEWHEEL:
        if (g_cap.pad) return 0;
        g_cap.wheel += GET_WHEEL_DELTA_WPARAM(wp);
        if (g_cap.wheel >= WHEEL_DELTA) cap_finish(h, IN_WHEEL_UP);
        else if (g_cap.wheel <= -WHEEL_DELTA) cap_finish(h, IN_WHEEL_DOWN);
        return 0;
    case WM_TIMER: {
        pad_raw r; pad_kind kind = padsrc_read(&r); int have = kind != PAD_NONE;
        pad_names(kind);
        static const char *none = "No controller found yet. Connect one and press a button.";
        if (!have) { g_cap.primed = 0; if (strcmp(g_cap.hint, none)) cap_hint(h, none); return 0; }
        if (!strcmp(g_cap.hint, none)) cap_hint(h, "");
        pad_cfg c; pad_cfg_defaults(&c); c.walk = 0; c.dz_move = 0.6f; c.dz_look = 0.6f; c.trigger = 0.5f;
        uint32_t b = pad_buttons(&c, &r, g_cap.prev), went = b & ~g_cap.prev;
        g_cap.prev = b;
        if (!g_cap.primed) { g_cap.primed = 1; return 0; }  /* what was held when the box opened doesn't count */
        for (int k = 0; k < PB_COUNT; k++) if (went & PBIT(k)) {
            if (k == PB_START) { cap_hint(h, kind == PAD_PS ? "Options always opens the menu. Press another." : "Start always opens the menu. Press another."); break; }
            cap_finish(h, IN_PAD + k); break;
        }
        return 0;
    }
    case WM_CLOSE: cap_finish(h, IN_NONE); return 0;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE && !g_cap.done) cap_finish(h, IN_NONE); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); FillRect(dc, &rc, GetSysColorBrush(COLOR_WINDOW));
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        HGDIOBJ old = SelectObject(dc, g_font_bold);
        RECT r = { S(12), S(16), rc.right - S(12), S(38) };
        DrawTextA(dc, k_actions[g_cap.action].label, -1, &r, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, g_font);
        r.top = S(42); r.bottom = S(64);
        DrawTextA(dc, g_cap.pad ? "Press a button on the controller, or push a stick." : "Press a key or mouse button, or turn the wheel.", -1, &r, DT_CENTER | DT_SINGLELINE);
        r.top = S(66); r.bottom = S(88);
        DrawTextA(dc, g_cap.hint, -1, &r, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
        SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
        r.top = S(92); r.bottom = S(114);
        DrawTextA(dc, "Esc: leave it as it is", -1, &r, DT_CENTER | DT_SINGLELINE);
        SelectObject(dc, old); EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static int capture_input(int action, int pad)
{
    memset(&g_cap, 0, sizeof g_cap); g_cap.pad = pad; g_cap.action = action; g_cap.result = IN_NONE;
    static int reg;
    if (!reg) {
        WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = cap_proc; wc.hInstance = g_inst; wc.lpszClassName = "RmCapture";
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassA(&wc); reg = 1;
    }
    RECT m, r = { 0, 0, S(380), S(124) }; GetWindowRect(g_main, &m);
    AdjustWindowRect(&r, WS_POPUP | WS_CAPTION, FALSE);
    int w = r.right - r.left, hh = r.bottom - r.top;
    HWND h = CreateWindowExA(0, "RmCapture", pad ? "Choose a controller button" : "Choose a key", WS_POPUP | WS_CAPTION,
                             (m.left + m.right - w) / 2, (m.top + m.bottom - hh) / 2, w, hh, g_main, NULL, g_inst, NULL);
    if (!h) return IN_NONE;
    EnableWindow(g_main, FALSE);
    ShowWindow(h, SW_SHOW); SetFocus(h); SetCapture(h);
    if (pad) SetTimer(h, 1, 15, NULL);
    MSG msg;
    while (!g_cap.done && GetMessageA(&msg, NULL, 0, 0) > 0) DispatchMessageA(&msg);    /* no TranslateMessage: no characters wanted */
    ReleaseCapture();
    EnableWindow(g_main, TRUE);
    DestroyWindow(h);
    SetActiveWindow(g_main);
    /* the rest of the press belongs to nobody: a button coming up, or a wheel still turning, which
       would scroll the list */
    for (ULONGLONG end = GetTickCount64() + 200; GetTickCount64() < end; Sleep(5))
        while (PeekMessageA(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) || PeekMessageA(&msg, NULL, WM_LBUTTONDOWN, WM_MOUSELAST, PM_REMOVE)) { }
    return g_cap.result;
}

static void bind_change(void)
{
    int a = bind_action(), col = g_bcol;
    if (a < 0) return;
    int in = capture_input(a, col == 2);
    SetFocus(g_blist);
    if (in == IN_NONE || in == bindings_get(a, col)) return;
    int own = bindings_owner(in, a);
    if (own >= 0) {
        char n[64], b[320]; input_name(in, n, sizeof n);
        snprintf(b, sizeof b, "%s is already used for \"%s\".\n\nUse it for \"%s\" instead?", n, k_actions[own].label, k_actions[a].label);
        if (MessageBoxA(g_main, b, "Ringmaster", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    }
    bindings_set(a, col, in);
    show_bindings(); update_status();
}

static void bind_clear(void)
{
    int a = bind_action();
    if (a < 0 || bindings_get(a, g_bcol) == IN_NONE) return;
    bindings_set(a, g_bcol, IN_NONE);
    show_bindings(); update_status();
}

static LRESULT bind_notify(NMHDR *n)
{
    switch (n->code) {
    case NM_CUSTOMDRAW: {
        /* the row's own colours: the heading rows in bold, the chosen cell in the selection colour,
           the rest of its row in a pale one */
        NMLVCUSTOMDRAW *cd = (NMLVCUSTOMDRAW *)n;
        int r = (int)cd->nmcd.dwItemSpec;
        switch (cd->nmcd.dwDrawStage) {
        case CDDS_PREPAINT: return CDRF_NOTIFYITEMDRAW;
        case CDDS_ITEMPREPAINT:
            if (r < 0 || r >= g_nbrow) return CDRF_DODEFAULT;
            cd->nmcd.uItemState &= ~(UINT)(CDIS_SELECTED | CDIS_FOCUS);
            if (g_brow[r] < 0) {
                SelectObject(cd->nmcd.hdc, g_font_bold);
                cd->clrTextBk = GetSysColor(COLOR_BTNFACE); cd->clrText = GetSysColor(COLOR_WINDOWTEXT);
                return CDRF_NEWFONT;
            }
            return CDRF_NOTIFYSUBITEMDRAW;
        case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
            int here = r == bind_row(), cell = here && cd->iSubItem == g_bcol + 1;
            cd->nmcd.uItemState &= ~(UINT)(CDIS_SELECTED | CDIS_FOCUS);
            cd->clrTextBk = GetSysColor(cell ? COLOR_HIGHLIGHT : COLOR_WINDOW);
            cd->clrText = GetSysColor(cell ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
            if (here && !cell) cd->clrTextBk = RGB(229, 241, 251);
            if (here && !cell) cd->clrText = RGB(0, 0, 0);
            return CDRF_NEWFONT;
        }
        }
        return CDRF_DODEFAULT;
    }
    case NM_CLICK: case NM_DBLCLK: {
        NMITEMACTIVATE *ia = (NMITEMACTIVATE *)n;
        LVHITTESTINFO ht; memset(&ht, 0, sizeof ht); ht.pt = ia->ptAction;
        ListView_SubItemHitTest(g_blist, &ht);
        if (ht.iItem < 0) return 0;
        if (ht.iSubItem > 0) g_bcol = ht.iSubItem - 1;
        InvalidateRect(g_blist, NULL, FALSE); bind_buttons();
        if (n->code == NM_DBLCLK && ht.iItem < g_nbrow && g_brow[ht.iItem] >= 0) PostMessageA(g_main, WM_COMMAND, ID_BCHANGE, 0);
        return 0;
    }
    case LVN_ITEMCHANGED: InvalidateRect(g_blist, NULL, FALSE); bind_buttons(); return 0;
    case LVN_KEYDOWN: {
        int k = ((NMLVKEYDOWN *)n)->wVKey;
        if (k == VK_LEFT && g_bcol > 0) g_bcol--;
        else if (k == VK_RIGHT && g_bcol < BIND_COLS - 1) g_bcol++;
        else if (k == VK_DELETE) { bind_clear(); return 0; }
        else if (k == VK_SPACE || k == VK_F2) { PostMessageA(g_main, WM_COMMAND, ID_BCHANGE, 0); return 0; }
        else return 0;
        InvalidateRect(g_blist, NULL, FALSE); bind_buttons();
        return 0;
    }
    }
    return 0;
}

static void layout_bindings(void)
{
    RECT rc; GetClientRect(g_pages[TAB_BINDINGS], &rc);
    int W = rc.right, m = S(10), bh = S(26), gap = S(6);
    HWND bs[] = { g_bchange, g_bclear, g_bkeys, g_bpad };
    int bw[] = { S(90), S(70), S(200), S(210) };
    int y0 = rc.bottom - m - bh, x = m;
    HDWP dw = BeginDeferWindowPos(8);
    dw = DeferWindowPos(dw, g_bnote, NULL, m, m, W - 2 * m, S(34), SWP_NOZORDER | SWP_NOACTIVATE);
    dw = DeferWindowPos(dw, g_blist, NULL, m, m + S(40), W - 2 * m, y0 - m - (m + S(40)), SWP_NOZORDER | SWP_NOACTIVATE);
    for (int k = 0; k < 4; k++) { dw = DeferWindowPos(dw, bs[k], NULL, x, y0, bw[k], bh, SWP_NOZORDER | SWP_NOACTIVATE); x += bw[k] + gap; }
    EndDeferWindowPos(dw);
    int lw = W - 2 * m - GetSystemMetrics(SM_CXVSCROLL) * (int)g_dpi / 96 - S(6), first = lw * 29 / 100, mid = lw * 23 / 100;
    ListView_SetColumnWidth(g_blist, 0, first);
    ListView_SetColumnWidth(g_blist, 1, mid); ListView_SetColumnWidth(g_blist, 2, mid);
    ListView_SetColumnWidth(g_blist, 3, lw - first - 2 * mid);
}

/* ------------------------------------------------------------ layout */
/* Positions are worked out here only when the page's size or the DPI changes. Scrolling never
   comes here: it moves the pixels and the controls together with ScrollWindowEx (page_scroll). */
static void layout_page(int tab)
{
    HWND page = g_pages[tab];
    RECT rc; GetClientRect(page, &rc);
    if (tab == TAB_BINDINGS) { layout_bindings(); return; }
    int W = rc.right, m = S(10), rowh = S(27), labw = S(210), ctlw = S(300), headh = S(24);
    if (tab == TAB_CHECK) {
        /* the buttons flow left to right and wrap onto a second row when the page is narrow */
        int bh = S(26), gap = S(6);
        HWND bs[] = { g_fix_sel, g_fix_all, g_reset_all, g_open_game, g_open_backups, g_remove };
        int bw[] = { S(150), S(130), S(230), S(130), S(150), S(150) };
        int bx[6], brow[6], rows = 1, x = m;
        for (int k = 0; k < 6; k++) {
            if (x > m && x + bw[k] > W - m) { rows++; x = m; }
            bx[k] = x; brow[k] = rows - 1; x += bw[k] + gap;
        }
        int y0 = rc.bottom - m - rows * bh - (rows - 1) * gap;
        HDWP dw = BeginDeferWindowPos(8);
        dw = DeferWindowPos(dw, g_check_note, NULL, m, m, W - 2 * m, S(36), SWP_NOZORDER | SWP_NOACTIVATE);
        dw = DeferWindowPos(dw, g_list, NULL, m, m + S(40), W - 2 * m, y0 - m - (m + S(40)), SWP_NOZORDER | SWP_NOACTIVATE);
        for (int k = 0; k < 6; k++)
            dw = DeferWindowPos(dw, bs[k], NULL, bx[k], y0 + brow[k] * (bh + gap), bw[k], bh, SWP_NOZORDER | SWP_NOACTIVATE);
        EndDeferWindowPos(dw);
        int cw[] = { S(70), S(230), S(120), S(110), S(130), S(400) };
        for (int k = 0; k < 6; k++) ListView_SetColumnWidth(g_list, k, cw[k]);
        return;
    }
    /* content coordinates first */
    int y = m, nh = 0;
    const char *group = NULL;
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (s->tab != tab || !shown(s)) continue;
        if (!group || strcmp(group, s->group) != 0) {
            if (group) y += S(10);
            group = s->group;
            if (nh < MAX_HEADINGS) { g_head[tab][nh].text = s->group; g_head[tab][nh].y = y; nh++; }
            y += headh;
        }
        g_ctl[i].y = y; g_ctl[i].h = rowh;
        y += rowh;
    }
    g_nhead[tab] = nh;
    g_page_height[tab] = y + m;
    int max = g_page_height[tab] - rc.bottom;
    if (max < 0) max = 0;
    if (g_page_scroll[tab] > max) g_page_scroll[tab] = max;
    int off = g_page_scroll[tab];
    /* then place the controls, all in one go, without redrawing them one by one (SWP_NOREDRAW;
       not WM_SETREDRAW, which works by clearing and setting WS_VISIBLE and so would show every
       hidden page) */
    HDWP dw = BeginDeferWindowPos(2 * g_nsettings + 1);
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (s->tab != tab || !shown(s)) continue;
        int x = m + S(14), ry = g_ctl[i].y - off;
        if (s->type == ST_NOTE) {
            dw = DeferWindowPos(dw, g_ctl[i].label, NULL, x, ry + S(4), W - 2 * m - S(28), rowh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        } else {
            dw = DeferWindowPos(dw, g_ctl[i].label, NULL, x, ry + S(4), labw, rowh - S(4), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
            int ch = s->type == ST_COMBO || s->type == ST_RES || s->type == ST_MONITOR ? S(300) : S(23);
            int cw = s->type == ST_CHECK ? S(24) : s->type == ST_NUMBER ? S(90) : ctlw;
            dw = DeferWindowPos(dw, g_ctl[i].ctl, NULL, x + labw + S(8), ry + S(1), cw, ch, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        }
    }
    EndDeferWindowPos(dw);
    SCROLLINFO si = { sizeof si, SIF_RANGE | SIF_PAGE | SIF_POS, 0, g_page_height[tab] - 1, (UINT)rc.bottom, off, 0 };
    SetScrollInfo(page, SB_VERT, &si, TRUE);
    /* one repaint of the page and its controls, after everything has moved */
    RedrawWindow(page, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

/* Scroll a page: the pixels already on screen and the child controls move together in one
   block (ScrollWindowEx with SW_SCROLLCHILDREN), and only the strip that comes into view is
   painted - as Windows' own scrolling windows do. */
static void page_scroll_to(int tab, int pos)
{
    HWND page = g_pages[tab];
    RECT rc; GetClientRect(page, &rc);
    int max = g_page_height[tab] - rc.bottom;
    if (max < 0) max = 0;
    if (pos > max) pos = max;
    if (pos < 0) pos = 0;
    int dy = g_page_scroll[tab] - pos;
    if (!dy) return;
    g_page_scroll[tab] = pos;
    SCROLLINFO si = { sizeof si, SIF_POS, 0, 0, 0, pos, 0 };
    SetScrollInfo(page, SB_VERT, &si, TRUE);
    ScrollWindowEx(page, 0, dy, NULL, NULL, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
    UpdateWindow(page);
}

/* Keep a newly focused control (Tab key) fully in view. */
static void page_show_control(HWND c)
{
    if (!c) return;
    HWND page = GetParent(c);
    int tab = -1;
    for (int t = 0; t < TAB_COUNT; t++) if (g_pages[t] == page) tab = t;
    if (tab < 0 || tab == TAB_CHECK || tab == TAB_BINDINGS) return;
    for (int i = 0; i < g_nsettings; i++) {
        if (g_ctl[i].ctl != c && g_ctl[i].label != c) continue;
        RECT rc; GetClientRect(page, &rc);
        int top = g_ctl[i].y, bottom = g_ctl[i].y + g_ctl[i].h, pos = g_page_scroll[tab];
        /* the section heading too, when this is the first row under it */
        for (int k = 0; k < g_nhead[tab]; k++) if (g_head[tab][k].y < top && top - g_head[tab][k].y <= S(24)) top = g_head[tab][k].y;
        if (top - S(6) < pos) page_scroll_to(tab, top - S(6));
        else if (bottom + S(6) > pos + rc.bottom) page_scroll_to(tab, bottom + S(6) - rc.bottom);
        return;
    }
}

/* Bottom bar: three lines at the left (advanced options, direct start, status), the buttons at the right. */
static int bar_h(void) { return S(62); }
/* Bottom bar sizes. A checkbox is as wide as its text, measured in the current font. */
static int bar_button_w(void) { return S(88); }
static int check_w(HWND c)
{
    char t[160]; GetWindowTextA(c, t, sizeof t);
    HDC dc = GetDC(c); HGDIOBJ old = SelectObject(dc, g_font);
    SIZE sz; GetTextExtentPoint32A(dc, t, (int)strlen(t), &sz);
    SelectObject(dc, old); ReleaseDC(c, dc);
    return sz.cx + GetSystemMetrics(SM_CXMENUCHECK) * (int)g_dpi / 96 + S(12);
}
/* Banner (resource 2, art/banner.bmp) between the title bar and the tabs. Its drawn size is
   fixed in logical pixels (the artwork's 665 x 100 at 100% scaling), whatever the bitmap's own
   size, so a larger copy of the artwork can replace it for sharper high-DPI drawing. */
#define BANNER_W 665
#define BANNER_H 100
static HBITMAP g_banner;
static int banner_pad(void) { return S(8); }
static void banner_rect(RECT *out)
{
    RECT rc; GetClientRect(g_main, &rc);
    int w = S(BANNER_W), avail = rc.right - 2 * S(10);
    if (w > avail) w = avail;                       /* only while the window is being created */
    if (w < 0) w = 0;
    int h = w * BANNER_H / BANNER_W;
    out->left = (rc.right - w) / 2; out->top = banner_pad();
    out->right = out->left + w; out->bottom = out->top + h;
}
static int content_top(void) { return g_banner ? banner_pad() + S(BANNER_H) + banner_pad() : S(10); }

/* Narrowest client area that fits the bottom bar (checkbox + three buttons) and the banner. */
static int min_client_w(void)
{
    int bar = S(10) + check_w(g_direct) + S(20) + 3 * bar_button_w() + S(12) + S(10);
    int ban = g_banner ? S(BANNER_W) + 2 * S(10) : 0;
    return bar > ban ? bar : ban;
}

/* All main-window children move in one DeferWindowPos block, so a resize never shows a
   half-moved bottom bar; the class has CS_HREDRAW | CS_VREDRAW, so the main window's own
   background is repainted in full after each size change. */
static void layout(void)
{
    RECT rc; GetClientRect(g_main, &rc);
    int m = S(10), bh = S(28), bw = bar_button_w();
    int by = rc.bottom - m - bar_h(), top = content_top();
    RECT tr = { 0, 0, rc.right - 2 * m, by - m - top };
    TabCtrl_AdjustRect(g_tab, FALSE, &tr);
    int pw = tr.right - tr.left, ph = tr.bottom - tr.top;
    HDWP dw = BeginDeferWindowPos(8 + TAB_COUNT);
    dw = DeferWindowPos(dw, g_tab, NULL, m, top, rc.right - 2 * m, by - m - top, SWP_NOZORDER | SWP_NOACTIVATE);
    for (int t = 0; t < TAB_COUNT; t++)   /* a size change sends WM_SIZE, which lays the page out */
        dw = DeferWindowPos(dw, g_pages[t], NULL, m + tr.left, top + tr.top, pw, ph, SWP_NOZORDER | SWP_NOACTIVATE);
    int bx = rc.right - m - 3 * bw - S(12), l1 = by, l2 = by + S(22), l3 = by + S(44);
    int btn = rc.bottom - m - bh;
    dw = DeferWindowPos(dw, g_play, NULL, bx, btn, bw, bh, SWP_NOZORDER | SWP_NOACTIVATE);
    dw = DeferWindowPos(dw, g_save, NULL, bx + bw + S(6), btn, bw, bh, SWP_NOZORDER | SWP_NOACTIVATE);
    dw = DeferWindowPos(dw, g_close, NULL, bx + 2 * (bw + S(6)), btn, bw, bh, SWP_NOZORDER | SWP_NOACTIVATE);
    int lw = bx - S(16) - m;
    int aw = check_w(g_adv);
    dw = DeferWindowPos(dw, g_adv, NULL, m, l1, aw, S(20), SWP_NOZORDER | SWP_NOACTIVATE);
    dw = DeferWindowPos(dw, g_hidden, NULL, m + aw + S(16), l1 + S(2), rc.right - 2 * m - aw - S(16), S(18), SWP_NOZORDER | SWP_NOACTIVATE);
    int dwid = check_w(g_direct); if (dwid > lw) dwid = lw;
    dw = DeferWindowPos(dw, g_direct, NULL, m, l2, dwid, S(20), SWP_NOZORDER | SWP_NOACTIVATE);
    dw = DeferWindowPos(dw, g_status, NULL, m, l3, lw, S(18), SWP_NOZORDER | SWP_NOACTIVATE);
    EndDeferWindowPos(dw);
}

/* Size the window to its content and centre it on its monitor's work area: wide enough for the
   bottom bar, tall enough that every settings tab fits unscrolled, except the long ones once their advanced options are shown. */
static void fit_window(void)
{
    int need = S(430);            /* the lists on Bindings and Check want some room */
    for (int t = 0; t < TAB_COUNT; t++) {
        if (t == TAB_CHECK || t == TAB_BINDINGS || t == TAB_TESTING || (g_advanced && (t == TAB_GRAPHICS || t == TAB_CONTROLS))) continue;
        if (g_page_height[t] > need) need = g_page_height[t];
    }
    int m = S(10);
    int cw = min_client_w();
    /* tab control size for a page of the wanted height: the inverse of TabCtrl_AdjustRect */
    RECT tr = { 0, 0, cw - 2 * m, need };
    TabCtrl_AdjustRect(g_tab, TRUE, &tr);
    int ch = content_top() + (tr.bottom - tr.top) + m + bar_h() + m;
    RECT wr, cr; GetWindowRect(g_main, &wr); GetClientRect(g_main, &cr);
    int fw = (wr.right - wr.left) - cr.right, fh = (wr.bottom - wr.top) - cr.bottom;
    MONITORINFO mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi;
    GetMonitorInfoA(MonitorFromWindow(g_main, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT a = mi.rcWork;
    int w = cw + fw, h = ch + fh;
    if (w > a.right - a.left) w = a.right - a.left;
    if (h > a.bottom - a.top) h = a.bottom - a.top;
    SetWindowPos(g_main, NULL, a.left + (a.right - a.left - w) / 2, a.top + (a.bottom - a.top - h) / 2, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

/* Put the settings that belong on the pages now there, and take the others off. */
static void show_settings(void)
{
    for (int i = 0; i < g_nsettings; i++) {
        int on = shown(&g_settings[i]) ? SW_SHOW : SW_HIDE;
        if (g_ctl[i].label) ShowWindow(g_ctl[i].label, on);
        if (g_ctl[i].ctl) ShowWindow(g_ctl[i].ctl, on);
    }
    for (int t = 0; t < TAB_COUNT; t++) { g_page_scroll[t] = 0; layout_page(t); }
    update_status();
}

/* ------------------------------------------------------------ actions */
static void select_tab(int t);
static void page_show_control(HWND c);
static void show_settings(void);
static int validate(void)
{
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (s->type != ST_NUMBER || s->src == SRC_NONE) continue;
        char *e; double v = strtod(s->cur, &e);
        while (*e == ' ') e++;
        if (!s->cur[0] || *e || v < s->minv || v > s->maxv) {
            char msg[256];
            snprintf(msg, sizeof msg, "%s: please enter a number from %g to %g.", s->label, s->minv, s->maxv);
            if (!shown(s)) {        /* a bad value from the file: bring the setting up, or put a testing one right */
                if (s->tab == TAB_TESTING || s->tab < 0) { setting_reset(s); continue; }
                g_advanced = 1; SendMessageA(g_adv, BM_SETCHECK, BST_CHECKED, 0); show_settings();
            }
            if (s->tab >= 0) select_tab(s->tab);
            MessageBoxA(g_main, msg, "Ringmaster", MB_ICONWARNING);
            if (g_ctl[i].ctl) SetFocus(g_ctl[i].ctl);
            return 0;
        }
    }
    return 1;
}

static int do_save(void)
{
    if (!validate()) return 0;
    if (!settings_dirty() && !settings_upkeep()) return 1;
    char err[256] = "";
    if (!settings_save(err, sizeof err)) { MessageBoxA(g_main, err, "Ringmaster", MB_ICONERROR); return 0; }
    show_values();
    show_bindings();
    refresh_checks();
    update_status();
    return 1;
}

/* Wine and Proton (Steam Deck) have a dinput.dll of their own and use it even when ours is next to the game, so there was
   no controller, no mouse fix and none of the fixes to the game's code. This tells them to take ours, for CLIENT.EXE only.
   It is Wine's own per-program setting (winecfg, Libraries); on Windows nothing is written. */
static void wine_use_our_dinput(void)
{
    if (!on_wine()) return;
    HKEY k; char now[64] = ""; DWORD n = sizeof now - 1;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Wine\\AppDefaults\\client.exe\\DllOverrides", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, NULL)) return;
    if (RegQueryValueExA(k, "dinput", NULL, NULL, (BYTE *)now, &n) || (now[0] != 'n' && now[0] != 'N'))
        RegSetValueExA(k, "dinput", 0, REG_SZ, (const BYTE *)"native,builtin", sizeof "native,builtin");
    RegCloseKey(k);
}

static int launch_game(HWND owner)
{
    char missing[64];
    if (missing_game_file(missing, sizeof missing)) {
        char msg[512]; snprintf(msg, sizeof msg, "%s isn't in %s.\n\nRingmaster.exe needs to be in the game folder.", missing, g_game);
        MessageBoxA(owner, msg, "Ringmaster", MB_ICONERROR);
        return 0;
    }
    char cmd[2048];
    if (!build_command_line(cmd, sizeof cmd)) return 0;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    wine_use_our_dinput();
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, g_game, &si, &pi)) {
        char msg[512]; snprintf(msg, sizeof msg, "Couldn't start the game (error %lu).", GetLastError());
        MessageBoxA(owner, msg, "Ringmaster", MB_ICONERROR);
        return 0;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

static void open_folder(const char *sub)
{
    char p[MAX_PATH];
    if (sub) { snprintf(p, sizeof p, "%s\\%s", g_game, sub); CreateDirectoryA(p, NULL); }
    else snprintf(p, sizeof p, "%s", g_game);
    ShellExecuteA(g_main, "open", p, NULL, NULL, SW_SHOWNORMAL);
}

static void on_setting(int i, int code)
{
    Setting *s = &g_settings[i];
    HWND c = g_ctl[i].ctl;
    if (s->flags & F_LATER) return;
    switch (s->type) {
    case ST_CHECK:
        if (code != BN_CLICKED) return;
        { char items[2][160]; split(s->choices, items, 2);
          snprintf(s->cur, RM_VAL, "%s", SendMessageA(c, BM_GETCHECK, 0, 0) == BST_CHECKED ? items[0] : items[1]); }
        break;
    case ST_COMBO: {
        if (code != CBN_SELCHANGE) return;
        int sel = (int)SendMessageA(c, CB_GETCURSEL, 0, 0);
        int k = (int)SendMessageA(c, CB_GETITEMDATA, sel, 0);
        if (k < 0) return;
        if (!strcmp(s->key, "c_Crosshair")) snprintf(crosshair_folder()->cur, RM_VAL, "%s", k >= CROSS_ITEM ? g_cross[k - CROSS_ITEM] : "");
        if (k >= CROSS_ITEM) { snprintf(s->cur, RM_VAL, "2"); break; }
        char items[16][160]; split(s->choices, items, 16);
        char v[RM_VAL], l[160]; choice_value(items[k], v, sizeof v, l, sizeof l);
        snprintf(s->cur, RM_VAL, "%s", v);
        break;
    }
    case ST_RES: {
        if (code != CBN_SELCHANGE) return;
        int sel = (int)SendMessageA(c, CB_GETCURSEL, 0, 0);
        int d = (int)SendMessageA(c, CB_GETITEMDATA, sel, 0);
        snprintf(s->cur, RM_VAL, "%d", d / 10000); snprintf(s->cur2, RM_VAL, "%d", d % 10000);
        break;
    }
    case ST_MONITOR: {
        if (code != CBN_SELCHANGE) return;
        int sel = (int)SendMessageA(c, CB_GETCURSEL, 0, 0);
        int k = (int)SendMessageA(c, CB_GETITEMDATA, sel, 0);
        if (k < 0) return;                                  /* the not-connected entry: keep it */
        snprintf(s->cur, RM_VAL, "%s", k == 100 || k >= g_nmons ? "" : g_mons[k].dev);
        /* the resolution list shows the chosen monitor's modes, and its default is that monitor's size */
        mon_set_res_default();
        for (int r = 0; r < g_nsettings; r++)
            if (g_settings[r].type == ST_RES) { fill_combo(r); update_label(r); }
        break;
    }
    case ST_NUMBER:
        if (code != EN_CHANGE) return;
        GetWindowTextA(c, s->cur, RM_VAL);
        break;
    default: return;
    }
    if (s->src == SRC_PROXY && !strcmp(s->key, "Enabled") && controller_on()) bindings_pad_on(NULL);
    if (s->tab == TAB_DISPLAY && (s->type == ST_RES || s->type == ST_MONITOR || !strcmp(s->key, "Windowed")))
        for (int r = 0; r < g_nsettings; r++) if (g_settings[r].flags & F_3DSIZE) fill_combo(r);     /* the sizes changed */
    update_label(i);
    update_status();
}

/* ------------------------------------------------------------ pages */
static void page_paint(HWND h, int tab)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    if (tab != TAB_CHECK && tab != TAB_BINDINGS) {
        RECT rc; GetClientRect(h, &rc);
        int m = S(10), off = g_page_scroll[tab];
        HFONT old = (HFONT)SelectObject(dc, g_font_bold);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        HPEN pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DSHADOW));
        HPEN oldpen = (HPEN)SelectObject(dc, pen);
        for (int k = 0; k < g_nhead[tab]; k++) {
            int y = g_head[tab][k].y - off;
            if (y > ps.rcPaint.bottom || y + S(24) < ps.rcPaint.top) continue;
            RECT tr = { m, y, rc.right - m, y + S(20) };
            DrawTextA(dc, g_head[tab][k].text, -1, &tr, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_CALCRECT);
            int th = tr.bottom - tr.top, ty = y + (S(20) - th) / 2;
            OffsetRect(&tr, 0, ty - tr.top);
            DrawTextA(dc, g_head[tab][k].text, -1, &tr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
            int ly = ty + th / 2 + 1;
            MoveToEx(dc, tr.right + S(8), ly, NULL);
            LineTo(dc, rc.right - m, ly);
        }
        SelectObject(dc, oldpen); DeleteObject(pen);
        SelectObject(dc, old);
    }
    EndPaint(h, &ps);
}

static LRESULT CALLBACK page_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int tab = (int)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (msg) {
    case WM_NCCALCSIZE: { RECT was = *(RECT *)lp; LRESULT r = DefWindowProcA(h, msg, wp, lp); ui_edge(h, (RECT *)lp, was); return r; }
    case WM_COMMAND: case WM_NOTIFY:
        return SendMessageA(g_main, msg, wp, lp);
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        /* opaque, in the page's own colour: a label that moves or changes never leaves old
           text behind, and needs no repaint of the page under it */
        HDC dc = (HDC)wp;
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, GetSysColor(COLOR_WINDOW));
        SetTextColor(dc, GetSysColor(IsWindowEnabled((HWND)lp) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    case WM_MOUSEWHEEL: {
        if (tab == TAB_CHECK || tab == TAB_BINDINGS) break;
        /* in proportion to the wheel's movement (fine-grained wheels and touchpads send small
           steps): the Windows "lines per notch" setting, 20 pixels a line at 96 dpi */
        UINT lines = 3;
        SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        RECT rc; GetClientRect(h, &rc);
        int per_notch = lines == WHEEL_PAGESCROLL ? rc.bottom : (int)lines * S(20);
        int acc = g_wheel_rest[tab] + GET_WHEEL_DELTA_WPARAM(wp) * per_notch;
        int px = acc / WHEEL_DELTA;
        g_wheel_rest[tab] = acc - px * WHEEL_DELTA;
        if (px) page_scroll_to(tab, g_page_scroll[tab] - px);
        return 0;
    }
    case WM_VSCROLL: {
        RECT rc; GetClientRect(h, &rc);
        int pos = g_page_scroll[tab];
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= S(20); break;
        case SB_LINEDOWN: pos += S(20); break;
        case SB_PAGEUP: pos -= rc.bottom - S(20); break;
        case SB_PAGEDOWN: pos += rc.bottom - S(20); break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = g_page_height[tab]; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: {
            SCROLLINFO si = { sizeof si, SIF_TRACKPOS, 0, 0, 0, 0, 0 };
            GetScrollInfo(h, SB_VERT, &si); pos = si.nTrackPos; break;
        }
        default: return 0;
        }
        page_scroll_to(tab, pos);
        return 0;
    }
    case WM_SIZE:
        layout_page(tab);
        return 0;
    case WM_ERASEBKGND: {
        RECT rc; GetClientRect(h, &rc); FillRect((HDC)wp, &rc, GetSysColorBrush(COLOR_WINDOW)); return 1;
    }
    case WM_PAINT:
        page_paint(h, tab);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static void add_tip(HWND ctl, const char *text)
{
    if (!text || !ctl) return;
    TOOLINFOA ti; memset(&ti, 0, sizeof ti);
    ti.cbSize = sizeof ti; ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = g_main; ti.uId = (UINT_PTR)ctl; ti.lpszText = (char *)text;
    SendMessageA(g_tip, TTM_ADDTOOLA, 0, (LPARAM)&ti);
}

static void create_controls(void)
{
    g_ctl = calloc(g_nsettings, sizeof *g_ctl);
    g_tab = CreateWindowExA(0, WC_TABCONTROLA, "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, g_main, (HMENU)ID_TAB, g_inst, NULL);
    for (int t = 0; t < TAB_COUNT; t++) {
        TCITEMA ti; memset(&ti, 0, sizeof ti); ti.mask = TCIF_TEXT; ti.pszText = (char *)k_tab_names[t];
        if (t != TAB_TESTING || g_testing) TabCtrl_InsertItem(g_tab, t, &ti);     /* the last tab */
        /* Pages sit over the tab control's display area as siblings, above it in the stacking
           order (set once here); both clip their siblings, so neither paints over the other.
           WS_CLIPCHILDREN: the page never paints under its controls. */
        g_pages[t] = CreateWindowExA(WS_EX_CONTROLPARENT, "RmPage", "",
                                     WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | (t == TAB_CHECK || t == TAB_BINDINGS ? 0 : WS_VSCROLL),
                                     0, 0, 10, 10, g_main, NULL, g_inst, NULL);
        SetWindowLongPtrA(g_pages[t], GWLP_USERDATA, t);
        SetWindowPos(g_pages[t], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    g_tip = CreateWindowExA(WS_EX_TOPMOST, TOOLTIPS_CLASSA, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, g_main, NULL, g_inst, NULL);
    SendMessageA(g_tip, TTM_SETMAXTIPWIDTH, 0, S(420));
    { LOGFONTA q; if (ui_face(&q)) SendMessageA(g_tip, WM_SETFONT, (WPARAM)g_font, 0); }
    SendMessageA(g_tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 20000);

    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (s->tab < 0 || s->tab == TAB_CHECK) continue;
        HWND page = g_pages[s->tab];
        HMENU id = (HMENU)(INT_PTR)(ID_SETTING0 + i);
        DWORD dis = (s->flags & F_LATER) ? WS_DISABLED : 0;
        if (s->type == ST_NOTE) {
            g_ctl[i].label = CreateWindowExA(0, "STATIC", s->label, WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, page, NULL, g_inst, NULL);
            continue;
        }
        g_ctl[i].label = CreateWindowExA(0, "STATIC", s->label, WS_CHILD | WS_VISIBLE | SS_NOTIFY | dis, 0, 0, 10, 10, page, NULL, g_inst, NULL);
        switch (s->type) {
        case ST_CHECK:
            g_ctl[i].ctl = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | dis, 0, 0, 10, 10, page, id, g_inst, NULL);
            break;
        case ST_COMBO: case ST_RES: case ST_MONITOR:
            g_ctl[i].ctl = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | dis, 0, 0, 10, 10, page, id, g_inst, NULL);
            break;
        case ST_NUMBER:
            g_ctl[i].ctl = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | dis, 0, 0, 10, 10, page, id, g_inst, NULL);
            ui_keep_edge(g_ctl[i].ctl);
            break;
        default: break;
        }
        char tip[512];
        if (s->src != SRC_NONE)
            snprintf(tip, sizeof tip, "%s%s(%s: %s; Ringmaster default %s)", s->help ? s->help : "", s->help ? "\n" : "",
                     src_file(s->src), s->key, s->type == ST_RES ? "the monitor's resolution" : setting_default(s));
        else snprintf(tip, sizeof tip, "%s", s->help ? s->help : "");
        char *keep = _strdup(tip);
        add_tip(g_ctl[i].label, keep); add_tip(g_ctl[i].ctl, keep);
    }

    HWND bp = g_pages[TAB_BINDINGS];
    g_bnote = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, bp, NULL, g_inst, NULL);
    g_blist = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | LVS_NOSORTHEADER,
                              0, 0, 10, 10, bp, (HMENU)ID_BLIST, g_inst, NULL);
    ui_keep_edge(g_blist);
    ListView_SetExtendedListViewStyle(g_blist, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    static const char *bcols[] = { "Action", "Keyboard / mouse", "Second key", "Controller" };
    for (int k = 0; k < 4; k++) {
        LVCOLUMNA c; memset(&c, 0, sizeof c); c.mask = LVCF_TEXT | LVCF_WIDTH; c.pszText = (char *)bcols[k]; c.cx = 100;
        ListView_InsertColumn(g_blist, k, &c);
    }
    g_bchange = CreateWindowExA(0, "BUTTON", "Change...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, bp, (HMENU)ID_BCHANGE, g_inst, NULL);
    g_bclear = CreateWindowExA(0, "BUTTON", "Clear", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, bp, (HMENU)ID_BCLEAR, g_inst, NULL);
    g_bkeys = CreateWindowExA(0, "BUTTON", "Reset keys...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, bp, (HMENU)ID_BKEYS, g_inst, NULL);
    g_bpad = CreateWindowExA(0, "BUTTON", "Controller: back to the default", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, bp, (HMENU)ID_BPAD, g_inst, NULL);

    HWND cp = g_pages[TAB_CHECK];
    g_check_note = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, cp, NULL, g_inst, NULL);
    g_list = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS,
                             0, 0, 10, 10, cp, (HMENU)ID_LIST, g_inst, NULL);
    ui_keep_edge(g_list);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_INFOTIP);
    static const char *cols[] = { "", "Setting", "File", "Now", "Ringmaster default", "Why" };
    for (int k = 0; k < 6; k++) {
        LVCOLUMNA c; memset(&c, 0, sizeof c); c.mask = LVCF_TEXT | LVCF_WIDTH; c.pszText = (char *)cols[k]; c.cx = 100;
        ListView_InsertColumn(g_list, k, &c);
    }
    g_fix_sel = CreateWindowExA(0, "BUTTON", "Fix / reset selected", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_FIX_SEL, g_inst, NULL);
    g_fix_all = CreateWindowExA(0, "BUTTON", "Fix all problems", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_FIX_ALL, g_inst, NULL);
    g_reset_all = CreateWindowExA(0, "BUTTON", "Reset everything to Ringmaster defaults", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_RESET_ALL, g_inst, NULL);
    g_open_game = CreateWindowExA(0, "BUTTON", "Open game folder", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_OPEN_GAME, g_inst, NULL);
    g_open_backups = CreateWindowExA(0, "BUTTON", "Open backups folder", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_OPEN_BACKUPS, g_inst, NULL);
    g_remove = CreateWindowExA(0, "BUTTON", "Remove Ringmaster...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, cp, (HMENU)ID_REMOVE, g_inst, NULL);

    g_play = CreateWindowExA(0, "BUTTON", "Play", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 10, 10, g_main, (HMENU)ID_PLAY, g_inst, NULL);
    g_save = CreateWindowExA(0, "BUTTON", "Save", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, g_main, (HMENU)ID_SAVE, g_inst, NULL);
    g_close = CreateWindowExA(0, "BUTTON", "Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, g_main, (HMENU)ID_CLOSE, g_inst, NULL);
    g_direct = CreateWindowExA(0, "BUTTON", "Start the game directly next time (hold Shift to open this window)",
                               WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_DIRECT, g_inst, NULL);
    g_status = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS, 0, 0, 10, 10, g_main, NULL, g_inst, NULL);
    g_adv = CreateWindowExA(0, "BUTTON", "Show advanced options", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 0, 0, 10, 10, g_main, (HMENU)ID_ADVANCED, g_inst, NULL);
    g_hidden = CreateWindowExA(0, "STATIC", "", WS_CHILD | SS_NOTIFY | SS_ENDELLIPSIS, 0, 0, 10, 10, g_main, (HMENU)ID_HIDDEN, g_inst, NULL);
    SetWindowPos(g_adv, g_tab, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    add_tip(g_adv, "Fine-tuning, and switches for parts of the picture and the HUD. Ringmaster's defaults suit nearly everyone.");
    SendMessageA(g_adv, BM_SETCHECK, g_advanced ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageA(g_direct, BM_SETCHECK, self_get_int("StartDirect", 0) ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void apply_fonts(void)
{
    EnumChildWindows(g_main, set_font_cb, (LPARAM)g_font);
    for (int t = 0; t < TAB_COUNT; t++) EnumChildWindows(g_pages[t], set_font_cb, (LPARAM)g_font);
    SendMessageA(g_play, WM_SETFONT, (WPARAM)g_font_bold, TRUE);
}

static int g_cur_tab = -1;
static void select_tab(int t)
{
    if (t < 0 || t >= TAB_COUNT || (t == TAB_TESTING && !g_testing)) t = 0;
    if (TabCtrl_GetCurSel(g_tab) != t) TabCtrl_SetCurSel(g_tab, t);
    if (t == g_cur_tab) return;
    /* show the new page before hiding the old, so the tab control's body never shows between */
    ShowWindow(g_pages[t], SW_SHOW);
    if (g_cur_tab >= 0) ShowWindow(g_pages[g_cur_tab], SW_HIDE);
    g_cur_tab = t;
    if (t == TAB_CHECK) refresh_checks();
    if (t == TAB_BINDINGS) { show_bindings(); SetTimer(g_main, ID_PADTIMER, 200, NULL); } else KillTimer(g_main, ID_PADTIMER);
    self_set_int("LastTab", t);
}

static int confirm_close(void)
{
    if (!settings_dirty()) return 1;
    int r = MessageBoxA(g_main, "Save your changes?", "Ringmaster", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return do_save();
    return 1;
}

/* Title-bar and taskbar icons at the window's own DPI, picked from the sizes in
   icon/ringmaster.ico (the class icon alone would be scaled down from one size). */
static void set_window_icons(HWND h)
{
    static HICON big, small;
    int bs = S(32), ss = S(16);
    HICON nb = (HICON)LoadImageA(g_inst, MAKEINTRESOURCEA(1), IMAGE_ICON, bs, bs, LR_DEFAULTCOLOR);
    HICON ns = (HICON)LoadImageA(g_inst, MAKEINTRESOURCEA(1), IMAGE_ICON, ss, ss, LR_DEFAULTCOLOR);
    if (nb) SendMessageA(h, WM_SETICON, ICON_BIG, (LPARAM)nb);
    if (ns) SendMessageA(h, WM_SETICON, ICON_SMALL, (LPARAM)ns);
    if (nb && big) DestroyIcon(big);
    if (ns && small) DestroyIcon(small);
    if (nb) big = nb;
    if (ns) small = ns;
}

static LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (wp == ID_PADTIMER && controller_on()) { pad_raw r; pad_names(padsrc_read(&r)); }
        return 0;
    case WM_CREATE:
        g_main = h;
        g_dpi = dpi_for(h);
        make_fonts();
        g_banner = (HBITMAP)LoadImageA(g_inst, MAKEINTRESOURCEA(2), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
        create_controls();
        apply_fonts();
        set_window_icons(h);
        show_values();
        show_settings();
        return 0;
    case WM_SETCURSOR:
        if ((HWND)wp == g_hidden) { SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE; }
        break;
    case WM_SIZE:
        if (g_tab) layout();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        if (g_direct) {
            RECT wr, cr; GetWindowRect(h, &wr); GetClientRect(h, &cr);
            mm->ptMinTrackSize.x = min_client_w() + (wr.right - wr.left) - cr.right;
            mm->ptMinTrackSize.y = S(380) + (wr.bottom - wr.top) - cr.bottom;
        }
        return 0;
    }
    case 0x02E0: {   /* WM_DPICHANGED */
        g_dpi = HIWORD(wp);
        make_fonts(); apply_fonts();
        set_window_icons(h);
        SendMessageA(g_tip, TTM_SETMAXTIPWIDTH, 0, S(420));
        { LOGFONTA q; if (ui_face(&q)) SendMessageA(g_tip, WM_SETFONT, (WPARAM)g_font, 0); }
        RECT *r = (RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        for (int t = 0; t < TAB_COUNT; t++) layout_page(t);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        if (n->idFrom == ID_TAB && n->code == TCN_SELCHANGE) select_tab(TabCtrl_GetCurSel(g_tab));
        if (n->idFrom == ID_BLIST) return bind_notify(n);
        if (n->idFrom == ID_LIST && n->code == NM_DBLCLK) SendMessageA(h, WM_COMMAND, ID_FIX_SEL, 0);
        return 0;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        SetBkMode(dc, OPAQUE); SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
        SetTextColor(dc, (HWND)lp == g_hidden ? RGB(0, 84, 180) : GetSysColor(COLOR_BTNTEXT));     /* Wine's own link colour is too pale to read */
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id >= ID_SETTING0 && id < ID_SETTING0 + g_nsettings) { on_setting(id - ID_SETTING0, code); return 0; }
        switch (id) {
        case ID_PLAY:
            if (do_save() && launch_game(h)) DestroyWindow(h);
            return 0;
        case ID_SAVE: do_save(); return 0;
        case ID_CLOSE: if (confirm_close()) DestroyWindow(h); return 0;
        case ID_DIRECT: self_set_int("StartDirect", SendMessageA(g_direct, BM_GETCHECK, 0, 0) == BST_CHECKED); return 0;
        case ID_ADVANCED:
            g_advanced = SendMessageA(g_adv, BM_GETCHECK, 0, 0) == BST_CHECKED;
            self_set_int("ShowAdvanced", g_advanced); show_settings(); return 0;
        case ID_HIDDEN: if (code == STN_CLICKED) select_tab(TAB_CHECK); return 0;
        case ID_FIX_SEL: {
            int sel = -1, any = 0;
            while ((sel = ListView_GetNextItem(g_list, sel, LVNI_SELECTED)) >= 0) {
                LVITEMA it; memset(&it, 0, sizeof it); it.mask = LVIF_PARAM; it.iItem = sel;
                ListView_GetItem(g_list, &it);
                if (it.lParam >= 0 && it.lParam < g_nrows && g_rows[it.lParam].kind < 2) { checks_fix(&g_rows[it.lParam]); any = 1; }
            }
            if (any) { show_values(); refresh_checks(); update_status(); }
            return 0;
        }
        case ID_FIX_ALL:
            for (int r = 0; r < g_nrows; r++) if (g_rows[r].kind == 1) checks_fix(&g_rows[r]);
            show_values(); refresh_checks(); update_status();
            return 0;
        case ID_RESET_ALL:
            if (MessageBoxA(h, "Reset every setting in this launcher to Ringmaster's defaults, and fix all problems?\n\n"
                               "Key bindings, your profile and save names are kept. Nothing is written until you Save or Play.",
                            "Ringmaster", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 0;
            for (int i = 0; i < g_nsettings; i++) if (!(g_settings[i].flags & F_LATER)) setting_reset(&g_settings[i]);
            for (int r = 0; r < g_nrows; r++) if (g_rows[r].kind == 1) checks_fix(&g_rows[r]);
            show_values(); refresh_checks(); update_status();
            return 0;
        case ID_BCHANGE: bind_change(); return 0;
        case ID_BCLEAR: bind_clear(); return 0;
        case ID_BKEYS:
        {
            int a = MessageBoxA(h, "Replace every keyboard and mouse binding with Ringmaster's layout (WASD)?\n\nYes: Ringmaster's layout\nNo: the original game's layout (ESDF)\nCancel: leave them as they are\n\n"
                                "The controller stays as it is. Nothing is written until you Save or Play.", "Ringmaster", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (a != IDYES && a != IDNO) return 0;
            bindings_reset_keys(a == IDNO);
        }
            show_bindings(); update_status(); return 0;
        case ID_BPAD:
            if (MessageBoxA(h, "Put the controller's buttons back to Ringmaster's layout?\n\nKeyboard and mouse stay as they are. Nothing is written until you Save or Play.",
                            "Ringmaster", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 0;
            bindings_reset_pad(); show_bindings(); update_status(); return 0;
        case ID_OPEN_GAME: open_folder(NULL); return 0;
        case ID_OPEN_BACKUPS: open_folder("Ringmaster backups"); return 0;
        case ID_REMOVE: if (setup_remove(h)) DestroyWindow(h); return 0;
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        if (g_banner) {
            RECT br; banner_rect(&br);
            BITMAP bm; GetObjectA(g_banner, sizeof bm, &bm);
            HDC mdc = CreateCompatibleDC(dc); HGDIOBJ old = SelectObject(mdc, g_banner);
            SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL);
            StretchBlt(dc, br.left, br.top, br.right - br.left, br.bottom - br.top, mdc, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
            SelectObject(mdc, old); DeleteDC(mdc);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CLOSE:
        if (confirm_close()) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

/* ------------------------------------------------------------ start */
static int has_arg(const char *cmd, const char *a)
{
    const char *p = cmd;
    size_t n = strlen(a);
    while ((p = strstr(p, a)) != NULL) {
        if ((p == cmd || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return 1;
        p += n;
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    (void)prev;
    g_inst = inst;
    GetModuleFileNameA(NULL, g_game, sizeof g_game);
    char exe[MAX_PATH]; snprintf(exe, sizeof exe, "%s", g_game);
    char *slash = strrchr(g_game, '\\');
    if (slash) *slash = 0;
    if (!setup_run(inst, cmd, exe)) return 0;

    settings_set_monitor_default(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    settings_load();
    mon_set_res_default();          /* the chosen monitor's size, once its setting is read */

    int direct = has_arg(cmd, "-play") || self_get_int("StartDirect", 0);
    if (has_arg(cmd, "-settings") || has_arg(cmd, "-testing") || (GetAsyncKeyState(VK_SHIFT) & 0x8000)) direct = 0;
    if (direct) {
        char missing[64];
        char err[256];
        if (settings_upkeep()) settings_save(err, sizeof err);     /* e.g. the first controller layout; not worth stopping for */
        if (!missing_game_file(missing, sizeof missing) && launch_game(NULL)) return 0;
        /* otherwise fall through to the window, which explains */
    }

    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSA wc; memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = page_proc; wc.hInstance = inst; wc.lpszClassName = "RmPage";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    wc.lpfnWndProc = main_proc; wc.lpszClassName = "RmLauncher";
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    RegisterClassA(&wc);

    g_testing = has_arg(cmd, "-testing"); g_advanced = self_get_int("ShowAdvanced", 0) != 0;
    char title[128];                                    /* the release's number; a launcher without its pack is a test build */
    if (!g_npack) snprintf(title, sizeof title, "%s", RM_LAUNCHER_VERSION);
    else if (g_testing) snprintf(title, sizeof title, "Ringmaster %s (build %u) - %s", g_pack_version, (unsigned)g_pack_build, RM_LAUNCHER_VERSION);
    else snprintf(title, sizeof title, "Ringmaster %s", g_pack_version);
    /* Created hidden on the monitor under the mouse pointer (where Ringmaster.exe was just
       opened from), then sized to its content and centred there by fit_window. */
    POINT cur; GetCursorPos(&cur);
    MONITORINFO mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi;
    GetMonitorInfoA(MonitorFromPoint(cur, MONITOR_DEFAULTTOPRIMARY), &mi);
    HWND h = CreateWindowExA(WS_EX_CONTROLPARENT, "RmLauncher", title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             mi.rcWork.left + 50, mi.rcWork.top + 50, 800, 600, NULL, NULL, inst, NULL);
    if (!h) return 1;
    layout();
    fit_window();
    select_tab(self_get_int("LastTab", 0));
    ShowWindow(h, show);
    UpdateWindow(h);

    MSG m;
    HWND focus = NULL;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        /* a control that just got the keyboard focus scrolls into view */
        HWND f = GetFocus();
        if (f != focus) { focus = f; page_show_control(f); }
    }
    return 0;
}
