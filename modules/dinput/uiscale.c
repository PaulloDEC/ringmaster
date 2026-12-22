/* See uiscale.h, and docs/findings.md, "HUD and menus". All addresses are cshell.dll US 1.13. */
#include "uiscale.h"
#include "pad.h"
#include <string.h>

#define THISCALL_ __attribute__((thiscall))
static BYTE *g_cs;                       /* the hooked cshell */
static int g_mode = UI_OFF;
static float g_ptr_speed = 50.0f;        /* menu pointer: pixels per unit of mouse movement (the game's 50) */

/* ------------------------------------------------------------ what the renderer says */
typedef int  (__cdecl *PFN_Int)(void);
typedef void (__cdecl *PFN_Fov)(float *, float *);
static PFN_Int r_wide, r_margin; static PFN_Fov r_fov;
static void find_renderer(void)
{
    static HMODULE last;
    HMODULE m = GetModuleHandleA("d3d.ren");
    if (m && m == last && r_wide && (void *)GetProcAddress(m, "RingmasterWideUi") == (void *)r_wide) return;
    last = m; r_wide = r_margin = NULL; r_fov = NULL;
    if (!m) return;
    r_wide   = (PFN_Int)(void *)GetProcAddress(m, "RingmasterWideUi");
    r_margin = (PFN_Int)(void *)GetProcAddress(m, "RingmasterHudMargin");
    r_fov    = (PFN_Fov)(void *)GetProcAddress(m, "RingmasterTrueFov");
}

/* the renderer asks once per frame */
__declspec(dllexport) int __cdecl RingmasterUiMode(void) { return g_mode; }

/* ------------------------------------------------------------ the engine's function table */
typedef void *(__cdecl *PFN_GetScreen)(void);                         /* +0x148 */
typedef void (__cdecl *PFN_GetDims)(void *, uint32_t *, uint32_t *);  /* +0x174 */
typedef void (__cdecl *PFN_GetFov)(void *, float *, float *);         /* +0x2d4 */
static PFN_GetDims o_dims; static PFN_GetFov o_fov;
static BYTE *lt(void) { return g_cs ? *(BYTE **)(g_cs + 0x1C8DFC) : NULL; }
static void *screen_surface(void) { BYTE *t = lt(); return t ? (*(PFN_GetScreen *)(t + 0x148))() : NULL; }

static void __cdecl my_dims(void *s, uint32_t *w, uint32_t *h)
{
    o_dims(s, w, h);
    if (g_mode == UI_MENU && s && s == screen_surface()) { if (w) *w = UI_MENU_W; if (h) *h = UI_MENU_H; }
}

/* Used by the crosshair only (0x200e3280, 0x200e3da0), to place the marker on the auto-aim target. The
 * game knows its own field of view; the picture has the renderer's wider one. */
static void __cdecl my_fov(void *cam, float *x, float *y)
{
    o_fov(cam, x, y);
    if (g_mode == UI_PLAY && r_fov && x && y) r_fov(x, y);
}

static int swap_slot(BYTE *table, int off, void *to, void **old)
{
    void **slot = (void **)(table + off); DWORD p;
    if (*slot == to) return 1;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &p)) return 0;
    *old = *slot; *slot = to;
    VirtualProtect(slot, sizeof *slot, p, &p);
    return 1;
}

/* ------------------------------------------------------------ telling the game */
static uint32_t *g32(BYTE *p, int off) { return (uint32_t *)(p + off); }

static void apply(int mode)
{
    BYTE *shell = *(BYTE **)(g_cs + 0x1C8DE8), *scr = shell ? *(BYTE **)(shell + 0x1388) : NULL, *menu = shell ? *(BYTE **)(shell + 0x1380) : NULL;
    if (mode != UI_OFF && lt() && (!swap_slot(lt(), 0x174, (void *)my_dims, (void **)&o_dims) || !swap_slot(lt(), 0x2D4, (void *)my_fov, (void **)&o_fov))) mode = UI_OFF;
    if (!scr || !lt()) { g_mode = UI_OFF; return; }
    if (mode == UI_OFF && g_mode == UI_OFF) return;                /* the game's own business */
    int was = g_mode; g_mode = mode;
    uint32_t w = 0, h = 0; void *s = screen_surface();
    if (!s) return;
    (*(PFN_GetDims *)(lt() + 0x174))(s, &w, &h);              /* through my_dims: what this mode is to see */
    if (!w || !h) return;
    if (*g32(scr, 0x210) != w || *g32(scr, 0x20C) != h || was != mode) {
        *g32(scr, 0x210) = w; *g32(scr, 0x20C) = h;
        *g32(scr, 0x1FC) = *g32(scr, 0x200) = 0; *g32(scr, 0x204) = w; *g32(scr, 0x208) = h;
        scr[0x218] = 1; *g32(scr, 0x214) = *g32(scr, 0x21C); *g32(scr, 0x220) = 0; *g32(scr, 0x224) = 0xFFFFFFFFu;   /* "draw everything again", as the game says it (0x2002bea0) */
        logf_("[ui] %s: the game sees a %ux%u screen", mode == UI_MENU ? "menu" : mode == UI_PLAY ? "play" : "off", (unsigned)w, (unsigned)h);
    }
    if (menu && (mode == UI_MENU || was != mode)) {            /* the menu keeps its own copy and its picture's rectangle */
        *g32(menu, 0xFF8) = w; *g32(menu, 0xFFC) = h;
        *g32(menu, 0xFD8) = *g32(menu, 0xFDC) = 0; *g32(menu, 0xFE0) = w; *g32(menu, 0xFE4) = h;
    }
    g_ptr_speed = mode == UI_MENU ? 50.0f * UI_MENU_H / 720.0f : 50.0f;    /* as fast across the monitor as at 1280 x 720 */
}

/* 1 playing, 6 paused, 7 a multiplayer screen; everything else is a screen of its own. The screen object
 * (shell +0x138c, kind at +4): 0 loading, 1 "paused", 2 deathmatch scores between levels, 3 a line of text,
 * 4 the score table over the game, 5 a full-screen message. 2 and 5 cover the screen with 640 x 480 art. */
static int g_opening = -1;               /* the kind being opened: the object still says the old one */
static int wanted(void)
{
    find_renderer();
    if (!r_wide || !r_wide()) return UI_OFF;
    BYTE *shell = *(BYTE **)(g_cs + 0x1C8DE8), *menu = shell ? *(BYTE **)(shell + 0x1380) : NULL;
    if (!shell) return UI_OFF;
    int st = *(int *)(shell + 0x1398);
    if ((menu && *(int *)(menu + 0xFD0) == 2) || g_cs[0x1D7BB8]) return UI_MENU;      /* the menu; the in-game book */
    BYTE *so = *(BYTE **)(shell + 0x138C); int kind = g_opening >= 0 ? g_opening : so ? *(int *)(so + 4) : -1;
    if (kind == 2 || kind == 5) return UI_MENU;
    return st == 1 || st == 6 || st == 7 ? UI_PLAY : UI_MENU;
}
static void sync(void) { apply(wanted()); }
static void force_menu(void) { find_renderer(); apply(r_wide && r_wide() ? UI_MENU : UI_OFF); }

/* ------------------------------------------------------------ the hooks */
static uint32_t (THISCALL_ *o_menu_open)(void *, int, void *);     /* 0x2002a6f0 */
static uint32_t (THISCALL_ *o_menu_close)(void *, int);            /* 0x2002ad20 */
static uint32_t (THISCALL_ *o_book_open)(void *);                  /* 0x200dd160 */
static uint32_t (THISCALL_ *o_book_close)(void *);                 /* 0x200dd420 */
static uint32_t (THISCALL_ *o_screen_open)(void *, int);           /* 0x200ad1b0: loading, pause, scores */
static uint32_t (THISCALL_ *o_frame)(void *);                      /* 0x200cd990 */
static uint32_t (THISCALL_ *o_panel_pos)(void *, int *, int *);    /* 0x200a0110 */
static uint32_t (*o_monster_bars)(void);                      /* 0x200b8dc0 */

static uint32_t THISCALL_ h_menu_open(void *t, int a, void *b) { force_menu(); uint32_t r = o_menu_open(t, a, b); sync(); return r; }
static uint32_t THISCALL_ h_menu_close(void *t, int a)         { uint32_t r = o_menu_close(t, a); sync(); return r; }
static uint32_t THISCALL_ h_book_open(void *t)                 { force_menu(); uint32_t r = o_book_open(t); sync(); return r; }
static uint32_t THISCALL_ h_book_close(void *t)                { uint32_t r = o_book_close(t); sync(); return r; }
static uint32_t THISCALL_ h_screen_open(void *t, int type)     { g_opening = type; sync(); g_opening = -1; return o_screen_open(t, type); }
static uint32_t THISCALL_ h_frame(void *t)                     { sync(); return o_frame(t); }

/* On very wide screens the panels that belong at the sides stay within a 16:9 middle part.
 * Panels at an edge can slide (0x200a0420: +0x68 = pixels still to go, of the width at +0x48). They have to
 * come from the real edge of the screen. The information panel also waits there with 29% showing (0x200a56c0);
 * up to that point it moves as in the original, and the rest of the way takes it to its place. */
#define PEEK 0.71
static int margin(void) { return g_mode == UI_PLAY && r_margin ? r_margin() : 0; }
static uint32_t THISCALL_ h_panel_pos(void *t, int *x, int *y)
{
    uint32_t r = o_panel_pos(t, x, y); int m = margin();
    if (m > 0) {
        uint32_t anchor = *(uint32_t *)((BYTE *)t + 0x18); int w = *(int *)(*(BYTE **)((BYTE *)t + 0x28) + 0x210);
        if (w <= 2 * m) return r;
        if (anchor & 0x10) *x = m + (int)((double)*x * (w - 2 * m) / w + 0.5);        /* in proportion to the width */
        else if (anchor & 0x40) ;                                                    /* the group in the middle */
        else {
            double width = *(int *)((BYTE *)t + 0x48), togo = *(float *)((BYTE *)t + 0x68), in = 1;
            if (width > 0) { in = 1 - (togo < 0 ? -togo : togo) / width / PEEK; if (in < 0) in = 0; }
            int d = (int)(m * in + 0.5);
            *x += anchor & 8 ? -d : d;                                                /* right edge, left edge */
        }
    }
    return r;
}
static uint32_t h_monster_bars(void)
{
    BYTE *shell = *(BYTE **)(g_cs + 0x1C8DE8), *scr = shell ? *(BYTE **)(shell + 0x1388) : NULL; int m = margin();
    if (m <= 0 || !scr) return o_monster_bars();
    *(int *)(scr + 0x210) -= m;                                 /* they hang on the right edge and use the width for nothing else */
    uint32_t r = o_monster_bars();
    *(int *)(scr + 0x210) += m;
    return r;
}

/* Text over the game: captions, messages in the middle, the message list, multiplayer's line of text. The game
 * lays it out on 640 x 480 and stretches every letter to the screen's shape (0x200b2940: width / 640 across,
 * height / 480 down): 1.8 times too wide on ultrawide, and out of the cutscene's picture. Here the letters keep
 * their own pixels, like the rest of the HUD, and the line keeps its place: in the middle, or at the bottom left. */
static uint32_t (THISCALL_ *o_text)(void *, void *, int, int, const char *);     /* 0x200b2940; the font, screen, x, y */
static uint32_t text(BYTE *font, void *to, int x, int y, const char *s, int middle)
{
    BYTE *scr = *(BYTE **)(font + 0x524);
    if (g_mode != UI_PLAY || !scr) return o_text(font, to, x, y, s);
    int w = *(int *)(scr + 0x210), h = *(int *)(scr + 0x20C);
    if (middle) {
        int line = middle == 2 ? 240 : y >= 300 ? 452 : 172;       /* where the game centres it: captions 452, messages 172 (0x1c4, 0xac) */
        x = w / 2 + (x - 320); y = h * line / 480 + (y - line);
    } else { x += margin(); y += h - 480; }
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    *(int *)(scr + 0x210) = 640; *(int *)(scr + 0x20C) = 480;      /* makes both stretches 1 */
    uint32_t r = o_text(font, to, x, y, s);
    *(int *)(scr + 0x210) = w; *(int *)(scr + 0x20C) = h;
    return r;
}
static uint32_t THISCALL_ h_text_list(void *f, void *to, int x, int y, const char *s)   { return text(f, to, x, y, s, 0); }
static uint32_t THISCALL_ h_text_middle(void *f, void *to, int x, int y, const char *s) { return text(f, to, x, y, s, 1); }
static uint32_t THISCALL_ h_text_multi(void *f, void *to, int x, int y, const char *s)  { return text(f, to, x, y, s, 2); }
#define TEXT_RVA 0x0B2940
static const struct { DWORD at; void *to; } k_calls[] = {
    { 0x0D6101, (void *)h_text_list }, { 0x0D62F8, (void *)h_text_list }, { 0x0D6483, (void *)h_text_middle }, { 0x0AD5C6, (void *)h_text_multi } };
#define NCALL ((int)(sizeof k_calls / sizeof k_calls[0]))

/* n = whole instructions to move, at least 5 bytes, none of them relative; pat: expected code, -1 = any */
typedef struct { DWORD rva; void *to; void **old; int n; short pat[12]; } Hook;
static const Hook k_hooks[] = {
    { 0x02A6F0, (void *)h_menu_open,    (void **)&o_menu_open,    6,  { 0x64, 0xA1, 0, 0, 0, 0 } },
    { 0x02AD20, (void *)h_menu_close,   (void **)&o_menu_close,   5,  { 0xA1, -1, -1, -1, -1 } },
    { 0x0DD160, (void *)h_book_open,    (void **)&o_book_open,    7,  { 0x6A, 0xFF, 0x68, -1, -1, -1, -1 } },
    { 0x0DD420, (void *)h_book_close,   (void **)&o_book_close,   5,  { 0x83, 0xEC, 0x10, 0x53, 0x55 } },
    { 0x0AD1B0, (void *)h_screen_open,  (void **)&o_screen_open,  6,  { 0x64, 0xA1, 0, 0, 0, 0 } },
    { 0x0CD990, (void *)h_frame,        (void **)&o_frame,        11, { 0x51, 0x56, 0x8B, 0xF1, 0x80, 0xBE, 0xA6, 0x13, 0, 0, 1 } },
    { 0x0A0110, (void *)h_panel_pos,    (void **)&o_panel_pos,    5,  { 0x83, 0xEC, 0x08, 0x53, 0x55 } },
    { 0x0B8DC0, (void *)h_monster_bars, (void **)&o_monster_bars, 6,  { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 } },
};
#define NHOOK ((int)(sizeof k_hooks / sizeof k_hooks[0]))
static const DWORD k_speed[] = { 0x0245A8, 0 };                 /* fmul [50.0] in the pointer's move, x; y is found below */

static void jump(BYTE *at, const void *to) { LONG r = (LONG)((const BYTE *)to - (at + 5)); at[0] = 0xE9; memcpy(at + 1, &r, 4); }

int uiscale_cshell(BYTE *cs)
{
    BYTE *sp[2] = { NULL, NULL }; int nsp = 0;
    for (int i = 0; i < NHOOK; i++)                             /* all or nothing */
        for (int k = 0; k < k_hooks[i].n; k++) if (k_hooks[i].pat[k] >= 0 && cs[k_hooks[i].rva + k] != k_hooks[i].pat[k]) return 0;
    for (int i = 0; i < NCALL; i++) { BYTE *at = cs + k_calls[i].at; if (at[0] != 0xE8 || at + 5 + *(LONG *)(at + 1) != cs + TEXT_RVA) return 0; }
    for (BYTE *p = cs + k_speed[0]; p < cs + k_speed[0] + 0xA0; p++)
        if (p[0] == 0xD8 && p[1] == 0x0D && nsp < 2 && *(BYTE **)(p + 2) == cs + 0xFD800) sp[nsp++] = p + 2;
    if (nsp != 2) return 0;
    BYTE *tr = VirtualAlloc(NULL, NHOOK * 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return 0;
    g_cs = cs; g_mode = UI_OFF;
    for (int i = 0; i < NHOOK; i++) {
        const Hook *h = &k_hooks[i]; BYTE *at = cs + h->rva, *t = tr + i * 32; DWORD p;
        memcpy(t, at, h->n); jump(t + h->n, at + h->n);
        *h->old = t;
        if (!VirtualProtect(at, h->n, PAGE_EXECUTE_READWRITE, &p)) { logf_("[ui] hook %d: can't write", i); return 0; }
        memset(at, 0x90, h->n); jump(at, h->to);
        VirtualProtect(at, h->n, p, &p);
    }
    o_text = (void *)(cs + TEXT_RVA);
    for (int i = 0; i < NCALL; i++) {
        BYTE *at = cs + k_calls[i].at; DWORD p; LONG r = (LONG)((BYTE *)k_calls[i].to - (at + 5));
        if (VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &p)) { memcpy(at + 1, &r, 4); VirtualProtect(at, 5, p, &p); }
    }
    for (int i = 0; i < 2; i++) { DWORD p; float *f = &g_ptr_speed; if (VirtualProtect(sp[i], 4, PAGE_EXECUTE_READWRITE, &p)) { memcpy(sp[i], &f, 4); VirtualProtect(sp[i], 4, p, &p); } }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    return 1;
}
