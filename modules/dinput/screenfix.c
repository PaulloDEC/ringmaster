/* Ringmaster screen fix: 16-bit 2D drawing on a 32-bit screen.
 *
 * The 1.13 renderer (d3d.ren) accepts a 32-bit screen but still tells the
 * engine the screen is 16-bit RGB565. The engine then writes 16-bit pixels
 * straight into the locked 32-bit screen, which gives the rainbow, half-width
 * menus and videos.
 *
 * The engine locks the screen through two functions in the table the renderer
 * fills in RenderDLLSetup: +0xd0 LockScreen(l, t, r, b, &ptr, &pitch) and
 * +0xd4 UnlockScreen(). We catch the engine's GetProcAddress lookup of
 * RenderDLLSetup, let the real one run, then swap those two entries for ours:
 *
 *   lock:   lock the real screen; if it is 32-bit, convert the rectangle into a
 *           16-bit scratch buffer and give the engine that instead
 *   unlock: convert the scratch buffer back into the real screen, then unlock
 *
 * The renderer's 2D images (table +0xb4) and the video player's frame buffer
 * are created without a pixel format, so they come out 32-bit too, while the
 * engine and Smacker fill them with 16-bit pixels. See "DirectDraw hooks"
 * below: they are created as real RGB565, and Blts from them onto the 32-bit
 * screen are converted here.
 *
 * On a 16-bit screen, or any renderer that isn't the US 1.13 d3d.ren, nothing
 * changes. No game file is modified.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "proxy.h"
#include "pixconv.h"
#include "screenfix.h"

/* --- US 1.13 d3d.ren identification and addresses (preferred base 0x10000000) */
#define REN113_TIMESTAMP   0x39a4512dUL
#define REN113_IMAGESIZE   0x181000UL
#define REN113_BACKBUFFER  0x166744u   /* IDirectDrawSurface7 * of the surface LockScreen locks */
#define RTAB_LOCKSCREEN    0xd0
#define RTAB_UNLOCKSCREEN  0xd4
#define REN113_DDRAW       0x166738u   /* IDirectDraw7 * */
#define RTAB_IS555         0xb0   /* int Is555(void): which 16-bit layout the engine draws in */

typedef char (__cdecl *PFN_LockScreen)(int, int, int, int, void **, long *);
typedef void (__cdecl *PFN_UnlockScreen)(void);
typedef void *(__cdecl *PFN_RenderDLLSetup)(void *);
typedef int (__cdecl *PFN_Is555)(void);
typedef HRESULT (WINAPI *PFN_DDCreateSurface)(void *dd, void *desc, void **out, void *outer);
typedef FARPROC (WINAPI *PFN_GetProcAddress)(HMODULE, LPCSTR);

typedef struct {                /* DDPIXELFORMAT, as much as we need */
    DWORD dwSize, dwFlags, dwFourCC, dwRGBBitCount;
    DWORD dwRBitMask, dwGBitMask, dwBBitMask, dwAlphaMask;
} PixFmt;
typedef HRESULT (WINAPI *PFN_GetPixelFormat)(void *surf, PixFmt *pf);

static PFN_GetProcAddress g_realGPA;
static PFN_RenderDLLSetup g_realSetup;
static PFN_LockScreen     g_realLock;
static PFN_UnlockScreen   g_realUnlock;
static uintptr_t          g_renBase;
static PFN_Is555          g_realIs555;
static int                g_fixOn = 1;   /* Fix32BitScreen */
static int                g_force16;     /* 0 = as the renderer says, 555 or 565 = override */
static int                g_loggedIs555;
static PFN_DDCreateSurface g_realDDCreate;
static unsigned           g_made16;

static uint8_t *g_shadow;       /* 16-bit scratch buffer */
static size_t   g_shadowSize;
static int      g_active;       /* scratch buffer is handed out */
static uint8_t *g_realPtr;
static long     g_realPitch;
static int      g_w, g_h;
static pix32_layout g_lay;

static int      g_loggedFormat;
static unsigned g_locks;
static LONGLONG g_convTicks;

static void ensure_dd_hooks(void);

/* ---------------------------------------------------------------- helpers */
static int screen_layout(pix32_layout *lay, DWORD *bits, DWORD m[3])
{
    void **pp = (void **)(g_renBase + REN113_BACKBUFFER);
    void *surf = *pp;
    if (!surf) return 0;
    PixFmt pf; memset(&pf, 0, sizeof pf); pf.dwSize = sizeof pf;
    PFN_GetPixelFormat gpf = (PFN_GetPixelFormat)((void **)*(void **)surf)[0x54 / 4];
    if (FAILED(gpf(surf, &pf))) return 0;
    *bits = pf.dwRGBBitCount;
    m[0] = pf.dwRBitMask; m[1] = pf.dwGBitMask; m[2] = pf.dwBBitMask;
    if (pf.dwRGBBitCount != 32) return 0;
    return pix32_layout_from_masks(pf.dwRBitMask, pf.dwGBitMask, pf.dwBBitMask, lay);
}

/* ---------------------------------------------------------------- hooks */
static char __cdecl my_LockScreen(int l, int t, int r, int b, void **ptr, long *pitch)
{
    void *p = NULL; long pt = 0;
    ensure_dd_hooks();
    char ok = g_realLock(l, t, r, b, &p, &pt);
    if (!ok) return ok;

    DWORD bits = 0, m[3] = {0, 0, 0};
    pix32_layout lay;
    int convert = screen_layout(&lay, &bits, m) && r > l && b > t && p && pt > 0;
    if (!g_loggedFormat) {
        g_loggedFormat = 1;
        logf_("screenfix: screen is %lu-bit (masks R %08lx G %08lx B %08lx) -> %s",
              (unsigned long)bits, (unsigned long)m[0], (unsigned long)m[1], (unsigned long)m[2],
              convert ? "converting the engine's 16-bit 2D drawing" : "no conversion needed");
    }
    if (!convert) {
        if (ptr) *ptr = p;
        if (pitch) *pitch = pt;
        return ok;
    }

    int w = r - l, h = b - t;
    size_t need = (size_t)w * h * 2;
    if (need > g_shadowSize) {
        uint8_t *n = realloc(g_shadow, need);
        if (!n) { if (ptr) *ptr = p; if (pitch) *pitch = pt; return ok; }
        g_shadow = n; g_shadowSize = need;
    }
    LARGE_INTEGER a, z; QueryPerformanceCounter(&a);
    conv_32_to_565((const uint8_t *)p, (int)pt, g_shadow, w * 2, w, h, &lay);
    QueryPerformanceCounter(&z); g_convTicks += z.QuadPart - a.QuadPart;

    g_realPtr = p; g_realPitch = pt; g_w = w; g_h = h; g_lay = lay; g_active = 1;
    if (ptr) *ptr = g_shadow;
    if (pitch) *pitch = w * 2;
    return ok;
}

static void __cdecl my_UnlockScreen(void)
{
    if (g_active) {
        LARGE_INTEGER a, z; QueryPerformanceCounter(&a);
        conv_565_to_32(g_shadow, g_w * 2, g_realPtr, (int)g_realPitch, g_w, g_h, &g_lay);
        QueryPerformanceCounter(&z); g_convTicks += z.QuadPart - a.QuadPart;
        g_active = 0;
        if (++g_locks % 1000 == 0) {
            LARGE_INTEGER f; QueryPerformanceFrequency(&f);
            logf_("screenfix: %u converted locks, average %.3f ms each (last %dx%d)",
                  g_locks, (double)g_convTicks * 1000.0 / f.QuadPart / 1000.0, g_w, g_h);
            g_convTicks = 0;
        }
    }
    g_realUnlock();
}

/* ---------------------------------------------------------------------
 * DirectDraw hooks (vtable entries, shared by every object of the interface).
 *
 * CreateSurface: on a 32-bit screen, a plain system-memory surface requested
 *   without a pixel format (the renderer's 2D images: caps 0x840; the video
 *   player's frame buffer: caps 0x800) is created as 16-bit RGB565, which is
 *   what the engine and Smacker write into it.
 * Blt: DirectDraw won't convert between formats, so a Blt from a 16-bit
 *   surface onto a 32-bit one is done here: converted, stretched (nearest
 *   neighbour) and colour-keyed like DirectDraw's own software Blt.
 * Everything else goes straight to DirectDraw.
 * ------------------------------------------------------------------- */
typedef HRESULT (WINAPI *PFN_Blt)(void *dst, RECT *dr, void *src, RECT *sr, DWORD flags, void *fx);
typedef HRESULT (WINAPI *PFN_Lock)(void *s, RECT *r, void *desc, DWORD flags, HANDLE ev);
typedef HRESULT (WINAPI *PFN_Unlock)(void *s, RECT *r);
typedef HRESULT (WINAPI *PFN_GetDesc)(void *s, void *desc);
typedef HRESULT (WINAPI *PFN_GetColorKey)(void *s, DWORD flags, DWORD key[2]);

static PFN_Blt g_realBlt;
static unsigned g_softBlts, g_bltFails, g_bltSeen;
#define BLT_LOG_N 40

#define VT(obj, off) (((void **)*(void **)(obj))[(off) / 4])

typedef struct { uint8_t b[0x7c]; } SurfDesc;          /* DDSURFACEDESC2 */
#define SD_HEIGHT(d) (*(DWORD *)((d)->b + 0x08))
#define SD_WIDTH(d)  (*(DWORD *)((d)->b + 0x0c))
#define SD_PITCH(d)  (*(LONG  *)((d)->b + 0x10))
#define SD_SURF(d)   (*(void **)((d)->b + 0x24))
#define SD_PF(d)     ((PixFmt *)((d)->b + 0x48))

static int surf_desc(void *s, SurfDesc *d)
{
    memset(d, 0, sizeof *d); *(DWORD *)d->b = sizeof *d;
    return SUCCEEDED(((PFN_GetDesc)VT(s, 0x58))(s, d));
}

static int is_565(const PixFmt *pf)
{
    return pf->dwRGBBitCount == 16 && pf->dwRBitMask == 0xF800 &&
           pf->dwGBitMask == 0x07E0 && pf->dwBBitMask == 0x001F;
}

static void blt_note(const char *what, void *dst, void *src, DWORD flags)
{
    if (g_bltSeen > BLT_LOG_N) return;
    SurfDesc a, b;
    int ha = src && surf_desc(src, &a), hb = dst && surf_desc(dst, &b);
    logf_("screenfix: Blt #%u flags %08lx src %p %s%lux%lu %lu-bit R%08lx | dst %p %s%lux%lu %lu-bit -> %s",
          g_bltSeen, (unsigned long)flags,
          src, ha ? "" : "(no desc) ", ha ? (unsigned long)SD_WIDTH(&a) : 0UL, ha ? (unsigned long)SD_HEIGHT(&a) : 0UL,
          ha ? (unsigned long)SD_PF(&a)->dwRGBBitCount : 0UL, ha ? (unsigned long)SD_PF(&a)->dwRBitMask : 0UL,
          dst, hb ? "" : "(no desc) ", hb ? (unsigned long)SD_WIDTH(&b) : 0UL, hb ? (unsigned long)SD_HEIGHT(&b) : 0UL,
          hb ? (unsigned long)SD_PF(&b)->dwRGBBitCount : 0UL, what);
}

static HRESULT WINAPI my_Blt(void *dst, RECT *dr, void *src, RECT *sr, DWORD flags, void *fx)
{
    g_bltSeen++;
    /* Only plain or source-colour-keyed copies (plus DDBLT_WAIT/ASYNC) */
    const DWORD handled = 0x8000 /* KEYSRC */ | 0x1000000 /* WAIT */ | 0x200 /* ASYNC */;
    if (!src || !dst || (flags & ~handled)) {
        blt_note("not a plain copy: DirectDraw", dst, src, flags);
        return g_realBlt(dst, dr, src, sr, flags, fx);
    }

    SurfDesc sd, dd;
    pix32_layout lay;
    if (!surf_desc(src, &sd) || !surf_desc(dst, &dd) || !is_565(SD_PF(&sd)) ||
        SD_PF(&dd)->dwRGBBitCount != 32 ||
        !pix32_layout_from_masks(SD_PF(&dd)->dwRBitMask, SD_PF(&dd)->dwGBitMask, SD_PF(&dd)->dwBBitMask, &lay)) {
        blt_note("formats need no conversion: DirectDraw", dst, src, flags);
        HRESULT r = g_realBlt(dst, dr, src, sr, flags, fx);
        if (g_bltSeen <= BLT_LOG_N && FAILED(r)) logf_("screenfix:   ...DirectDraw Blt failed 0x%08lx", (unsigned long)r);
        return r;
    }

    RECT S = { 0, 0, (LONG)SD_WIDTH(&sd), (LONG)SD_HEIGHT(&sd) };
    RECT D = { 0, 0, (LONG)SD_WIDTH(&dd), (LONG)SD_HEIGHT(&dd) };
    if (sr) S = *sr;
    if (dr) D = *dr;
    /* Source must lie inside its surface; clip the destination to its surface. */
    if (S.left < 0 || S.top < 0 || S.right > (LONG)SD_WIDTH(&sd) || S.bottom > (LONG)SD_HEIGHT(&sd) ||
        S.right <= S.left || S.bottom <= S.top || D.right <= D.left || D.bottom <= D.top) {
        blt_note("odd rectangles: DirectDraw", dst, src, flags);
        return g_realBlt(dst, dr, src, sr, flags, fx);
    }
    RECT C = D;
    if (C.left < 0) C.left = 0;
    if (C.top < 0) C.top = 0;
    if (C.right > (LONG)SD_WIDTH(&dd)) C.right = SD_WIDTH(&dd);
    if (C.bottom > (LONG)SD_HEIGHT(&dd)) C.bottom = SD_HEIGHT(&dd);
    if (C.right <= C.left || C.bottom <= C.top) return 0;   /* nothing visible */

    int use_key = 0; uint16_t key = 0;
    if (flags & 0x8000) {
        DWORD ck[2] = { 0, 0 };
        if (SUCCEEDED(((PFN_GetColorKey)VT(src, 0x40))(src, 8 /* DDCKEY_SRCBLT */, ck))) {
            use_key = 1; key = (uint16_t)ck[0];
        }
    }

    SurfDesc sl, dl;
    memset(&sl, 0, sizeof sl); *(DWORD *)sl.b = sizeof sl;
    memset(&dl, 0, sizeof dl); *(DWORD *)dl.b = sizeof dl;
    HRESULT hr = ((PFN_Lock)VT(src, 0x64))(src, NULL, &sl, 0x1 | 0x10 /* WAIT|READONLY */, NULL);
    if (FAILED(hr)) goto fail;
    hr = ((PFN_Lock)VT(dst, 0x64))(dst, &C, &dl, 0x1 /* WAIT */, NULL);
    if (FAILED(hr)) { ((PFN_Unlock)VT(src, 0x80))(src, NULL); goto fail; }

    const uint8_t *sp = (const uint8_t *)SD_SURF(&sl) + (intptr_t)S.top * SD_PITCH(&sl) + S.left * 2;
    blit_565_to_32(sp, SD_PITCH(&sl), S.right - S.left, S.bottom - S.top,
                   (uint8_t *)SD_SURF(&dl), SD_PITCH(&dl), D.right - D.left, D.bottom - D.top,
                   C.left - D.left, C.top - D.top, C.right - C.left, C.bottom - C.top,
                   &lay, use_key, key);

    ((PFN_Unlock)VT(dst, 0x80))(dst, &C);
    ((PFN_Unlock)VT(src, 0x80))(src, NULL);
    blt_note("converted", dst, src, flags);
    if (++g_softBlts == 1 || g_softBlts % 2000 == 0)
        logf_("screenfix: %u 16-bit to 32-bit blits done (last %ldx%ld -> %ldx%ld%s)", g_softBlts,
              S.right - S.left, S.bottom - S.top, D.right - D.left, D.bottom - D.top, use_key ? ", colour keyed" : "");
    return 0;

fail:
    blt_note("lock failed: DirectDraw", dst, src, flags);
    if (g_bltFails++ < 10) logf_("screenfix: could not lock for a 16-to-32 blit (0x%08lx)", (unsigned long)hr);
    return g_realBlt(dst, dr, src, sr, flags, fx);
}

static HRESULT WINAPI my_DDCreateSurface(void *dd, void *desc, void **out, void *outer)
{
    DWORD bits = 0, m[3]; pix32_layout lay;
    const uint8_t *in = (const uint8_t *)desc;
    if (!desc || *(const DWORD *)in < 0x7c) return g_realDDCreate(dd, desc, out, outer);
    DWORD flags = *(const DWORD *)(in + 4), caps = *(const DWORD *)(in + 0x68);
    const DWORD excluded = 0x1000 /* TEXTURE */ | 0x200 /* PRIMARY */ | 0x4 /* BACKBUFFER */ |
                           0x20000 /* ZBUFFER */ | 0x2000 /* 3DDEVICE */ | 0x8 /* COMPLEX */ | 0x4000 /* VIDEOMEM */;
    if ((flags & 0x1000) /* has a pixel format */ || !(caps & 0x800) /* SYSTEMMEMORY */ || (caps & excluded) ||
        !screen_layout(&lay, &bits, m))
        return g_realDDCreate(dd, desc, out, outer);

    uint8_t d[0x7c];
    memcpy(d, desc, sizeof d);
    *(DWORD *)(d + 4) |= 0x1000;                       /* DDSD_PIXELFORMAT */
    *(DWORD *)(d + 0x68) |= 0x40;                      /* DDSCAPS_OFFSCREENPLAIN: needed with a format */
    PixFmt *pf = (PixFmt *)(d + 0x48);
    memset(pf, 0, sizeof *pf);
    pf->dwSize = sizeof *pf;
    pf->dwFlags = 0x40;                                /* DDPF_RGB */
    pf->dwRGBBitCount = 16;
    pf->dwRBitMask = 0xF800; pf->dwGBitMask = 0x07E0; pf->dwBBitMask = 0x001F;
    HRESULT hr = g_realDDCreate(dd, d, out, outer);
    if (FAILED(hr)) {
        logf_("screenfix: 16-bit surface %lux%lu refused (0x%08lx); using the screen format",
              (unsigned long)*(DWORD *)(d + 0xc), (unsigned long)*(DWORD *)(d + 8), (unsigned long)hr);
        return g_realDDCreate(dd, desc, out, outer);
    }
    if (++g_made16 <= 3 || g_made16 % 200 == 0)
        logf_("screenfix: %u surfaces created as 16-bit RGB565 (latest %lux%lu, caps %08lx)", g_made16,
              (unsigned long)*(DWORD *)(d + 0xc), (unsigned long)*(DWORD *)(d + 8), (unsigned long)caps);
    return hr;
}

static int patch_vt(void **slot, void *fn, void **orig)
{
    if (*slot == fn) return 1;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) return 0;
    *orig = *slot;
    *slot = fn;
    VirtualProtect(slot, sizeof(void *), old, &old);
    return 1;
}

/* Install once the renderer's DirectDraw object and screen surface exist. */
static void ensure_dd_hooks(void)
{
    if (g_realDDCreate && g_realBlt) return;
    void *dd = *(void **)(g_renBase + REN113_DDRAW);
    void *bb = *(void **)(g_renBase + REN113_BACKBUFFER);
    if (!dd || !bb) return;
    if (!g_realDDCreate && patch_vt(&((void **)*(void **)dd)[0x18 / 4], (void *)my_DDCreateSurface, (void **)&g_realDDCreate))
        logf_("screenfix: DirectDraw CreateSurface hooked");
    if (!g_realBlt && patch_vt(&((void **)*(void **)bb)[0x14 / 4], (void *)my_Blt, (void **)&g_realBlt))
        logf_("screenfix: DirectDraw Blt hooked");
}

/* Log what the renderer asked for and what Windows gave it. Read-only. */
static void log_display_state(void)
{
    DWORD windowed = *(DWORD *)(g_renBase + 0x1667c4);
    DWORD bpp      = *(DWORD *)(g_renBase + 0x166778);
    DWORD w        = *(DWORD *)(g_renBase + 0x166840);
    DWORD h        = *(DWORD *)(g_renBase + 0x166858);
    logf_("screenfix: renderer windowed=%lu, requested %lux%lu at %lu-bit",
          (unsigned long)windowed, (unsigned long)w, (unsigned long)h, (unsigned long)bpp);
    void *dd = *(void **)(g_renBase + REN113_DDRAW);
    void *bbs = *(void **)(g_renBase + REN113_BACKBUFFER);
    void *probe[2] = { dd ? VT(dd, 0x18) : NULL, bbs ? VT(bbs, 0x14) : NULL };
    const char *what[2] = { "DirectDraw CreateSurface", "screen surface Blt" };
    for (int i = 0; i < 2; i++) {
        HMODULE owner = NULL; char path[MAX_PATH] = "(not in any DLL)";
        if (probe[i] && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                           (LPCSTR)probe[i], &owner))
            GetModuleFileNameA(owner, path, MAX_PATH);
        logf_("screenfix: %s code at %p is in %s", what[i], probe[i], path);
    }
    HMODULE ddm = GetModuleHandleA("ddraw.dll");
    char ddp[MAX_PATH] = "(not loaded)";
    if (ddm) GetModuleFileNameA(ddm, ddp, MAX_PATH);
    logf_("screenfix: ddraw.dll loaded from %s", ddp);
    if (dd) {
        uint8_t desc[0x7c]; memset(desc, 0, sizeof desc); *(DWORD *)desc = sizeof desc;
        typedef HRESULT (WINAPI *PFN_GetDisplayMode)(void *, void *);
        HRESULT hr = ((PFN_GetDisplayMode)VT(dd, 0x30))(dd, desc);
        PixFmt *pf = (PixFmt *)(desc + 0x48);
        if (SUCCEEDED(hr))
            logf_("screenfix: DirectDraw display mode %lux%lu %lu-bit (R %08lx G %08lx B %08lx)",
                  (unsigned long)*(DWORD *)(desc + 0xc), (unsigned long)*(DWORD *)(desc + 8),
                  (unsigned long)pf->dwRGBBitCount, (unsigned long)pf->dwRBitMask,
                  (unsigned long)pf->dwGBitMask, (unsigned long)pf->dwBBitMask);
        else
            logf_("screenfix: DirectDraw GetDisplayMode failed 0x%08lx", (unsigned long)hr);
    }
    DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
    if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm))
        logf_("screenfix: Windows display mode %lux%lu %lu-bit %lu Hz",
              (unsigned long)dm.dmPelsWidth, (unsigned long)dm.dmPelsHeight,
              (unsigned long)dm.dmBitsPerPel, (unsigned long)dm.dmDisplayFrequency);
    DWORD bits = 0, m[3] = {0, 0, 0}; pix32_layout lay;
    screen_layout(&lay, &bits, m);
    logf_("screenfix: screen surface %lu-bit (R %08lx G %08lx B %08lx)",
          (unsigned long)bits, (unsigned long)m[0], (unsigned long)m[1], (unsigned long)m[2]);
}

static int __cdecl my_Is555(void)
{
    if (g_fixOn) ensure_dd_hooks();
    int real = g_realIs555();
    int use = g_force16 == 555 ? 1 : g_force16 == 565 ? 0 : real;
    if (!g_loggedIs555) {
        g_loggedIs555 = 1;
        log_display_state();
        logf_("screenfix: renderer says the 16-bit layout is %s; engine will draw %s%s",
              real ? "555" : "565", use ? "555" : "565", g_force16 ? " (Force16BitLayout)" : "");
    }
    return use;
}

/* Render table +0xd8: draw a 2D image onto the screen (diagnostics only). */
typedef void (__cdecl *PFN_DrawToScreen)(void *params);
static PFN_DrawToScreen g_realDraw;
static unsigned g_drawSeen;
static void __cdecl my_DrawToScreen(void *params)
{
    if (g_drawSeen++ < 20 && params) {
        uint8_t *obj = *(uint8_t **)params;
        void *dds = obj ? *(void **)obj : NULL;
        void *bb = *(void **)(g_renBase + REN113_BACKBUFFER);
        logf_("screenfix: draw-to-screen #%u image %p texture %p flags %08lx; image vtable %p, screen vtable %p, inScene %lu",
              g_drawSeen, (void *)obj, obj ? *(void **)(obj + 0x84) : NULL, (unsigned long)((DWORD *)params)[1],
              dds ? *(void **)dds : NULL, bb ? *(void **)bb : NULL,
              (unsigned long)*(DWORD *)(g_renBase + 0x167240));
    }
    g_realDraw(params);
}

static void *__cdecl my_RenderDLLSetup(void *tab)
{
    void *ret = g_realSetup(tab);
    void **slot_l = (void **)((uint8_t *)tab + RTAB_LOCKSCREEN);
    void **slot_u = (void **)((uint8_t *)tab + RTAB_UNLOCKSCREEN);
    if (g_fixOn && *slot_l != (void *)my_LockScreen) {
        g_realLock = (PFN_LockScreen)*slot_l;
        g_realUnlock = (PFN_UnlockScreen)*slot_u;
        *slot_l = (void *)my_LockScreen;
        *slot_u = (void *)my_UnlockScreen;
    }
    void **slot_d = (void **)((uint8_t *)tab + 0xd8);
    if (g_fixOn && *slot_d != (void *)my_DrawToScreen) {
        g_realDraw = (PFN_DrawToScreen)*slot_d;
        *slot_d = (void *)my_DrawToScreen;
    }
    void **slot_f = (void **)((uint8_t *)tab + RTAB_IS555);
    if (*slot_f != (void *)my_Is555) {
        g_realIs555 = (PFN_Is555)*slot_f;
        *slot_f = (void *)my_Is555;
    }
    g_loggedIs555 = 0;
    g_active = 0;
    g_loggedFormat = 0;   /* log the format again after a mode change */
    logf_("screenfix: renderer set up%s", g_fixOn ? ", screen fixes on" : " (Fix32BitScreen=0: diagnostics only)");
    return ret;
}

static int is_ren113(HMODULE h)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)h;
    if (!h || dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)((const uint8_t *)h + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE &&
           nt->FileHeader.TimeDateStamp == REN113_TIMESTAMP &&
           nt->OptionalHeader.SizeOfImage == REN113_IMAGESIZE;
}

static FARPROC WINAPI my_GetProcAddress(HMODULE h, LPCSTR name)
{
    FARPROC real = g_realGPA(h, name);
    if (real && HIWORD((uintptr_t)name) && strcmp(name, "RenderDLLSetup") == 0) {
        char path[MAX_PATH] = "";
        GetModuleFileNameA(h, path, MAX_PATH);
        if (is_ren113(h)) {
            g_renBase = (uintptr_t)h;
            g_realSetup = (PFN_RenderDLLSetup)(void *)real;
            logf_("screenfix: catching RenderDLLSetup in %s", path);
            return (FARPROC)(void *)my_RenderDLLSetup;
        }
        logf_("screenfix: %s is not the US 1.13 d3d.ren; leaving it alone", path);
    }
    return real;
}

/* Replace one import of the main exe. Returns the old address, or NULL. */
static void *iat_hook(const char *dll, const char *func, void *repl)
{
    uint8_t *base = (uint8_t *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); d->Name; d++) {
        if (_stricmp((char *)(base + d->Name), dll) != 0) continue;
        IMAGE_THUNK_DATA32 *names = (IMAGE_THUNK_DATA32 *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA32 *iat = (IMAGE_THUNK_DATA32 *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, func) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&iat->u1.Function, sizeof(DWORD), PAGE_READWRITE, &old)) return NULL;
            void *prev = (void *)(uintptr_t)iat->u1.Function;
            iat->u1.Function = (DWORD)(uintptr_t)repl;
            VirtualProtect(&iat->u1.Function, sizeof(DWORD), old, &old);
            return prev;
        }
    }
    return NULL;
}

void screenfix_install(int fix_on, int force16)
{
    g_fixOn = fix_on;
    g_force16 = (force16 == 555 || force16 == 565) ? force16 : 0;
    g_realGPA = (PFN_GetProcAddress)iat_hook("KERNEL32.dll", "GetProcAddress", (void *)my_GetProcAddress);
    logf_("screenfix: %s", g_realGPA ? "watching for the renderer" : "could not hook GetProcAddress; disabled");
}
