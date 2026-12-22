/* Minimal stand-ins for IDirectDraw7 / IDirectDrawSurface7, just enough for
 * the engine's Smacker video player (client.exe SmackVideoInst), which asks the
 * renderer's GetHook for "LPDIRECTDRAW" and "BACKBUFFER".
 *
 * The player (client.exe 0x1d1a940 / 0x1d1af50):
 *   dd->GetDisplayMode(desc)                  only checks for success
 *   dd->CreateSurface(desc{w,h, sysmem}, &s)  the frame buffer
 *   s->Blt(NULL, NULL, NULL, COLORFILL, fx)   clear it
 *   s->Lock(NULL, desc, WRITEONLY) / Unlock    Smacker decodes RGB565 into it
 *   backbuffer->Blt(dstRect, s, srcRect, 0, NULL)       stretched, or
 *   backbuffer->BltFast(x, y, s, srcRect, 0)             centred
 *   s->Release()
 * Every other method logs its slot number and exits the game, so an
 * unexpected call is obvious in ringmaster_ren.log instead of corrupting memory.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "blit16.h"
#include "fakedd.h"

typedef struct FakeSurf {
    void   **vtbl;
    LONG     refs;
    int      w, h, pitch;           /* pitch in bytes */
    uint16_t *px;
    int      owns_px;               /* the back buffer borrows the renderer's screen */
} FakeSurf;

typedef struct { void **vtbl; } FakeDD;

static void (*g_log)(const char *fmt, ...);

/* --- trap stubs: one per vtable slot, so the log names the method ----- */
#define TRAP(kind, n) static void WINAPI trap_##kind##_##n(void) { \
    if (g_log) g_log("fakedd: unexpected %s method, vtable slot %d (offset 0x%x); stopping", #kind, n, (n) * 4); \
    ExitProcess(3); }
TRAP(dd, 0) TRAP(dd, 1) TRAP(dd, 2) TRAP(dd, 3) TRAP(dd, 4) TRAP(dd, 5) TRAP(dd, 6) TRAP(dd, 7) TRAP(dd, 8) TRAP(dd, 9) TRAP(dd, 10) TRAP(dd, 11) TRAP(dd, 12) TRAP(dd, 13) TRAP(dd, 14) TRAP(dd, 15) TRAP(dd, 16) TRAP(dd, 17) TRAP(dd, 18) TRAP(dd, 19) TRAP(dd, 20) TRAP(dd, 21) TRAP(dd, 22) TRAP(dd, 23) TRAP(dd, 24) TRAP(dd, 25) TRAP(dd, 26) TRAP(dd, 27) TRAP(dd, 28) TRAP(dd, 29) TRAP(dd, 30) TRAP(dd, 31)
TRAP(surf, 0) TRAP(surf, 1) TRAP(surf, 2) TRAP(surf, 3) TRAP(surf, 4) TRAP(surf, 5) TRAP(surf, 6) TRAP(surf, 7) TRAP(surf, 8) TRAP(surf, 9) TRAP(surf, 10) TRAP(surf, 11) TRAP(surf, 12) TRAP(surf, 13) TRAP(surf, 14) TRAP(surf, 15) TRAP(surf, 16) TRAP(surf, 17) TRAP(surf, 18) TRAP(surf, 19) TRAP(surf, 20) TRAP(surf, 21) TRAP(surf, 22) TRAP(surf, 23) TRAP(surf, 24) TRAP(surf, 25) TRAP(surf, 26) TRAP(surf, 27) TRAP(surf, 28) TRAP(surf, 29) TRAP(surf, 30) TRAP(surf, 31) TRAP(surf, 32) TRAP(surf, 33) TRAP(surf, 34) TRAP(surf, 35) TRAP(surf, 36) TRAP(surf, 37) TRAP(surf, 38) TRAP(surf, 39) TRAP(surf, 40) TRAP(surf, 41) TRAP(surf, 42) TRAP(surf, 43) TRAP(surf, 44) TRAP(surf, 45) TRAP(surf, 46) TRAP(surf, 47) TRAP(surf, 48) TRAP(surf, 49) TRAP(surf, 50) TRAP(surf, 51) TRAP(surf, 52) TRAP(surf, 53) TRAP(surf, 54) TRAP(surf, 55)

static uint16_t *fakedd_screen_px(void);
static void *g_ddVt[32];
static void *g_surfVt[56];

/* --- common ----------------------------------------------------------- */
static HRESULT WINAPI qi(void *self, REFIID iid, void **out) { (void)self; (void)iid; if (out) *out = NULL; return E_NOINTERFACE; }

/* --- surface ---------------------------------------------------------- */
static ULONG WINAPI s_AddRef(FakeSurf *s) { return (ULONG)InterlockedIncrement(&s->refs); }
static ULONG WINAPI s_Release(FakeSurf *s)
{
    LONG r = InterlockedDecrement(&s->refs);
    if (r == 0 && s->owns_px) { free(s->px); free(s); }
    return (ULONG)(r < 0 ? 0 : r);
}

static void fill_desc(FakeSurf *s, uint8_t *d)
{
    DWORD size = *(DWORD *)d;
    if (size < 0x7c) size = 0x7c;
    memset(d, 0, 0x7c);
    *(DWORD *)d = size;
    *(DWORD *)(d + 0x04) = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000;   /* CAPS HEIGHT WIDTH PITCH PIXELFORMAT */
    *(DWORD *)(d + 0x08) = (DWORD)s->h;
    *(DWORD *)(d + 0x0c) = (DWORD)s->w;
    *(LONG  *)(d + 0x10) = s->pitch;
    *(void **)(d + 0x24) = s->px;
    DWORD *pf = (DWORD *)(d + 0x48);
    pf[0] = 32; pf[1] = 0x40; pf[3] = 16; pf[4] = 0xF800; pf[5] = 0x07E0; pf[6] = 0x001F;
    *(DWORD *)(d + 0x68) = 0x800;                               /* SYSTEMMEMORY */
}

static HRESULT WINAPI s_Lock(FakeSurf *s, RECT *r, uint8_t *desc, DWORD flags, HANDLE ev)
{
    (void)flags; (void)ev;
    if (!desc) return E_INVALIDARG;
    fill_desc(s, desc);
    if (r) *(void **)(desc + 0x24) = (uint8_t *)s->px + (intptr_t)r->top * s->pitch + r->left * 2;
    return 0;
}
static HRESULT WINAPI s_Unlock(FakeSurf *s, RECT *r) { (void)s; (void)r; return 0; }
static HRESULT WINAPI s_GetSurfaceDesc(FakeSurf *s, uint8_t *desc) { if (!desc) return E_INVALIDARG; fill_desc(s, desc); return 0; }
static HRESULT WINAPI s_GetPixelFormat(FakeSurf *s, DWORD *pf)
{
    (void)s; if (!pf) return E_INVALIDARG;
    memset(pf, 0, 32); pf[0] = 32; pf[1] = 0x40; pf[3] = 16; pf[4] = 0xF800; pf[5] = 0x07E0; pf[6] = 0x001F;
    return 0;
}

/* Where the video player last put a movie frame, and the frame's own size (present() shows only that). */
static int g_movie_new, g_movie[6];
static void note_movie(FakeSurf *d, FakeSurf *src, int x1, int y1, int x2, int y2, int sw, int sh)
{
    if (d->px != fakedd_screen_px() || src->px == d->px || x2 <= x1 || y2 <= y1) return;
    g_movie_new = 1;
    g_movie[0] = x1; g_movie[1] = y1; g_movie[2] = x2; g_movie[3] = y2; g_movie[4] = sw; g_movie[5] = sh;
}
void fakedd_drop_movie(void) { g_movie_new = 0; }
int fakedd_take_movie(int out[6]) { int n = g_movie_new; g_movie_new = 0; if (n) memcpy(out, g_movie, sizeof g_movie); return n; }

static HRESULT WINAPI s_Blt(FakeSurf *d, RECT *dr, FakeSurf *src, RECT *sr, DWORD flags, uint8_t *fx)
{
    RECT D = { 0, 0, d->w, d->h };
    if (dr) D = *dr;
    if (flags & 0x400) {                                  /* DDBLT_COLORFILL */
        uint16_t c = fx ? (uint16_t)*(DWORD *)(fx + 0x50) : 0;
        fill16(d->px, d->pitch, d->w, d->h, D.left, D.top, D.right, D.bottom, c);
        return 0;
    }
    if (!src) return E_INVALIDARG;
    RECT S = { 0, 0, src->w, src->h };
    if (sr) S = *sr;
    blit16(src->px, src->pitch, src->w, src->h, S.left, S.top, S.right, S.bottom,
           d->px, d->pitch, d->w, d->h, D.left, D.top, D.right, D.bottom, 0, 0);
    note_movie(d, src, D.left, D.top, D.right, D.bottom, S.right - S.left, S.bottom - S.top);
    return 0;
}

static HRESULT WINAPI s_BltFast(FakeSurf *d, DWORD x, DWORD y, FakeSurf *src, RECT *sr, DWORD trans)
{
    (void)trans;
    if (!src) return E_INVALIDARG;
    RECT S = { 0, 0, src->w, src->h };
    if (sr) S = *sr;
    int w = S.right - S.left, h = S.bottom - S.top;
    blit16(src->px, src->pitch, src->w, src->h, S.left, S.top, S.right, S.bottom,
           d->px, d->pitch, d->w, d->h, (int)x, (int)y, (int)x + w, (int)y + h, 0, 0);
    note_movie(d, src, (int)x, (int)y, (int)x + w, (int)y + h, w, h);
    return 0;
}

/* --- DirectDraw -------------------------------------------------------- */
static ULONG WINAPI dd_AddRef(FakeDD *dd) { (void)dd; return 1; }
static ULONG WINAPI dd_Release(FakeDD *dd) { (void)dd; return 1; }

static HRESULT WINAPI dd_GetDisplayMode(FakeDD *dd, uint8_t *desc);
static HRESULT WINAPI dd_CreateSurface(FakeDD *dd, uint8_t *desc, FakeSurf **out, void *outer);

static FakeDD g_dd = { g_ddVt };
static FakeSurf g_bb = { g_surfVt, 1, 0, 0, 0, NULL, 0 };

static HRESULT WINAPI dd_GetDisplayMode(FakeDD *dd, uint8_t *desc)
{
    (void)dd;
    if (!desc) return E_INVALIDARG;
    fill_desc(&g_bb, desc);
    *(void **)(desc + 0x24) = NULL;
    return 0;
}

static HRESULT WINAPI dd_CreateSurface(FakeDD *dd, uint8_t *desc, FakeSurf **out, void *outer)
{
    (void)dd; (void)outer;
    if (!desc || !out) return E_INVALIDARG;
    int h = (int)*(DWORD *)(desc + 8), w = (int)*(DWORD *)(desc + 0xc);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return E_INVALIDARG;
    FakeSurf *s = calloc(1, sizeof *s);
    if (!s) return E_OUTOFMEMORY;
    s->vtbl = g_surfVt; s->refs = 1; s->w = w; s->h = h; s->pitch = ((w * 2) + 3) & ~3; s->owns_px = 1;
    s->px = calloc((size_t)s->pitch * h, 1);
    if (!s->px) { free(s); return E_OUTOFMEMORY; }
    if (g_log) g_log("fakedd: video surface %dx%d created", w, h);
    *out = s;
    return 0;
}

/* --- setup ------------------------------------------------------------- */
#define TP(k, n) (void *)trap_##k##_##n
void fakedd_init(void (*log)(const char *, ...))
{
    g_log = log;
    void *dd[32] = { TP(dd,0),TP(dd,1),TP(dd,2),TP(dd,3),TP(dd,4),TP(dd,5),TP(dd,6),TP(dd,7),TP(dd,8),TP(dd,9),
        TP(dd,10),TP(dd,11),TP(dd,12),TP(dd,13),TP(dd,14),TP(dd,15),TP(dd,16),TP(dd,17),TP(dd,18),TP(dd,19),
        TP(dd,20),TP(dd,21),TP(dd,22),TP(dd,23),TP(dd,24),TP(dd,25),TP(dd,26),TP(dd,27),TP(dd,28),TP(dd,29),
        TP(dd,30),TP(dd,31) };
    void *sf[56] = { TP(surf,0),TP(surf,1),TP(surf,2),TP(surf,3),TP(surf,4),TP(surf,5),TP(surf,6),TP(surf,7),
        TP(surf,8),TP(surf,9),TP(surf,10),TP(surf,11),TP(surf,12),TP(surf,13),TP(surf,14),TP(surf,15),
        TP(surf,16),TP(surf,17),TP(surf,18),TP(surf,19),TP(surf,20),TP(surf,21),TP(surf,22),TP(surf,23),
        TP(surf,24),TP(surf,25),TP(surf,26),TP(surf,27),TP(surf,28),TP(surf,29),TP(surf,30),TP(surf,31),
        TP(surf,32),TP(surf,33),TP(surf,34),TP(surf,35),TP(surf,36),TP(surf,37),TP(surf,38),TP(surf,39),
        TP(surf,40),TP(surf,41),TP(surf,42),TP(surf,43),TP(surf,44),TP(surf,45),TP(surf,46),TP(surf,47),
        TP(surf,48),TP(surf,49),TP(surf,50),TP(surf,51),TP(surf,52),TP(surf,53),TP(surf,54),TP(surf,55) };
    memcpy(g_ddVt, dd, sizeof dd);
    memcpy(g_surfVt, sf, sizeof sf);
    /* IDirectDraw7 */
    g_ddVt[0x00 / 4] = (void *)qi;
    g_ddVt[0x04 / 4] = (void *)dd_AddRef;
    g_ddVt[0x08 / 4] = (void *)dd_Release;
    g_ddVt[0x18 / 4] = (void *)dd_CreateSurface;
    g_ddVt[0x30 / 4] = (void *)dd_GetDisplayMode;
    /* IDirectDrawSurface7 */
    g_surfVt[0x00 / 4] = (void *)qi;
    g_surfVt[0x04 / 4] = (void *)s_AddRef;
    g_surfVt[0x08 / 4] = (void *)s_Release;
    g_surfVt[0x14 / 4] = (void *)s_Blt;
    g_surfVt[0x1c / 4] = (void *)s_BltFast;
    g_surfVt[0x54 / 4] = (void *)s_GetPixelFormat;
    g_surfVt[0x58 / 4] = (void *)s_GetSurfaceDesc;
    g_surfVt[0x64 / 4] = (void *)s_Lock;
    g_surfVt[0x80 / 4] = (void *)s_Unlock;
}

void fakedd_set_screen(uint16_t *px, int w, int h)
{
    g_bb.px = px; g_bb.w = w; g_bb.h = h; g_bb.pitch = w * 2;
}

static uint16_t *fakedd_screen_px(void) { return g_bb.px; }
void *fakedd_ddraw(void)      { return &g_dd; }
void *fakedd_backbuffer(void) { return g_bb.px ? &g_bb : NULL; }
