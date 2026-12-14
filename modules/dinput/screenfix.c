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
 * The renderer's 2D surfaces (menu art, video frames; table +0xb4) are made
 * without a pixel format, so they come out 32-bit too, while the engine fills
 * them with 16-bit pixels. While that function runs we add an explicit RGB565
 * format to DirectDraw's CreateSurface (its vtable entry, gated by a flag), so
 * the surfaces really are 16-bit. The renderer's own conversion of those
 * surfaces into textures already reads them as 16-bit.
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
#define RTAB_CREATESURF    0xb4   /* void *CreateSurface(int w, int h): 2D system-memory surface */
#define RTAB_IS555         0xb0   /* int Is555(void): which 16-bit layout the engine draws in */

typedef char (__cdecl *PFN_LockScreen)(int, int, int, int, void **, long *);
typedef void (__cdecl *PFN_UnlockScreen)(void);
typedef void *(__cdecl *PFN_RenderDLLSetup)(void *);
typedef int (__cdecl *PFN_Is555)(void);
typedef void *(__cdecl *PFN_CreateSurface)(int, int);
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
static int                g_force16;     /* 0 = as the renderer says, 555 or 565 = override */
static int                g_loggedIs555;
static PFN_CreateSurface  g_realCreateSurf;
static PFN_DDCreateSurface g_realDDCreate;
static int                g_want16;      /* set while the renderer creates a 2D surface */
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

/* IDirectDraw7::CreateSurface, hooked in its vtable. Only changes anything
   while my_CreateSurface is running: adds an explicit RGB565 pixel format. */
static HRESULT WINAPI my_DDCreateSurface(void *dd, void *desc, void **out, void *outer)
{
    if (!g_want16 || !desc) return g_realDDCreate(dd, desc, out, outer);
    uint8_t d[0x7c];
    memcpy(d, desc, sizeof d);
    DWORD *flags = (DWORD *)(d + 4);
    PixFmt *pf = (PixFmt *)(d + 0x48);
    *flags |= 0x1000;                                  /* DDSD_PIXELFORMAT */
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
    if (++g_made16 == 1 || g_made16 % 200 == 0)
        logf_("screenfix: %u 2D surfaces created as 16-bit RGB565", g_made16);
    return hr;
}

static void hook_ddraw_createsurface(void)
{
    void *dd = *(void **)(g_renBase + REN113_DDRAW);
    if (!dd) return;
    void **vt = *(void ***)dd;
    if (vt[0x18 / 4] == (void *)my_DDCreateSurface) return;
    DWORD old;
    if (!VirtualProtect(&vt[0x18 / 4], sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) return;
    g_realDDCreate = (PFN_DDCreateSurface)vt[0x18 / 4];
    vt[0x18 / 4] = (void *)my_DDCreateSurface;
    VirtualProtect(&vt[0x18 / 4], sizeof(void *), old, &old);
    logf_("screenfix: DirectDraw CreateSurface hooked");
}

static void *__cdecl my_CreateSurface(int w, int h)
{
    DWORD bits = 0, m[3]; pix32_layout lay;
    if (screen_layout(&lay, &bits, m)) {          /* screen is 32-bit */
        hook_ddraw_createsurface();
        g_want16 = g_realDDCreate != NULL;
    }
    void *r = g_realCreateSurf(w, h);
    g_want16 = 0;
    return r;
}

static int __cdecl my_Is555(void)
{
    int real = g_realIs555();
    int use = g_force16 == 555 ? 1 : g_force16 == 565 ? 0 : real;
    if (!g_loggedIs555) {
        g_loggedIs555 = 1;
        logf_("screenfix: renderer says the 16-bit layout is %s; engine will draw %s%s",
              real ? "555" : "565", use ? "555" : "565", g_force16 ? " (Force16BitLayout)" : "");
    }
    return use;
}

static void *__cdecl my_RenderDLLSetup(void *tab)
{
    void *ret = g_realSetup(tab);
    void **slot_l = (void **)((uint8_t *)tab + RTAB_LOCKSCREEN);
    void **slot_u = (void **)((uint8_t *)tab + RTAB_UNLOCKSCREEN);
    if (*slot_l != (void *)my_LockScreen) {
        g_realLock = (PFN_LockScreen)*slot_l;
        g_realUnlock = (PFN_UnlockScreen)*slot_u;
        *slot_l = (void *)my_LockScreen;
        *slot_u = (void *)my_UnlockScreen;
    }
    void **slot_c = (void **)((uint8_t *)tab + RTAB_CREATESURF);
    if (*slot_c != (void *)my_CreateSurface) {
        g_realCreateSurf = (PFN_CreateSurface)*slot_c;
        *slot_c = (void *)my_CreateSurface;
    }
    void **slot_f = (void **)((uint8_t *)tab + RTAB_IS555);
    if (*slot_f != (void *)my_Is555) {
        g_realIs555 = (PFN_Is555)*slot_f;
        *slot_f = (void *)my_Is555;
    }
    g_loggedIs555 = 0;
    g_active = 0;
    g_loggedFormat = 0;   /* log the format again after a mode change */
    logf_("screenfix: renderer set up, screen lock hooked");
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

void screenfix_install(int force16)
{
    g_force16 = (force16 == 555 || force16 == 565) ? force16 : 0;
    g_realGPA = (PFN_GetProcAddress)iat_hook("KERNEL32.dll", "GetProcAddress", (void *)my_GetProcAddress);
    logf_("screenfix: %s", g_realGPA ? "watching for the renderer" : "could not hook GetProcAddress; disabled");
}
