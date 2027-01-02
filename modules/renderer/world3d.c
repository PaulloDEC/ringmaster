/* First 3D: textures and the level geometry (main BSP), drawn with OpenGL 1.x
 * immediate mode from the engine's camera. No lightmaps, objects, doors, sky
 * or visibility yet. Layouts: docs/world-data.md.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include "glstate.h"
#include <string.h>
#include "world3d.h"
#include "ui.h"

#ifndef GL_GENERATE_MIPMAP
#define GL_GENERATE_MIPMAP 0x8191
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

static void (*g_log)(const char *fmt, ...);

#define GL_TEXTURE0_ 0x84C0
#define GL_TEXTURE1_ 0x84C1
typedef void (APIENTRY *PFN_ActiveTex)(GLenum);
typedef void (APIENTRY *PFN_MultiTC2f)(GLenum, GLfloat, GLfloat);
static PFN_ActiveTex glActiveTex;
static PFN_MultiTC2f glMultiTC2f;
static PFN_ActiveTex glClientActiveTex;
typedef void (APIENTRY *PFN_GenBuffers)(GLsizei, GLuint *);
typedef void (APIENTRY *PFN_BindBuffer)(GLenum, GLuint);
typedef void (APIENTRY *PFN_BufferData)(GLenum, ptrdiff_t, const void *, GLenum);
static PFN_GenBuffers glGenBuffers_, glDeleteBuffers_;
static PFN_BindBuffer glBindBuffer_;
static PFN_BufferData glBufferData_;
typedef void (APIENTRY *PFN_BufferSubData)(GLenum, ptrdiff_t, ptrdiff_t, const void *);
static PFN_BufferSubData glBufferSubData_;
static PFN_ActiveTex glBlendEquation_;
#define GL_FUNC_ADD_ 0x8006
#define GL_FUNC_REVERSE_SUBTRACT_ 0x800B
#define GL_ARRAY_BUFFER_ 0x8892
#define GL_STATIC_DRAW_ 0x88E4
static int g_horPlus;
static uint8_t *g_rs;          /* engine RenderStruct */
int g_mirrors_on = 1;                 /* [Display] Mirrors */
static int g_portals = 1;             /* the game's DrawPortals: "Draw Mirrors" in its own options, Mirrors in the launcher */
#define MIRRORS_ON (g_mirrors_on && g_portals)

typedef void *(__cdecl *PFN_GetTexture)(void *shared, void *out);
typedef void  (__cdecl *PFN_FreeTexture)(void *shared);
typedef uint8_t *(__cdecl *PFN_PalColours)(void *pal);

typedef struct { GLuint id; int w, h, alpha; GLuint kid; int cut;      /* kid: black-keyed copy for effects; cut: has holes */
                 float solid; int no_solid, no_soft, splat; } Tex;           /* see-through world models: alpha above "solid" hides what is behind */

/* [Display] TextureFilter, for game textures only (world, models, sprites, decals, chrome):
   0 nearest, 1 bilinear, 2 trilinear, 3-6 anisotropic 2x / 4x / 8x / 16x (trilinear underneath).
   The original (d3d.ren 0x1001f230) sets MINFILTER = MAGFILTER = POINT or LINEAR from the
   console variable Bilinear (default 1, table entry at 0x10044484) and MIPFILTER = POINT always:
   so 1 is the original look with Bilinear 1, and 0 the look with Bilinear 0. Lightmaps and the 2D
   layers keep LINEAR in every mode, as their originals do not follow Bilinear either. */
int g_tex_filter = 2;
static float g_aniso_max;              /* 0 = GL_EXT/ARB_texture_filter_anisotropic missing */
#define GL_TEXTURE_MAX_ANISOTROPY_    0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_ 0x84FF

static void tex_filter_apply(void)
{
    int f = g_tex_filter < 0 ? 0 : g_tex_filter > 6 ? 6 : g_tex_filter;
    GLint mn = f == 0 ? GL_NEAREST_MIPMAP_NEAREST : f == 1 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mn);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f == 0 ? GL_NEAREST : GL_LINEAR);
    if (f >= 3 && g_aniso_max > 1.0f) {
        float a = (float)(1 << (f - 2));               /* 3 -> 2x ... 6 -> 16x */
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_, a < g_aniso_max ? a : g_aniso_max);
    }
}

void w3d_init(uint8_t *rs, void (*log)(const char *, ...), int hor_plus)
{
    g_rs = rs; g_log = log; g_horPlus = hor_plus;
    glActiveTex = (PFN_ActiveTex)(void *)wglGetProcAddress("glActiveTexture");
    glMultiTC2f = (PFN_MultiTC2f)(void *)wglGetProcAddress("glMultiTexCoord2f");
    glClientActiveTex = (PFN_ActiveTex)(void *)wglGetProcAddress("glClientActiveTexture");
    glGenBuffers_ = (PFN_GenBuffers)(void *)wglGetProcAddress("glGenBuffers");
    glDeleteBuffers_ = (PFN_GenBuffers)(void *)wglGetProcAddress("glDeleteBuffers");
    glBindBuffer_ = (PFN_BindBuffer)(void *)wglGetProcAddress("glBindBuffer");
    glBufferData_ = (PFN_BufferData)(void *)wglGetProcAddress("glBufferData");
    glBufferSubData_ = (PFN_BufferSubData)(void *)wglGetProcAddress("glBufferSubData");
    glBlendEquation_ = (PFN_ActiveTex)(void *)wglGetProcAddress("glBlendEquation");
    if (!glGenBuffers_ || !glDeleteBuffers_ || !glBindBuffer_ || !glBufferData_ || !glBufferSubData_) glGenBuffers_ = NULL;
    g_log("GL vertex arrays: %s, buffers: %s", glClientActiveTex ? "yes" : "no", glGenBuffers_ ? "yes" : "no");
    {
        const char *ext = (const char *)glGetString(GL_EXTENSIONS);
        if (ext && (strstr(ext, "GL_EXT_texture_filter_anisotropic") || strstr(ext, "GL_ARB_texture_filter_anisotropic")))
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_, &g_aniso_max);
        static const char *names[] = { "nearest", "bilinear", "trilinear", "anisotropic 2x", "anisotropic 4x",
                                       "anisotropic 8x", "anisotropic 16x" };
        int f = g_tex_filter < 0 ? 0 : g_tex_filter > 6 ? 6 : g_tex_filter;
        g_log("Texture filter: %s (anisotropy up to %.0fx available)", names[f], g_aniso_max);
    }
    g_log("GL multitexture: %s", glActiveTex && glMultiTC2f ? "yes" : "NO (lightmaps off)");
}

/* Where the time of the 3D view goes: for the log's "3D parts" line. A part begun inside another is taken out of that one. */
enum { TM_OTHER, TM_LEVEL, TM_LIGHTS, TM_SKY, TM_SHAPES, TM_MODELS, TM_SHADOWS, TM_WALK, TM_SPRITES, TM_PARTICLES, TM_DECALS, TM_N };
static double g_tm[TM_N], g_tm_at; static int g_tm_cur; static unsigned g_tm_frames, g_seen_models, g_seen_out;
static double tm_now(void) { static double f; LARGE_INTEGER q; if (!f) { QueryPerformanceFrequency(&q); f = 1000.0 / (double)q.QuadPart; } QueryPerformanceCounter(&q); return (double)q.QuadPart * f; }
static int tm_go(int part) { double t = tm_now(); int was = g_tm_cur; g_tm[was] += t - g_tm_at; g_tm_at = t; g_tm_cur = part; return was; }
void w3d_parts_log(void)
{
    if (g_tm_frames) {
        double n = g_tm_frames; const double *t = g_tm;
        g_log("3D parts (ms): level %.2f, lights %.2f, sky %.2f, doors and other shapes %.2f, models %.2f, shadows %.2f, sprites %.2f, particles %.2f, decals %.2f, lists %.2f, rest %.2f; "
              "models drawn %.0f, out of view %.0f", t[TM_LEVEL] / n, t[TM_LIGHTS] / n, t[TM_SKY] / n, t[TM_SHAPES] / n, t[TM_MODELS] / n, t[TM_SHADOWS] / n, t[TM_SPRITES] / n,
              t[TM_PARTICLES] / n, t[TM_DECALS] / n, t[TM_WALK] / n, t[TM_OTHER] / n, g_seen_models / n, g_seen_out / n);
    }
    memset(g_tm, 0, sizeof g_tm); g_tm_frames = g_seen_models = g_seen_out = 0;
}

/* ------------------------------------------------------------ textures */
/* VirtualQuery is a system call; remember the last few committed regions so most checks
   are a couple of comparisons. Regions are re-queried every 256 frames (w3d_frame_tick). */
static int g_vp_w = 640, g_vp_h = 480;
static struct { const uint8_t *lo, *hi; } g_rgn[32];
static unsigned g_rgn_next;
static void ok_ptr_flush(void) { memset(g_rgn, 0, sizeof g_rgn); }
static int ok_ptr(const void *p, size_t n)
{
    const uint8_t *a = p, *e = a + n;
    if (!p || e < a) return 0;
    for (int i = 0; i < 32; i++)
        if (a >= g_rgn[i].lo && e <= g_rgn[i].hi) return 1;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return 0;
    const uint8_t *hi = (const uint8_t *)mi.BaseAddress + mi.RegionSize;
    if (e > hi) return 0;
    g_rgn[g_rgn_next & 31].lo = mi.BaseAddress;
    g_rgn[g_rgn_next & 31].hi = hi;
    g_rgn_next++;
    return 1;
}

/* The engine keeps each texture's file name: SharedTexture +0x2c -> file record, +0x1c = "TEXTURES\\R3M1\\GD_TOPPOINT.DTX" */
static int tex_is(const void *shared, const char *file)
{
    if (!shared || !ok_ptr(shared, 0x30)) return 0;
    const uint8_t *rec = *(const uint8_t *const *)((const uint8_t *)shared + 0x2c);
    if (!rec || !ok_ptr(rec, 0x20)) return 0;
    const char *nm = *(const char *const *)(rec + 0x1c), *base = nm;
    if (!nm) return 0;
    for (int i = 0; i < 260; i++) {
        if (!ok_ptr(nm + i, 1)) return 0;
        if (!nm[i]) return !_stricmp(base, file);
        if (nm[i] == '\\' || nm[i] == '/') base = nm + i + 1;
    }
    return 0;
}

/* a blood texture: "SPLAT" in its path (SPRITETEXTURES\SPLATS, GREENSPLAT, GUBSPLAT) */
static int tex_splat(const void *shared)
{
    const uint8_t *rec = *(const uint8_t *const *)((const uint8_t *)shared + 0x2c);
    if (!rec || !ok_ptr(rec, 0x20)) return 0;
    const char *nm = *(const char *const *)(rec + 0x1c);
    for (int i = 0; nm && i < 260 && ok_ptr(nm + i, 1) && nm[i]; i++)
        for (int k = 0; ok_ptr(nm + i + k, 1) && (nm[i + k] & ~32) == "SPLAT"[k]; k++) if (k == 4) return 1;
    return 0;
}

/* The ornament on the roofs of Waste Wharf (GD_TOPPOINT.DTX) is on a see-through surface, but its file has no alpha
   mask, so the original draws a black square round it. Its mask is made here: the black that reaches the picture's
   edge is see-through, the dark parts inside the outline stay. Only for this file: paintings and walls on such
   surfaces have no mask either, and are right that way (docs/findings.md, 30 Dec). [Display] FixTextures=0 = as the original.
   Returns 0, picture untouched, when its corners aren't black (another picture under that name). */
int g_fix_textures = 1;
static int key_background(uint8_t *px, int w, int h)
{
    enum { DARK = 20 };
    #define LUM(q) (px[(q) * 4] > px[(q) * 4 + 1] ? (px[(q) * 4] > px[(q) * 4 + 2] ? px[(q) * 4] : px[(q) * 4 + 2]) : (px[(q) * 4 + 1] > px[(q) * 4 + 2] ? px[(q) * 4 + 1] : px[(q) * 4 + 2]))
    int n = w * h, top = 0; unsigned sum[3] = { 0, 0, 0 }, cnt = 0;
    if (LUM(0) > DARK || LUM(w - 1) > DARK || LUM(n - w) > DARK || LUM(n - 1) > DARK) return 0;
    uint8_t *lum = malloc((size_t)n), *out = calloc((size_t)n, 1); int *st = malloc((size_t)n * sizeof *st);
    if (!lum || !out || !st) { free(lum); free(out); free(st); return 0; }
    for (int i = 0; i < n; i++) lum[i] = (uint8_t)LUM(i);
    #undef LUM
    for (int i = 0; i < n; i++) {
        int x = i % w, y = i / w;
        if ((x == 0 || y == 0 || x == w - 1 || y == h - 1) && lum[i] <= DARK) { out[i] = 1; st[top++] = i; }
    }
    while (top) {
        int i = st[--top], x = i % w, y = i / w, nb[4] = { x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, y > 0 ? i - w : -1, y < h - 1 ? i + w : -1 };
        for (int k = 0; k < 4; k++) if (nb[k] >= 0 && !out[nb[k]] && lum[nb[k]] <= DARK) { out[nb[k]] = 1; st[top++] = nb[k]; }
    }
    for (int i = 0; i < n; i++) {
        if (out[i]) { px[i * 4 + 3] = 0; continue; }
        int x = i % w, y = i / w, edge = 0, most = lum[i];
        for (int b = y > 0 ? y - 1 : 0; b <= y + 1 && b < h; b++) for (int a = x > 0 ? x - 1 : 0; a <= x + 1 && a < w; a++) { edge |= out[b * w + a]; if (lum[b * w + a] > most) most = lum[b * w + a]; }
        if (edge) {                                  /* the outline was drawn onto black: how much of it is outline becomes alpha, at full colour */
            int al = lum[i] * 255 / most; px[i * 4 + 3] = (uint8_t)al;
            for (int k = 0; k < 3; k++) { int c = px[i * 4 + k] * 255 / al; px[i * 4 + k] = (uint8_t)(c > 255 ? 255 : c); }
        }
        for (int k = 0; k < 3; k++) sum[k] += px[i * 4 + k];
        cnt++;
    }
    /* what is see-through gets the ornament's average colour, so filtering makes no dark rim */
    for (int i = 0; cnt && i < n; i++) if (out[i]) for (int k = 0; k < 3; k++) px[i * 4 + k] = (uint8_t)(sum[k] / cnt);
    free(lum); free(out); free(st);
    return 1;
}

void w3d_bind_texture(void *shared, int force)
{
    static int logged;
    if (!shared || !g_rs) return;
    Tex **slot = (Tex **)((uint8_t *)shared + 0x10);
    if (*slot && !force) return;
    if (*slot) w3d_unbind_texture(shared);

    PFN_GetTexture gt = *(PFN_GetTexture *)(g_rs + 0x04);
    PFN_FreeTexture ft = *(PFN_FreeTexture *)(g_rs + 0x08);
    PFN_PalColours pc = *(PFN_PalColours *)(g_rs + 0x10);
    uint32_t tmp = 0;
    uint8_t *d = gt ? gt(shared, &tmp) : NULL;
    if (!d) return;

    uint32_t flags = *(uint32_t *)(d + 0x14);
    int w = *(int *)(d + 0xc8), h = *(int *)(d + 0xcc);
    uint8_t *px = *(uint8_t **)(d + 0xd4), *am = *(uint8_t **)(d + 0xd8);
    void *pal = *(void **)(d + 0xb8);
    uint8_t *cols = (pal && pc) ? pc(pal) : NULL;
    if (logged < 6) {
        logged++;
        g_log("texture %p: %dx%d flags %08x palette %p colours %p alpha %p", shared, w, h, flags, pal, (void *)cols, (void *)am);
    }
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || !ok_ptr(px, (size_t)w * h) || !ok_ptr(cols, 1024)) {
        if (ft) ft(shared);
        return;
    }
    int has_alpha = (flags & 2) && ok_ptr(am, (size_t)w * h / 2), cut = 0;
    unsigned hist[16] = { 0 };
    uint8_t *rgba = malloc((size_t)w * h * 4);
    if (!rgba) { if (ft) ft(shared); return; }
    for (int i = 0; i < w * h; i++) {
        const uint8_t *c = cols + px[i] * 4;
        rgba[i * 4 + 0] = c[1];
        rgba[i * 4 + 1] = c[2];
        rgba[i * 4 + 2] = c[3];
        uint8_t a = 255;
        if (has_alpha) { uint8_t n = am[i >> 1]; n = (i & 1) ? (n >> 4) : (n & 15); a = (uint8_t)(n * 17); }
        rgba[i * 4 + 3] = a;
    }
    if (!has_alpha && g_fix_textures && tex_is(shared, "GD_TOPPOINT.DTX")) {
        has_alpha = key_background(rgba, w, h);
        g_log("roof ornament GD_TOPPOINT.DTX: %s", has_alpha ? "missing mask made" : "left as it is (its corners aren't black)");
    }
    for (int i = 0; i < w * h; i++) {
        uint8_t a = rgba[i * 4 + 3];
        cut |= a < 128;                 /* a hole */
        hist[a >> 4]++;
    }
    Tex *t = calloc(1, sizeof *t);
    if (t) {
        t->w = w; t->h = h; t->alpha = has_alpha; t->cut = cut; t->splat = !has_alpha && tex_splat(shared);
        {   /* A cut-out (fence, grate, ladder): real holes, and more solid than soft. Its edge is half way.
               Anything else (water, glass, cobwebs): only what is fully solid, such as the lead in a window. */
            unsigned low = 0, high = 0, all = (unsigned)w * (unsigned)h, over = 0;
            for (int i = 1; i < 16; i++) { if (i < 8) low += hist[i]; else high += hist[i]; }
            int cutout = hist[0] * 20 >= all && high > low;
            t->solid = cutout ? 0.5f : 0.94f;
            for (int i = cutout ? 8 : 15; i < 16; i++) over += hist[i];
            t->no_solid = over == 0; t->no_soft = over == all;
        }
        glGenTextures(1, &t->id);
        glBindTexture(GL_TEXTURE_2D, t->id);
        glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
        tex_filter_apply();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        *slot = t;
    }
    free(rgba);
    if (ft) ft(shared);
}


/* Black-keyed copy of a texture that has no alpha mask (black = see-through, soft edge), built on
   first use from the engine's texture data. A Ringmaster fix, not the original: d3d.ren colour-keys
   only 2D surfaces for blits (DDCKEY_SRCBLT in 0x10021900 / 0x10021b14), never 3D textures, and
   leaves COLORKEYENABLE off (checked 19 Dec). Used for canvases (blood cards) and, with
   [Display] KeyFlatSprites, for flat sprites and decals (one of the five SPRITETEXTURES\SPLATS
   textures has no alpha mask and drew as a black card). */
static GLuint tex_keyed(void *shared, Tex *t)
{
    if (!t || t->alpha) return t ? t->id : 0;
    if (t->kid) return t->kid;
    PFN_GetTexture gt = *(PFN_GetTexture *)(g_rs + 0x04);
    PFN_FreeTexture ft = *(PFN_FreeTexture *)(g_rs + 0x08);
    PFN_PalColours pc = *(PFN_PalColours *)(g_rs + 0x10);
    uint32_t tmp = 0;
    uint8_t *d = gt ? gt(shared, &tmp) : NULL;
    if (!d) return t->id;
    int w = *(int *)(d + 0xc8), h = *(int *)(d + 0xcc);
    uint8_t *px = *(uint8_t **)(d + 0xd4);
    void *pal = *(void **)(d + 0xb8);
    uint8_t *cols = (pal && pc) ? pc(pal) : NULL;
    if (w > 0 && h > 0 && w <= 4096 && h <= 4096 && ok_ptr(px, (size_t)w * h) && ok_ptr(cols, 1024)) {
        uint8_t *rgba = malloc((size_t)w * h * 4);
        if (rgba) {
            for (int i = 0; i < w * h; i++) {
                const uint8_t *c = cols + px[i] * 4;
                rgba[i * 4 + 0] = c[1]; rgba[i * 4 + 1] = c[2]; rgba[i * 4 + 2] = c[3];
                /* soft key: fully clear at black, fully solid from a quarter brightness up */
                int m = c[1] > c[2] ? c[1] : c[2]; if (c[3] > m) m = c[3];
                int a = (m - 4) * 4;
                rgba[i * 4 + 3] = (uint8_t)(a < 0 ? 0 : a > 255 ? 255 : a);
            }
            glGenTextures(1, &t->kid);
            glBindTexture(GL_TEXTURE_2D, t->kid);
            glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
            tex_filter_apply();
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            free(rgba);
        }
    }
    if (ft) ft(shared);
    return t->kid ? t->kid : t->id;
}

void w3d_unbind_texture(void *shared)
{
    if (!shared) return;
    Tex **slot = (Tex **)((uint8_t *)shared + 0x10);
    if (*slot) {
        glDeleteTextures(1, &(*slot)->id);
        if ((*slot)->kid) glDeleteTextures(1, &(*slot)->kid);
        free(*slot);
        *slot = NULL;
    }
}

/* ------------------------------------------------------------ lightmaps
 * Polygon +0x24: lightmap origin; +0x38: data {u8 w, u8 h, w*h RGB565}.
 * Lightmap axes: surface vectors 3 and 4 (+0x24, +0x30); texel = dot(p - origin, axis) / grid + 0.5,
 * grid = main world +0x04 (20). Packed per BSP into 1024x1024 atlas pages.
 */
#define LM_PAGE 1024
#define LM_MAXPAGES 64
#define MAX_BSPS 1024
typedef struct { uint16_t page, x, y, w, h; } LmSlot;
typedef struct { float x, y, z, u, v, lu, lv; uint8_t c[4]; } Vtx;          /* 32 bytes */
typedef struct { void *shared; int lm; int first, count, polys, nomirror; } Batch;
/* One polygon of a cached mesh, as it was when the mesh was made (see mesh_animate). */
typedef struct { const uint8_t *poly, *surf; void *shared; float uv[6]; int lm; uint32_t first; uint16_t nv; uint8_t moving; } PolyRec;
typedef struct { int built; GLuint vbo; Vtx *mem; Batch *b; int nb;
                 Vtx *all; PolyRec *rec; uint32_t nrec, cursor; unsigned stamp;      /* every polygon */
                 uint32_t *mv; uint32_t nmv; Vtx *mvtx; Batch *mb; int nmb; } Mesh;  /* the moving ones */
typedef struct { const uint8_t *bsp; uint32_t npoly; LmSlot *slots; Mesh mesh; } BspLm;

static struct {
    const uint8_t *world;
    float grid;
    GLuint pages[LM_MAXPAGES]; int npages;
    int x, y, shelf;                 /* packer position on the last page */
    BspLm bsps[MAX_BSPS]; int nbsps;
    unsigned lightmaps;
} g_lm;

static void lm_free(void)
{
    if (g_lm.npages) glDeleteTextures(g_lm.npages, g_lm.pages);
    for (int i = 0; i < g_lm.nbsps; i++) {
        Mesh *m = &g_lm.bsps[i].mesh;
        if (m->vbo && glDeleteBuffers_) glDeleteBuffers_(1, &m->vbo);
        free(m->mem); free(m->b);
        free(m->all); free(m->rec); free(m->mv); free(m->mvtx); free(m->mb);
        free(g_lm.bsps[i].slots);
    }
    memset(&g_lm, 0, sizeof g_lm);
}

static void lightlevel_flush(void);
static int g_sky_log;
static void mirror_forget(void);
static float g_cam_pos[3];          /* main camera position (world) */
void w3d_forget_world(void) { lm_free(); ok_ptr_flush(); lightlevel_flush(); g_sky_log = 0; mirror_forget(); }

static int lm_new_page(void)
{
    if (g_lm.npages >= LM_MAXPAGES) return 0;
    static uint8_t *zero;
    if (!zero) zero = calloc((size_t)LM_PAGE * LM_PAGE, 3);
    if (!zero) return 0;
    GLuint id; glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, LM_PAGE, LM_PAGE, 0, GL_RGB, GL_UNSIGNED_BYTE, zero);
    g_lm.pages[g_lm.npages++] = id;
    g_lm.x = g_lm.y = g_lm.shelf = 0;
    return 1;
}

/* Copy one lightmap into the atlas; returns 0 when out of space. Its edge texels are repeated LM_BORDER
   times around it: with antialiasing the card also shades screen pixels whose middle is just outside a
   polygon, and those would pick up the neighbouring lightmap (bright or dark specks along edges). */
#define LM_BORDER 2
static int lm_add(const uint8_t *d, LmSlot *out)
{
    int lw = d[0], lh = d[1], bw = lw + 2 * LM_BORDER, bh = lh + 2 * LM_BORDER;
    if (!g_lm.npages && !lm_new_page()) return 0;
    if (g_lm.x + bw > LM_PAGE) { g_lm.x = 0; g_lm.y += g_lm.shelf; g_lm.shelf = 0; }
    if (g_lm.y + bh > LM_PAGE && !lm_new_page()) return 0;
    static uint8_t rgb[(256 + 2 * LM_BORDER) * (256 + 2 * LM_BORDER) * 3];
    const uint16_t *src = (const uint16_t *)(d + 2);
    uint8_t *o = rgb;
    for (int y = -LM_BORDER; y < lh + LM_BORDER; y++)
        for (int x = -LM_BORDER; x < lw + LM_BORDER; x++, o += 3) {
            uint16_t v = src[(y < 0 ? 0 : y >= lh ? lh - 1 : y) * lw + (x < 0 ? 0 : x >= lw ? lw - 1 : x)];
            int R = v >> 11, G = (v >> 5) & 63, B = v & 31;
            o[0] = (uint8_t)((R << 3) | (R >> 2));
            o[1] = (uint8_t)((G << 2) | (G >> 4));
            o[2] = (uint8_t)((B << 3) | (B >> 2));
        }
    glBindTexture(GL_TEXTURE_2D, g_lm.pages[g_lm.npages - 1]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, g_lm.x, g_lm.y, bw, bh, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    out->page = (uint16_t)(g_lm.npages - 1);
    out->x = (uint16_t)(g_lm.x + LM_BORDER); out->y = (uint16_t)(g_lm.y + LM_BORDER);
    out->w = (uint16_t)lw; out->h = (uint16_t)lh;
    g_lm.x += bw; if (bh > g_lm.shelf) g_lm.shelf = bh;
    g_lm.lightmaps++;
    return 1;
}

/* Lightmap slots for one BSP, built the first time it is drawn. */
static BspLm *lm_for_bsp(const uint8_t *world, const uint8_t *bsp, uint8_t **polys, uint32_t npoly)
{
    if (!glActiveTex) return NULL;
    if (g_lm.world != world) {
        lm_free();
        g_lm.world = world;
        g_lm.grid = *(const float *)(world + 0x04);
        if (!(g_lm.grid > 1.0f && g_lm.grid < 256.0f)) g_lm.grid = 20.0f;
    }
    for (int i = 0; i < g_lm.nbsps; i++)
        if (g_lm.bsps[i].bsp == bsp && g_lm.bsps[i].npoly == npoly) return &g_lm.bsps[i];
    if (g_lm.nbsps >= MAX_BSPS) return NULL;
    LmSlot *slots = calloc(npoly, sizeof(LmSlot));
    if (!slots) return NULL;
    for (uint32_t i = 0; i < npoly; i++) {
        uint8_t *p = polys[i];
        if (!p) continue;
        const uint8_t *d = *(const uint8_t **)(p + 0x38);
        if (!d || !ok_ptr(d, 2) || !d[0] || !d[1] || !ok_ptr(d, 2 + (size_t)d[0] * d[1] * 2)) continue;
        if (!lm_add(d, &slots[i])) break;
    }
    BspLm *b = &g_lm.bsps[g_lm.nbsps++];
    memset(b, 0, sizeof *b);
    b->bsp = bsp; b->npoly = npoly; b->slots = slots;
    if (g_lm.nbsps == 1 || (g_lm.nbsps % 50) == 0)
        g_log("lightmaps: %d BSPs, %u lightmaps, %d atlas page(s), grid %.1f", g_lm.nbsps, g_lm.lightmaps, g_lm.npages, g_lm.grid);
    return b;
}

/* ------------------------------------------------------------ camera */
static void viewport_for(const int *rect, int gw, int gh, int ww, int wh, int *vx, int *vy, int *vw, int *vh)
{
    /* the game screen is fitted into the window with its aspect kept (as present() does) */
    UiRect f = ui_fit((double)gw / gh, ww, wh);
    double s = (double)f.w / gw, t = (double)f.h / gh;
    *vx = f.x + (int)(rect[0] * s + 0.5);
    *vw = (int)((rect[2] - rect[0]) * s + 0.5);
    *vh = (int)((rect[3] - rect[1]) * t + 0.5);
    *vy = wh - f.y - f.h + (int)((gh - rect[3]) * t + 0.5);   /* GL's y goes up */
}


/* The engine-side view parameters the original d3d.ren hands to game drawing code (canvas
   interface "Get" method, see 0x100259b0): seven 4x4 row-major matrices, LithTech
   convention (x right, y up, z forward; translation in the 4th column), then up, right,
   forward, position. Matrix 3 is the world -> camera transform the blood code uses. */
static float g_lt_mat[7][16];
static float g_lt_vec[12];
static void lt_view_params(float r[3][3], const float *pos, float tx, float ty, float n, float f)
{
    float *I = g_lt_mat[0], *iv = g_lt_mat[1], *v = g_lt_mat[2], *p = g_lt_mat[4];
    memset(g_lt_mat, 0, sizeof g_lt_mat);
    I[0] = I[5] = I[10] = I[15] = 1;
    for (int i = 0; i < 3; i++) {                 /* view: rows = camera axes in world */
        for (int j = 0; j < 3; j++) { v[i * 4 + j] = r[j][i]; iv[i * 4 + j] = r[i][j]; }
        v[i * 4 + 3] = -(r[0][i] * pos[0] + r[1][i] * pos[1] + r[2][i] * pos[2]);
        iv[i * 4 + 3] = pos[i];
    }
    v[15] = iv[15] = 1;
    memcpy(g_lt_mat[3], v, sizeof g_lt_mat[3]);
    /* Matrix 1 must also map world to camera: the game's camera-facing particle cards
       (cshell 0x2006ea26) turn the camera's world up / right axes (+0x1c / +0x28 below) through
       its 3x3 part to get the card's on-screen axes. Test 28-41 put camera->world here, which
       turned every card by the camera's own rotation instead of facing it. */
    memcpy(g_lt_mat[1], v, sizeof g_lt_mat[1]);
    (void)iv;
    p[0] = 1.0f / tx; p[5] = 1.0f / ty;
    p[10] = f / (f - n); p[11] = -n * f / (f - n); p[14] = 1;
    memcpy(g_lt_mat[5], p, sizeof g_lt_mat[5]);
    float *full = g_lt_mat[6];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += p[i * 4 + k] * v[k * 4 + j];
            full[i * 4 + j] = s;
        }
    for (int k = 0; k < 3; k++) {
        g_lt_vec[0 + k] = r[k][1];      /* up */
        g_lt_vec[3 + k] = r[k][0];      /* right */
        g_lt_vec[6 + k] = r[k][2];      /* forward */
        g_lt_vec[9 + k] = pos[k];
    }
}

/* Hor+ widens views that span the game screen's width (the level, the first-person weapon, the
   character select band). A view in part of the screen (the intermission's player portrait,
   592 x 588 at (32, 36)) keeps the game's own angles, as the original uses them (SetupSceneView
   0x100198c0 passes fov x / fov y straight to the projection, 0x10016b60): Hor+ squeezed its
   vertical view to 3/4 of the horizontal, which cut off the player's head. */
static int g_cam_fullwidth = 1;
int g_portrait_zoom = 110;      /* [Display] PortraitZoomOut, percent */
static void cam_note_rect(const uint8_t *desc)
{
    const int *vr = (const int *)(desc + 0xa8);
    /* On screens wider than 16:9 the cutscenes' 16:9 picture (cshell 0x200d33c0) is as high as the
       screen with bars at the sides, instead of as wide: that is a main view too. */
    int tall = vr[1] <= 0 && vr[3] >= g_vp_h && vr[0] > 0 && abs(vr[0] - (g_vp_w - vr[2])) <= 2 &&
               (vr[2] - vr[0]) * 3 >= (vr[3] - vr[1]) * 4;
    g_cam_fullwidth = (vr[2] <= vr[0]) || (vr[0] <= 0 && vr[2] >= g_vp_w) || tall;
}

/* [Display] WeaponFOV: the first-person weapon's own field of view (horizontal degrees at 4:3,
   widened like the view for wider screens), 0 = the view's. A Ringmaster option, not original
   behaviour: the original draws the close pass (0x1002b9a0) with the scene's projection, so a wide
   view field of view stretches the weapon and shows its unmodelled back. Only the projection of
   the close pass changes; camera position and angle stay, so the weapon stays attached. */
int g_weapon_fov;
static float g_proj_near = 2.0f, g_proj_far = 10000.0f, g_proj_aspect = 4.0f / 3.0f, g_proj_tx = 1, g_proj_ty = 0.75f;
static void set_weapon_projection(void)
{
    if (g_weapon_fov < 10 || g_weapon_fov > 170 || !g_cam_fullwidth) return;
    float ty = tanf(g_weapon_fov * 3.14159265f / 360.0f) * 0.75f;
    float tx = ty * (g_horPlus ? g_proj_aspect : 4.0f / 3.0f);
    if (!g_horPlus) ty = tx / g_proj_aspect;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-g_proj_near * tx, g_proj_near * tx, -g_proj_near * ty, g_proj_near * ty, g_proj_near, g_proj_far);
    glMatrixMode(GL_MODELVIEW);
}
static void restore_projection(void)
{
    if (g_weapon_fov < 10 || g_weapon_fov > 170 || !g_cam_fullwidth) return;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-g_proj_near * g_proj_tx, g_proj_near * g_proj_tx, -g_proj_near * g_proj_ty, g_proj_near * g_proj_ty, g_proj_near, g_proj_far);
    glMatrixMode(GL_MODELVIEW);
}

static void set_camera(const uint8_t *desc, float aspect)
{
    float fovx = *(const float *)(desc + 0xb8), fovy = *(const float *)(desc + 0xbc);
    if (g_horPlus && aspect > 0.1f && g_cam_fullwidth) {
        /* keep the vertical view a 4:3 screen would have, widen sideways. The game always sets
           fov y = fov x x (screen height / width), linearly (every logged pair, 19 Dec: 0.5625 at
           16:9, through cutscene zooms and the underwater wave), so fov x carries every change it
           makes. Tests 65-72 also carried the change in tan(y/2)/tan(x/2), which a zoom shifts
           (11% for the intro's 90 -> 59 degree zoom), and re-based it after 60 still frames:
           the cutscene framing popped when a zoom settled. */
        (void)fovy;
        float ty43 = tanf(fovx * 0.5f) * 0.75f;
        float txw = tanf(fovx * 0.5f) * 0.75f * aspect;
        fovy = 2.0f * atanf(ty43);
        fovx = 2.0f * atanf(txw);
    }
    float farz = *(const float *)(desc + 0xc0);
    const float *pos = (const float *)(desc + 0xc4);
    const float *q = (const float *)(desc + 0xd0);     /* x, y, z, w */
    if (!(farz > 10.0f && farz < 1e7f)) farz = 10000.0f;
    float nearz = 2.0f;
    float tx = tanf(fovx * 0.5f), ty = tanf(fovy * 0.5f);
    const uint8_t *zctx = *(const uint8_t *const *)(desc + 0x34);
    int in_level = zctx && ok_ptr(zctx, 4) && *(const uint8_t *const *)zctx;   /* the information panel: its backdrop fits its view exactly */
    if (!g_cam_fullwidth && !in_level && g_vp_w * 3 != g_vp_h * 4 && g_portrait_zoom > 100 && g_portrait_zoom <= 200) {
        /* [Display] PortraitZoomOut (percent): a view in part of the screen (the intermission's
           player portrait) is widened by this much in both directions. The game's own angles
           crop the player's head and feet at 16:9. Not when the screen it is part of is 4:3, as
           the original's (all menus since test 89): the game's framing is right there. 100 = exactly the game's framing. A Ringmaster
           adjustment, not original behaviour. */
        tx *= g_portrait_zoom / 100.0f; ty *= g_portrait_zoom / 100.0f;
    }
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-nearz * tx, nearz * tx, -nearz * ty, nearz * ty, nearz, farz);
    g_proj_near = nearz; g_proj_far = farz; g_proj_tx = tx; g_proj_ty = ty;
    g_proj_aspect = aspect > 0.1f ? aspect : 4.0f / 3.0f;

    float x = q[0], y = q[1], z = q[2], w = q[3];
    /* rotation matrix (camera -> world), rows */
    float r[3][3] = {
        { 1 - 2 * (y * y + z * z), 2 * (x * y - z * w),     2 * (x * z + y * w) },
        { 2 * (x * y + z * w),     1 - 2 * (x * x + z * z), 2 * (y * z - x * w) },
        { 2 * (x * z - y * w),     2 * (y * z + x * w),     1 - 2 * (x * x + y * y) } };
    /* view = flipZ * R^T * T(-pos); LithTech is left-handed (z forward), GL looks down -z */
    float m[16];
    for (int i = 0; i < 3; i++) {             /* row i of R^T = column i of R */
        float sgn = (i == 2) ? -1.0f : 1.0f;
        float a = r[0][i] * sgn, b = r[1][i] * sgn, c = r[2][i] * sgn;
        m[0 + i] = a; m[4 + i] = b; m[8 + i] = c;
        m[12 + i] = -(a * pos[0] + b * pos[1] + c * pos[2]);
    }
    m[3] = m[7] = m[11] = 0; m[15] = 1;
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(m);
    lt_view_params(r, pos, tx, ty, nearz, farz);
    memcpy(g_cam_pos, pos, sizeof g_cam_pos);
}

/* ------------------------------------------------------------ what is in view
 * Up to test 116 everything in the level was handed to the driver whichever way the player looked. These say whether something is
 * surely outside the picture. Measured against the matrix in force, so they hold for mirrors too. Not used for the gun's pass, which has angles
 * of its own, nor for views without a level. */
int g_view_cull = 1;           /* [Debug] ViewCulling */
static int g_close_pass; static const uint8_t *g_cur_world;
static int cull_now(void) { return g_view_cull && g_cur_world && !g_close_pass; }
/* n points: 1 = all of them on the far side of one edge of the picture */
static int points_out(const float *p, int n, int stride, const float *mv)
{
    unsigned all = 31;
    for (int i = 0; i < n && all; i++, p = (const float *)((const uint8_t *)p + stride)) {
        float x = mv[0] * p[0] + mv[4] * p[1] + mv[8] * p[2] + mv[12], y = mv[1] * p[0] + mv[5] * p[1] + mv[9] * p[2] + mv[13], d = -(mv[2] * p[0] + mv[6] * p[1] + mv[10] * p[2] + mv[14]);
        float w = d * g_proj_tx, h = d * g_proj_ty;
        all &= (x < -w - 0.01f ? 1u : 0) | (x > w + 0.01f ? 2u : 0) | (y < -h - 0.01f ? 4u : 0) | (y > h + 0.01f ? 8u : 0) | (d < g_proj_near ? 16u : 0);
    }
    return all != 0;
}
static int box_out(const float mn[3], const float mx[3], const float *own)       /* own: the box's own matrix, NULL = none */
{
    float c[8][3], m[16]; const float *mv = gls_modelview();
    for (int i = 0; i < 8; i++) { c[i][0] = i & 1 ? mx[0] : mn[0]; c[i][1] = i & 2 ? mx[1] : mn[1]; c[i][2] = i & 4 ? mx[2] : mn[2]; }
    if (own) { gls_mul(m, mv, own); mv = m; }
    return points_out(c[0], 8, sizeof c[0], mv);
}
static int ball_out(const float p[3], float r)
{
    float mn[3] = { p[0] - r, p[1] - r, p[2] - r }, mx[3] = { p[0] + r, p[1] + r, p[2] + r };
    return box_out(mn, mx, NULL);
}

/* ------------------------------------------------------------ drawing */
static int g_saturate;
int g_door_xform = 1;   /* [Debug] DoorTransform */

static void set_lightmap_env(void)
{
    glActiveTex(GL_TEXTURE1_);
    if (g_saturate) {        /* the original's "Saturate" console variable: lightmap x2 */
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, 0x8570);      /* GL_COMBINE */
        glTexEnvi(GL_TEXTURE_ENV, 0x8571, GL_MODULATE);             /* COMBINE_RGB */
        glTexEnvi(GL_TEXTURE_ENV, 0x8580, GL_TEXTURE);              /* SOURCE0_RGB */
        glTexEnvi(GL_TEXTURE_ENV, 0x8581, 0x8578);                  /* SOURCE1_RGB = PREVIOUS */
        glTexEnvf(GL_TEXTURE_ENV, 0x8573, 2.0f);                    /* RGB_SCALE */
    } else {
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    }
    glActiveTex(GL_TEXTURE0_);
}

/* ---- fast path: each BSP is turned once into triangles grouped by texture and
   lightmap page, kept in a vertex buffer, and drawn with one call per group. */
typedef struct { uintptr_t shared; int lm, nomirror; uint32_t idx; } PolyKey;
static int cmp_key(const void *a, const void *b)
{
    const PolyKey *x = a, *y = b;
    if (x->shared != y->shared) return x->shared < y->shared ? -1 : 1;
    if (x->lm != y->lm) return x->lm < y->lm ? -1 : 1;
    if (x->nomirror != y->nomirror) return x->nomirror - y->nomirror;
    return x->idx < y->idx ? -1 : (x->idx > y->idx);
}

static void build_mesh(BspLm *bl, uint8_t **polys, uint32_t npoly, int use_lm)
{
    Mesh *m = &bl->mesh;
    m->built = 1;
    PolyKey *keys = malloc(sizeof(PolyKey) * npoly);
    if (!keys) return;
    uint32_t nk = 0; size_t ntri = 0;
    for (uint32_t i = 0; i < npoly; i++) {
        uint8_t *p = polys[i];
        if (!p) continue;
        uint8_t *surf = *(uint8_t **)(p + 0x14);
        uint32_t sflags = surf ? *(uint32_t *)(surf + 0x4c) : 0;
        if (sflags & (0x4 | 0x10)) continue;            /* invisible, sky */
        if (MIRRORS_ON && surf && (*(const uint16_t *)(surf + 0x58) & 0x7fff) == 0x7ffe) continue;   /* mirror / portal: drawn by draw_mirrors */
        unsigned nv = *(uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256) continue;
        const LmSlot *ls = use_lm ? &bl->slots[i] : NULL;
        keys[nk].shared = (uintptr_t)(surf ? *(void **)(surf + 0x44) : NULL);
        keys[nk].lm = (ls && ls->w && !(sflags & 0x20)) ? ls->page : -1;   /* 0x20 = full bright */
        keys[nk].idx = i;
        keys[nk].nomirror = (sflags & 0x400000) != 0;     /* the original leaves these out of mirror views (0x10036df0) */
        nk++; ntri += nv - 2;
    }
    qsort(keys, nk, sizeof *keys, cmp_key);
    Vtx *vb = malloc(sizeof(Vtx) * ntri * 3 + 1);
    Batch *bt = malloc(sizeof(Batch) * (nk + 1));
    PolyRec *rec = calloc(nk + 1, sizeof(PolyRec));
    if (!vb || !bt || !rec) { free(vb); free(bt); free(rec); free(keys); return; }
    int nb = 0; size_t nvtx = 0;
    float ig = 1.0f / g_lm.grid, ip = 1.0f / LM_PAGE;
    for (uint32_t k = 0; k < nk; k++) {
        if (!nb || bt[nb - 1].shared != (void *)keys[k].shared || bt[nb - 1].lm != keys[k].lm ||
            bt[nb - 1].nomirror != keys[k].nomirror) {
            bt[nb].nomirror = keys[k].nomirror;
            bt[nb].shared = (void *)keys[k].shared; bt[nb].lm = keys[k].lm;
            bt[nb].first = (int)nvtx; bt[nb].count = 0; bt[nb].polys = 0;
            nb++;
        }
        uint8_t *p = polys[keys[k].idx];
        uint8_t *surf = *(uint8_t **)(p + 0x14);
        unsigned nv = *(uint16_t *)(p + 0x44);
        const LmSlot *ls = &bl->slots[keys[k].idx];
        int lit = keys[k].lm >= 0;
        const float *org = (const float *)(p + 0x24);
        const float *ax = surf ? (const float *)(surf + 0x24) : NULL, *ay = surf ? (const float *)(surf + 0x30) : NULL;
        Vtx pv[256];
        const uint8_t *v = p + 0x48;
        for (unsigned j = 0; j < nv; j++, v += 24) {
            const float *pt = *(const float **)v;
            const float *uv = (const float *)(v + 4);
            Vtx *o = &pv[j];
            o->x = pt[0]; o->y = pt[1]; o->z = pt[2];
            o->u = uv[0]; o->v = uv[1];          /* texels; scaled by the texture matrix */
            o->lu = o->lv = 0;
            if (lit && ax && ay) {
                float dx = pt[0] - org[0], dy = pt[1] - org[1], dz = pt[2] - org[2];
                o->lu = (ls->x + (dx * ax[0] + dy * ax[1] + dz * ax[2]) * ig + 0.5f) * ip;
                o->lv = (ls->y + (dx * ay[0] + dy * ay[1] + dz * ay[2]) * ig + 0.5f) * ip;
                o->c[0] = o->c[1] = o->c[2] = 255;
            } else {
                const uint8_t *c = v + 20;
                o->c[0] = c[0]; o->c[1] = c[1]; o->c[2] = c[2];
            }
            o->c[3] = 255;
        }
        rec[k].poly = p; rec[k].surf = surf; rec[k].shared = (void *)keys[k].shared; rec[k].lm = keys[k].lm;
        rec[k].first = (uint32_t)nvtx; rec[k].nv = (uint16_t)nv;
        for (int j = 0; j < 3; j++) memcpy(&rec[k].uv[j * 2], p + 0x48 + 24 * j + 4, 8);
        for (unsigned j = 1; j + 1 < nv; j++) {
            vb[nvtx++] = pv[0]; vb[nvtx++] = pv[j]; vb[nvtx++] = pv[j + 1];
        }
        bt[nb - 1].count = (int)nvtx - bt[nb - 1].first;
        bt[nb - 1].polys++;
    }
    free(keys);
    m->b = bt; m->nb = nb;
    m->all = vb; m->rec = rec; m->nrec = nk;
    if (glGenBuffers_ && nvtx) {
        glGenBuffers_(1, &m->vbo);
        glBindBuffer_(GL_ARRAY_BUFFER_, m->vbo);
        glBufferData_(GL_ARRAY_BUFFER_, (ptrdiff_t)(sizeof(Vtx) * nvtx), vb, GL_STATIC_DRAW_);
        glBindBuffer_(GL_ARRAY_BUFFER_, 0);
    } else if (nvtx) {
        m->mem = malloc(sizeof(Vtx) * nvtx);
        if (m->mem) memcpy(m->mem, vb, sizeof(Vtx) * nvtx);
        else m->nb = 0;
    }
}

/* Surfaces that change while the level runs. The engine moves the texture of surfaces with the
   Pan, Rotate or Warble effect by rewriting their polygons' texture coordinates (client.exe
   0x1cc9630, 0x1cc9780, 0x1cc9970; seen in the 21 Dec snapshots), and plays sprite textures on
   surfaces with flag 0x4000 by rewriting the surface's texture (0x1ca4680): sliding clouds, water
   and lava, the walls of flesh, the electric steps of R3M4A. The mesh above holds what they were
   when it was made, so until test 96 they all stood still, except in the sky, which is drawn from
   the live data. Here a sixteenth of the polygons is compared with the live data each frame, and
   any that changed is taken out of the fixed mesh for good and rebuilt every frame instead. */
static int g_in_mirror;             /* drawing a mirror's reflected view */
static const float *g_sky_mirror;   /* the mirror's matrix while its sky is drawn (GL order) ... */
static float g_sky_mirror_eye[3];   /* ... and its camera's position */
static unsigned g_frame_stamp;
static int rec_changed(const PolyRec *r)
{
    if (r->surf && *(void *const *)(r->surf + 0x44) != r->shared) return 1;
    for (int j = 0; j < 3; j++) if (memcmp(&r->uv[j * 2], r->poly + 0x48 + 24 * j + 4, 8)) return 1;
    return 0;
}
static void mesh_animate(Mesh *m)
{
    if (m->stamp == g_frame_stamp || !m->nrec) return;       /* once a frame (mirrors draw again) */
    m->stamp = g_frame_stamp;
    for (uint32_t n = m->nrec / 16 + 1; n; n--) {
        uint32_t i = m->cursor; m->cursor = (i + 1) % m->nrec;
        PolyRec *r = &m->rec[i];
        if (r->moving || !rec_changed(r)) continue;
        uint32_t nt = (r->nv - 2u) * 3u;
        if ((m->nmv & 63) == 0) {
            uint32_t *q = realloc(m->mv, sizeof(uint32_t) * (m->nmv + 64));
            if (!q) return;
            m->mv = q;
        }
        /* keep the list in mesh order, so neighbours still share a batch */
        uint32_t k = m->nmv++;
        while (k && m->mv[k - 1] > i) { m->mv[k] = m->mv[k - 1]; k--; }
        m->mv[k] = i;
        r->moving = 1;
        /* its triangles in the fixed mesh shrink to nothing */
        static const Vtx zero[(256 - 2) * 3];
        if (!m->vbo) { if (m->mem) memset(m->mem + r->first, 0, sizeof(Vtx) * nt); }
        else {
            glBindBuffer_(GL_ARRAY_BUFFER_, m->vbo);
            glBufferSubData_(GL_ARRAY_BUFFER_, (ptrdiff_t)(sizeof(Vtx) * r->first), (ptrdiff_t)(sizeof(Vtx) * nt), zero);
            glBindBuffer_(GL_ARRAY_BUFFER_, 0);
        }
        free(m->mvtx); free(m->mb); m->mvtx = NULL; m->mb = NULL;       /* made again below */
    }
    if (!m->nmv) return;
    if (!m->mvtx) {
        size_t nt = 0;
        for (uint32_t k = 0; k < m->nmv; k++) nt += (m->rec[m->mv[k]].nv - 2u) * 3u;
        m->mvtx = malloc(sizeof(Vtx) * nt); m->mb = malloc(sizeof(Batch) * m->nmv);
        if (!m->mvtx || !m->mb) { free(m->mvtx); free(m->mb); m->mvtx = NULL; m->mb = NULL; m->nmb = 0; return; }
    }
    int nb = 0, nvtx = 0;
    for (uint32_t k = 0; k < m->nmv; k++) {
        const PolyRec *r = &m->rec[m->mv[k]];
        void *shared = r->surf ? *(void *const *)(r->surf + 0x44) : NULL;
        if (shared && !ok_ptr(shared, 0x14)) shared = NULL;
        if (shared && !*(Tex **)((uint8_t *)shared + 0x10)) w3d_bind_texture(shared, 0);     /* a frame not shown before */
        if (!nb || m->mb[nb - 1].shared != shared || m->mb[nb - 1].lm != r->lm) {
            m->mb[nb].shared = shared; m->mb[nb].lm = r->lm; m->mb[nb].nomirror = 0;
            m->mb[nb].first = nvtx; m->mb[nb].count = 0; m->mb[nb].polys = 0;
            nb++;
        }
        const Vtx *src = m->all + r->first;
        for (unsigned j = 1; j + 1 < r->nv; j++) {
            const unsigned c[3] = { 0, j, j + 1 };
            for (int e = 0; e < 3; e++) {
                Vtx *o = &m->mvtx[nvtx++];
                *o = *src++;
                memcpy(&o->u, r->poly + 0x48 + 24 * c[e] + 4, 8);
            }
        }
        m->mb[nb - 1].count = nvtx - m->mb[nb - 1].first;
        m->mb[nb - 1].polys++;
    }
    m->nmb = nb;
    static int logged;
    static uint32_t most;
    if (m->nmv > most && logged < 12) {
        logged++; most = m->nmv;
        g_log("moving surfaces: %u polygons of %u in one mesh (%d batches)", m->nmv, m->nrec, nb);
    }
}

/* set while drawing see-through world models: no lightmaps, each vertex's own colour, as the
   original's translucent world-model walk (d3d.ren 0x10030db0) */
static int g_bsp_nolm;
static int g_wm_part;                /* of those: 1 only what is solid, 2 only the rest, 0 everything */

int g_aa_samples;                    /* of the picture being drawn to; set before each view */

static void draw_mesh(const Mesh *m, unsigned *drawn, unsigned *lit)
{
    const uint8_t *base = NULL;
    if (m->vbo) glBindBuffer_(GL_ARRAY_BUFFER_, m->vbo);
    else base = (const uint8_t *)m->mem;
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vtx), base + 0);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vtx), base + 28);
    glClientActiveTex(GL_TEXTURE0_);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vtx), base + 12);
    glClientActiveTex(GL_TEXTURE1_);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vtx), base + 20);
    glClientActiveTex(GL_TEXTURE0_);

    glMatrixMode(GL_TEXTURE);
    GLuint bound = (GLuint)-1; int lm_bound = -2;
    for (int i = 0; i < m->nb; i++) {
        const Batch *b = &m->b[i];
        if (b->nomirror && g_in_mirror) continue;
        Tex *t = b->shared ? *(Tex **)((uint8_t *)b->shared + 0x10) : NULL;
        GLuint id = t ? t->id : 0;
        if (id != bound) {
            if (id) {
                glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, id);
                glLoadIdentity(); glScalef(1.0f / t->w, 1.0f / t->h, 1.0f);
            } else glDisable(GL_TEXTURE_2D);
            bound = id;
        }
        if (b->lm != lm_bound) {
            glActiveTex(GL_TEXTURE1_);
            if (b->lm >= 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_lm.pages[b->lm]); }
            else glDisable(GL_TEXTURE_2D);
            glActiveTex(GL_TEXTURE0_);
            lm_bound = b->lm;
        }
        glDrawArrays(GL_TRIANGLES, b->first, b->count);
        *drawn += b->polys;
        if (b->lm >= 0) *lit += b->polys;
    }
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);

    glClientActiveTex(GL_TEXTURE1_);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glClientActiveTex(GL_TEXTURE0_);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    if (m->vbo) glBindBuffer_(GL_ARRAY_BUFFER_, 0);
    glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_);
    glColor4f(1, 1, 1, 1);
}

/* Level surfaces are one-sided: the original draws a polygon only when the camera is in front of
   its plane (0x10036df0 for the level, 0x10030900 for solid world models; not for see-through
   ones, 0x10030db0). Every polygon's winding agrees with its plane (68,000 polygons in nine
   snapshots), so GL can do that test. The view flips handedness, and a mirror flips it back. */
static void face_cull(int on)
{
    if (!on) { glDisable(GL_CULL_FACE); return; }
    glFrontFace(g_in_mirror ? GL_CCW : GL_CW);
    glCullFace(GL_BACK);
    glEnable(GL_CULL_FACE);
}

/* Draw one BSP's polygons (level geometry or a world model's world-space copy). */
static const float *g_cull_eye;      /* set while drawing the sky: object-space eye position */
int g_sky_sharp = 1;                 /* [Renderer] SkySharp */
static void draw_bsp_as_is(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit)
{
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50);
    uint8_t **polys = *(uint8_t ***)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return;
    BspLm *bl = lm_for_bsp(world, bsp, polys, npoly);
    LmSlot *slots = bl ? bl->slots : NULL;
    int use_lm = glActiveTex && glMultiTC2f && slots && g_lm.npages > 0 && !g_bsp_nolm;
    if (bl && glClientActiveTex && use_lm && !g_cull_eye) {
        if (!bl->mesh.built) build_mesh(bl, polys, npoly, use_lm);
        if (bl->mesh.b) {
            set_lightmap_env();
            mesh_animate(&bl->mesh);
            face_cull(1);
            draw_mesh(&bl->mesh, drawn, lit);
            if (bl->mesh.nmv && bl->mesh.mvtx) {
                Mesh mv; memset(&mv, 0, sizeof mv);
                mv.mem = bl->mesh.mvtx; mv.b = bl->mesh.mb; mv.nb = bl->mesh.nmb;
                draw_mesh(&mv, drawn, lit);
                *drawn -= bl->mesh.nmv;             /* counted in the fixed mesh too */
            }
            face_cull(0);
            return;
        }
    }
    if (use_lm) {
        glActiveTex(GL_TEXTURE1_);
        if (g_saturate) {        /* the original's "Saturate" console variable: lightmap x2 */
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, 0x8570);      /* GL_COMBINE */
            glTexEnvi(GL_TEXTURE_ENV, 0x8571, GL_MODULATE);             /* COMBINE_RGB */
            glTexEnvi(GL_TEXTURE_ENV, 0x8580, GL_TEXTURE);              /* SOURCE0_RGB */
            glTexEnvi(GL_TEXTURE_ENV, 0x8581, 0x8578);                  /* SOURCE1_RGB = PREVIOUS */
            glTexEnvf(GL_TEXTURE_ENV, 0x8573, 2.0f);                    /* RGB_SCALE */
        } else {
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        }
        glActiveTex(GL_TEXTURE0_);
    }

    GLuint bound = (GLuint)-1; int lm_bound = -2;
    for (uint32_t i = 0; i < npoly; i++) {
        uint8_t *p = polys[i];
        if (!p) continue;
        uint8_t *surf = *(uint8_t **)(p + 0x14);
        uint32_t sflags = surf ? *(uint32_t *)(surf + 0x4c) : 0;
        if (sflags & (0x4 | 0x10)) continue;            /* invisible, sky */
        if (MIRRORS_ON && surf && (*(const uint16_t *)(surf + 0x58) & 0x7fff) == 0x7ffe) continue;   /* mirror / portal: drawn by draw_mirrors */
        unsigned nv = *(uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256) continue;
        if (g_cull_eye) {       /* draw only polygons facing the eye, as the original's sky walk does */
            const float *a = *(const float **)(p + 0x48), *b = *(const float **)(p + 0x48 + 24),
                        *c = *(const float **)(p + 0x48 + 48);
            float u0 = b[0] - a[0], u1 = b[1] - a[1], u2 = b[2] - a[2];
            float w0 = c[0] - a[0], w1 = c[1] - a[1], w2 = c[2] - a[2];
            float n0 = u1 * w2 - u2 * w1, n1 = u2 * w0 - u0 * w2, n2 = u0 * w1 - u1 * w0;
            if (n0 * (g_cull_eye[0] - a[0]) + n1 * (g_cull_eye[1] - a[1]) + n2 * (g_cull_eye[2] - a[2]) <= 0) continue;
        }
        Tex *t = NULL;
        void *shared = surf ? *(void **)(surf + 0x44) : NULL;
        if (shared) t = *(Tex **)((uint8_t *)shared + 0x10);
        GLuint id = t ? t->id : 0;
        if (g_wm_part == 1 ? t && t->no_solid : g_wm_part == 2 && (!t || t->no_soft)) continue;
        if (id != bound) {
            if (g_wm_part) glAlphaFunc(g_wm_part == 1 ? GL_GREATER : GL_LEQUAL, t ? t->solid : 0.5f);
            if (id) {
                glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, id);
                /* sky textures: no mipmap blending, which dimmed the one-pixel stars */
                if (g_cull_eye && g_sky_sharp) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, g_tex_filter == 0 ? GL_NEAREST : GL_LINEAR);
            }
            else glDisable(GL_TEXTURE_2D);
            bound = id;
        }
        const LmSlot *ls = use_lm ? &slots[i] : NULL;
        int want_lm = (ls && ls->w && !(sflags & 0x20)) ? ls->page : -1;   /* 0x20 = full bright */
        if (want_lm != lm_bound) {
            glActiveTex(GL_TEXTURE1_);
            if (want_lm >= 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_lm.pages[want_lm]); }
            else glDisable(GL_TEXTURE_2D);
            glActiveTex(GL_TEXTURE0_);
            lm_bound = want_lm;
        }
        float iw = t ? 1.0f / t->w : 0, ih = t ? 1.0f / t->h : 0;
        const float *org = (const float *)(p + 0x24);
        const float *ax = surf ? (const float *)(surf + 0x24) : NULL, *ay = surf ? (const float *)(surf + 0x30) : NULL;
        float ig = 1.0f / g_lm.grid, ip = 1.0f / LM_PAGE;
        glBegin(GL_TRIANGLE_FAN);
        const uint8_t *v = p + 0x48;
        for (unsigned k = 0; k < nv; k++, v += 24) {
            const float *pt = *(const float **)v;
            const float *uv = (const float *)(v + 4);
            if (want_lm >= 0) {
                float dx = pt[0] - org[0], dy = pt[1] - org[1], dz = pt[2] - org[2];
                float lu = (dx * ax[0] + dy * ax[1] + dz * ax[2]) * ig + 0.5f;
                float lv = (dx * ay[0] + dy * ay[1] + dz * ay[2]) * ig + 0.5f;
                glMultiTC2f(GL_TEXTURE1_, (ls->x + lu) * ip, (ls->y + lv) * ip);
            } else {
                const uint8_t *c = v + 20;
                glColor4ub(c[0], c[1], c[2], 255);
            }
            glTexCoord2f(uv[0] * iw, uv[1] * ih);
            glVertex3f(pt[0], pt[1], pt[2]);
        }
        glEnd();
        if (want_lm < 0) glColor4f(1, 1, 1, 1);
        else (*lit)++;
        (*drawn)++;
    }
    if (use_lm) { glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_); }
}

/* Holes in a texture show only on see-through world models. The level and every other world model are opaque, whatever
   the texture's mask or the surface's own flag 0x8: the original has blending off there and its alpha test lets everything
   through (docs/render-state-map.md). The same window texture is broken glass on a see-through brush and whole on a solid
   one. Until test 112 the holes were cut out everywhere. */
static void draw_bsp(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit)
{
    GLboolean at = !g_bsp_nolm && glIsEnabled(GL_ALPHA_TEST);
    if (at) glDisable(GL_ALPHA_TEST);
    draw_bsp_as_is(world, bsp, drawn, lit);
    if (at) glEnable(GL_ALPHA_TEST);
}

/* ------------------------------------------------------------ models
 * KPC model objects (type 1), layouts in docs/world-data.md:
 *  object +328 SharedTexture*, +352 ModelData*, +360 model flags (bit 2 = server copy),
 *         +0x178 current animation index, +0x180 time in the animation (ms)
 *  ModelData +0x84 nodes[] / +0x88 count, +0x98 vertex count, +0x9c vertices (28 bytes:
 *         pos, uv, normal[3], node index), +0xa0 vertices used by the full-detail mesh,
 *         +0xa4 faces / +0xa8 face array (10 bytes: 3 x u16, normal), +0xac face UVs (6 floats),
 *         +0xfc animations[] / +0x100 count
 *  Animation +0x34 keyframes (44 bytes, time first) / +0x38 count, +0x40 AnimNode*[node]
 *  AnimNode  +0x08 packed vertices (3 bytes each, per keyframe), +0x10 scale, +0x1c offset,
 *         +0x28 per-keyframe transform {vec3 pos, quat x y z w} (28 bytes), relative to the parent
 *  ModelNode +0x1c deformed vertex indices (u16) / +0x20 count, +0x2a flags (4 = vertex animated),
 *         +0x34 child count (nodes are stored parent first)
 * The model's own space is turned into the engine's by mirroring z (as the original does).
 */
typedef struct { float m[12]; } Mat34;      /* rows: 3x4 */

static void m34_mul(Mat34 *o, const Mat34 *a, const Mat34 *b)
{
    Mat34 r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) {
            float v = a->m[i * 4 + 0] * b->m[0 + j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j];
            if (j == 3) v += a->m[i * 4 + 3];
            r.m[i * 4 + j] = v;
        }
    *o = r;
}

static void m34_from(Mat34 *o, const float *p, const float *q)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float r[12] = {
        1 - 2 * (y * y + z * z), 2 * (x * y - z * w),     2 * (x * z + y * w),     p[0],
        2 * (x * y + z * w),     1 - 2 * (x * x + z * z), 2 * (y * z - x * w),     p[1],
        2 * (x * z - y * w),     2 * (y * z + x * w),     1 - 2 * (x * x + y * y), p[2] };
    memcpy(o->m, r, sizeof r);
}

static void m34_apply(const Mat34 *m, const float *v, float *out)
{
    for (int i = 0; i < 3; i++)
        out[i] = m->m[i * 4] * v[0] + m->m[i * 4 + 1] * v[1] + m->m[i * 4 + 2] * v[2] + m->m[i * 4 + 3];
}

static unsigned g_models_drawn, g_model_tris;
int g_sky_on = 1;            /* [Display] Sky */
int g_models_on = 1;           /* [Debug] Models */
/* Chrome: the original's environment mapping (0x1000fae0 / 0x1002ac50). Models with object flag
   0x20 are drawn first with the environment texture (object +0x19c, else RenderStruct +0x100, the
   game's "EnvMap" Textures\metal2.dtx), its coordinates taken from the vertex normals in the
   object's parent space, then with their own skin over it by the skin's alpha. */
int g_chrome_on = 1;           /* [Display] Chrome */
static int g_env_enable = 1, g_env_all = 0;
static float g_env_scale = 1.0f, g_env_pan = 0.0005f, g_env_anim = 0.0f;

/* Blob shadow, as the original 0x10029f20 (called from the model draw for object flag 0x2,
   LithTech FLAG_SHADOW): within 1500 units of the camera, find the floor under the model (the
   original casts a line 3000 units down), and lay the shadow texture (SetEnvironmentMap's,
   the game's textures\shadow.dtx) flat on it, alpha min(110, 0.255 x (1000 - distance)).
   Size 1.5 x the model's width (object +0xc4 dims min, +0xd0 dims max). */
void *g_shadow_tex;
int g_shadows_on = 1;          /* [Display] BlobShadows */
static const uint8_t *g_cur_world;
typedef struct { uint32_t idx; float n[3], d; } FloorPoly;
static struct { const uint8_t *bsp; FloorPoly *p; uint32_t n; } g_floors;

static void floors_build(const uint8_t *bsp)
{
    free(g_floors.p); g_floors.p = NULL; g_floors.n = 0; g_floors.bsp = bsp;
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50);
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return;
    g_floors.p = (FloorPoly *)malloc(sizeof(FloorPoly) * npoly);
    if (!g_floors.p) return;
    for (uint32_t i = 0; i < npoly; i++) {
        const uint8_t *p = polys[i];
        if (!p || !ok_ptr(p, 0x48)) continue;
        const uint8_t *sf = *(const uint8_t *const *)(p + 0x14);
        if (sf && ok_ptr(sf, 0x50) && (*(const uint32_t *)(sf + 0x4c) & (0x4 | 0x10))) continue;   /* invisible, sky */
        unsigned nv = *(const uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256 || !ok_ptr(p, 0x48 + 24 * nv)) continue;
        const float *a = *(const float *const *)(p + 0x48), *b = *(const float *const *)(p + 0x48 + 24),
                    *c = *(const float *const *)(p + 0x48 + 48);
        float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        n[0] /= len; n[1] /= len; n[2] /= len;
        if (n[1] < 0.5f) continue;                 /* floors only: front side facing up */
        FloorPoly *f = &g_floors.p[g_floors.n++];
        f->idx = i; f->n[0] = n[0]; f->n[1] = n[1]; f->n[2] = n[2];
        f->d = n[0] * a[0] + n[1] * a[1] + n[2] * a[2];
    }
    g_log("shadows: %u floor polygons of %u in BSP %p", g_floors.n, npoly, (const void *)bsp);
}

/* the highest floor point under p (at most 3000 below); returns 0 if none */
static int floor_below(const uint8_t *bsp, const float *p, float hit[3], float n[3])
{
    if (g_floors.bsp != bsp) floors_build(bsp);
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    float best = -1e30f; int found = 0;
    for (uint32_t k = 0; k < g_floors.n; k++) {
        const FloorPoly *f = &g_floors.p[k];
        float y = (f->d - f->n[0] * p[0] - f->n[2] * p[2]) / f->n[1];
        if (y > p[1] + 1.0f || y < p[1] - 3000.0f || y <= best) continue;
        const uint8_t *pl = polys[f->idx];
        unsigned nv = *(const uint16_t *)(pl + 0x44);
        int pos = 0, neg = 0;
        for (unsigned j = 0; j < nv; j++) {
            const float *a = *(const float *const *)(pl + 0x48 + 24 * j);
            const float *b = *(const float *const *)(pl + 0x48 + 24 * ((j + 1) % nv));
            float cr = (b[0] - a[0]) * (p[2] - a[2]) - (b[2] - a[2]) * (p[0] - a[0]);
            if (cr > 0) pos++; else if (cr < 0) neg++;
        }
        if (pos && neg) continue;                  /* outside (polygons are convex) */
        best = y; found = 1;
        hit[0] = p[0]; hit[1] = y; hit[2] = p[2];
        n[0] = f->n[0]; n[1] = f->n[1]; n[2] = f->n[2];
    }
    return found;
}

/* ------------------------------------------------------------ dynamic lights
 * Light objects (type 4): colour +56 (each byte b gives (2b - 255) / 255, so 128 is no light and
 * below 128 darkens), position +64, radius +0x140, flags +40 (0x1 on, as the original's light walk
 * 0x10035980 needs; 0x20 = not on models and sprites; 0x40 = only surfaces facing the light).
 * Collected each frame (the original keeps up to 40, 0x10027460).
 * Sprites and models: + (1 - d / r) x 0.7 x colour for each light in range (0x100164b0; models
 * take the first 4, 0x10014a90). World: each polygon within range is drawn again, its own texture
 * x a radial falloff x the light colour, added on (the original adds the light into the
 * polygon's lightmap, which gives texture x (lightmap + light)).
 */
typedef struct { float p[3], r, c[3]; uint32_t fl; } DLight;
static DLight g_dl[40];
static int g_ndl;
int g_dlights_on = 1;          /* [Display] DynamicLights */
static void fog_apply(int sky, int black);

/* The original's object walk (d3d.ren 0x100362f0, VisWalkNodeObjects) stops reading a BSP node's
   object list at the first object whose +0x13c is non-zero, and skips flag 0x1000. In single
   player +0x13c is set on the server's copy of each object, and every node list holds the client's
   objects first (checked in the 19 Dec water snapshot: 231 lists, no exception; all 99 server-flagged
   models had +0x13c set, no client model did). See docs/render-state-map.md. */
static int node_list_end(const uint8_t *o)
{
    return ok_ptr(o, 0x140) && *(const uint32_t *)(o + 0x13c) != 0;
}

static void dlights_collect(const uint8_t *bsp)
{
    g_ndl = 0;
    if (!g_dlights_on || !bsp) return;
    const uint8_t *nodes = *(const uint8_t *const *)(bsp + 0x10);
    uint32_t nn = *(const uint32_t *)(bsp + 0x14);
    if (!nodes || nn > 2000000 || !ok_ptr(nodes, (size_t)nn * 0x34)) return;
    for (uint32_t i = 0; i < nn && g_ndl < 40; i++) {
        const uint8_t *head = *(const uint8_t *const *)(nodes + (size_t)i * 0x34 + 0x28);
        if (!head) continue;
        const uint8_t *cur = *(const uint8_t *const *)head;
        for (int guard = 0; cur && cur != head && guard < 4096 && g_ndl < 40; guard++, cur = *(const uint8_t *const *)cur) {
            const uint8_t *o = *(const uint8_t *const *)(cur + 8);
            if (o && node_list_end(o)) break;
            if (!o || !ok_ptr(o, 0x144) || o[118] != 4) continue;
            uint32_t of = *(const uint32_t *)(o + 40);
            float r = *(const float *)(o + 0x140);
            if (!(of & 1) || (of & 0x1000) || !(r > 1.0f) || r > 100000.0f) continue;
            int dup = 0;
            for (int k = 0; k < g_ndl; k++) if (g_dl[k].fl == of && memcmp(g_dl[k].p, o + 64, 12) == 0 && g_dl[k].r == r) dup = 1;
            if (dup) continue;
            DLight *L = &g_dl[g_ndl++];
            memcpy(L->p, o + 64, 12); L->r = r; L->fl = of;
            for (int k = 0; k < 3; k++) L->c[k] = (2.0f * o[56 + k] - 255.0f) / 255.0f;
        }
    }
    static int logged;
    if (g_ndl && logged < 8) {
        logged++;
        g_log("dynamic lights: %d (first at %.0f %.0f %.0f, radius %.0f, colour %.2f %.2f %.2f, flags %x)",
              g_ndl, g_dl[0].p[0], g_dl[0].p[1], g_dl[0].p[2], g_dl[0].r, g_dl[0].c[0], g_dl[0].c[1], g_dl[0].c[2], g_dl[0].fl);
    }
}

/* light from dynamic lights at p, in 0..1 units (x 255 for sprites); max = how many lights */
static int dlights_at(const float *p, float rgb[3], int max)
{
    int used = 0;
    rgb[0] = rgb[1] = rgb[2] = 0;
    for (int i = 0; i < g_ndl && used < max; i++) {
        const DLight *L = &g_dl[i];
        if (L->fl & 0x20) continue;
        float dx = L->p[0] - p[0], dy = L->p[1] - p[1], dz = L->p[2] - p[2];
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= L->r * L->r) continue;
        float f = (1.0f - sqrtf(d2) / L->r) * 0.7f;
        for (int k = 0; k < 3; k++) rgb[k] += f * L->c[k];
        used++;
    }
    return used;
}

typedef struct { float n[3], d, mn[3], mx[3]; } PolyInfo;
static struct { const uint8_t *bsp; PolyInfo *p; uint32_t n; } g_pinfo;
static GLuint g_falloff_tex;

static void pinfo_build(const uint8_t *bsp)
{
    free(g_pinfo.p); g_pinfo.p = NULL; g_pinfo.n = 0; g_pinfo.bsp = bsp;
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50);
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return;
    g_pinfo.p = (PolyInfo *)calloc(npoly, sizeof(PolyInfo));
    if (!g_pinfo.p) return;
    g_pinfo.n = npoly;
    for (uint32_t i = 0; i < npoly; i++) {
        PolyInfo *pi = &g_pinfo.p[i];
        pi->mn[0] = 1; pi->mx[0] = -1;                 /* empty: never lit */
        const uint8_t *p = polys[i];
        if (!p || !ok_ptr(p, 0x48)) continue;
        unsigned nv = *(const uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256 || !ok_ptr(p, 0x48 + 24 * nv)) continue;
        const float *a = *(const float *const *)(p + 0x48), *b = *(const float *const *)(p + 0x48 + 24),
                    *c = *(const float *const *)(p + 0x48 + 48);
        float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        for (int k = 0; k < 3; k++) pi->n[k] = n[k] / len;
        pi->d = pi->n[0] * a[0] + pi->n[1] * a[1] + pi->n[2] * a[2];
        for (int k = 0; k < 3; k++) { pi->mn[k] = 1e30f; pi->mx[k] = -1e30f; }
        for (unsigned j = 0; j < nv; j++) {
            const float *v = *(const float *const *)(p + 0x48 + 24 * j);
            for (int k = 0; k < 3; k++) { if (v[k] < pi->mn[k]) pi->mn[k] = v[k]; if (v[k] > pi->mx[k]) pi->mx[k] = v[k]; }
        }
    }
}

static void falloff_make(void)
{
    if (g_falloff_tex) return;
    static uint8_t px[64 * 64];
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            float fx = (x + 0.5f) / 32.0f - 1.0f, fy = (y + 0.5f) / 32.0f - 1.0f;
            float v = 1.0f - sqrtf(fx * fx + fy * fy);
            px[y * 64 + x] = v <= 0 ? 0 : (uint8_t)(v * 255.0f + 0.5f);
        }
    glGenTextures(1, &g_falloff_tex);
    glBindTexture(GL_TEXTURE_2D, g_falloff_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);    /* CLAMP_TO_EDGE */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 64, 64, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, px);
}

/* the world pass: main BSP polygons within each light's reach, added on */
static unsigned dlights_world(const uint8_t *bsp)
{
    if (!g_ndl || !bsp || !glActiveTex || !glMultiTC2f) return 0;
    if (g_pinfo.bsp != bsp) pinfo_build(bsp);
    if (!g_pinfo.p) return 0;
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    falloff_make();
    unsigned drawn = 0;
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -1.0f);
    face_cull(1);
    fog_apply(0, 1);                              /* fog to black: the added light fades out with distance */
    glActiveTex(GL_TEXTURE1_);
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_falloff_tex);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glActiveTex(GL_TEXTURE0_);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    float sat = g_saturate ? 2.0f : 1.0f;
    for (int li = 0; li < g_ndl; li++) {
        const DLight *L = &g_dl[li];
        if (cull_now() && ball_out(L->p, L->r)) continue;
        /* colour bytes under 128 take light away (2b - 255): that part is subtracted in a second
           round, which gives the original's texture x (lightmap + light) for those channels */
        for (int neg = 0; neg < 2; neg++) {
        float sg = neg ? -1.0f : 1.0f;
        if (L->c[0] * sg <= 0 && L->c[1] * sg <= 0 && L->c[2] * sg <= 0) continue;
        if (neg) { if (!glBlendEquation_) continue; glBlendEquation_(GL_FUNC_REVERSE_SUBTRACT_); }
        GLuint bound = (GLuint)-1;
        for (uint32_t i = 0; i < g_pinfo.n; i++) {
            const PolyInfo *pi = &g_pinfo.p[i];
            if (pi->mn[0] > pi->mx[0]) continue;
            /* sphere against the polygon's box, then its plane */
            float e2 = 0;
            for (int k = 0; k < 3; k++) {
                float v = L->p[k] < pi->mn[k] ? pi->mn[k] - L->p[k] : L->p[k] > pi->mx[k] ? L->p[k] - pi->mx[k] : 0;
                e2 += v * v;
            }
            if (e2 >= L->r * L->r) continue;
            float h = pi->n[0] * L->p[0] + pi->n[1] * L->p[1] + pi->n[2] * L->p[2] - pi->d;
            if ((L->fl & 0x40) && h < 0) continue;
            float ah = h < 0 ? -h : h;
            if (ah >= L->r) continue;
            const uint8_t *p = polys[i];
            const uint8_t *surf = *(const uint8_t *const *)(p + 0x14);
            uint32_t sflags = surf ? *(const uint32_t *)(surf + 0x4c) : 0;
            if (sflags & (0x4 | 0x10 | 0x20)) continue;        /* invisible, sky, full bright */
            if (MIRRORS_ON && surf && (*(const uint16_t *)(surf + 0x58) & 0x7fff) == 0x7ffe) continue;
            void *shared = surf ? *(void *const *)(surf + 0x44) : NULL;
            Tex *t = shared ? *(Tex **)((uint8_t *)shared + 0x10) : NULL;
            if (!t) continue;
            if (t->id != bound) { glBindTexture(GL_TEXTURE_2D, t->id); bound = t->id; }
            float I = (1.0f - ah / L->r) * 0.7f * sat * sg;
            float cr = L->c[0] * I, cg = L->c[1] * I, cb = L->c[2] * I;
            glColor4f(cr > 0 ? cr : 0, cg > 0 ? cg : 0, cb > 0 ? cb : 0, 1);
            float rp = sqrtf(L->r * L->r - h * h);
            /* two directions in the polygon's plane */
            const float *n = pi->n;
            float a[3];
            if (n[1] > 0.9f || n[1] < -0.9f) { a[0] = 1; a[1] = 0; a[2] = 0; }
            else { a[0] = -n[2]; a[1] = 0; a[2] = n[0]; }     /* up x n */
            float al = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
            a[0] /= al; a[1] /= al; a[2] /= al;
            float b[3] = { n[1] * a[2] - n[2] * a[1], n[2] * a[0] - n[0] * a[2], n[0] * a[1] - n[1] * a[0] };
            float k2 = 0.5f / rp;
            float iw = 1.0f / t->w, ih = 1.0f / t->h;
            unsigned nv = *(const uint16_t *)(p + 0x44);
            glBegin(GL_TRIANGLE_FAN);
            const uint8_t *v = p + 0x48;
            for (unsigned k = 0; k < nv; k++, v += 24) {
                const float *pt = *(const float *const *)v;
                const float *uv = (const float *)(v + 4);
                float dx = pt[0] - L->p[0], dy = pt[1] - L->p[1], dz = pt[2] - L->p[2];
                glMultiTC2f(GL_TEXTURE1_, (dx * a[0] + dy * a[1] + dz * a[2]) * k2 + 0.5f,
                                          (dx * b[0] + dy * b[1] + dz * b[2]) * k2 + 0.5f);
                glTexCoord2f(uv[0] * iw, uv[1] * ih);
                glVertex3f(pt[0], pt[1], pt[2]);
            }
            glEnd();
            drawn++;
        }
        if (neg) glBlendEquation_(GL_FUNC_ADD_);
        }
    }
    glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_);
    glEnable(GL_TEXTURE_2D);
    face_cull(0);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glColor4f(1, 1, 1, 1);
    fog_apply(0, 0);
    return drawn;
}

static void draw_blob_shadow(const uint8_t *o)
{
    if (!g_shadows_on || !g_shadow_tex || !g_cur_world || !ok_ptr(o, 0xdc)) return;
    const float *op = (const float *)(o + 64);
    float dx = op[0] - g_cam_pos[0], dy = op[1] - g_cam_pos[1], dz = op[2] - g_cam_pos[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist > 1500.0f) return;
    float a = (1000.0f - (dist < 1000.0f ? dist : 1000.0f)) * 0.255f;
    if (a > 110.0f) a = 110.0f;
    if (a < 1.0f) return;
    const uint8_t *bsp = ok_ptr(g_cur_world, 12) ? *(const uint8_t *const *)(g_cur_world + 8) : NULL;
    if (!bsp || !ok_ptr(bsp, 0x54)) return;
    float hit[3], n[3];
    if (!floor_below(bsp, op, hit, n)) return;
    const float *mn = (const float *)(o + 0xc4), *mx = (const float *)(o + 0xd0);
    float h = 0.75f * (mx[0] - mn[0]);             /* half of 1.5 x width */
    if (!(h > 0.5f) || h > 2000.0f) return;
    Tex *t = *(Tex **)((uint8_t *)g_shadow_tex + 0x10);
    if (!t) { w3d_bind_texture(g_shadow_tex, 0); t = *(Tex **)((uint8_t *)g_shadow_tex + 0x10); }
    if (!t) return;
    /* two directions in the floor plane */
    float t1[3] = { n[1], -n[0], 0 };              /* n x z */
    float l1 = sqrtf(t1[0] * t1[0] + t1[1] * t1[1]);
    if (l1 < 1e-4f) { t1[0] = 1; t1[1] = 0; l1 = 1; }
    t1[0] /= l1; t1[1] /= l1;
    float t2[3] = { n[1] * t1[2] - n[2] * t1[1], n[2] * t1[0] - n[0] * t1[2], n[0] * t1[1] - n[1] * t1[0] };
    float c[3] = { hit[0] + n[0] * 0.25f, hit[1] + n[1] * 0.25f, hit[2] + n[2] * 0.25f };

    GLboolean blend = glIsEnabled(GL_BLEND), at = glIsEnabled(GL_ALPHA_TEST);
    GLboolean dm; dm = gls.depth_mask;
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_ALPHA_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -4.0f);
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id);
    glColor4f(1, 1, 1, a / 255.0f);
    static const float cs[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    glBegin(GL_QUADS);
    for (int k = 0; k < 4; k++) {
        glTexCoord2f(cs[k][0] * 0.5f + 0.5f, cs[k][1] * 0.5f + 0.5f);
        glVertex3f(c[0] + (t1[0] * cs[k][0] + t2[0] * cs[k][1]) * h,
                   c[1] + (t1[1] * cs[k][0] + t2[1] * cs[k][1]) * h,
                   c[2] + (t1[2] * cs[k][0] + t2[2] * cs[k][1]) * h);
    }
    glEnd();
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(dm);
    if (!blend) glDisable(GL_BLEND);
    if (at) glEnable(GL_ALPHA_TEST);
    glColor4f(1, 1, 1, 1);
    static int logged;
    if (logged < 3) { logged++; g_log("shadow: model %p at (%.0f %.0f %.0f), floor %.0f, alpha %.0f", (const void *)o, op[0], op[1], op[2], hit[1], a); }
}
static float g_model_light = 0.8f;


/* Model brightness: the average of the lightmap on the BSP node the model hangs from
   (a cheap stand-in for the original's per-vertex model lighting). */
static const uint8_t *g_model_node_poly;
static const uint8_t *g_cur_desc;      /* the scene being drawn (also declared below) */
int g_model_grid_light = 1;    /* [Display] ModelLighting: 1 = light grid at the model (original), 0 = old (node polygon) */
static int lightgrid_sample(const uint8_t *world, const float *p, float rgb[3]);
static const uint8_t *g_ll_key[1024];
static float g_ll_val[1024];
static void lightlevel_flush(void) { memset(g_ll_key, 0, sizeof g_ll_key); }
static float lightmap_level(const uint8_t *poly)
{
    const uint8_t **key = g_ll_key; float *val = g_ll_val;
    if (!poly) return -1;
    unsigned h = (unsigned)(((uintptr_t)poly >> 3) * 2654435761u) & 1023;
    if (key[h] == poly) return val[h];
    float v = -1;
    const uint8_t *d = ok_ptr(poly, 0x3c) ? *(const uint8_t *const *)(poly + 0x38) : NULL;
    if (d && ok_ptr(d, 2) && d[0] && d[1] && ok_ptr(d, 2 + (size_t)d[0] * d[1] * 2)) {
        const uint16_t *px = (const uint16_t *)(d + 2);
        unsigned n = (unsigned)d[0] * d[1]; double s = 0;
        for (unsigned i = 0; i < n; i++) {
            uint16_t p = px[i];
            s += ((p >> 11) / 31.0 + ((p >> 5) & 63) / 63.0 + (p & 31) / 31.0) / 3.0;
        }
        v = (float)(s / n);
    }
    key[h] = poly; val[h] = v;
    return v;
}

#define MDL_MAXNODES 128
#define MDL_MAXVERTS 8192

static int g_in_mirror;        /* defined with the mirrors below */
int g_model_cull = 1;    /* [Display] ModelCulling: skip back faces, as the original */
static int draw_model(const uint8_t *o, unsigned *tris)
{
    static float pos[MDL_MAXVERTS][3];
    /* object colour +56: r, g, b, a bytes. a = 0 hides the object (e.g. MODELS\DEFAULT.ABC on
       invisible game objects, which showed as a white triangle); 1-254 is see-through. */
    unsigned alpha = o[59];
    if (alpha == 0) return 0;
    /* Where the model stands: position +0x40 plus the offset at +0x1a0, as the original draws
       and lights it (d3d.ren 0x1000f920). The game places attached objects (the player's torso
       and head, creatures' pieces) from the same sum (client.exe 0x1cd06f0), so leaving the
       offset out pulled bodies away from their attachments (the player's body is offset by -6
       in y in the fortune-teller scene). */
    float mpos[3];
    {
        const float *p0 = (const float *)(o + 64), *d0 = (const float *)(o + 0x1a0);
        for (int k = 0; k < 3; k++) {
            float d = d0[k];
            mpos[k] = p0[k] + ((d == d && d > -1e5f && d < 1e5f) ? d : 0.0f);
        }
    }
    const uint8_t *md = *(const uint8_t **)(o + 352);
    if (!md || !ok_ptr(md, 0x104)) return 0;
    /* all vertices, not just the full-detail count at +0xa0: some models' faces use the rest */
    uint32_t nn = *(const uint32_t *)(md + 0x88), nv = *(const uint32_t *)(md + 0x98);
    uint32_t nf = *(const uint32_t *)(md + 0xa4), na = *(const uint32_t *)(md + 0x100);
    const uint8_t *const *nodes = *(const uint8_t *const **)(md + 0x84);
    const uint8_t *verts = *(const uint8_t **)(md + 0x9c);
    const uint16_t *faces = *(const uint16_t **)(md + 0xa8);
    const float *fuv = *(const float **)(md + 0xac);
    const uint8_t *const *anims = *(const uint8_t *const **)(md + 0xfc);
    if (!nn || nn > MDL_MAXNODES || !nv || nv > MDL_MAXVERTS || !nf || nf > 65536 || !na || na > 4096) return 0;
    if (!ok_ptr(nodes, nn * 4) || !ok_ptr(verts, (size_t)nv * 28) || !ok_ptr(faces, (size_t)nf * 10) ||
        !ok_ptr(fuv, (size_t)nf * 24) || !ok_ptr(anims, na * 4)) return 0;

    /* The engine stores the two poses it blends between: {animation, keyframe, time} at
       +0x16c and +0x178, and the blend at +0x184. When an animation changes, the first pose is
       still in the old animation, which gives the smooth transition (test 13 jumped). */
    uint32_t aiA = *(const uint32_t *)(o + 0x16c), A = *(const uint32_t *)(o + 0x170);
    uint32_t aiB = *(const uint32_t *)(o + 0x178), B = *(const uint32_t *)(o + 0x17c);
    float t = *(const float *)(o + 0x184);
    if (aiB >= na) aiB = 0;
    if (aiA >= na) aiA = aiB;
    const uint8_t *anA = anims[aiA], *anB = anims[aiB];
    if (!anA || !anB || !ok_ptr(anA, 0x44) || !ok_ptr(anB, 0x44)) return 0;
    uint32_t nkA = *(const uint32_t *)(anA + 0x38), nkB = *(const uint32_t *)(anB + 0x38);
    const uint8_t *const *anodesA = *(const uint8_t *const **)(anA + 0x40);
    const uint8_t *const *anodesB = *(const uint8_t *const **)(anB + 0x40);
    if (!nkA || !nkB || nkA > 100000 || nkB > 100000 || !ok_ptr(anodesA, nn * 4) || !ok_ptr(anodesB, nn * 4)) return 0;
    if (A >= nkA) A = nkA - 1;
    if (B >= nkB) B = nkB - 1;
    if (!(t >= 0.0f)) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    /* node transforms */
    Mat34 G[MDL_MAXNODES];
    int parent[MDL_MAXNODES], stk[MDL_MAXNODES], left[MDL_MAXNODES], sp = 0;
    Mat34 root; memset(&root, 0, sizeof root);
    root.m[0] = root.m[5] = root.m[10] = 1;
    /* the root node's own half-turn about Y faces props and characters the right way; no mirroring */
    for (uint32_t i = 0; i < nn; i++) {
        const uint8_t *nd = nodes[i];
        if (!nd || !ok_ptr(nd, 0x38)) return 0;
        while (sp && left[sp - 1] == 0) sp--;
        parent[i] = sp ? stk[sp - 1] : -1;
        if (sp) left[sp - 1]--;
        stk[sp] = (int)i; left[sp] = (int)*(const uint32_t *)(nd + 0x34); sp++;
        if (sp >= MDL_MAXNODES) sp = MDL_MAXNODES - 1;

        Mat34 L; memset(&L, 0, sizeof L); L.m[0] = L.m[5] = L.m[10] = 1;
        const uint8_t *a1 = anodesA[i], *a2 = anodesB[i];
        const float *trA = a1 && ok_ptr(a1, 0x34) ? *(const float *const *)(a1 + 0x28) : NULL;
        const float *trB = a2 && ok_ptr(a2, 0x34) ? *(const float *const *)(a2 + 0x28) : NULL;
        if (trA && trB && ok_ptr(trA, (size_t)(A + 1) * 28) && ok_ptr(trB, (size_t)(B + 1) * 28)) {
            const float *pa = trA + A * 7, *pb = trB + B * 7;
            float qa[4] = { pa[3], pa[4], pa[5], pa[6] }, qb[4] = { pb[3], pb[4], pb[5], pb[6] };
            if (qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0)
                for (int k = 0; k < 4; k++) qb[k] = -qb[k];
            float q[4], p[3], len = 0;
            for (int k = 0; k < 4; k++) { q[k] = qa[k] + (qb[k] - qa[k]) * t; len += q[k] * q[k]; }
            for (int k = 0; k < 3; k++) p[k] = pa[k] + (pb[k] - pa[k]) * t;
            if (len > 1e-6f) {
                len = 1.0f / sqrtf(len);
                for (int k = 0; k < 4; k++) q[k] *= len;
                m34_from(&L, p, q);
            }
        }
        if (parent[i] >= 0) m34_mul(&G[i], &G[parent[i]], &L);
        else m34_mul(&G[i], &root, &L);
    }

    /* rigid vertices */
    for (uint32_t v = 0; v < nv; v++) {
        const uint8_t *vp = verts + (size_t)v * 28;
        unsigned n = vp[23];
        if (n >= nn) n = 0;
        m34_apply(&G[n], (const float *)vp, pos[v]);
    }
    /* vertex-animated nodes */
    for (uint32_t i = 0; i < nn; i++) {
        const uint8_t *nd = nodes[i];
        if (!((*(const uint16_t *)(nd + 0x2a)) & 4)) continue;
        const uint8_t *a1 = anodesA[i], *a2 = anodesB[i];
        if (!a1 || !a2 || !ok_ptr(a1, 0x34) || !ok_ptr(a2, 0x34)) continue;
        const uint8_t *cvA = *(const uint8_t *const *)(a1 + 0x08), *cvB = *(const uint8_t *const *)(a2 + 0x08);
        const float *scA = (const float *)(a1 + 0x10), *ofA = (const float *)(a1 + 0x1c);
        const float *scB = (const float *)(a2 + 0x10), *ofB = (const float *)(a2 + 0x1c);
        const uint16_t *dv = *(const uint16_t *const *)(nd + 0x1c);
        uint32_t dn = *(const uint32_t *)(nd + 0x20);
        if (!cvA || !cvB || !dv || !dn || dn > MDL_MAXVERTS || !ok_ptr(dv, dn * 2) ||
            !ok_ptr(cvA, (size_t)(A + 1) * dn * 3) || !ok_ptr(cvB, (size_t)(B + 1) * dn * 3)) continue;
        /* The node's own matrix (parent x this node's keyframe position/rotation), as the
           original: it builds the decoded vertices' node matrix as M(node) x scale/offset
           (d3d.ren 0x10034610 tail) and transforms each vertex by its node's matrix
           (0x1000f8a0). Using the parent's matrix dropped the node's own keyframe motion: the
           fire dogs' torso moves 37-40 units forward in its leap (attackC) and was left behind
           while the legs, its children, went with it. */
        const Mat34 *P = &G[i];
        const uint8_t *ca = cvA + (size_t)A * dn * 3, *cb = cvB + (size_t)B * dn * 3;
        for (uint32_t j = 0; j < dn; j++) {
            uint16_t vi = dv[j];
            if (vi >= nv) continue;
            float l[3];
            for (int k = 0; k < 3; k++) {
                float xa = ca[j * 3 + k] * scA[k] + ofA[k], xb = cb[j * 3 + k] * scB[k] + ofB[k];
                l[k] = xa + (xb - xa) * t;
            }
            m34_apply(P, l, pos[vi]);
        }
    }

    /* object transform: position, rotation (same quaternion convention as the camera), scale */
    const float *op = mpos, *oq = (const float *)(o + 76), *os = (const float *)(o + 92);
    Mat34 W; m34_from(&W, op, oq);
    for (int r = 0; r < 3; r++) { W.m[r * 4 + 0] *= os[0]; W.m[r * 4 + 1] *= os[1]; W.m[r * 4 + 2] *= os[2]; }
    float gm[16] = { W.m[0], W.m[4], W.m[8], 0, W.m[1], W.m[5], W.m[9], 0,
                     W.m[2], W.m[6], W.m[10], 0, W.m[3], W.m[7], W.m[11], 1 };
    /* Hidden nodes: object +0x194 points to a list of node indices ending in 0xff. The player
       model uses it to hide the upper body that the separate torso and head models replace. */
    uint8_t hidden[MDL_MAXNODES];
    int any_hidden = 0;
    memset(hidden, 0, sizeof hidden);
    const uint8_t *hl = *(const uint8_t *const *)(o + 0x194);
    if (hl && ok_ptr(hl, 1)) {
        for (int k = 0; k < 64 && ok_ptr(hl + k, 1) && hl[k] != 0xff; k++)
            if (hl[k] < nn) { hidden[hl[k]] = 1; any_hidden = 1; }
    }
    if (cull_now()) {           /* as it stands now, is any of it in the picture? */
        float mn[3], mx[3];
        memcpy(mn, pos[0], 12); memcpy(mx, pos[0], 12);
        for (uint32_t v = 1; v < nv; v++) for (int k = 0; k < 3; k++) { float x = pos[v][k]; if (x < mn[k]) mn[k] = x; if (x > mx[k]) mx[k] = x; }
        if (box_out(mn, mx, gm)) {
            g_seen_out++;
            void *sh = *(void *const *)(o + 328);       /* its texture is made ready all the same, so that turning round doesn't stall */
            if (sh && ok_ptr(sh, 0x14) && !*(Tex **)((uint8_t *)sh + 0x10)) w3d_bind_texture(sh, 0);
            if (*(const uint32_t *)(o + 40) & 0x2) { tm_go(TM_SHADOWS); draw_blob_shadow(o); tm_go(TM_MODELS); }
            return 0;
        }
    }

    /* texture */
    void *shared = *(void *const *)(o + 328);
    Tex *tex = NULL;
    if (shared && ok_ptr(shared, 0x14)) {
        tex = *(Tex **)((uint8_t *)shared + 0x10);
        if (!tex) { w3d_bind_texture(shared, 0); tex = *(Tex **)((uint8_t *)shared + 0x10); }
    }
    if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex->id); }
    else {
        glDisable(GL_TEXTURE_2D);
        static const void *told[64]; static int nt;
        int known = 0;
        for (int i = 0; i < nt; i++) if (told[i] == md) known = 1;
        if (!known && nt < 64) {
            told[nt++] = md;
            const char *nm = *(const char *const *)(md + 0x0c);
            g_log("model without texture: %s (texture %p, object flags %08x, colour %08x)",
                  nm && ok_ptr(nm, 8) ? nm : "?", shared, *(const uint32_t *)(o + 40), *(const uint32_t *)(o + 56));
        }
    }

    glPushMatrix();
    glMultMatrixf(gm);
    /* Model textures' alpha masks mark the shiny (environment-mapped) parts, not holes:
       alpha-testing them cut pieces out of the drums, mic stand and tables. */
    GLboolean at = glIsEnabled(GL_ALPHA_TEST);
    glDisable(GL_ALPHA_TEST);
    if (alpha < 255) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
    }
    float lv = g_model_light;
    float grid[3] = { 0, 0, 0 };
    int have_grid = 0;
    if (g_model_grid_light && g_cur_world && lightgrid_sample(g_cur_world, mpos, grid)) {
        /* as the original (d3d.ren 0x10014a90): the light grid's colour where the model stands,
           as a light 128 units in front of it on the camera's side (lit per vertex below) */
        have_grid = 1;
        for (int k = 0; k < 3; k++) grid[k] /= 255.0f;
    } else if (g_model_node_poly) {
        float l = lightmap_level(g_model_node_poly);
        if (l >= 0) {
            lv = l * (g_saturate ? 2.0f : 1.0f) * 1.5f;   /* lift a little: models were lit per vertex */
            if (lv < 0.2f) lv = 0.2f;
            if (lv > 1.0f) lv = 1.0f;
        }
    }
    if (!have_grid) {   /* old method: one colour, plus nearby dynamic lights */
        float dl[3] = { 0, 0, 0 };
        if (g_ndl) dlights_at(mpos, dl, 4);
        float cr = (have_grid ? grid[0] : lv) + dl[0], cg = (have_grid ? grid[1] : lv) + dl[1], cb = (have_grid ? grid[2] : lv) + dl[2];
        cr = cr < 0 ? 0 : cr > 1 ? 1 : cr; cg = cg < 0 ? 0 : cg > 1 ? 1 : cg; cb = cb < 0 ? 0 : cb > 1 ? 1 : cb;
        glColor4f(cr, cg, cb, alpha / 255.0f);
    }
    /* chrome: decided per model, as the original 0x1000fb0d. See-through models too: enemies from a spawner with
       SpawnInvisible wear only skins\\invismap.dtx (flags2 0x40), at alpha 191 */
    uint32_t ofl = *(const uint32_t *)(o + 40), ofl2 = *(const uint32_t *)(o + 44);
    Tex *etex = NULL;
    if (g_chrome_on && g_env_enable && ((ofl & 0x20) || g_env_all) && ok_ptr(o, 0x1a0)) {
        void *es = *(void *const *)(o + 0x19c);
        if (!es && g_rs) es = *(void *const *)(g_rs + 0x100);
        if (es && ok_ptr(es, 0x14)) {
            etex = *(Tex **)((uint8_t *)es + 0x10);
            if (!etex) { w3d_bind_texture(es, 0); etex = *(Tex **)((uint8_t *)es + 0x10); }
        }
        static int env_logged;
        if (env_logged < 4) {
            env_logged++;
            const char *nm = *(const char *const *)(md + 0x0c);
            g_log("chrome: %s, environment texture %p (object %p, global %p), %s",
                  nm && ok_ptr(nm, 8) ? nm : "?", es, *(void *const *)(o + 0x19c),
                  g_rs ? *(void *const *)(g_rs + 0x100) : NULL, etex ? "drawn" : "no texture");
        }
    }
    static float enrm[MDL_MAXVERTS][2];
    if (etex) {
        /* normal (signed bytes at +20, node at +23) through the node and object transforms;
           u from x, v from y, x 1/254 (so a unit normal spans half the texture), plus a pan
           that follows the camera's x and z (and time, with flags2 0x20) */
        for (uint32_t v = 0; v < nv; v++) {
            const uint8_t *vp = verts + (size_t)v * 28;
            unsigned n = vp[23];
            if (n >= nn) n = 0;
            float r[3] = { (float)(int8_t)vp[20], (float)(int8_t)vp[21], (float)(int8_t)vp[22] }, m[3];
            const float *g = G[n].m;
            for (int k = 0; k < 3; k++) m[k] = g[k * 4] * r[0] + g[k * 4 + 1] * r[1] + g[k * 4 + 2] * r[2];
            enrm[v][0] = W.m[0] * m[0] + W.m[1] * m[1] + W.m[2] * m[2];
            enrm[v][1] = W.m[4] * m[0] + W.m[5] * m[1] + W.m[6] * m[2];
        }
    }
    /* Per-vertex lighting for flag-0x8 models, as the original (0x10013f16): no ambient; each light adds
       colour x (1 - d^2 / r^2) x max(0, normal . direction), summed and capped at 1. Lights: the
       light grid's colour 128 units from the model towards the camera (radius 512), then up to 3
       dynamic lights (not flagged 0x20) whose radius reaches the model. */
    static uint8_t vcol[MDL_MAXVERTS][4];
    /* No world (object-list scenes: character select, intermission, the first-person weapon):
       the original (SetupSceneView 0x100198c0) clears its world for these, so models take the
       same formulas with no light grid (D = directional add only; flag 0x8: dynamic lights only)
       and the list's own lights (draw_object_list). */
    if ((have_grid || (ofl & 0x200) || !g_cur_world) && !(ofl & 0x8)) {
        /* Most models, as the original (d3d.ren 0x1000fae0 / 0x1000f0a0; docs/findings.md):
           ambient A = (object colour + model add + dynamic lights at the model, unless flag
           0x200) x light scale, clamped 0..255; directional D = (light grid at the model + model
           directional add) x light scale, capped at 255 - A. Each vertex takes one of 16 steps,
           A + D x k/16, k = floor(8 x (n.L + 1)), L a fixed world direction from above. */
        const float *ls = g_cur_desc ? (const float *)(g_cur_desc + 0x50) : NULL;
        const float *madd = g_cur_desc ? (const float *)(g_cur_desc + 0x1c) : NULL;
        const float *dadd = g_cur_desc ? (const float *)(g_cur_desc + 0x28) : NULL;
        float A[3], D[3], dl[3] = { 0, 0, 0 };
        if (!(ofl & 0x200) && g_ndl) dlights_at((const float *)(o + 64), dl, 40);   /* +0x40 only, as 0x100164b0 */
        for (int k = 0; k < 3; k++) {
            float sc = ls ? ls[k] : 1.0f;
            float a = ((float)o[56 + k] + (madd ? madd[k] : 0) + (ofl & 0x200 ? 0.0f : dl[k] * 255.0f)) * sc;
            A[k] = a < 0 ? 0 : a > 255 ? 255 : a;
            float d;
            if (ofl & 0x200) {
                /* Flag 0x200 (the fortune teller's set, candles, the portal frame): the original
                   (0x1000fae0, else branch) takes no light grid and no dynamic lights at all;
                   the directional part is the full rest of the range, D = (255 - A) x light
                   scale, so these models are lit from above whatever the room's light. Test 59
                   used the light grid for them too, which made the gold frame dark. */
                d = (255.0f - A[k]) * sc;
            } else {
                d = (grid[k] * 255.0f + (dadd ? dadd[k] : 0)) * sc;
                if (d > 255 - A[k]) d = 255 - A[k];
            }
            if (d < 0) d = 0;
            D[k] = d;
        }
        uint8_t band[16][3];
        for (int b = 0; b < 16; b++)
            for (int k = 0; k < 3; k++) {
                float c = A[k] + D[k] * (float)b / 16.0f;
                band[b][k] = (uint8_t)(c > 255.0f ? 255.0f : c);
            }
        static const float Lw[3] = { 0.0f, 0.894427191f, 0.447213595f };
        for (uint32_t v = 0; v < nv; v++) {
            const uint8_t *vp = verts + (size_t)v * 28;
            unsigned n = vp[23];
            if (n >= nn) n = 0;
            float r[3] = { (float)(int8_t)vp[20], (float)(int8_t)vp[21], (float)(int8_t)vp[22] }, m[3], nw[3];
            const float *g = G[n].m;
            for (int k = 0; k < 3; k++) m[k] = g[k * 4] * r[0] + g[k * 4 + 1] * r[1] + g[k * 4 + 2] * r[2];
            for (int k = 0; k < 3; k++) nw[k] = W.m[k * 4] * m[0] + W.m[k * 4 + 1] * m[1] + W.m[k * 4 + 2] * m[2];
            float nl = sqrtf(nw[0] * nw[0] + nw[1] * nw[1] + nw[2] * nw[2]);
            float ndl = nl > 1e-6f ? (nw[0] * Lw[0] + nw[1] * Lw[1] + nw[2] * Lw[2]) / nl : 0.0f;
            /* the original: ((n x L x 1024) + 0x20000) >> 14 with normal bytes of length ~127 */
            int b = (int)floorf(ndl * 127.0f * 1024.0f / 16384.0f + 8.0f);
            if (b < 0) b = 0;
            if (b > 15) b = 15;
            vcol[v][0] = band[b][0]; vcol[v][1] = band[b][1]; vcol[v][2] = band[b][2];
            vcol[v][3] = (uint8_t)alpha;
        }
    } else if (have_grid || !g_cur_world) {
        /* Models with flag 0x8 (the player's own body parts, gibs, spawners): the original's
           other path (0x10014d90 / 0x10014a90), lights per vertex: */
        const float *opp = mpos;
        float l[3] = { g_cam_pos[0] - opp[0], g_cam_pos[1] - opp[1], g_cam_pos[2] - opp[2] };
        float ll = sqrtf(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
        if (ll < 1e-3f) { l[0] = 0; l[1] = 1; l[2] = 0; } else { l[0] /= ll; l[1] /= ll; l[2] /= ll; }
        float lp[3] = { opp[0] + l[0] * 128.0f, opp[1] + l[1] * 128.0f, opp[2] + l[2] * 128.0f };
        int dli[4], ndli = 0;
        float dld[4][3];
        /* as 0x10014a90: four lights in all (the grid light counts as one when there is a
           world), each taken when distance^2 - R^2 < radius^2, R = object +0x68, measured from
           object +0x40 */
        const float *op40 = (const float *)(o + 64);
        float R = *(const float *)(o + 0x68);
        if (!(R == R) || R < 0 || R > 1e5f) R = 0;
        int maxdl = have_grid ? 3 : 4;
        for (int i = 0; i < g_ndl && ndli < maxdl; i++) {
            const DLight *L = &g_dl[i];
            if (L->fl & 0x20) continue;
            float d[3] = { L->p[0] - op40[0], L->p[1] - op40[1], L->p[2] - op40[2] };
            float dd = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (dd * dd - R * R >= L->r * L->r) continue;
            if (dd < 1e-3f) { d[0] = 0; d[1] = 1; d[2] = 0; dd = 1; }
            dld[ndli][0] = d[0] / dd; dld[ndli][1] = d[1] / dd; dld[ndli][2] = d[2] / dd;
            dli[ndli++] = i;
        }
        for (uint32_t v = 0; v < nv; v++) {
            const uint8_t *vp = verts + (size_t)v * 28;
            unsigned n = vp[23];
            if (n >= nn) n = 0;
            float r[3] = { (float)(int8_t)vp[20], (float)(int8_t)vp[21], (float)(int8_t)vp[22] }, m[3], nw[3], wv[3];
            const float *g = G[n].m;
            for (int k = 0; k < 3; k++) m[k] = g[k * 4] * r[0] + g[k * 4 + 1] * r[1] + g[k * 4 + 2] * r[2];
            for (int k = 0; k < 3; k++) {
                nw[k] = W.m[k * 4] * m[0] + W.m[k * 4 + 1] * m[1] + W.m[k * 4 + 2] * m[2];
                wv[k] = W.m[k * 4] * pos[v][0] + W.m[k * 4 + 1] * pos[v][1] + W.m[k * 4 + 2] * pos[v][2] + W.m[k * 4 + 3];
            }
            float nl = sqrtf(nw[0] * nw[0] + nw[1] * nw[1] + nw[2] * nw[2]);
            if (nl > 1e-6f) { nw[0] /= nl; nw[1] /= nl; nw[2] /= nl; }
            float c[3] = { 0, 0, 0 };
            {
                float d[3] = { wv[0] - lp[0], wv[1] - lp[1], wv[2] - lp[2] };
                float att = 1.0f - (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / 262144.0f;
                float nd = nw[0] * l[0] + nw[1] * l[1] + nw[2] * l[2];
                if (att > 0 && nd > 0) for (int k = 0; k < 3; k++) c[k] += grid[k] * att * nd;
            }
            for (int j = 0; j < ndli; j++) {
                /* as the original's light list for these models (0x10014a90): radius 2 x the
                   light's, colour = the light object's colour bytes / 255 */
                const DLight *L = &g_dl[dli[j]];
                float d[3] = { wv[0] - L->p[0], wv[1] - L->p[1], wv[2] - L->p[2] };
                float att = 1.0f - (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / (4.0f * L->r * L->r);
                float nd = nw[0] * dld[j][0] + nw[1] * dld[j][1] + nw[2] * dld[j][2];
                if (att > 0 && nd > 0) for (int k = 0; k < 3; k++) c[k] += (L->c[k] + 1.0f) * 0.5f * att * nd;
            }
            for (int k = 0; k < 3; k++) {
                float x = c[k] < 0 ? 0 : c[k] > 1 ? 1 : c[k];
                vcol[v][k] = (uint8_t)(x * 255.0f + 0.5f);
            }
            vcol[v][3] = (uint8_t)alpha;
        }
    }
    static uint8_t ca[65536 * 3][4];
    float ek = 1.0f / (254.0f * g_env_scale);
    float eu0 = 0.5f + g_env_pan * g_cam_pos[0], ev0 = 0.5f + g_env_pan * g_cam_pos[2];
    if (ofl2 & 0x20) { eu0 += g_env_anim; ev0 += g_env_anim; }
    static float va[65536 * 3][5];
    static float ea[65536 * 3][2];
    /* Back faces: the original never draws them. Its clipped model drawers test each triangle's
       screen winding (d3d.ren 0x10007a90 etc.: "if (0.0 < cross)", reversed in mirrors via
       0x10166554) and the unclipped one turns on CULLMODE CCW (0x10008b40). In the model files
       cross(v1 - v0, v2 - v0) points outwards (checked on the fortune teller scene's models, 19 Dec),
       so a triangle is drawn when that normal faces the camera. Without this, see-through models
       (no depth writes) showed their far side through the near side: the crystal ball's patchwork.
       Tested in the object's own space (camera taken through the inverse of W). In a mirror g_cam_pos is the reflected camera, which makes it right there too. */
    int cull = g_model_cull;
    float camo[3] = { 0, 0, 0 }, wind = 1.0f;
    if (cull) {
        const float *M = W.m;
        float a = M[0], b = M[1], c = M[2], d = M[4], e = M[5], f2 = M[6], g = M[8], h = M[9], i = M[10];
        float det = a * (e * i - f2 * h) - b * (d * i - f2 * g) + c * (d * h - e * g);
        if (fabsf(det) < 1e-12f) cull = 0;
        else {
            float inv[9] = { (e * i - f2 * h) / det, (c * h - b * i) / det, (b * f2 - c * e) / det,
                             (f2 * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f2) / det,
                             (d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det };
            float dc[3] = { g_cam_pos[0] - M[3], g_cam_pos[1] - M[7], g_cam_pos[2] - M[11] };
            for (int k = 0; k < 3; k++) camo[k] = inv[k * 3] * dc[0] + inv[k * 3 + 1] * dc[1] + inv[k * 3 + 2] * dc[2];
            if (det < 0) wind = -wind;
        }
    }
    uint32_t nt = 0;
    for (uint32_t f = 0; f < nf && nt < 65536; f++) {
        const uint16_t *fi = (const uint16_t *)((const uint8_t *)faces + (size_t)f * 10);
        if (fi[0] >= nv || fi[1] >= nv || fi[2] >= nv) continue;
        if (any_hidden && (hidden[verts[(size_t)fi[0] * 28 + 23] % nn] || hidden[verts[(size_t)fi[1] * 28 + 23] % nn] ||
                           hidden[verts[(size_t)fi[2] * 28 + 23] % nn])) continue;
        if (cull) {
            const float *p0 = pos[fi[0]], *p1 = pos[fi[1]], *p2 = pos[fi[2]];
            float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
            float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
            float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
            float vis = cr[0] * (camo[0] - p0[0]) + cr[1] * (camo[1] - p0[1]) + cr[2] * (camo[2] - p0[2]);
            if (vis * wind <= 0) continue;
        }
        const float *uv = fuv + f * 6;
        for (int k = 0; k < 3; k++) {
            float *d = va[nt * 3 + k];
            d[0] = pos[fi[k]][0]; d[1] = pos[fi[k]][1]; d[2] = pos[fi[k]][2];
            d[3] = uv[k * 2]; d[4] = uv[k * 2 + 1];
            if (have_grid) memcpy(ca[nt * 3 + k], vcol[fi[k]], 4);
            if (etex) {
                ea[nt * 3 + k][0] = eu0 + enrm[fi[k]][0] * ek;
                ea[nt * 3 + k][1] = ev0 + enrm[fi[k]][1] * ek;
            }
        }
        nt++;
    }
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, 20, &va[0][0]);
    if (have_grid) { glEnableClientState(GL_COLOR_ARRAY); glColorPointer(4, GL_UNSIGNED_BYTE, 4, &ca[0][0]); }
    if (glClientActiveTex) glClientActiveTex(GL_TEXTURE0_);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    if (etex) {
        /* pass 1: the environment texture */
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, etex->id);
        glTexCoordPointer(2, GL_FLOAT, 8, &ea[0][0]);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(nt * 3));
        /* pass 2: the skin over it by its alpha, unless flags2 0x40 (chrome only) */
        if (!(ofl2 & 0x40)) {
            if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex->id); }
            else glDisable(GL_TEXTURE_2D);
            GLint df = gls.depth_func;
            glDepthFunc(GL_LEQUAL);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glTexCoordPointer(2, GL_FLOAT, 20, &va[0][3]);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(nt * 3));
            glDisable(GL_BLEND);
            glDepthFunc((GLenum)df);
        }
    } else {
        glTexCoordPointer(2, GL_FLOAT, 20, &va[0][3]);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(nt * 3));
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    if (have_grid) { glDisableClientState(GL_COLOR_ARRAY); glColor4f(1, 1, 1, 1); }
    if (alpha < 255) { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
    if (at) glEnable(GL_ALPHA_TEST);
    glPopMatrix();
    glColor4f(1, 1, 1, 1);
    if (ofl & 0x2) { tm_go(TM_SHADOWS); draw_blob_shadow(o); tm_go(TM_MODELS); }
    *tris += nf;
    return 1;
}


/* ------------------------------------------------------------ sprites
 * Sprite object (type 3): +0x140 SpriteData {link[3], SpriteRaw*}, SpriteRaw {name[32],
 * +0x20 SharedTexture*[frames], +0x24 frame count, +0x28 loop length ms}; +0x148 the same
 * texture list; +0x14c time in the loop (ms). Size = texture size x scale (+92).
 * Object flag 0x8 = oriented by the object's rotation instead of facing the camera.
 * Drawn after the level and models: depth-tested, not depth-written, blended by
 * texture alpha x object alpha, added to what's behind (glows, sparkles).
 */
#define MAX_SPRITES 4096
static const uint8_t *g_sprites[MAX_SPRITES];
static unsigned g_nsprites;
int g_sprite_blend = 0;        /* [Display] SpriteBlend: 0 additive, 1 normal transparency */


/* "Line systems" (type 8) in KPC hold textured ribbons (the light streaks round the player
   when picking up the first weapon). Read the same way as the original d3d.ren
   (0x10027c40): segment = object [+0x1f4], next = segment [+0xac], until the segment is the
   object's own +0x148 (the list's sentinel). Segment: +0 flags (bit 0 = draw), +4 four 40-byte
   vertices {pos[3], u, v, 0, r, g, b, a} (0/1 and 2/3 are the edges at each end),
   +0xb4 SpriteRaw* (texture). */
int g_lines_on = 1;            /* line-system line segments (projectile tracers) */
int g_line_scale = 1;          /* [Display] LineScale: 1 = widen with the view height, 0 = one pixel */
static float g_line_px = 1.0f;
/* The whip's rope (SCOURGEBEAM.DTX, the weapon's own line system) is drawn at full brightness by the original wherever
   it is, while its handle takes the level's light. Here the rope takes the same light as the handle (draw_model, "Most
   models": both objects stand at the camera). [Display] WhipLighting=0 = as the original. */
static int lightgrid_sample(const uint8_t *world, const float *p, float rgb[3]);
int g_whip_light = 1;
#define WHIP_LIT 0.75f          /* how much of the light from above falls on a round rope */
static int whip_light(const uint8_t *o, float l[3])
{
    float grid[3], dl[3] = { 0, 0, 0 };
    if (!g_whip_light || !g_cur_world || (*(const uint32_t *)(o + 40) & 0x52) != 0x42) return 0;
    const void *const *hold = *(const void *const *const *)(o + 0x23c);
    if (!hold || !ok_ptr(hold, 4) || !tex_is(*hold, "SCOURGEBEAM.DTX")) return 0;
    const float *at = (const float *)(o + 64);
    if (!lightgrid_sample(g_cur_world, at, grid)) return 0;
    if (g_ndl) dlights_at(at, dl, 40);
    const float *ls = g_cur_desc ? (const float *)(g_cur_desc + 0x50) : NULL, *madd = g_cur_desc ? (const float *)(g_cur_desc + 0x1c) : NULL,
                *dadd = g_cur_desc ? (const float *)(g_cur_desc + 0x28) : NULL;
    for (int k = 0; k < 3; k++) {
        float sc = ls ? ls[k] : 1.0f, a = ((madd ? madd[k] : 0) + dl[k] * 255.0f) * sc, d = (grid[k] + (dadd ? dadd[k] : 0)) * sc;
        a = a < 0 ? 0 : a > 255 ? 255 : a; d = d < 0 ? 0 : d > 255 - a ? 255 - a : d;
        l[k] = (a + d * WHIP_LIT) / 255.0f;
    }
    return 1;
}

static unsigned draw_ribbons(const uint8_t *o)
{
    if (!ok_ptr(o, 0x1f8)) return 0;
    const uint8_t *end = o + 0x148;
    const uint8_t *p = *(const uint8_t *const *)(o + 0x1f4);
    unsigned drawn = 0;
    const void *last_shared = NULL; int first_seg = 1;
    const uint8_t *oc = o + 56;
    float wl[3] = { 1, 1, 1 }; whip_light(o, wl);
    /* As the original (0x10027890): line systems with object flag 0x10 are added to the scene
       (glow streaks); the rest use normal transparency (debris pieces). */
    if (g_sprite_blend || !(*(const uint32_t *)(o + 40) & 0x10)) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    float om[16]; int have_om = 0;
    float prev[2][3]; int have_prev = 0;     /* last ribbon segment's far edge (flag 0x10) */
    for (int guard = 0; p && p != end && guard < 4096; guard++, p = *(const uint8_t *const *)(p + 0xac)) {
        if (!ok_ptr(p, 0xb8)) break;
        if (!(*(const uint32_t *)p & 1)) {
            /* Segment flag bit 0 clear: the original draws a one-pixel line from vertex 0 to vertex 1
               (0x100279b0: DrawPrimitive(LINELIST, 2 vertices)), colour = the vertices' RGB, alpha =
               object alpha x vertex alpha, through the object's transform when flag 0x8 is set. It
               binds no texture for it (the one already bound stays). Projectile tracers are these.
               [Display] LineScale widens them with the view height (one pixel per 480 lines, the
               look of the original at 640 x 480); 0 = always one pixel, as the original. */
            if (!g_lines_on) continue;
            const float *v = (const float *)(p + 4);
            uint32_t lfl = *(const uint32_t *)p;
            if (lfl & 0x8) {
                if (!have_om) {
                    Mat34 R; m34_from(&R, (const float *)(o + 64), (const float *)(o + 76));
                    const float *sc = (const float *)(o + 92);
                    for (int r = 0; r < 3; r++)
                        for (int k = 0; k < 4; k++) om[k * 4 + r] = R.m[r * 4 + k] * (k < 3 ? sc[k] : 1.0f);
                    om[3] = om[7] = om[11] = 0; om[15] = 1;
                    have_om = 1;
                }
                glMatrixMode(GL_MODELVIEW);
                glPushMatrix();
                glMultMatrixf(om);
            }
            glLineWidth(g_line_px);
            glBegin(GL_LINES);
            for (int j = 0; j < 2; j++) {
                const float *q = v + j * 10;
                glColor4f(q[6], q[7], q[8], q[9] * oc[3] / 255.0f);
                glTexCoord2f(q[3], q[4]);
                glVertex3f(q[0], q[1], q[2]);
            }
            glEnd();
            glLineWidth(1.0f);
            if (lfl & 0x8) glPopMatrix();
            drawn++;
            continue;
        }
        /* Texture, as the original (0x10027d7b): object flag 0x2 -> the object's own texture
           (+0x23c, e.g. the sword trail, whose segments carry none); otherwise the segment's
           (+0xb8). Either points at a SharedTexture* list. */
        const uint8_t *holder = (*(const uint32_t *)(o + 40) & 0x2) ? *(const uint8_t *const *)(o + 0x23c)
                                                                   : *(const uint8_t *const *)(p + 0xb8);
        void *shared = (holder && ok_ptr(holder, 4)) ? *(void *const *)holder : NULL;
        if (!shared) {           /* fall back to the segment's sprite (+0xb4 -> frames) */
            const uint8_t *raw = *(const uint8_t *const *)(p + 0xb4);
            if (raw && ok_ptr(raw, 0x2c)) {
                void *const *fr = *(void *const *const *)(raw + 0x20);
                if (fr && ok_ptr(fr, 4)) shared = fr[0];
            }
        }
        if (!first_seg && shared == last_shared) goto have_tex;
        first_seg = 0; last_shared = shared;
        {
            Tex *t = NULL;
            if (shared && ok_ptr(shared, 0x14)) {
                t = *(Tex **)((uint8_t *)shared + 0x10);
                if (!t) { w3d_bind_texture(shared, 0); t = *(Tex **)((uint8_t *)shared + 0x10); }
            }
            if (t) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id); }
            else glDisable(GL_TEXTURE_2D);
        }
    have_tex:;
        const float *v = (const float *)(p + 4);
        uint32_t sfl = *(const uint32_t *)p;
        /* segment flag 0x8: vertices are relative to the object (position, rotation, scale);
           0x4: a single triangle (vertices 0, 1, 3) - the breakable boxes' debris pieces */
        if (sfl & 0x8) {
            if (!have_om) {
                Mat34 R; m34_from(&R, (const float *)(o + 64), (const float *)(o + 76));
                const float *sc = (const float *)(o + 92);
                for (int r = 0; r < 3; r++)
                    for (int k = 0; k < 4; k++) om[k * 4 + r] = R.m[r * 4 + k] * (k < 3 ? sc[k] : 1.0f);
                om[3] = om[7] = om[11] = 0; om[15] = 1;
                have_om = 1;
            }
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            glMultMatrixf(om);
        }
        /* Vertex positions, as the original (DrawLineSystemObject 0x100279b0):
           flag 0x2 = camera-facing: each end edge (0-1, 2-3) is replaced by its midpoint +- its
           half width along normalize(cross(far mid - near mid, camera - near mid)), so the strip
           always faces the camera (whip rope, projectile trails; drawn as given they are flat
           strips that vanish edge-on). Flag 0x10 = joined: the near edge is the previous
           segment's (rebuilt) far edge. Colours and UVs stay the segment's own. */
        float P[4][3];
        for (int j = 0; j < 4; j++) for (int k = 0; k < 3; k++) P[j][k] = v[j * 10 + k];
        if (sfl & 0x2) {
            float m0[3], m1[3], h0[3], h1[3], d[3], tc[3], n[3];
            for (int k = 0; k < 3; k++) {
                h0[k] = (P[1][k] - P[0][k]) * 0.5f; m0[k] = P[0][k] + h0[k];
                h1[k] = (P[3][k] - P[2][k]) * 0.5f; m1[k] = P[2][k] + h1[k];
                d[k] = m1[k] - m0[k]; tc[k] = g_cam_pos[k] - m0[k];
            }
            float w0 = sqrtf(h0[0] * h0[0] + h0[1] * h0[1] + h0[2] * h0[2]);
            float w1 = sqrtf(h1[0] * h1[0] + h1[1] * h1[1] + h1[2] * h1[2]);
            n[0] = d[1] * tc[2] - d[2] * tc[1];
            n[1] = d[2] * tc[0] - d[0] * tc[2];
            n[2] = d[0] * tc[1] - d[1] * tc[0];
            float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (nl != 0.0f) for (int k = 0; k < 3; k++) n[k] /= nl;
            for (int k = 0; k < 3; k++) {
                P[0][k] = m0[k] + n[k] * w0; P[1][k] = m0[k] - n[k] * w0;
                P[2][k] = m1[k] + n[k] * w1; P[3][k] = m1[k] - n[k] * w1;
            }
        }
        if ((sfl & 0x10) && have_prev)
            for (int k = 0; k < 3; k++) { P[0][k] = prev[0][k]; P[1][k] = prev[1][k]; }
        for (int k = 0; k < 3; k++) { prev[0][k] = P[2][k]; prev[1][k] = P[3][k]; }
        have_prev = 1;
        static const int order[4] = { 0, 1, 3, 2 };
        int nvx = (sfl & 0x4) ? 3 : 4;
        glBegin(nvx == 3 ? GL_TRIANGLES : GL_QUADS);
        for (int j = 0; j < nvx; j++) {
            const float *q = v + order[j] * 10;
            glColor4f(q[6] * oc[0] / 255.0f * wl[0], q[7] * oc[1] / 255.0f * wl[1], q[8] * oc[2] / 255.0f * wl[2], q[9] * oc[3] / 255.0f);
            glTexCoord2f(q[3], q[4]);
            glVertex3fv(P[order[j]]);
        }
        glEnd();
        if (sfl & 0x8) glPopMatrix();
        drawn++;
    }
    glEnable(GL_TEXTURE_2D);
    return drawn ? 1 : 0;
}


/* ------------------------------------------------------------ canvases
 * Object type 10: the game draws it itself through a callback (blood splats and spray).
 * Object +0x164 = draw function (in cshell.dll), +0x168 = its data; sprite-like texture list
 * at +0x144 / +0x148. The renderer calls fn(&interface, object, data) (cdecl), and the game
 * calls back into the interface (thiscall), as with the original d3d.ren (0x10026760):
 *  0 DrawPoly(verts, count, flags)   world-space fan, 32-byte vertices
 *  1 DrawPoly(verts, count, flags)   camera-space fan
 *  2 SetState(state, value)  3 GetState(state, &value)
 *      states: 0 blending, 1 depth test, 2 depth write, 3 source / 4 destination blend
 *      (D3DBLEND: 1 zero, 2 one, 3 src colour, 4 1-src colour, 5 src alpha, 6 1-src alpha)
 *  4 Get(&ptr)  5 GetViewport(&info)  6 SetTexture(x: -1 none, 0 the object's own, else sprite)
 *  7 SetTexture(0)  8 SetTexture(-1)
 * Vertex: x, y, z, w, colour (ARGB), specular, u, v.
 */
typedef struct CanvasIface { void **vtbl; uint32_t state[5]; uint8_t ctx[0x80]; } CanvasIface;
static CanvasIface g_ci;
static const uint8_t *g_canvas_obj;
volatile const char *g_ci_step = "none";   /* last canvas step, for the crash log */
static int g_ci_tw = 1, g_ci_th = 1;

static GLenum d3dblend(uint32_t v)
{
    switch (v) {
    case 1: return GL_ZERO;
    case 3: return GL_SRC_COLOR;
    case 4: return GL_ONE_MINUS_SRC_COLOR;
    case 5: return GL_SRC_ALPHA;
    case 6: return GL_ONE_MINUS_SRC_ALPHA;
    case 7: return GL_DST_ALPHA;
    case 8: return GL_ONE_MINUS_DST_ALPHA;
    case 9: return GL_DST_COLOR;
    case 10: return GL_ONE_MINUS_DST_COLOR;
    default: return GL_ONE;
    }
}
static GLuint g_ci_plain, g_ci_keyed, g_ci_bound;   /* current canvas texture: as is / black-keyed */
/* The GL context is going away (renderer restart): forget texture names made in it. The
   renderer now stays loaded across restarts, so these would otherwise be stale. */
void w3d_gl_lost(void) { g_falloff_tex = 0; g_ci_plain = g_ci_keyed = g_ci_bound = 0; }
static void ci_apply(void)
{
    /* Added glow (dest factor ONE) uses the texture as is, so black adds nothing and bright
       parts stay at full strength; normal transparency uses the black-keyed copy for textures
       without an alpha channel (blood). */
    if (g_ci_plain) {
        GLuint want = (g_ci.state[0] && g_ci.state[4] == 2) ? g_ci_plain : g_ci_keyed;
        if (want != g_ci_bound) { glBindTexture(GL_TEXTURE_2D, want); g_ci_bound = want; }
    }
    /* With blending off, the original still drops transparent texels (alpha testing is on
       for its whole scene), which is what cuts blood cards down to the splat itself. */
    /* The blood code leaves blending off, but its splats have soft edges in the original;
       blend by alpha either way and drop only nearly clear texels. */
    glEnable(GL_BLEND);
    glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.02f);
    if (g_ci.state[1]) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthMask(g_ci.state[2] ? GL_TRUE : GL_FALSE);
    if (g_ci.state[0]) glBlendFunc(d3dblend(g_ci.state[3]), d3dblend(g_ci.state[4]));
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
static void ci_poly(const uint8_t *v, int n, int camspace)
{
    if (!v || n < 3 || n > 4096 || !ok_ptr(v, (size_t)n * 32)) return;
    ci_apply();
    if (camspace) { glPushMatrix(); glLoadIdentity(); glScalef(1, 1, -1); }
    glBegin(GL_TRIANGLE_FAN);
    for (int i = 0; i < n; i++) {
        const float *f = (const float *)(v + i * 32);
        uint32_t c = *(const uint32_t *)(v + i * 32 + 16);
        glColor4ub((uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c, (uint8_t)(c >> 24));
        glTexCoord2f(f[6], f[7]);
        glVertex3f(f[0], f[1], f[2]);
    }
    glEnd();
    if (camspace) glPopMatrix();
}
static int __attribute__((thiscall)) ci_draw0(CanvasIface *s, const uint8_t *v, int n, int fl) { (void)s; (void)fl; g_ci_step = "DrawPoly"; ci_poly(v, n, 0); return 0; }
static int __attribute__((thiscall)) ci_draw1(CanvasIface *s, const uint8_t *v, int n, int fl) { (void)s; (void)fl; g_ci_step = "DrawPolyCam"; ci_poly(v, n, 1); return 0; }
static int __attribute__((thiscall)) ci_set(CanvasIface *s, uint32_t st, uint32_t val) { g_ci_step = "SetState"; if (st >= 5) return 1; s->state[st] = val; return 0; }
static int __attribute__((thiscall)) ci_get(CanvasIface *s, uint32_t st, uint32_t *out) { g_ci_step = "GetState"; if (st >= 5 || !out) return 1; *out = s->state[st]; return 0; }
static int __attribute__((thiscall)) ci_ctx(CanvasIface *s, void **out) { g_ci_step = "GetContext"; if (out) *out = s->ctx; return 0; }
static int __attribute__((thiscall)) ci_viewport(CanvasIface *s, uint8_t *out)
{
    (void)s;
    /* The original fills, per texture stage (16 bytes each): bound texture width, height
       (as floats) and two texture-coordinate scales; +0x20 the current stage, +0x24 another
       stage index. */
    g_ci_step = "GetTextureInfo";
    if (!out) return 1;
    memset(out, 0, 0x28);
    ((float *)out)[0] = (float)g_ci_tw; ((float *)out)[1] = (float)g_ci_th;
    /* the game maps texel positions to 0..1 with these: (width - c) * scaleU (cshell 0x2006f6f0) */
    ((float *)out)[2] = 1.0f / (float)(g_ci_tw > 0 ? g_ci_tw : 1);
    ((float *)out)[3] = 1.0f / (float)(g_ci_th > 0 ? g_ci_th : 1);
    *(uint32_t *)(out + 0x20) = 0; *(uint32_t *)(out + 0x24) = 0;
    return 0;
}
static void ci_bind_shared(void *shared)
{
    Tex *t = NULL;
    if (shared && ok_ptr(shared, 0x14)) {
        t = *(Tex **)((uint8_t *)shared + 0x10);
        if (!t) { w3d_bind_texture(shared, 0); t = *(Tex **)((uint8_t *)shared + 0x10); }
    }
    if (t) {
        g_ci_plain = t->id; g_ci_keyed = tex_keyed(shared, t); g_ci_bound = 0;
        glEnable(GL_TEXTURE_2D); g_ci_tw = t->w; g_ci_th = t->h;
    } else { g_ci_plain = g_ci_keyed = 0; glDisable(GL_TEXTURE_2D); }
}
static int __attribute__((thiscall)) ci_settex(CanvasIface *s, intptr_t x)
{
    (void)s;
    g_ci_step = "SetTexture";
    void *shared = NULL;
    if (x == -1) { glDisable(GL_TEXTURE_2D); return 0; }
    if (x == 0) {
        const uint8_t *o = g_canvas_obj;
        if (o && ok_ptr(o, 0x150) && *(void *const *)(o + 0x144)) {
            void *const *fr = *(void *const *const *)(o + 0x148);
            if (fr && ok_ptr(fr, 4)) shared = fr[0];
        }
    } else if (ok_ptr((void *)x, 12) && *(void *const *)((const uint8_t *)x + 4)) {
        void *const *fr = *(void *const *const *)((const uint8_t *)x + 8);
        if (fr && ok_ptr(fr, 4)) shared = fr[0];
    }
    ci_bind_shared(shared);
    return 0;
}
static int __attribute__((thiscall)) ci_tex0(CanvasIface *s) { return ci_settex(s, 0); }
static int __attribute__((thiscall)) ci_texnone(CanvasIface *s) { return ci_settex(s, -1); }
static void *g_ci_vtbl[9] = { (void *)ci_draw0, (void *)ci_draw1, (void *)ci_set, (void *)ci_get, (void *)ci_ctx,
                              (void *)ci_viewport, (void *)ci_settex, (void *)ci_tex0, (void *)ci_texnone };
int g_canvas_on = 1;           /* [Display] Canvases */

static unsigned draw_canvas(const uint8_t *o)
{
    if (!g_canvas_on || !ok_ptr(o, 0x170)) return 0;
    typedef void (__cdecl *CanvasFn)(void *iface, const void *obj, void *data);
    CanvasFn fn = *(CanvasFn const *)(o + 0x164);
    if (!fn) return 0;
    g_ci.vtbl = g_ci_vtbl;
    {   /* view parameters block, laid out like the original's (iface + 0x30) */
        uint8_t *c = g_ci.ctx;
        memset(c, 0, sizeof g_ci.ctx);
        for (int i = 0; i < 7; i++) ((float **)c)[i] = g_lt_mat[i];
        memcpy(c + 0x1c, g_lt_vec, sizeof g_lt_vec);
    }
    /* Starting state, as the original (d3d.ren 0x100267f0 / 0x10026980): canvases are listed
       by byte +0x134 bit 0x10. Without it (blood, fire, frost) the list starts with blending ON,
       depth test on, depth writes off, src alpha / inverse src alpha (0x10025b50); the game then
       only changes the blend factors (dest ONE = added glow for fire and frost). With it: blending
       off, depth writes on (0x10025a80). */
    if (o[0x134] & 0x10) { g_ci.state[0] = 0; g_ci.state[2] = 1; }
    else { g_ci.state[0] = 1; g_ci.state[2] = 0; }
    g_ci.state[1] = 1; g_ci.state[3] = 5; g_ci.state[4] = 6;
    /* object flag 0x80: no fog while it draws (0x10026781) */
    GLboolean fog = glIsEnabled(GL_FOG);
    if ((*(const uint32_t *)(o + 40) & 0x80) && fog) glDisable(GL_FOG);
    g_canvas_obj = o;
    g_ci_plain = g_ci_keyed = g_ci_bound = 0;
    g_ci_step = "calling game";
    fn(&g_ci, o, *(void *const *)(o + 0x168));
    g_ci_step = "back from game";
    g_canvas_obj = NULL;
    if (fog) glEnable(GL_FOG);
    glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glColor4f(1, 1, 1, 1);
    return 1;
}


/* ---- splat / decal tracking (diagnostic): splats are sprites with flags 0xd (cshell 0x200662e2).
   Logs each new one in detail, how long each lasts, and asks for one automatic snapshot. */
int g_w3d_snap_request;               /* 1 = please write a snapshot (ren_main) */
typedef struct { const uint8_t *o; float pos[3]; unsigned first, last; } DecalTrack;
static DecalTrack g_dtrack[64]; static int g_ndtrack; static unsigned g_dframe, g_dlogs, g_dgone;
static void decal_seen(const uint8_t *o, const Tex *t, uint32_t nf, uint32_t len)
{
    const float *p = (const float *)(o + 64);
    for (int i = 0; i < g_ndtrack; i++)
        if (g_dtrack[i].o == o && g_dtrack[i].pos[0] == p[0] && g_dtrack[i].pos[1] == p[1] && g_dtrack[i].pos[2] == p[2]) {
            g_dtrack[i].last = g_dframe; return;
        }
    if (g_ndtrack < 64) {
        DecalTrack *d = &g_dtrack[g_ndtrack++];
        d->o = o; memcpy(d->pos, p, sizeof d->pos); d->first = d->last = g_dframe;
    }
    if (g_dlogs < 40) {
        g_dlogs++;
        const float *q = (const float *)(o + 76), *sc = (const float *)(o + 92);
        g_log("decal new %p: flags %x at (%.1f %.1f %.1f) rot (%.3f %.3f %.3f %.3f) scale %.2f colour %u %u %u %u; "
              "texture %dx%d alpha %d, frames %u, loop %u ms, time %u, control %x",
              (const void *)o, *(const uint32_t *)(o + 40), p[0], p[1], p[2], q[0], q[1], q[2], q[3], sc[0],
              o[56], o[57], o[58], o[59], t ? t->w : 0, t ? t->h : 0, t ? t->alpha : -1, nf, len,
              *(const uint32_t *)(o + 0x14c), *(const uint32_t *)(o + 0x150));
    }
}
static void decal_frame_end(void)
{
    for (int i = 0; i < g_ndtrack; ) {
        if (g_dtrack[i].last != g_dframe) {
            if (g_dgone < 40) {
                g_dgone++;
                g_log("decal gone %p: lasted %u frames", (const void *)g_dtrack[i].o, g_dtrack[i].last - g_dtrack[i].first + 1);
            }
            g_dtrack[i] = g_dtrack[--g_ndtrack];
        } else i++;
    }
    g_dframe++;
}


/* ---- level light grid (world +0x30), as the original's sprite lighting reads it (d3d.ren
   0x10010af0): +0x00 cells (4 bytes: B, G, R, -), +0x08 row stride, +0x20 layer stride (in cells),
   +0x14/+0x18/+0x1c largest index per axis, +0x30.. 1/cell size, +0x3c.. origin. Trilinear. */
static int lightgrid_sample(const uint8_t *world, const float *p, float rgb[3])
{
    if (!world || !ok_ptr(world + 0x30, 0x48)) return 0;
    const uint8_t *g = world + 0x30;
    const uint8_t *cells = *(const uint8_t *const *)g;
    uint32_t sy = *(const uint32_t *)(g + 0x08), sz = *(const uint32_t *)(g + 0x20);
    const uint32_t *mx = (const uint32_t *)(g + 0x14);
    const float *inv = (const float *)(g + 0x30), *org = (const float *)(g + 0x3c);
    if (!cells || !sy || !sz || mx[0] > 4096 || mx[1] > 4096 || mx[2] > 4096) return 0;
    size_t total = (size_t)(mx[2] + 1) * sz;
    if (!ok_ptr(cells, total * 4)) return 0;
    int i0[3]; float fr[3];
    for (int k = 0; k < 3; k++) {
        float f = (p[k] - org[k]) * inv[k];
        float fl = floorf(f);
        int i = (int)fl;
        fr[k] = f - fl;
        if (i < 0) { i = 0; fr[k] = 0; }
        if (i >= (int)mx[k]) { i = (int)mx[k]; fr[k] = 0; }
        i0[k] = i;
    }
    float acc[3] = { 0, 0, 0 };
    for (int c = 0; c < 8; c++) {
        int dx = c & 1, dy = (c >> 1) & 1, dz = (c >> 2) & 1;
        int x = i0[0] + dx, y = i0[1] + dy, z = i0[2] + dz;
        if (x > (int)mx[0]) x = (int)mx[0];
        if (y > (int)mx[1]) y = (int)mx[1];
        if (z > (int)mx[2]) z = (int)mx[2];
        float w = (dx ? fr[0] : 1 - fr[0]) * (dy ? fr[1] : 1 - fr[1]) * (dz ? fr[2] : 1 - fr[2]);
        const uint8_t *cell = cells + ((size_t)x + (size_t)sy * y + (size_t)sz * z) * 4;
        acc[0] += w * cell[2]; acc[1] += w * cell[1]; acc[2] += w * cell[0];
    }
    rgb[0] = acc[0]; rgb[1] = acc[1]; rgb[2] = acc[2];
    return 1;
}
int g_sprite_light = 1;                /* [Display] SpriteLighting */
int g_flares_on = 1;          /* [Display] LensFlares */
static int g_in_mirror;        /* drawing a mirror's reflected view */
static int g_wm_phase;         /* draw_world_models: 0 all, 1 world models, 2 solid models, 5 see-through world models' solid part, 3 the rest, 4 their soft part */
static int g_sky_window;       /* drawing the sky inside a portal surface */
static const uint8_t *g_cur_desc; static float g_cur_aspect;
static unsigned draw_sky(const uint8_t *desc, const uint8_t *world, float aspect);
/* ------------------------------------------------------------ decals (polygon sprites)
   The original (d3d.ren, 19 Dec reading): a flat sprite whose object +0x154 names a level polygon
   (low 16 bits = node index in its BSP, high 16 = world model index or 0xffff for the main level;
   the game sets it for splats through client interface slot 0x36c) is clipped to that polygon
   before drawing (ClipSpriteToPoly 0x100301d0: edge planes from each polygon edge x the polygon's
   normal; nothing if the camera is behind the polygon, camera . N - d <= 0.01). If the object also
   has flag 0x4, the clipped polygon is copied into a pool record and hung on the polygon
   (DrawSprite_Oriented 0x1002f350 -> 0x10015ff0 / 0x10016130). The pool has cv_SurfSprites records
   (default 1024, at most 1024; the oldest is recycled when full). Every frame the records on visible
   polygons are drawn in the translucent section before the see-through models (Pass_PolygonDecals
   0x1002ba70, row 7 of render-state-map.md): one fan each, lit colour and alpha as stored at
   creation, with the sprite's texture. The engine deletes splat objects after one frame; the
   records are what keeps them on the walls. Ringmaster keeps its own pool (it does not write into
   the engine's polygons) and draws every record each frame against the depth buffer. */
#define DECAL_MAXV 16
typedef struct { float x, y, z, u, v; } DecalV;
typedef struct {
    void *shared;                   /* SharedTexture of the sprite frame */
    uint8_t rgba[4];
    int nv;
    DecalV v[DECAL_MAXV];
} Decal;
static Decal g_decals[1024];
static int g_ndecal, g_decal_next;              /* records in use; next slot (oldest when full) */
int g_decal_max = 1024;                         /* [Display] Decals (the original's SurfSprites) */
int g_key_flat = 1;                             /* [Display] KeyFlatSprites */
static const uint8_t *g_decal_world;            /* level the records belong to */

static void decals_reset(void) { g_ndecal = 0; g_decal_next = 0; }
/* The engine starts a level afresh (render table +0xe8, client.exe 0x1ca2ec0): the original empties its pool
   (0x1001a6b0 -> 0x10016170). Loading a save in the level being played keeps the level where it is in memory,
   so a new address alone doesn't tell. The next frame then also looks at the chrome again. */
void w3d_level_reset(void) { decals_reset(); g_decal_world = NULL; }

/* [Display] ChromeFallback: four levels (R1M1b among them) name `Textures\Chrome.dtx` as their
   environment map, which doesn't exist, so the engine's EnvMap command (client.exe 0x1cbd4c0)
   stores no texture at RenderStruct +0x100 and chrome weapons render without chrome - in the
   original game too. With this on, once a level has been drawn for 30 frames (cshell has run its
   own EnvMap from the level's properties at load) and +0x100 is still empty, Ringmaster runs
   `EnvMap Textures\metal2.dtx` once through the engine (RunConsoleString, RenderStruct +0x1c):
   the texture cshell itself uses when a level names none. Levels with working chrome are left
   alone. An original-bug fix, not original behaviour. */
int g_chrome_fallback = 1;
static int g_env_frames;
static void chrome_fallback(void)
{
    if (!g_chrome_fallback || !g_rs || g_env_frames > 30) return;
    if (++g_env_frames <= 30) return;
    if (*(void *const *)(g_rs + 0x100)) return;
    typedef void (__cdecl *PFN_Run)(const char *);
    PFN_Run run = *(PFN_Run *)(g_rs + 0x1c);
    if (!run) return;
    char cmd[] = "EnvMap Textures\\metal2.dtx";
    run(cmd);
    g_log("chrome fallback: this level has no environment map; ran \"%s\" -> %s", cmd,
          *(void *const *)(g_rs + 0x100) ? "texture set" : "still none");
}

/* the polygon a sprite's +0x154 names, as 0x100301d0 / 0x1002f350 find it */
static const uint8_t *decal_polygon(uint32_t id)
{
    const uint8_t *w = g_cur_world;
    if (!w || !ok_ptr(w, 0xac)) return NULL;
    const uint8_t *bsp;
    uint32_t hi = id >> 16, lo = id & 0xffff;
    if (hi == 0xffff) bsp = *(const uint8_t *const *)(w + 8);
    else {
        uint32_t n = *(const uint32_t *)(w + 0xa8);
        const uint8_t *const *list = *(const uint8_t *const *const *)(w + 0xa4);
        if (hi >= n || !list || !ok_ptr(list, (hi + 1) * 4)) return NULL;
        const uint8_t *const *pp = (const uint8_t *const *)list[hi];
        if (!pp || !ok_ptr(pp, 4)) return NULL;
        bsp = *pp;
    }
    if (!bsp || !ok_ptr(bsp, 0x18)) return NULL;
    const uint8_t *nodes = *(const uint8_t *const *)(bsp + 0x10);
    if (lo >= *(const uint32_t *)(bsp + 0x14) || !nodes || !ok_ptr(nodes + (size_t)lo * 0x34, 8)) return NULL;
    const uint8_t *poly = *(const uint8_t *const *)(nodes + (size_t)lo * 0x34 + 4);
    return poly && ok_ptr(poly, 0x4c) ? poly : NULL;
}

/* Clip `in` (n vertices) to the polygon; returns the vertex count (0 = nothing left or facing away). */
static int decal_clip(const uint8_t *poly, const DecalV *in, int n, DecalV *out)
{
    const uint8_t *surf = *(const uint8_t *const *)(poly + 0x14);
    if (!surf || !ok_ptr(surf, 0x4c)) return 0;
    const float *pl = *(const float *const *)(surf + 0x48);
    if (!pl || !ok_ptr(pl, 16)) return 0;
    if (g_cam_pos[0] * pl[0] + g_cam_pos[1] * pl[1] + g_cam_pos[2] * pl[2] - pl[3] <= 0.01f) return 0;
    unsigned pv = *(const uint16_t *)(poly + 0x44);
    if (pv < 3 || pv > 64 || !ok_ptr(poly + 0x48, pv * 24)) return 0;
    DecalV a[DECAL_MAXV * 2], b[DECAL_MAXV * 2];
    int na = n < DECAL_MAXV ? n : DECAL_MAXV;
    memcpy(a, in, sizeof(DecalV) * na);
    for (unsigned e = 0; e < pv && na; e++) {
        const float *p0 = *(const float *const *)(poly + 0x48 + ((e + pv - 1) % pv) * 24);
        const float *p1 = *(const float *const *)(poly + 0x48 + e * 24);
        if (!p0 || !p1 || !ok_ptr(p0, 12) || !ok_ptr(p1, 12)) return 0;
        /* edge plane: (p1 - p0) x N, as 0x100301d0; keep the side where n . p - d > 0 */
        float ed[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
        float en[3] = { ed[2] * pl[1] - ed[1] * pl[2], ed[0] * pl[2] - ed[2] * pl[0], ed[1] * pl[0] - ed[0] * pl[1] };
        float l = sqrtf(en[0] * en[0] + en[1] * en[1] + en[2] * en[2]);
        if (l < 1e-6f) continue;
        en[0] /= l; en[1] /= l; en[2] /= l;
        float ed_ = en[0] * p1[0] + en[1] * p1[1] + en[2] * p1[2];
        int nb = 0;
        for (int i = 0; i < na; i++) {
            const DecalV *A = &a[(i + na - 1) % na], *B = &a[i];
            float da = en[0] * A->x + en[1] * A->y + en[2] * A->z - ed_;
            float db = en[0] * B->x + en[1] * B->y + en[2] * B->z - ed_;
            if ((da > 0) != (db > 0) && nb < DECAL_MAXV * 2) {
                float t = da / (da - db);
                DecalV *C = &b[nb++];
                C->x = A->x + (B->x - A->x) * t; C->y = A->y + (B->y - A->y) * t; C->z = A->z + (B->z - A->z) * t;
                C->u = A->u + (B->u - A->u) * t; C->v = A->v + (B->v - A->v) * t;
            }
            if (db > 0 && nb < DECAL_MAXV * 2) b[nb++] = *B;
        }
        if (nb > DECAL_MAXV) nb = DECAL_MAXV;
        memcpy(a, b, sizeof(DecalV) * nb);
        na = nb;
    }
    if (na < 3) return 0;
    memcpy(out, a, sizeof(DecalV) * na);
    return na;
}

static void decal_keep(void *shared, const uint8_t *rgba, const DecalV *v, int nv)
{
    int cap = g_decal_max < 0 ? 0 : g_decal_max > 1024 ? 1024 : g_decal_max;
    if (!cap || nv < 3) return;
    if (g_decal_next >= cap) g_decal_next = 0;
    Decal *d = &g_decals[g_decal_next++];
    if (g_ndecal < cap) g_ndecal++;
    d->shared = shared; memcpy(d->rgba, rgba, 4); d->nv = nv;
    memcpy(d->v, v, sizeof(DecalV) * nv);
    static int logged;
    if (logged < 8) { logged++; g_log("decal kept: %d vertices, %d in the pool", nv, g_ndecal); }
}

/* Pass_PolygonDecals: blended, no depth writes, pulled slightly towards the camera */
static unsigned draw_decals(void)
{
    if (!g_ndecal) return 0;
    /* everything goes back as it was: with the alpha test left off, see-through world models lost their two parts
       (draw_see_through) as soon as there was one splat, and came out on top of the glass in front of them */
    GLboolean at = glIsEnabled(GL_ALPHA_TEST), bl = glIsEnabled(GL_BLEND), cf = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
    glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -4.0f);
    unsigned n = 0;
    for (int i = 0; i < g_ndecal; i++) {
        Decal *d = &g_decals[i];
        if (!d->shared || !ok_ptr(d->shared, 0x14)) continue;
        Tex *t = *(Tex **)((uint8_t *)d->shared + 0x10);
        if (!t) { w3d_bind_texture(d->shared, 0); t = *(Tex **)((uint8_t *)d->shared + 0x10); }
        if (!t || !t->id) continue;
        glBindTexture(GL_TEXTURE_2D, (g_key_flat && !t->alpha) ? tex_keyed(d->shared, t) : t->id);
        glColor4ub(d->rgba[0], d->rgba[1], d->rgba[2], d->rgba[3]);
        glBegin(GL_TRIANGLE_FAN);
        for (int k = 0; k < d->nv; k++) { glTexCoord2f(d->v[k].u, d->v[k].v); glVertex3f(d->v[k].x, d->v[k].y, d->v[k].z); }
        glEnd();
        n++;
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    if (at) glEnable(GL_ALPHA_TEST);
    if (!bl) glDisable(GL_BLEND);
    if (cf) glEnable(GL_CULL_FACE);
    return n;
}

static int g_in_list;           /* drawing an object-list scene: its sprites leave no marks on the level */
static unsigned g_spr_first;   /* draw_sprites draws g_sprites[g_spr_first..] */
static unsigned draw_sprites(void)
{
    if (g_nsprites <= g_spr_first) { g_nsprites = g_spr_first; return 0; }
    float mv[16];
    memcpy(mv, gls_modelview(), 16 * sizeof(float));
    /* the view's right and up axes in world space (rows of the rotation part) */
    float cr[3] = { mv[0], mv[4], mv[8] }, cu[3] = { mv[1], mv[5], mv[9] };
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    if (g_sprite_blend) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_TEXTURE_2D);
    /* camera position and forward axis in world space */
    float cpos[3], cfw[3] = { -mv[2], -mv[6], -mv[10] };
    for (int k = 0; k < 3; k++) cpos[k] = -(mv[k * 4 + 0] * mv[12] + mv[k * 4 + 1] * mv[13] + mv[k * 4 + 2] * mv[14]);
    unsigned n = 0;
    /* The original (d3d.ren 0x1002fb90) sorts sprites by flags: 0x10 = added to the scene (glow),
       otherwise normal transparency; 0x80 = drawn without the depth test, after the rest.
       Pass 0 draws the depth-tested ones, pass 1 the 0x80 ones (lens flares). */
    for (int pass = 0; pass < 2; pass++) {
    if (pass == 1) glDisable(GL_DEPTH_TEST);
    for (unsigned i = g_spr_first; i < g_nsprites; i++) {
        const uint8_t *o = g_sprites[i];
        uint32_t ofl = *(const uint32_t *)(o + 40);
        if (((o[118] == 3 && (ofl & 0x80)) ? 1 : 0) != pass) continue;
        if (o[118] == 8) {          /* line systems: no fog (0x10027890) */
            GLboolean fog = glIsEnabled(GL_FOG); if (fog) glDisable(GL_FOG);
            n += draw_ribbons(o);
            if (fog) glEnable(GL_FOG);
            continue;
        }
        if (o[118] == 10) {
            n += draw_canvas(o);
            /* restore the sprite pass's state */
            glEnable(GL_BLEND);
            if (g_sprite_blend) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); else glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glEnable(GL_TEXTURE_2D);
            continue;
        }
        if (!ok_ptr(o, 0x160)) continue;
        const uint8_t *sd = *(const uint8_t *const *)(o + 0x140);
        const uint8_t *raw = sd && ok_ptr(sd, 16) ? *(const uint8_t *const *)(sd + 12) : NULL;
        if (!raw || !ok_ptr(raw, 0x2c)) continue;
        void *const *frames = *(void *const *const *)(raw + 0x20);
        uint32_t nf = *(const uint32_t *)(raw + 0x24), len = *(const uint32_t *)(raw + 0x28);
        if (!frames || !nf || nf > 4096 || !ok_ptr(frames, nf * 4)) continue;
        uint32_t f = 0;
        if (nf > 1 && len) f = (uint32_t)((uint64_t)(*(const uint32_t *)(o + 0x14c) % len) * nf / len);
        void *shared = frames[f < nf ? f : 0];
        if (!shared || !ok_ptr(shared, 0x14)) continue;
        Tex *t = *(Tex **)((uint8_t *)shared + 0x10);
        if (!t) { w3d_bind_texture(shared, 0); t = *(Tex **)((uint8_t *)shared + 0x10); }
        if (!t) continue;
        const float *p = (const float *)(o + 64), *sc = (const float *)(o + 92);
        float hw = t->w * sc[0] * 0.5f, hh = t->h * sc[1] * 0.5f;
        float r[3], u[3];
        const uint8_t *c = o + 56;
        unsigned alpha = c[3];
        if ((ofl & 0xc) == 0xc && !g_in_mirror && !g_in_list) decal_seen(o, t, (uint32_t)nf, len);   /* splat (flags 0xd) */
        if (ofl & 0x8) {
            /* flat sprites lie on walls and floors (splats): pull them slightly towards the camera */
            glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -4.0f);
            Mat34 R; static const float z[3] = { 0, 0, 0 };
            m34_from(&R, z, (const float *)(o + 76));
            for (int k = 0; k < 3; k++) { r[k] = R.m[k * 4 + 0]; u[k] = R.m[k * 4 + 1]; }
        } else if ((ofl & 0x22) == 0x22 && g_flares_on) {
            /* Lens flare (flags 0x2 + 0x20; the original's 0x1002e110): the same size on screen
               at any distance (scaled by depth / 256), fading in with depth (x depth / 768, at
               most 0.75), and turned in the view plane by depth x 2pi/1024 plus pi x how far
               the flare sits to the side of the view. */
            float d[3] = { p[0] - cpos[0], p[1] - cpos[1], p[2] - cpos[2] };
            float zc = d[0] * cfw[0] + d[1] * cfw[1] + d[2] * cfw[2];
            if (zc <= 0.01f) continue;
            float k = zc / 256.0f; hw *= k; hh *= k;
            float fa = zc * (1.0f / 768.0f); if (fa > 0.75f) fa = 0.75f;
            alpha = (unsigned)(alpha * fa + 0.5f);
            float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            float side = dl > 0 ? (d[0] * cr[0] + d[1] * cr[1] + d[2] * cr[2]) / dl : 0;
            float ang = zc * 0.0061359233f + side * 3.14159265f;
            float ca = cosf(ang), sa = sinf(ang);
            for (int q = 0; q < 3; q++) { r[q] = cr[q] * ca + cu[q] * sa; u[q] = cu[q] * ca - cr[q] * sa; }
        } else {
            memcpy(r, cr, sizeof r); memcpy(u, cu, sizeof u);
        }
        if (!(ofl & 0x8) && cull_now() && ball_out(p, sqrtf(hw * hw + hh * hh))) continue;        /* flat ones may still have to be kept as decals */
        if (g_sprite_blend || !(ofl & 0x10)) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        /* no mask: flat ones, and blood in the air (flags 0x3; SPLAT2.DTX, half of the spray of the Celestial's last boss) */
        GLuint sprite_tex = (g_key_flat && !t->alpha && ((ofl & 0x8) || (t->splat && !(ofl & 0x10)))) ? tex_keyed(shared, t) : t->id;
        glBindTexture(GL_TEXTURE_2D, sprite_tex);
        {   /* As the original: unless flagged 0x200, a sprite's colour is its own colour times
               the scene's light scale (SceneDesc +0x50) plus the level's light at its position */
            unsigned cr8 = c[0], cg8 = c[1], cb8 = c[2];
            float lrgb[3];
            if (g_sprite_light && !(ofl & 0x200)) {
                int have = lightgrid_sample(g_cur_world, p, lrgb);
                float dl[3];
                int nd = g_ndl ? dlights_at(p, dl, 40) : 0;
                if (!have) lrgb[0] = lrgb[1] = lrgb[2] = 0;
                if (have || nd) {
                    const float *ls = g_cur_desc ? (const float *)(g_cur_desc + 0x50) : NULL;
                    float sr = ls ? ls[0] : 1, sg = ls ? ls[1] : 1, sb = ls ? ls[2] : 1;
                    float r = c[0] * sr + lrgb[0], g = c[1] * sg + lrgb[1], b = c[2] * sb + lrgb[2];
                    if (nd) { r += dl[0] * 255.0f; g += dl[1] * 255.0f; b += dl[2] * 255.0f; }
                    cr8 = r > 255 ? 255 : r < 0 ? 0 : (unsigned)r;
                    cg8 = g > 255 ? 255 : g < 0 ? 0 : (unsigned)g;
                    cb8 = b > 255 ? 255 : b < 0 ? 0 : (unsigned)b;
                }
            }
            glColor4ub((uint8_t)cr8, (uint8_t)cg8, (uint8_t)cb8, (uint8_t)alpha);
        }
        DecalV q4[4] = {
            { p[0] - r[0] * hw - u[0] * hh, p[1] - r[1] * hw - u[1] * hh, p[2] - r[2] * hw - u[2] * hh, 0, 1 },
            { p[0] + r[0] * hw - u[0] * hh, p[1] + r[1] * hw - u[1] * hh, p[2] + r[2] * hw - u[2] * hh, 1, 1 },
            { p[0] + r[0] * hw + u[0] * hh, p[1] + r[1] * hw + u[1] * hh, p[2] + r[2] * hw + u[2] * hh, 1, 0 },
            { p[0] - r[0] * hw + u[0] * hh, p[1] - r[1] * hw + u[1] * hh, p[2] - r[2] * hw + u[2] * hh, 0, 0 } };
        const DecalV *dv = q4; int ndv = 4;
        DecalV clipped[DECAL_MAXV];
        uint32_t pid = *(const uint32_t *)(o + 0x154);
        if ((ofl & 0x8) && pid != 0xffffffffu && !g_in_mirror && !g_in_list && g_decal_max > 0) {
            /* a flat sprite on a polygon: clipped to it (0x1002f350 -> 0x100301d0); with flag 0x4
               the clipped shape is kept as a decal */
            const uint8_t *poly = decal_polygon(pid);
            if (poly) {
                ndv = decal_clip(poly, q4, 4, clipped);
                if (!ndv) { glDisable(GL_POLYGON_OFFSET_FILL); continue; }
                dv = clipped;
                if (ofl & 0x4) {
                    GLfloat cc[4]; glGetFloatv(GL_CURRENT_COLOR, cc);
                    uint8_t rgba[4] = { (uint8_t)(cc[0] * 255 + 0.5f), (uint8_t)(cc[1] * 255 + 0.5f),
                                        (uint8_t)(cc[2] * 255 + 0.5f), (uint8_t)(cc[3] * 255 + 0.5f) };
                    decal_keep(shared, rgba, dv, ndv);
                }
            }
        }
        glBegin(GL_TRIANGLE_FAN);
        for (int k = 0; k < ndv; k++) { glTexCoord2f(dv[k].u, dv[k].v); glVertex3f(dv[k].x, dv[k].y, dv[k].z); }
        glEnd();
        glDisable(GL_POLYGON_OFFSET_FILL);
        n++;
    }
    }
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glColor4f(1, 1, 1, 1);
    if (!g_in_mirror && !g_in_list) decal_frame_end();
    g_nsprites = g_spr_first;
    return n;
}


/* ------------------------------------------------------------ particle systems
 * Object type 6: the falling confetti of the circus levels (object.lto's CParticleSystem, in
 * R1M4A, R1M4B, R4M4B, R5M1A, R5M1B). The game and the engine make, move and remove the particles
 * (client.exe 0x1cefc60, 0x1ceff40); the renderer only draws the list, as Pass_Particles does
 * (d3d.ren 0x1002c150 -> 0x1000ab00 -> 0x1000b260). Object: +0x140 the list's end marker, whose
 * next (+0x158) is the first particle; +0x174 SharedTexture, +0x1b4 count, +0x1d8 size, +0x1dc
 * flags (2 = also a flat black copy on the floor: no level asks for it). Particle: +0x0c colour
 * (0..255 each), +0x18 next, +0x1c position in the object's own space. Each is a square facing
 * the camera, colour x the object's colour x the scene's light scale, normal transparency. Its
 * half side on screen is view width x cot(fov x / 2) x size / depth pixels, twice what a square
 * reaching "size" from its centre gives, hence the 2 below.
 */
#define MAX_PSYS 64
static const uint8_t *g_psys[MAX_PSYS];
static unsigned g_npsys;
static unsigned draw_particle_systems(void)
{
    unsigned total = 0, ns = g_npsys;
    g_npsys = 0;
    if (!ns) return 0;
    float mv[16];
    memcpy(mv, gls_modelview(), 16 * sizeof(float));
    float cr[3] = { mv[0], mv[4], mv[8] }, cu[3] = { mv[1], mv[5], mv[9] };
    GLboolean at = glIsEnabled(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float ls[3] = { 1, 1, 1 };
    if (g_cur_desc && ok_ptr(g_cur_desc, 0x5c)) memcpy(ls, g_cur_desc + 0x50, 12);
    for (unsigned i = 0; i < ns; i++) {
        const uint8_t *o = g_psys[i];
        if (!ok_ptr(o, 0x1e0)) continue;
        void *shared = *(void *const *)(o + 0x174);
        Tex *t = NULL;
        if (shared && ok_ptr(shared, 0x14)) {
            if (!*(Tex **)((uint8_t *)shared + 0x10)) w3d_bind_texture(shared, 0);
            t = *(Tex **)((uint8_t *)shared + 0x10);
        }
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        if (t) {            /* two texels in from each edge, as the original */
            glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id);
            u0 = 2.0f / t->w; u1 = (t->w - 2.0f) / t->w; v0 = 2.0f / t->h; v1 = (t->h - 2.0f) / t->h;
        } else glDisable(GL_TEXTURE_2D);
        const float *sc = (const float *)(o + 92);
        Mat34 W; m34_from(&W, (const float *)(o + 64), (const float *)(o + 76));
        for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) W.m[r * 4 + k] *= sc[k];
        float h = 2.0f * *(const float *)(o + 0x1d8);
        if (!(h > 0.0f) || h > 10000.0f) continue;
        float cs[3];
        for (int k = 0; k < 3; k++) cs[k] = o[56 + k] / 255.0f * ls[k] / 255.0f;
        float a = o[59] / 255.0f;
        int left = *(const int *)(o + 0x1b4);
        if (left > 20000) left = 20000;
        const uint8_t *p = *(const uint8_t *const *)(o + 0x158);
        unsigned n = 0;
        static struct { float x, y, z, u, v, c[4]; } *pv; static unsigned npv;
        if (npv < 4u * (unsigned)(left > 0 ? left : 0)) {
            free(pv); npv = 4u * (unsigned)left + 1024; pv = malloc(npv * sizeof *pv);
            if (!pv) { npv = 0; continue; }
        }
        for (; left > 0 && p != o + 0x140 && ok_ptr(p, 0x30); left--, p = *(const uint8_t *const *)(p + 0x18)) {
            const float *c = (const float *)(p + 0x0c);
            float w[3]; m34_apply(&W, (const float *)(p + 0x1c), w);
            static const float q[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
            for (int k = 0; k < 4; k++) {
                pv[n * 4 + k].u = q[k][0] < 0 ? u0 : u1; pv[n * 4 + k].v = q[k][1] > 0 ? v0 : v1;
                pv[n * 4 + k].x = w[0] + (cr[0] * q[k][0] + cu[0] * q[k][1]) * h;
                pv[n * 4 + k].y = w[1] + (cr[1] * q[k][0] + cu[1] * q[k][1]) * h;
                pv[n * 4 + k].z = w[2] + (cr[2] * q[k][0] + cu[2] * q[k][1]) * h;
                for (int j = 0; j < 3; j++) pv[n * 4 + k].c[j] = c[j] * cs[j];
                pv[n * 4 + k].c[3] = a;
            }
            n++;
        }
        if (n && !(cull_now() && points_out(&pv[0].x, (int)n * 4, sizeof *pv, mv))) {
            if (glClientActiveTex) glClientActiveTex(GL_TEXTURE0_);
            glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glVertexPointer(3, GL_FLOAT, sizeof *pv, &pv[0].x); glTexCoordPointer(2, GL_FLOAT, sizeof *pv, &pv[0].u); glColorPointer(4, GL_FLOAT, sizeof *pv, pv[0].c);
            glDrawArrays(GL_QUADS, 0, (GLsizei)n * 4);
            glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        total += n;
        static int logged;
        if (n && logged < 6) {
            logged++;
            const float *c = (const float *)(*(const uint8_t *const *)(o + 0x158) + 0x0c);
            g_log("particle system: %u drawn at %.0f %.0f %.0f, half side %.1f, texture %dx%d, first colour %.0f %.0f %.0f, flags %x",
                  n, ((const float *)(o + 64))[0], ((const float *)(o + 64))[1], ((const float *)(o + 64))[2], h,
                  t ? t->w : 0, t ? t->h : 0, c[0], c[1], c[2], *(const uint32_t *)(o + 0x1dc));
        }
    }
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    if (at) glEnable(GL_ALPHA_TEST);
    return total;
}

/* ------------------------------------------------------------ mirrors
 * A mirror is a level surface whose +0x58 word (low 15 bits) is 0x7ffe, set by the engine's
 * "Mirror" surface effect (client.exe 0x1cc92b0, surfaces with flag 0x80000); the original
 * d3d.ren (0x1001cc0c) draws the reflected view for each one the camera is in front of.
 * Here: mark the mirror's visible pixels in the stencil buffer, push its depth to the far
 * plane, draw the level, world models, models and effects reflected across its plane
 * (clipped to the room side), then lay the mirror's own texture on top if it has alpha.
 */
typedef struct { const uint8_t *bsp; int n; uint32_t idx[8]; } MirrorCache;
static MirrorCache g_mcache[4096];       /* by address: a level has well over a hundred pieces (R2M2: 122), and a mirror left out is an empty frame */
typedef struct { const uint8_t *poly; float xf[16]; int has_xf; } Mirror;
static Mirror g_mirrors[8]; static int g_nmirrors;

static void vsky_forget(void);
static void mirror_forget(void) { memset(g_mcache, 0, sizeof g_mcache); vsky_forget(); }

static const MirrorCache *mirror_scan(const uint8_t *bsp)
{
    unsigned h = (unsigned)(((uintptr_t)bsp >> 3) * 2654435761u) >> 20, tries = 0;
    while (g_mcache[h].bsp && g_mcache[h].bsp != bsp && ++tries < 64) h = (h + 1) & 4095;
    MirrorCache *c = &g_mcache[h];
    if (c->bsp == bsp) return c;            /* 64 taken in a row, which won't happen: this one is looked at again each time */
    c->bsp = bsp; c->n = 0;
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50);
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return c;
    for (uint32_t k = 0; k < npoly && c->n < 8; k++) {
        const uint8_t *p = polys[k];
        if (!p || !ok_ptr(p, 0x48)) continue;
        const uint8_t *sf = *(const uint8_t *const *)(p + 0x14);
        if (!sf || !ok_ptr(sf, 0x5c)) continue;
        if ((*(const uint16_t *)(sf + 0x58) & 0x7fff) != 0x7ffe) continue;
        if (*(const uint32_t *)(sf + 0x4c) & 0x4) continue;     /* invisible */
        c->idx[c->n++] = k;
    }
    if (c->n) g_log("mirrors: %d mirror polygon(s) in BSP %p", c->n, (const void *)bsp);
    return c;
}

/* note the mirrors of a BSP drawn this frame; a (object +324, row-major) may be NULL */
static void mirror_collect(const uint8_t *bsp, const float *a)
{
    if (!MIRRORS_ON || g_in_mirror) return;
    const MirrorCache *c = mirror_scan(bsp);
    if (!c || !c->n) return;
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    for (int i = 0; i < c->n && g_nmirrors < 8; i++) {
        Mirror *m = &g_mirrors[g_nmirrors++];
        m->poly = polys[c->idx[i]];
        m->has_xf = a != NULL;
        if (a) for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) m->xf[k * 4 + r] = a[r * 4 + k];
    }
}

static void mirror_vert(const Mirror *m, const float *v, float out[3])
{
    if (!m->has_xf) { out[0] = v[0]; out[1] = v[1]; out[2] = v[2]; return; }
    const float *x = m->xf;
    for (int r = 0; r < 3; r++) out[r] = x[r] * v[0] + x[4 + r] * v[1] + x[8 + r] * v[2] + x[12 + r];
}

static void mirror_poly_gl(const Mirror *m)
{
    unsigned nv = *(const uint16_t *)(m->poly + 0x44);
    glBegin(GL_TRIANGLE_FAN);
    for (unsigned k = 0; k < nv && k < 64; k++) {
        float w[3]; mirror_vert(m, *(const float *const *)(m->poly + 0x48 + 24 * k), w);
        glVertex3fv(w);
    }
    glEnd();
}

static unsigned draw_world_models(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit);
static unsigned draw_sprites(void);
static void fog_apply(int sky, int black);

/* The sky surfaces the original has in its list of visible polygons: those of the BSP leaves its
   visibility data gives for the camera's leaf (0x100198c0 finds the leaf, 0x10037730 walks the
   data), or, outside any leaf, all that face the camera (0x100362f0). BSP: +0x44 root node,
   +0x48 root of the visibility tree (entries +0x0c node, +0x10 / +0x14 children), +0x40 size of
   the data (0 = none), +0x5c portals (36 bytes each, +6 bit 0 = open). Leaf: +0x10 lists {u16
   portal, u16 size, bits}, +0x20 polygons, +0x24 count, +0x2c lists. Checked against nine
   snapshots and, with the level files, for every mirror in the game. */
#define MAX_SKYPOLY 1024
static struct { const uint8_t *bsp, *leaf; const uint8_t *p[MAX_SKYPOLY]; int n; } g_vsky;
static void vsky_forget(void) { g_vsky.bsp = NULL; g_vsky.n = 0; }
typedef struct { const uint8_t *bits; uint32_t pos, end; int budget; } VisBits;
static int vis_bit(VisBits *b)
{
    if (b->pos >= b->end) { b->budget = 0; return 0; }
    int v = b->bits[b->pos >> 3] >> (b->pos & 7) & 1; b->pos++; return v;
}
static void vsky_add(const uint8_t *p)
{
    if (!p || !ok_ptr(p, 0x48) || g_vsky.n >= MAX_SKYPOLY) return;
    const uint8_t *sf = *(const uint8_t *const *)(p + 0x14);
    if (!sf || !ok_ptr(sf, 0x60)) return;
    if ((*(const uint32_t *)(sf + 0x4c) & (0x10 | 0x4)) != 0x10) return;
    for (int i = 0; i < g_vsky.n; i++) if (g_vsky.p[i] == p) return;
    g_vsky.p[g_vsky.n++] = p;
}
static void vis_walk(const uint8_t *w, VisBits *b)
{
    while (b->budget-- > 0 && ok_ptr(w, 0x18)) {
        const uint8_t *nd = *(const uint8_t *const *)(w + 0x0c), *a = *(const uint8_t *const *)(w + 0x10),
                      *c = *(const uint8_t *const *)(w + 0x14);
        if (!ok_ptr(nd, 0x34) || !ok_ptr(a, 0x18) || !ok_ptr(c, 0x18)) return;
        const uint8_t *na = *(const uint8_t *const *)(a + 0x0c), *nc = *(const uint8_t *const *)(c + 0x0c);
        const uint8_t *leaf = *(const uint8_t *const *)(nd + 0x10);
        if (!ok_ptr(na, 4) || !ok_ptr(nc, 4)) return;
        if (leaf && vis_bit(b) && ok_ptr(leaf, 0x30)) {
            const uint8_t *const *pl = *(const uint8_t *const *const *)(leaf + 0x20);
            unsigned np = *(const uint16_t *)(leaf + 0x24);
            if (np && ok_ptr(pl, np * 4)) for (unsigned i = 0; i < np; i++) vsky_add(pl[i]);
        }
        if ((*na & 8) && vis_bit(b)) vis_walk(a, b);
        if (!(*nc & 8) || !vis_bit(b)) return;
        w = c;
    }
}
static void visible_sky(const uint8_t *bsp, const float *cam)
{
    const uint8_t *nd = *(const uint8_t *const *)(bsp + 0x44), *leaf = NULL;
    for (int g = 0; g < 10000 && ok_ptr(nd, 0x34) && !(*nd & 3); g++) {
        if (*(const uint8_t *const *)(nd + 0x10)) leaf = *(const uint8_t *const *)(nd + 0x10);
        const float *pl = *(const float *const *)(nd + 8);
        if (!ok_ptr(pl, 16)) break;
        nd = *(const uint8_t *const *)(nd + (cam[0] * pl[0] + cam[1] * pl[1] + cam[2] * pl[2] - pl[3] < -0.0001f ? 0x2c : 0x30));
    }
    if (!*(const uint32_t *)(bsp + 0x40) || (leaf && !ok_ptr(leaf, 0x30))) leaf = NULL;
    if (leaf && g_vsky.bsp == bsp && g_vsky.leaf == leaf) return;
    g_vsky.bsp = bsp; g_vsky.leaf = leaf; g_vsky.n = 0;
    if (leaf) {
        unsigned nl = *(const uint16_t *)(leaf + 0x2c);
        const uint8_t *e = *(const uint8_t *const *)(leaf + 0x10), *po = *(const uint8_t *const *)(bsp + 0x5c);
        if (nl && !ok_ptr(e, nl * 8)) return;
        for (unsigned i = 0; i < nl; i++, e += 8) {
            const uint8_t *q = po + 0x24 * *(const uint16_t *)e, *bits = *(const uint8_t *const *)(e + 4);
            unsigned sz = *(const uint16_t *)(e + 2);
            if (i && (!ok_ptr(q, 0x24) || !(q[6] & 1))) continue;
            if (!sz || !ok_ptr(bits, sz)) continue;
            VisBits b = { bits, 0, sz * 8, 200000 };
            vis_walk(*(const uint8_t *const *)(bsp + 0x48), &b);
        }
        return;
    }
    uint32_t np = *(const uint32_t *)(bsp + 0x50);
    uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    for (uint32_t i = 0; i < np; i++) {
        const uint8_t *p = polys[i];
        const uint8_t *sf = p ? *(const uint8_t *const *)(p + 0x14) : NULL;
        if (!sf || !(*(const uint32_t *)(sf + 0x4c) & 0x10)) continue;
        const float *pl = *(const float *const *)(sf + 0x48);
        if (ok_ptr(pl, 16) && cam[0] * pl[0] + cam[1] * pl[1] + cam[2] * pl[2] - pl[3] > 0.001f) vsky_add(p);
    }
}

/* a polygon's rectangle on screen (-1..1), clipped to the view; 0 = out of view */
static int screen_rect(const float (*w)[3], unsigned n, const float *mv, float R[4])
{
    float a[80][3], b[80][3]; unsigned na = 0;
    if (n > 64) n = 64;
    for (unsigned i = 0; i < n; i++, na++)
        for (int k = 0; k < 3; k++) a[na][k] = mv[k] * w[i][0] + mv[4 + k] * w[i][1] + mv[8 + k] * w[i][2] + mv[12 + k];
    for (int f = 0; f < 5; f++) {
        unsigned nb = 0;
        for (unsigned i = 0; i < na; i++) {
            const float *p = a[(i + na - 1) % na], *q = a[i];
#define SIDE(v) (f == 0 ? -(v)[2] - g_proj_near : f == 1 ? -(v)[2] * g_proj_tx + (v)[0] : f == 2 ? -(v)[2] * g_proj_tx - (v)[0] : \
                 f == 3 ? -(v)[2] * g_proj_ty + (v)[1] : -(v)[2] * g_proj_ty - (v)[1])
            float dp = SIDE(p), dq = SIDE(q);
#undef SIDE
            if ((dp >= 0) != (dq >= 0) && nb < 80) { float t = dp / (dp - dq); for (int k = 0; k < 3; k++) b[nb][k] = p[k] + (q[k] - p[k]) * t; nb++; }
            if (dq >= 0 && nb < 80) memcpy(b[nb++], q, 12);
        }
        na = nb; memcpy(a, b, nb * 12);
        if (!na) return 0;
    }
    for (unsigned i = 0; i < na; i++) {
        float x = a[i][0] / (-a[i][2] * g_proj_tx), y = a[i][1] / (-a[i][2] * g_proj_ty);
        if (x < R[0]) R[0] = x;
        if (y < R[1]) R[1] = y;
        if (x > R[2]) R[2] = x;
        if (y > R[3]) R[3] = y;
    }
    return 1;
}

/* Does the original end up with sky in this mirror? It draws the reflected views first, then the
   main view's sky, depth off, over one rectangle round every visible sky surface (0x1002db10,
   0x1002deb0), and the level after that. Where the rectangle covers a mirror, the reflection is
   painted over and the mirror looks like a window on the sky: the fortune teller's tent (R1M0,
   R2M0, R4M0), whose roof is open to the sky. The mirrors at the end of the ordinary levels
   have no sky surface in reach and reflect the room (PaulloDEC's screenshot of the original, 22 Dec).
   A partly covered mirror (rare, and never a level-end one straight on) keeps its reflection here;
   the original would show a square patch of sky in it. */
static int mirror_shows_sky(const Mirror *m, const uint8_t *bsp)
{
    float mv[16], G[4] = { 9, 9, -9, -9 }, S[4] = { 9, 9, -9, -9 }, w[64][3];
    memcpy(mv, gls_modelview(), 16 * sizeof(float));
    unsigned nv = *(const uint16_t *)(m->poly + 0x44);
    if (nv > 64) return 0;
    for (unsigned k = 0; k < nv; k++) mirror_vert(m, *(const float *const *)(m->poly + 0x48 + 24 * k), w[k]);
    if (!screen_rect((const float (*)[3])w, nv, mv, G)) return 0;
    visible_sky(bsp, g_cam_pos);
    for (int i = 0; i < g_vsky.n; i++) {
        const uint8_t *p = g_vsky.p[i];
        nv = *(const uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 64 || !ok_ptr(p, 0x48 + 24 * nv)) continue;
        for (unsigned k = 0; k < nv; k++) memcpy(w[k], *(const float *const *)(p + 0x48 + 24 * k), 12);
        screen_rect((const float (*)[3])w, nv, mv, S);
    }
    const float e = 0.004f;
    return S[0] <= G[0] + e && S[1] <= G[1] + e && S[2] >= G[2] - e && S[3] >= G[3] - e;
}

static void mat_mul(float *o, const float *a, const float *b)      /* GL order: o = a x b */
{
    for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++)
        o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
}

/* Where the eye is for a view transformed by R (column-major, rotation / reflection and shift): R^-1 x eye. */
static void mirror_eye(const float R[16], const float e[3], float out[3])
{
    float d[3] = { e[0] - R[12], e[1] - R[13], e[2] - R[14] };
    for (int k = 0; k < 3; k++) out[k] = R[k * 4] * d[0] + R[k * 4 + 1] * d[1] + R[k * 4 + 2] * d[2];
}

static void draw_mirrors(const uint8_t *world, const uint8_t *bsp)
{
    int nm = g_nmirrors; g_nmirrors = 0;
    if (!nm) return;
    /* the "rotate" mirrors (R2M2C, R3M3C, R4M2C) turn at 22.5 degrees a second (0x10011b10, +0xc0) */
    static float turn;
    float dt = g_cur_desc ? *(const float *)(g_cur_desc + 0x68) : 0;
    if (dt > 0 && dt < 1) turn = fmodf(turn + dt * 0.3926991f, 6.2831853f);
    GLint sb = 0; glGetIntegerv(GL_STENCIL_BITS, &sb);
    if (sb <= 0) { static int warned; if (!warned++) g_log("mirrors: no stencil buffer; mirrors not drawn"); return; }
    for (int i = 0; i < nm; i++) {
        Mirror *m = &g_mirrors[i];
        const uint8_t *p = m->poly;
        if (!ok_ptr(p, 0x48)) continue;
        unsigned nv = *(const uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 64 || !ok_ptr(p, 0x48 + 24 * nv)) continue;
        /* plane from the first three (transformed) vertices; the facing test picks its side */
        float v0[3], v1[3], v2[3];
        mirror_vert(m, *(const float *const *)(p + 0x48), v0);
        mirror_vert(m, *(const float *const *)(p + 0x48 + 24), v1);
        mirror_vert(m, *(const float *const *)(p + 0x48 + 48), v2);
        float u[3] = { v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2] }, w[3] = { v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2] };
        float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        n[0] /= len; n[1] /= len; n[2] /= len;
        float d = n[0] * v0[0] + n[1] * v0[1] + n[2] * v0[2];
        float side = n[0] * g_cam_pos[0] + n[1] * g_cam_pos[1] + n[2] * g_cam_pos[2] - d;
        if (side <= 0.1f) continue;             /* camera behind the mirror: nothing to see */

        /* 1: stencil = 1 where the mirror is visible */
        glEnable(GL_STENCIL_TEST);
        glClearStencil(0); glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS, 1, 0xff); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDisable(GL_TEXTURE_2D); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
        /* the glass itself is left out of the normal pass, so nothing at its depth competes
           with it here and frame pieces in front of it keep it covered */
        mirror_poly_gl(m);
        /* 2: inside it, depth = far */
        glStencilFunc(GL_EQUAL, 1, 0xff); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
        glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE); glDepthRange(1, 1);
        mirror_poly_gl(m);
        glDepthRange(0, 1); glDepthFunc(GL_LEQUAL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        const uint8_t *msf = *(const uint8_t *const *)(p + 0x14);
        unsigned mod = msf && ok_ptr(msf, 0x5c) ? *(const uint16_t *)(msf + 0x5a) : 0;
        int portal = g_cur_desc && mirror_shows_sky(m, bsp);
        {
            static struct { const uint8_t *p; int sky; } said[16]; static int ns;
            int k = 0; while (k < ns && (said[k].p != p || said[k].sky != portal)) k++;
            if (k == ns && ns < 16) {
                said[ns].p = p; said[ns++].sky = portal;
                g_log("mirror at %.0f %.0f %.0f (modifiers %x) from %.0f %.0f %.0f: %s (%d sky surfaces in reach)", v0[0], v0[1], v0[2], mod,
                      g_cam_pos[0], g_cam_pos[1], g_cam_pos[2], portal ? "sky" : "reflection", g_vsky.n);
            }
        }
        if (portal) {
            g_sky_window = 1;
            draw_sky(g_cur_desc, world, g_cur_aspect);
            g_sky_window = 0;
            glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
        }
        if (!portal) {
        /* 3: the scene reflected across the plane, clipped to the room side */
        float R[16] = {
            1 - 2 * n[0] * n[0], -2 * n[1] * n[0],     -2 * n[2] * n[0],     0,
            -2 * n[0] * n[1],    1 - 2 * n[1] * n[1],  -2 * n[2] * n[1],     0,
            -2 * n[0] * n[2],    -2 * n[1] * n[2],     1 - 2 * n[2] * n[2],  0,
            2 * d * n[0],        2 * d * n[1],         2 * d * n[2],         1 };
        if (mod & 0x2) {        /* the camera turned about the mirror's normal, then reflected */
            float c = cosf(turn), q = -sinf(turn), t = 1 - c, T[16] = { 0 }, M[16];
            const float *e = g_cam_pos;
            for (int k = 0; k < 3; k++) for (int r = 0; r < 3; r++) T[k * 4 + r] = t * n[k] * n[r] + (k == r ? c : 0);
            T[4] -= n[2] * q; T[8] += n[1] * q; T[1] += n[2] * q; T[9] -= n[0] * q; T[2] -= n[1] * q; T[6] += n[0] * q;
            for (int r = 0; r < 3; r++) T[12 + r] = e[r] - (T[r] * e[0] + T[4 + r] * e[1] + T[8 + r] * e[2]);
            T[15] = 1;
            mat_mul(M, T, R); memcpy(R, M, sizeof R);
        }
        /* what the reflected view looks out on: black, then the sky if any is in reach */
        glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glColor4f(0, 0, 0, 1);
        mirror_poly_gl(m);
        if (g_cur_desc && g_vsky.n) {
            float L[16]; memcpy(L, R, sizeof L); L[12] = L[13] = L[14] = 0;
            for (int k = 0; k < 3; k++) g_sky_mirror_eye[k] = g_cam_pos[k] - 2 * side * n[k];
            g_sky_mirror = L; g_sky_window = 1;
            draw_sky(g_cur_desc, world, g_cur_aspect);
            g_sky_mirror = NULL; g_sky_window = 0;
        }
        glColor4f(1, 1, 1, 1); glEnable(GL_TEXTURE_2D);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glMultMatrixf(R);
        GLdouble cp[4] = { n[0], n[1], n[2], -(d + 0.5) };   /* keep only what is in front of the glass */
        glClipPlane(GL_CLIP_PLANE0, cp);
        glEnable(GL_CLIP_PLANE0);
        /* The original puts the reflected camera, its position included, in place of the main one for the
           reflected scene (0x10011b10 -> 0x10016c90, 0x1016653c): models are lit from the glass's side
           (0x10014a90), and their back faces, ribbons, decals and shadows go by it. With the player's own
           eye, just behind and above the reflected face, the light came from behind the head. */
        float eye[3]; memcpy(eye, g_cam_pos, sizeof eye);
        mirror_eye(R, eye, g_cam_pos);
        g_in_mirror = 1;
        unsigned dr = 0, li = 0;
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
        fog_apply(0, 0);
        draw_bsp(world, bsp, &dr, &li);
        unsigned first = g_spr_first;
        g_spr_first = g_nsprites;             /* keep the main view's sprites for later */
        { int ph = g_wm_phase; g_wm_phase = 0; draw_world_models(world, bsp, &dr, &li); g_wm_phase = ph; }
        fog_apply(0, 0);
        draw_sprites();
        g_spr_first = first;
        glDisable(GL_FOG);
        g_in_mirror = 0;
        memcpy(g_cam_pos, eye, sizeof eye);
        glDisable(GL_CLIP_PLANE0);
        glPopMatrix();

        /* 4: the mirror's own texture over the reflection, for "Overlay" mirrors only (0x100135f0) */
        void *shared = NULL; Tex *t = NULL;
        const uint8_t *sf = *(const uint8_t *const *)(p + 0x14);
        if (sf && ok_ptr(sf, 0x48)) shared = *(void *const *)(sf + 0x44);
        if (shared && ok_ptr(shared, 0x14)) t = *(Tex **)((uint8_t *)shared + 0x10);
        if (t && t->alpha && (mod & 0x1)) {
            glDisable(GL_DEPTH_TEST); glDisable(GL_ALPHA_TEST);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id);
            glColor4f(1, 1, 1, 1);
            float iw = 1.0f / t->w, ih = 1.0f / t->h;
            glBegin(GL_TRIANGLE_FAN);
            for (unsigned k = 0; k < nv; k++) {
                const uint8_t *vv = p + 0x48 + 24 * k;
                const float *uv = (const float *)(vv + 4);
                float wv[3]; mirror_vert(m, *(const float *const *)vv, wv);
                glTexCoord2f(uv[0] * iw, uv[1] * ih);
                glVertex3fv(wv);
            }
            glEnd();
            glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST);
        }
        }   /* !portal */
        /* 5: put the mirror's (or portal's) own depth back, so later drawing sorts against it:
           semi-transparent models behind a portal (the fortune teller's plate) stay hidden, the
           frame's rim in front of it shows */
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDisable(GL_TEXTURE_2D);
        glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
        mirror_poly_gl(m);
        glDepthFunc(GL_LEQUAL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDisable(GL_STENCIL_TEST);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
        glEnable(GL_TEXTURE_2D);
        glColor4f(1, 1, 1, 1);
    }
}

/* Objects hang off the level BSP's nodes (node +0x28: circular ObjectList {prev, next, object}).
   KPC object: +40 flags (1 = visible), +64 position, +76 rotation, +118 type (2 = world model);
   world model +320 -> WorldData {+4 BSP in world space at its original placement}. */
/* "Really close" objects (flag 0x40: the first-person weapon and its effects) are drawn in a
   pass of their own after everything else, over a cleared depth buffer, as the original does
   (d3d.ren 0x1002b9a0: VS_MODELS_CLOSE, VS_SPRITES_CLOSE...). So lens flares and other
   no-depth sprites never cover the weapon, and the weapon never sinks into walls. */
static int g_close_pass, g_close_seen;

/* A world model is see-through when its first polygon's surface has flag 0x8 (the original's
   test, 0x10030af1..0x10030b0c). */
static int wm_see_through(const uint8_t *o)
{
    if (!ok_ptr(o, 0x150)) return 0;
    const uint8_t *wd = *(const uint8_t *const *)(o + 320);
    if (!wd || !ok_ptr(wd, 8)) return 0;
    const uint8_t *wbsp = *(const uint8_t *const *)(wd + 4);
    if (!wbsp || !ok_ptr(wbsp, 0x70)) return 0;
    uint32_t np = *(const uint32_t *)(wbsp + 0x50);
    uint8_t *const *pl = *(uint8_t *const *const *)(wbsp + 0x4c);
    if (!np || !pl || !ok_ptr(pl, 4) || !pl[0] || !ok_ptr(pl[0], 0x18)) return 0;
    const uint8_t *sf = *(const uint8_t *const *)(pl[0] + 0x14);
    return sf && ok_ptr(sf, 0x50) && (*(const uint32_t *)(sf + 0x4c) & 0x8);
}

/* See-through world models, as the original draws them (d3d.ren 0x10030ce0 -> 0x10030d00 ->
   0x10030db0): sorted after the solid scene, each polygon without its lightmap, vertex colour =
   the polygon's own vertex colour through the light-scale tables (white for the water), vertex
   alpha always 255 (0x101666f0), so the see-through amount is the texture's own alpha mask;
   the object's alpha (178 for the water) is not used. Blending is whatever the line systems
   drawn just before left on: source alpha / inverse source alpha. Checked against PaulloDEC's
   screenshots: ct_water1 texture x its alpha = (3.6, 54.2, 39.3), ripple spread 11.7 in green;
   vanilla on screen (10.6, 59.1, 51.0), spread 11.7. */
static GLfloat g_wm_saved_aref; static GLboolean g_wm_saved_at;
static void wm_blend_begin(const uint8_t *o)
{
    static int logged;
    g_bsp_nolm = 1;
    g_wm_saved_aref = gls.alpha_ref;
    g_wm_saved_at = glIsEnabled(GL_ALPHA_TEST); glEnable(GL_ALPHA_TEST);      /* the two parts depend on it */
    glAlphaFunc(GL_GREATER, 0.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    if (logged < 6) {
        logged++;
        g_log("see-through world model %p (type %u, flags %08x): colour %u %u %u alpha %u (texture alpha used, no lightmap)",
              (const void *)o, o[118], *(const uint32_t *)(o + 40), o[56], o[57], o[58], o[59]);
    }
}
static void wm_blend_end(void)
{
    g_bsp_nolm = 0;
    glAlphaFunc(GL_GREATER, g_wm_saved_aref);
    if (!g_wm_saved_at) glDisable(GL_ALPHA_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

/* Fences, grates, ladders and the like are see-through world models too: one flat texture with holes. The
   original draws them like the water, without writing depth and in no particular order, so whatever comes
   later shows on top of a nearer fence: flames, sprites, another fence (PaulloDEC, 22 Dec). Here in two parts:
   what is solid in the texture (Tex.solid) goes first, right after the solid scene, and writes depth; the
   rest, soft edges and all of the water and glass, is blended where the original does it, without depth.
   A pixel belongs to exactly one part and is blended the same way in both, so the fence itself looks as before. */
static void draw_see_through(const uint8_t *o, const uint8_t *world, const uint8_t *wbsp, unsigned *drawn, unsigned *lit)
{
    for (int part = 1; part <= 2; part++) {
        if ((g_wm_phase == 5 && part == 2) || (g_wm_phase == 4 && part == 1)) continue;
        wm_blend_begin(o);
        if (part == 1) glDepthMask(GL_TRUE);
        g_wm_part = part;
        draw_bsp(world, wbsp, drawn, lit);
        g_wm_part = 0;
        wm_blend_end();
    }
}

/* ------------------------------------------------------------ polygrids
 * PolyGrid object (type 7), as the original draws it (d3d.ren 0x1002c1f0; vertices 0x1002d640 /
 * 0x1002d6f0): +0x188 x +0x18c points, one height byte each at +0x140 (signed; flag 0x2 =
 * unsigned, lowered by 128); triangle list +0x144, +0x178 indices; texture **(+0x154) when +0x148
 * is set; texture pan +0x164 / +0x168 and scale +0x16c / +0x170; colour table at +0x190, 256 x
 * {r, g, b, a} floats indexed by height (+128 when signed). Point (x, y) sits at
 * (x - (w-1)/2, height, y - (h-1)/2), scaled by ((w+1)/w x scale.x, scale.y, (h+1)/h x scale.z),
 * then the object's rotation and position. Colour = table through the light-scale tables (entry
 * x SceneDesc +0x50), alpha = table alpha x object alpha. UV = (pan / texture size + x) x
 * w/(w-1) / tex scale / texture width x scale.x (v alike with z). Alpha 255 = Pass_PolyGrids_a
 * (solid), otherwise the translucent list. Flag 0x20 skips the main pass (environment-map only;
 * that second pass, texture +0x160, is not done yet). The poison is one of these: its container
 * (type 9, flags 0x100) is the invisible volume. */
static unsigned g_polygrids_drawn;
static void draw_polygrid(const uint8_t *o)
{
    if (!ok_ptr(o, 0x190 + 256 * 16)) return;
    uint32_t fl = *(const uint32_t *)(o + 40);
    {   /* diagnostics: the flags as the game sees them, whenever they change (first 40 changes) */
        static const uint8_t *who[16]; static uint32_t last[16]; static int n, lines;
        int k = 0;
        while (k < n && who[k] != o) k++;
        if (k == n && n < 16) { who[n] = o; last[n] = ~fl; n++; }
        if (k < n && last[k] != fl && lines < 40) {
            lines++;
            g_log("polygrid %p flags %08x (was %08x), pos %.1f %.1f %.1f, tex scale %.3f %.3f", (const void *)o, fl, last[k],
                  ((const float *)(o + 64))[0], ((const float *)(o + 64))[1], ((const float *)(o + 64))[2],
                  *(const float *)(o + 0x16c), *(const float *)(o + 0x170));
            last[k] = fl;
        }
    }
    /* As the original (0x1002c1f0): mark the grid as drawn. The game only updates a polygrid
       (cshell 0x20059a90: follow its volume's position, ripple, texture-scale animation) when its
       flags say it was seen; without this the rising poison's surface stayed put and still. */
    *(uint32_t *)(o + 40) = fl | 0x20000000;
    if (fl & 0x20) {
        static int logged;
        if (!logged) { logged = 1; g_log("polygrid %p: environment-map-only (flag 0x20), not drawn yet", (const void *)o); }
        return;
    }
    const uint8_t *data = *(const uint8_t *const *)(o + 0x140);
    const uint16_t *idx = *(const uint16_t *const *)(o + 0x144);
    uint32_t W = *(const uint32_t *)(o + 0x188), H = *(const uint32_t *)(o + 0x18c);
    uint32_t ni = *(const uint32_t *)(o + 0x178);
    if (!data || !idx || W < 2 || H < 2 || W > 1024 || H > 1024 || !ni || ni > 3000000 ||
        !ok_ptr(data, (size_t)W * H) || !ok_ptr(idx, (size_t)ni * 2)) return;
    /* texture */
    Tex *t = NULL;
    if (*(const uint32_t *)(o + 0x148)) {
        void *const *sp = *(void *const *const *)(o + 0x154);
        void *shared = (sp && ok_ptr(sp, 4)) ? *sp : NULL;
        if (shared && ok_ptr(shared, 0x14)) {
            t = *(Tex **)((uint8_t *)shared + 0x10);
            if (!t) { w3d_bind_texture(shared, 0); t = *(Tex **)((uint8_t *)shared + 0x10); }
        }
    }
    if (t) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t->id); }
    else glDisable(GL_TEXTURE_2D);
    float itw = t && t->w > 0 ? 1.0f / t->w : 1.0f, ith = t && t->h > 0 ? 1.0f / t->h : 1.0f;
    const float *sc = (const float *)(o + 92);
    float tsx = *(const float *)(o + 0x16c), tsy = *(const float *)(o + 0x170);
    if (!(tsx != 0.0f)) tsx = 1.0f;
    if (!(tsy != 0.0f)) tsy = 1.0f;
    float su = ((float)W / (float)(W - 1)) * (1.0f / tsx) * itw * sc[0];
    float sv = ((float)H / (float)(H - 1)) * (1.0f / tsy) * sc[2] * ith;
    float pu = itw * *(const float *)(o + 0x164), pv = ith * *(const float *)(o + 0x168);
    /* light-scale tables, as r_RenderScene builds them: entry i = (i x (scale x 65536)) >> 16 */
    uint8_t lst[3][256];
    for (int k = 0; k < 3; k++) {
        float ls = g_cur_desc ? ((const float *)(g_cur_desc + 0x50))[k] : 1.0f;
        int step = (int)(ls * 65536.0f);
        for (int i = 0, acc = 0; i < 256; i++, acc += step) lst[k][i] = (uint8_t)((unsigned)acc >> 16);
    }
    float oa = o[59] / 255.0f;
    int unsig = (fl & 0x2) != 0;
    const float *tab = (const float *)(o + 0x190);
    /* transform: rotation and position, axes scaled */
    Mat34 M; m34_from(&M, (const float *)(o + 64), (const float *)(o + 76));
    float kx = (float)(W + 1) * sc[0] / (float)W, ky = sc[1], kz = (float)(H + 1) * sc[2] / (float)H;
    for (int r = 0; r < 3; r++) { M.m[r * 4 + 0] *= kx; M.m[r * 4 + 1] *= ky; M.m[r * 4 + 2] *= kz; }
    float gm[16] = { M.m[0], M.m[4], M.m[8], 0, M.m[1], M.m[5], M.m[9], 0,
                     M.m[2], M.m[6], M.m[10], 0, M.m[3], M.m[7], M.m[11], 1 };
    static float *vb; static uint8_t *cb; static float *tb; static size_t cap;
    size_t n = (size_t)W * H;
    if (n > cap) {
        free(vb); free(cb); free(tb);
        vb = (float *)malloc(n * 12); cb = (uint8_t *)malloc(n * 4); tb = (float *)malloc(n * 8);
        cap = (vb && cb && tb) ? n : 0;
        if (!cap) return;
    }
    float x0 = -((float)W - 1.0f) * 0.5f, z0 = -((float)H - 1.0f) * 0.5f;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++) {
            size_t i = (size_t)y * W + x;
            int hv = unsig ? (int)data[i] : (int)(int8_t)data[i];
            const float *c = tab + (unsig ? hv : hv + 128) * 4;
            vb[i * 3 + 0] = x0 + (float)x;
            vb[i * 3 + 1] = (float)hv - (unsig ? 128.0f : 0.0f);
            vb[i * 3 + 2] = z0 + (float)y;
            for (int k = 0; k < 3; k++) cb[i * 4 + k] = lst[k][(int)c[k] & 0xff];
            cb[i * 4 + 3] = (uint8_t)(int)(oa * c[3]);
            tb[i * 2 + 0] = (pu + (float)x) * su;
            tb[i * 2 + 1] = (pv + (float)y) * sv;
        }
    int trans = o[59] != 255;
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glMultMatrixf(gm);
    GLboolean at = glIsEnabled(GL_ALPHA_TEST);
    glDisable(GL_ALPHA_TEST);
    if (trans) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(3, GL_FLOAT, 0, vb);
    glEnableClientState(GL_COLOR_ARRAY); glColorPointer(4, GL_UNSIGNED_BYTE, 0, cb);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, 0, tb);
    uint32_t nt = ni - ni % 3;
    static uint16_t *ib; static size_t icap;
    if (nt > icap) { free(ib); ib = (uint16_t *)malloc(nt * 2); icap = ib ? nt : 0; if (!ib) goto done; }
    {   /* drop indices outside the grid rather than read past the vertex arrays */
        uint32_t m = 0;
        for (uint32_t i = 0; i + 2 < nt; i += 3) {
            if (idx[i] >= n || idx[i + 1] >= n || idx[i + 2] >= n) continue;
            ib[m++] = idx[i]; ib[m++] = idx[i + 1]; ib[m++] = idx[i + 2];
        }
        glDrawElements(GL_TRIANGLES, (GLsizei)m, GL_UNSIGNED_SHORT, ib);
    }
done:
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    if (trans) { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
    if (at) glEnable(GL_ALPHA_TEST);
    glPopMatrix();
    glColor4f(1, 1, 1, 1);
    glEnable(GL_TEXTURE_2D);
    g_polygrids_drawn++;
    static int logged;
    if (logged < 4) {
        logged++;
        g_log("polygrid %p: %ux%u, %u indices, alpha %u, texture %dx%d, pos %.0f %.0f %.0f", (const void *)o, W, H, ni,
              o[59], t ? t->w : 0, t ? t->h : 0, ((const float *)(o + 64))[0], ((const float *)(o + 64))[1], ((const float *)(o + 64))[2]);
    }
}

/* Everything in the level, read off the BSP's nodes once per view: in the nodes' order, each object once (one that reaches into several
   nodes hangs on each of them), with the polygon of the first. Mirrors and all passes use the same list. */
typedef struct { const uint8_t *o, *poly; } LevelObj;
static LevelObj *g_objs; static unsigned g_nobjs, g_maxobjs, g_objs_stamp; static const uint8_t *g_objs_bsp;
static int objs_list(const uint8_t *bsp)
{
    if (g_objs_bsp == bsp && g_objs_stamp == g_frame_stamp) return 1;
    g_objs_bsp = NULL; g_nobjs = 0;
    const uint8_t *nodes = *(const uint8_t **)(bsp + 0x10);
    uint32_t nn = *(const uint32_t *)(bsp + 0x14);
    if (!nodes || nn > 2000000 || !ok_ptr(nodes, (size_t)nn * 0x34)) return 0;
    static const uint8_t *seen[8192]; unsigned nseen = 0;
    memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < nn; i++) {
        const uint8_t *head = *(const uint8_t **)(nodes + (size_t)i * 0x34 + 0x28);
        if (!head) continue;
        const uint8_t *cur = *(const uint8_t **)head;
        for (int guard = 0; cur && cur != head && guard < 4096; guard++, cur = *(const uint8_t **)cur) {
            const uint8_t *o = *(const uint8_t **)(cur + 8);
            if (o && node_list_end(o)) break;     /* the rest of the list is the server's copies */
            if (!o || nseen >= 8000) continue;
            unsigned h = (unsigned)(((uintptr_t)o >> 3) * 2654435761u) & 8191;
            while (seen[h] && seen[h] != o) h = (h + 1) & 8191;
            if (seen[h] == o) continue;
            seen[h] = o; nseen++;
            if (g_nobjs == g_maxobjs) {
                unsigned m = g_maxobjs ? g_maxobjs * 2 : 1024; LevelObj *p = realloc(g_objs, m * sizeof *p);
                if (!p) return 0;
                g_objs = p; g_maxobjs = m;
            }
            g_objs[g_nobjs].o = o; g_objs[g_nobjs++].poly = *(const uint8_t *const *)(nodes + (size_t)i * 0x34 + 0x04);
        }
    }
    g_objs_bsp = bsp; g_objs_stamp = g_frame_stamp;
    return 1;
}

/* The box round a door or other shape, as stored (before its matrix), from its polygons; kept per level. */
static int shape_bounds(const uint8_t *bsp, const float **mn, const float **mx)
{
    static struct { const uint8_t *bsp, *polys; uint32_t npoly; float mn[3], mx[3]; } B[1024]; static const uint8_t *level;
    if (level != g_cur_world) { memset(B, 0, sizeof B); level = g_cur_world; }
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50); uint8_t *const *polys = *(uint8_t *const *const *)(bsp + 0x4c);
    unsigned h = (unsigned)(((uintptr_t)bsp >> 3) * 2654435761u) >> 22;
    if (B[h].bsp != bsp || B[h].polys != (const uint8_t *)polys || B[h].npoly != npoly) {
        if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return 0;
        float a[3] = { 1e30f, 1e30f, 1e30f }, b[3] = { -1e30f, -1e30f, -1e30f };
        for (uint32_t i = 0; i < npoly; i++) {
            const uint8_t *p = polys[i]; if (!p || !ok_ptr(p, 0x48)) continue;
            unsigned nv = *(const uint16_t *)(p + 0x44); if (nv > 256 || !ok_ptr(p, 0x48 + 24 * nv)) return 0;
            for (unsigned k = 0; k < nv; k++) {
                const float *v = *(const float *const *)(p + 0x48 + 24 * k); if (!ok_ptr(v, 12)) return 0;
                for (int j = 0; j < 3; j++) { if (v[j] < a[j]) a[j] = v[j]; if (v[j] > b[j]) b[j] = v[j]; }
            }
        }
        if (!(b[0] >= a[0])) return 0;
        B[h].bsp = bsp; B[h].polys = (const uint8_t *)polys; B[h].npoly = npoly; memcpy(B[h].mn, a, 12); memcpy(B[h].mx, b, 12);
        return 0;                    /* drawn once wherever it is: that makes its lightmaps and vertices ready */
    }
    *mn = B[h].mn; *mx = B[h].mx; return 1;
}

static unsigned draw_world_models(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit)
{
    int tm_was = tm_go(TM_WALK);
    unsigned count = 0;
    if (!objs_list(bsp)) { tm_go(tm_was); return 0; }
    {
        for (unsigned at = 0; at < g_nobjs; at++) {
            const uint8_t *o = g_objs[at].o;
            if (!o || (o[118] != 2 && o[118] != 9 && o[118] != 1 && o[118] != 3 && o[118] != 8 && o[118] != 10 && o[118] != 7 && o[118] != 6)) continue;
            if (o[118] == 6) {
                /* with the see-through models (Pass_Particles follows Pass_TranslucentModels), which is
                   phase 3; a mirror's one pass has them too */
                uint32_t of = *(const uint32_t *)(o + 40);
                if (!(of & 1) || (of & 0x1000) || g_close_pass || (g_wm_phase && g_wm_phase != 3)) continue;
                unsigned k = 0;
                while (k < g_npsys && g_psys[k] != o) k++;
                if (k == g_npsys && k < MAX_PSYS) g_psys[g_npsys++] = o;
                continue;
            }
            if (o[118] == 7) {
                /* polygrids: solid ones with the solid models (Pass_PolyGrids_a), see-through ones
                   with the see-through world models (translucent list); never in the close pass;
                   in a mirror only without flag2 0x8 (as Pass_PolyGrids_a) */
                uint32_t of = *(const uint32_t *)(o + 40);
                if (!(of & 1) || g_close_pass || !ok_ptr(o, 0x190)) continue;
                if (g_in_mirror && (*(const uint32_t *)(o + 44) & 0x8)) continue;
                if (g_wm_phase && g_wm_phase != (o[59] == 255 ? 2 : 4)) continue;
                draw_polygrid(o);
                continue;
            }
            /* type 9 = container (water, lava...): a world model to draw, as the original
               (d3d.ren type table 0x10046058 gives it the world-model handler 0x100305e0) */
            int is_wm = o[118] == 2 || o[118] == 9;
            /* As the original (d3d.ren 0x10030aa0, Pass_WorldModels): a world model whose first
               polygon's surface has flag 0x8 goes to the translucent list, whatever the object's
               colour or alpha (the water's drawn copy is colour 0 0 0 alpha 255); test 65's
               alpha < 255 rule picked the server's copy and drew the client's solid. */
            int wm_trans = is_wm && wm_see_through(o);
            {
                /* As the original (d3d.ren 0x10036337): in a mirror, objects flagged 0x400 are drawn
                   even when hidden - the player's own body. The first-person weapon and other
                   "really close" (0x40) objects stay out of reflections. */
                uint32_t of = *(const uint32_t *)(o + 40);
                if (g_in_mirror) { if (!(of & 0x401) || (of & 0x40)) continue; }
                else if (!(of & 1)) continue;
                if (of & 0x1000) continue;        /* the original's walk skips these too */
                if (!g_in_mirror && !is_wm) {
                    int close = (of & 0x40) != 0;
                    if (close != g_close_pass) { if (close) g_close_seen++; continue; }
                }
                /* phases: 1 = world models only, 2 = everything else (see w3d_render_scene) */
                /* see-through world models (first polygon's surface flag 0x8, as the original's
                   0x10030b08 sends them to VS_WORLDMODELS_TRANSLUCENT) go with the see-through
                   pass; the server's copy never gets here (node_list_end) */
                /* world models are never part of the close pass (it redraws the see-through phase
                   over a cleared depth buffer for the weapon: the water showed through walls) */
                if (is_wm && g_close_pass) continue;
                /* Mirrors on see-through world models are collected here in phase 1 (before
                   draw_mirrors), though the model is drawn in phase 4: collected only when drawn,
                   they came after the mirror pass and the glass, left out of the normal pass,
                   showed black (R1M1's mirror, whose world model's first surface is 0x00400108;
                   broken since test 69 moved see-through world models to phase 4). */
                if (g_wm_phase == 1 && is_wm && wm_trans && !g_in_mirror) {
                    const uint8_t *wd = *(const uint8_t **)(o + 320);
                    const uint8_t *wbsp = (wd && ok_ptr(wd, 8)) ? *(const uint8_t **)(wd + 4) : NULL;
                    if (wbsp && wbsp != bsp && ok_ptr(wbsp, 0x70)) {
                        const float *ma = (const float *)(o + 324);
                        mirror_collect(wbsp, (g_door_xform && ok_ptr(ma, 64) && ma[15] == 1.0f) ? ma : NULL);
                    }
                }
                if (g_wm_phase == 1 && !(is_wm && !wm_trans)) continue;
                if (g_wm_phase == 2 && is_wm) continue;
                /* 3 = see-through models (and the effects collected for later), 4 = see-through
                   world models after them, as the original: Pass_TranslucentModels (row 8 of
                   render-state-map.md) comes before DrawTranslucentWorldModels (row 13). Mixed in
                   one pass, the crystal ball could be drawn after the pillars and cover them. */
                if (g_wm_phase == 3 && is_wm) continue;
                /* 5 = the solid part of see-through world models, before 3 (draw_see_through) */
                if (g_wm_phase >= 4 && !(is_wm && wm_trans)) continue;
                {   /* 2 = solid models, 3 = see-through models (colour alpha < 255) and effects */
                    int solid_model = o[118] == 1 && o[59] == 255;
                    if (!is_wm && g_wm_phase == 2 && !solid_model) continue;
                    if (!is_wm && g_wm_phase == 3 && solid_model) continue;
                }
            }
            if (o[118] == 3 || o[118] == 8 || o[118] == 10) {
                if (g_nsprites < MAX_SPRITES) g_sprites[g_nsprites++] = o;
                continue;
            }
            if (o[118] == 1) {
                g_model_node_poly = g_objs[at].poly;
                tm_go(TM_MODELS);
                /* bit 2 of the model flags marks the server's copy of an object (no texture) */
                if (g_models_on && !(*(const uint32_t *)(o + 360) & 4) && draw_model(o, &g_model_tris)) g_models_drawn++;
                g_model_node_poly = NULL;
                tm_go(TM_WALK);
                continue;
            }
            const uint8_t *wd = *(const uint8_t **)(o + 320);
            if (!wd || !ok_ptr(wd, 8)) continue;
            const uint8_t *wbsp = *(const uint8_t **)(wd + 4);
            if (!wbsp || wbsp == bsp || !ok_ptr(wbsp, 0x70)) continue;
            tm_go(TM_SHAPES);
            {
                const float *ma = (const float *)(o + 324);
                if (!wm_trans)   /* see-through ones were collected in phase 1 */
                    mirror_collect(wbsp, (g_door_xform && ok_ptr(ma, 64) && ma[15] == 1.0f) ? ma : NULL);
            }
            /* +324: 4x4 row-major transform from the stored geometry to where the object is now
               (+388 holds its inverse). The engine does not move the geometry itself. */
            const float *a = (const float *)(o + 324);
            const float *bmn, *bmx; int bounded = cull_now() && shape_bounds(wbsp, &bmn, &bmx);
            if (g_door_xform && ok_ptr(a, 64) && a[15] == 1.0f) {
                float m[16];
                for (int r = 0; r < 4; r++)
                    for (int c = 0; c < 4; c++) m[c * 4 + r] = a[r * 4 + c];
                if (bounded && box_out(bmn, bmx, m)) { tm_go(TM_WALK); continue; }
                static int moved_logged;
                if (moved_logged < 8 && (fabsf(a[3]) > 1.0f || fabsf(a[7]) > 1.0f || fabsf(a[11]) > 1.0f || a[0] < 0.999f)) {
                    moved_logged++;
                    g_log("world model %p moved: offset (%.1f %.1f %.1f), x axis (%.3f %.3f %.3f)",
                          (const void *)o, a[3], a[7], a[11], a[0], a[4], a[8]);
                }
                glMatrixMode(GL_MODELVIEW);
                glPushMatrix();
                glMultMatrixf(m);
                if (wm_trans) draw_see_through(o, world, wbsp, drawn, lit);
                else draw_bsp(world, wbsp, drawn, lit);
                glPopMatrix();
            } else {
                if (bounded && box_out(bmn, bmx, NULL)) { tm_go(TM_WALK); continue; }
                if (wm_trans) draw_see_through(o, world, wbsp, drawn, lit);
                else draw_bsp(world, wbsp, drawn, lit);
            }
            tm_go(TM_WALK);
            count++;
        }
    }
    tm_go(TM_PARTICLES);
    draw_particle_systems();
    tm_go(tm_was);
    return count;
}



/* Draw mode 2: the engine hands over a list of objects to draw without a level
   (e.g. the character-select screen). SceneDesc +0xe0 objects[] / +0xe4 count. */
static void set_camera(const uint8_t *desc, float aspect);
static void viewport_for(const int *r, int gw, int gh, int ww, int wh, int *x, int *y, int *w, int *h);

/* ------------------------------------------------------------ skybox
   Render table +0xf4 hands the renderer six textures (copied, d3d.ren 0x10020a00; at character
   select TEXTURES\SKYBOX\SKY_DN, _LF, _FR, _RT, _BK, _UP) and +0xf8 switches the box on
   (0x10020a20 -> 0x10166fac). While it is on, the original (RenderSceneBody 0x1001c270) builds a
   box of 12 triangles (0x1001dc90: x and z +-2, y +-1.25, UVs inset by 1/256) and draws it
   centred on the camera in world axes, two triangles per texture in that order, white, with depth
   test, depth writes and fog off (0x1001e2d0): in draw mode 2 before the objects, in draw mode 1
   after the sky and before the level. Here the box is scaled up about the eye (the picture is
   the same) so it stays clear of the near plane. */
static void *g_skybox_tex[6];
static int g_skybox_on;
void w3d_set_skybox(void *const *tex6)
{
    for (int i = 0; i < 6; i++) g_skybox_tex[i] = (tex6 && ok_ptr(tex6, 24)) ? tex6[i] : NULL;
}
int  w3d_skybox_is_on(void) { return g_skybox_on; }
void w3d_skybox_enable(int on) { g_skybox_on = on & 0xff; }
static const float k_skybox[12][3][5] = {
    {{-2.0f, -1.25f, -2.0f, 0.0039f, 0.9961f}, {-2.0f, -1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}},
    {{-2.0f, -1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, 2.0f, 0.9961f, 0.0039f}, {2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}},
    {{-2.0f, -1.25f, -2.0f, 0.0039f, 0.9961f}, {-2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {-2.0f, -1.25f, 2.0f, 0.9961f, 0.9961f}},
    {{-2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {-2.0f, -1.25f, 2.0f, 0.9961f, 0.9961f}, {-2.0f, 1.25f, 2.0f, 0.9961f, 0.0039f}},
    {{-2.0f, -1.25f, 2.0f, 0.0039f, 0.9961f}, {-2.0f, 1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, 2.0f, 0.9961f, 0.9961f}},
    {{-2.0f, 1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, 2.0f, 0.9961f, 0.9961f}, {2.0f, 1.25f, 2.0f, 0.9961f, 0.0039f}},
    {{2.0f, -1.25f, 2.0f, 0.0039f, 0.9961f}, {2.0f, 1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}},
    {{2.0f, 1.25f, 2.0f, 0.0039f, 0.0039f}, {2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}, {2.0f, 1.25f, -2.0f, 0.9961f, 0.0039f}},
    {{2.0f, -1.25f, -2.0f, 0.0039f, 0.9961f}, {2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {-2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}},
    {{2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {-2.0f, -1.25f, -2.0f, 0.9961f, 0.9961f}, {-2.0f, 1.25f, -2.0f, 0.9961f, 0.0039f}},
    {{-2.0f, 1.25f, 2.0f, 0.0039f, 0.9961f}, {-2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {2.0f, 1.25f, 2.0f, 0.9961f, 0.9961f}},
    {{-2.0f, 1.25f, -2.0f, 0.0039f, 0.0039f}, {2.0f, 1.25f, 2.0f, 0.9961f, 0.9961f}, {2.0f, 1.25f, -2.0f, 0.9961f, 0.0039f}}
};
static void draw_skybox(void)
{
    if (!g_skybox_on) return;
    static int logged;
    const float S = 100.0f;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4f(1, 1, 1, 1);
    int faces = 0;
    for (int f = 0; f < 6; f++) {
        uint8_t *sh = (uint8_t *)g_skybox_tex[f];
        if (!sh || !ok_ptr(sh, 0x14)) continue;
        w3d_bind_texture(sh, 0);
        const Tex *t = *(Tex *const *)(sh + 0x10);
        if (!t || !t->id) continue;
        glBindTexture(GL_TEXTURE_2D, t->id);
        glBegin(GL_TRIANGLES);
        for (int k = 0; k < 2; k++)
            for (int v = 0; v < 3; v++) {
                const float *p = k_skybox[f * 2 + k][v];
                glTexCoord2f(p[3], p[4]);
                glVertex3f(g_cam_pos[0] + S * p[0], g_cam_pos[1] + S * p[1], g_cam_pos[2] + S * p[2]);
            }
        glEnd();
        faces++;
    }
    if (logged < 2) { logged++; g_log("skybox: %d of 6 faces drawn", faces); }
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
}

/* Everything in an object list but the models: line systems (normal, then added ones), canvases, sprites, as
   DrawScenePasses 0x1002bdc0 and DrawClosePass 0x1002b9a0 order them. close: the objects with flag 0x40. */
static unsigned list_effects(const uint8_t *const *objs, uint32_t n, int close)
{
    static const struct { uint8_t type; int added; } kind[4] = { { 8, 0 }, { 8, 1 }, { 10, -1 }, { 3, -1 } };
    unsigned first = g_spr_first;
    g_spr_first = g_nsprites;
    for (int k = 0; k < 4; k++)
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t *o = objs[i];
            if (!o || !ok_ptr(o, 0x160) || o[118] != kind[k].type) continue;
            uint32_t of = *(const uint32_t *)(o + 40);
            if (((of & 0x40) != 0) != close) continue;
            if (kind[k].added >= 0 && ((of & 0x10) != 0) != kind[k].added) continue;
            if (g_nsprites < MAX_SPRITES) g_sprites[g_nsprites++] = o;
        }
    g_in_list = 1;
    unsigned d = draw_sprites();
    g_in_list = 0;
    g_spr_first = first;
    /* the models' state back */
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_2D);
    return d;
}

static int draw_object_list(const uint8_t *desc, int gw, int gh, int ww, int wh)
{
    const uint8_t *const *objs = *(const uint8_t *const *const *)(desc + 0xe0);
    uint32_t n = *(const uint32_t *)(desc + 0xe4);
    if (!objs || !n || n > 4096 || !ok_ptr(objs, n * 4)) return 0;
    int vx, vy, vw, vh;
    viewport_for((const int *)(desc + 0xa8), gw, gh, ww, wh, &vx, &vy, &vw, &vh);
    glViewport(vx, vy, vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, vy, vw, vh);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    const int *vr = (const int *)(desc + 0xa8);
    float aspect = (vr[3] - vr[1]) > 0 ? (float)(vr[2] - vr[0]) / (float)(vr[3] - vr[1]) : 0;
    cam_note_rect(desc);
    set_camera(desc, aspect);
    draw_skybox();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    g_model_light = 0.9f;
    unsigned drawn = 0, tris = 0;
    /* Lighting as the original's draw mode 2 (RenderSceneBody 0x1001c270): no world (no light
       grid), the scene's light scale and adds, and every light object in the list as a dynamic
       light (type handler 0x10027410 -> AddDynLight 0x10027460: all but flag 0x20, at most 40;
       range checked per model). The intermission's white, red, green and blue lights colour the
       player this way. */
    const uint8_t *save_world = g_cur_world, *save_desc = g_cur_desc;
    g_cur_world = NULL; g_cur_desc = desc;
    g_ndl = 0;
    if (g_dlights_on)
        for (uint32_t i = 0; i < n && g_ndl < 40; i++) {
            const uint8_t *o = objs[i];
            if (!o || !ok_ptr(o, 0x144) || o[118] != 4) continue;
            uint32_t of = *(const uint32_t *)(o + 40);
            float r = *(const float *)(o + 0x140);
            if ((of & 0x20) || !(r > 0.0f) || r > 100000.0f) continue;
            DLight *L = &g_dl[g_ndl++];
            memcpy(L->p, o + 64, 12); L->r = r; L->fl = of;
            for (int k = 0; k < 3; k++) L->c[k] = (2.0f * o[56 + k] - 255.0f) / 255.0f;
        }
    /* As the original's model handler (d3d.ren 0x1002b6a0): alpha 255 -> VS_MODELS, drawn in
       Pass_SolidModels; anything else -> VS_MODELS_TRANSLUCENT, drawn after the solid scene
       (Pass_TranslucentModels, blended, no depth writes). Character select's see-through heads
       came before the avatar cube in list order, and the cube covered them. */
    /* "Really close" objects (flag 0x40) go last and in another order: line systems before see-through
       models. The information panel's black backdrop is such a line system (a black quad, cshell
       0x200a4d60), and its crystal ball a see-through model in front of it. Until test 92 only the models
       were drawn, so the level showed through. */
    unsigned fx = 0;
    glDisable(GL_FOG);
    for (int pass = 0; pass < 3; pass++) {          /* solid; see-through; see-through and close */
        if (pass == 2) { fx += list_effects(objs, n, 0); fx += list_effects(objs, n, 1); }
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t *o = objs[i];
            if (!o || !ok_ptr(o, 0x190) || o[118] != 1) continue;
            if ((o[59] == 255 ? 0 : *(const uint32_t *)(o + 40) & 0x40 ? 2 : 1) != pass) continue;
            if (draw_model(o, &tris)) drawn++;
        }
    }
    g_cur_world = save_world; g_cur_desc = save_desc;
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    static int logged;
    if (logged < 3) { logged++; g_log("object list: %u objects, %u models drawn (%u triangles), %u effects, %d lights", n, drawn, tris, fx, g_ndl); }
    return 1;
}



/* ------------------------------------------------------------ fog */
/* The sky is fogged whenever the level is, only at distances of its own: the original's DrawSky (d3d.ren 0x1001eed0)
   sets SkyFogNearZ / SkyFogFarZ and never looks at SkyFog, which exists only in cshell. SkyFog 0 therefore means
   "keep the sky's distances as they were" (cshell 0x200d2aa0 doesn't send new ones), not "no fog": cutscene scripts
   change the level's fog that way ("fog_fade 1 on 1 4000 22 99 46 off"). No fog when near = far (0x1001f230). */
typedef struct { int on; float nearz, farz, sky_near, sky_far, rgb[3]; } Fog;
static Fog g_fog;
int g_fog_setting = 1;        /* [Display] Fog */
/* What a level's view starts as. The game has the screen cleared every frame to a colour it passes along (r_Clear's third
   argument, d3d.ren 0x1001bd00), and cshell makes that the fog's (0x200d2aa0, 0x200e2c30). A level without a sky, or with
   gaps in it, shows it there. 0..1; once a frame, before the level.
   Most levels aren't cleared at all (cshell 0x200cd910): a gap in the sky, such as the slit round the box of Midway 1,
   then keeps what the frames before left there, so it goes unseen. Here every frame starts anew, and black would show
   as a bar. So a frame the game didn't clear starts from the fog's colour, which is what the sky's rim has. */
float w3d_clear_rgb[3]; int w3d_clear_due, w3d_clear_asked;
static void fog_apply(int sky, int black)
{
    if (!g_fog.on) { glDisable(GL_FOG); return; }
    float c[4] = { black ? 0 : g_fog.rgb[0], black ? 0 : g_fog.rgb[1], black ? 0 : g_fog.rgb[2], 1 };
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, sky ? g_fog.sky_near : g_fog.nearz);
    glFogf(GL_FOG_END, sky ? g_fog.sky_far : g_fog.farz);
    glFogfv(GL_FOG_COLOR, c);
    glHint(GL_FOG_HINT, GL_NICEST);
}

/* Sky: SceneDesc +0xa0 objects[] / +0xa4 count are the sky's world models, built in a
   separate box in the level. +0x70 / +0x7c hold that box's min / max. They are drawn first,
   seen from the box's centre with the player's view direction; the level's sky surfaces
   are left out, so the sky shows through them. */
int g_sky_parallax = 1;      /* [Renderer] SkyParallax */
static unsigned draw_sky(const uint8_t *desc, const uint8_t *world, float aspect)
{
    const uint8_t *const *objs = *(const uint8_t *const *const *)(desc + 0xa0);
    uint32_t n = *(const uint32_t *)(desc + 0xa4);
    if (!g_sky_on || !objs || !n || n > 256 || !ok_ptr(objs, n * 4)) return 0;
    const float *mn = (const float *)(desc + 0x70), *mx = (const float *)(desc + 0x7c);
    float c[3]; int okbox = 1;
    for (int k = 0; k < 3; k++) { if (!(mx[k] > mn[k])) okbox = 0; c[k] = (mn[k] + mx[k]) * 0.5f; }
    if (!okbox) {           /* fall back to the average of the sky objects' positions */
        c[0] = c[1] = c[2] = 0; unsigned m = 0;
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t *o = objs[i];
            if (!o || !ok_ptr(o, 0x150)) continue;
            for (int k = 0; k < 3; k++) c[k] += ((const float *)(o + 64))[k];
            m++;
        }
        if (!m) return 0;
        for (int k = 0; k < 3; k++) c[k] /= (float)m;
    }
    /* The original (d3d.ren 0x100197d0) doesn't sit the sky camera at the box centre: it moves
       it between the two points at +0x88 / +0x94 in proportion to where the player is inside
       the level's bounding box (main BSP +0xe0 min / +0xec max). Near layers (clouds) shift
       against the far backdrop as the player moves: the sky's parallax. */
    {
        const float *p0 = (const float *)(desc + 0x88), *p1 = (const float *)(desc + 0x94);
        const float *cam = g_sky_mirror ? g_sky_mirror_eye : (const float *)(desc + 0xc4);
        const uint8_t *mb = world ? *(const uint8_t *const *)(world + 8) : NULL;
        if (g_sky_parallax && mb && ok_ptr(mb, 0xf8)) {
            const float *wmn = (const float *)(mb + 0xe0), *wmx = (const float *)(mb + 0xec);
            int ok = 1; float e[3];
            for (int k = 0; k < 3; k++) {
                float span = wmx[k] - wmn[k];
                if (!(span > 1.0f) || !(p1[k] >= p0[k] - 1e5f)) { ok = 0; break; }
                e[k] = p0[k] + (cam[k] - wmn[k]) / span * (p1[k] - p0[k]);
            }
            if (ok) memcpy(c, e, sizeof e);
        }
    }
    uint8_t d2[0xf0];
    memcpy(d2, desc, sizeof d2);
    memcpy(d2 + 0xc4, c, 12);
    set_camera(d2, aspect);
    if (g_sky_mirror) {     /* turned as the mirror's view is, about the sky camera */
        const float *m = g_sky_mirror; float r[16];
        memcpy(r, m, sizeof r);
        for (int k = 0; k < 3; k++) r[12 + k] = c[k] - (m[k] * c[0] + m[4 + k] * c[1] + m[8 + k] * c[2]);
        glMultMatrixf(r);
    }
    fog_apply(1, 0);
    unsigned drawn = 0, lit = 0, count = 0;
    GLboolean at = glIsEnabled(GL_ALPHA_TEST);
    glDisable(GL_ALPHA_TEST);
    if (g_sky_window) glDisable(GL_DEPTH_TEST);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    /* As the original (0x1001eed0): pieces are painted in list order with the depth buffer off,
       so later pieces cover earlier ones (the city goes over the clouds). Pieces whose first
       polygon is see-through (surface flag 0x8) blend; the rest are opaque. Inside a piece the
       original walks its BSP back to front and skips polygons facing away; here the depth
       buffer (cleared per piece) does the sorting and the facing test is done per polygon. */
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *o = objs[i];
        if (!o || !ok_ptr(o, 0x1c8) || o[118] != 2 || !(*(const uint32_t *)(o + 40) & 1)) continue;
        const uint8_t *wd = *(const uint8_t *const *)(o + 320);
        if (!wd || !ok_ptr(wd, 8)) continue;
        const uint8_t *wbsp = *(const uint8_t *const *)(wd + 4);
        if (!wbsp || !ok_ptr(wbsp, 0x70)) continue;
        uint32_t np = *(const uint32_t *)(wbsp + 0x50);
        uint8_t *const *pl = *(uint8_t *const *const *)(wbsp + 0x4c);
        int see_through = 0;
        if (np && pl && ok_ptr(pl, 4) && pl[0] && ok_ptr(pl[0], 0x18)) {
            const uint8_t *sf = *(const uint8_t *const *)(pl[0] + 0x14);
            if (sf && ok_ptr(sf, 0x50)) see_through = (*(const uint32_t *)(sf + 0x4c) & 0x8) != 0;
        }
        if (see_through) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        /* +324: the piece's transform (the original applies it to every vertex) */
        const float *a = (const float *)(o + 324);
        int xf = ok_ptr(a, 64) && a[15] == 1.0f;
        float eye[3] = { c[0], c[1], c[2] };
        if (xf) {       /* eye into the piece's space (rotation part is orthonormal) */
            float d0 = c[0] - a[3], d1 = c[1] - a[7], d2v = c[2] - a[11];
            eye[0] = a[0] * d0 + a[4] * d1 + a[8] * d2v;
            eye[1] = a[1] * d0 + a[5] * d1 + a[9] * d2v;
            eye[2] = a[2] * d0 + a[6] * d1 + a[10] * d2v;
            float m[16];
            for (int r = 0; r < 4; r++)
                for (int k = 0; k < 4; k++) m[k * 4 + r] = a[r * 4 + k];
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            glMultMatrixf(m);
        }
        if (g_sky_window) glDepthMask(GL_FALSE);      /* inside a portal: painted in order */
        else { glClear(GL_DEPTH_BUFFER_BIT); glDepthMask(see_through ? GL_FALSE : GL_TRUE); }
        unsigned before = drawn;
        g_cull_eye = eye;
        draw_bsp(world, wbsp, &drawn, &lit);
        g_cull_eye = NULL;
        if (xf) glPopMatrix();
        if (g_sky_log < 12 && !g_sky_window) {
            g_sky_log++;
            g_log("sky object %u/%u: flags %08x %s, %u polygons, %u facing the eye; eye (%.0f %.0f %.0f)",
                  i + 1, n, *(const uint32_t *)(o + 40), see_through ? "blended" : "opaque",
                  np, drawn - before, c[0], c[1], c[2]);
        }
        count++;
    }
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    if (at) glEnable(GL_ALPHA_TEST);
    glDisable(GL_FOG);
    if (!g_sky_window) glClear(GL_DEPTH_BUFFER_BIT);
    set_camera(desc, aspect);
    return count;
}

int w3d_render_scene(const uint8_t *desc, int gw, int gh, int ww, int wh)
{
    g_vp_w = gw; g_vp_h = gh;
    static int logged;
    if (!desc || !ok_ptr(desc, 0xf0)) return 0;
    uint8_t *ctx = *(uint8_t **)(desc + 0x34);
    uint8_t *world = (ctx && ok_ptr(ctx, 4)) ? *(uint8_t **)ctx : NULL;
    {
        static unsigned seen_modes;
        uint32_t mode = *(const uint32_t *)desc;
        unsigned key = (mode & 7) | (world ? 8 : 0) | (*(const uint32_t *)(desc + 0xe4) ? 16 : 0);
        if (!(seen_modes & (1u << key))) {
            seen_modes |= 1u << key;
            g_log("scene: first draw mode %u, world %s, object list %u, extra list %u",
                  mode, world ? "yes" : "no", *(const uint32_t *)(desc + 0xe4), *(const uint32_t *)(desc + 0xa4));
        }
    }
    {
        static unsigned fr;
        if ((++fr & 255) == 0) ok_ptr_flush();
    }
    g_frame_stamp++;
    gls_sync();
    if (*(const uint32_t *)desc == 2) return draw_object_list(desc, gw, gh, ww, wh);
    if (!world || !ok_ptr(world, 0xd0)) return 0;
    uint8_t *bsp = *(uint8_t **)(world + 0x08);
    if (!bsp || !ok_ptr(bsp, 0x70)) return 0;
    uint32_t npoly = *(uint32_t *)(bsp + 0x50);
    uint8_t **polys = *(uint8_t ***)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return 0;

    g_tm_cur = TM_OTHER; g_tm_at = tm_now(); g_tm_frames++;
    int vx, vy, vw, vh;
    viewport_for((const int *)(desc + 0xa8), gw, gh, ww, wh, &vx, &vy, &vw, &vh);
    g_line_px = g_line_scale && vh > 480 ? vh / 480.0f : 1.0f;
    glViewport(vx, vy, vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, vy, vw, vh);
    if (w3d_clear_due && g_fog_setting) {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        const float *from = !w3d_clear_asked && world && g_fog.on ? g_fog.rgb : w3d_clear_rgb;
        glClearColor(from[0], from[1], from[2], 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glClearColor(0, 0, 0, 1);
    }
    w3d_clear_due = 0;
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    {
        const int *vr = (const int *)(desc + 0xa8);
        float aspect = (vr[3] - vr[1]) > 0 ? (float)(vr[2] - vr[0]) / (float)(vr[3] - vr[1]) : 0;
        cam_note_rect(desc);
        set_camera(desc, aspect);
    }

    {   /* engine console variable "Saturate" (the original's lightmap x2 option) */
        /* read every frame: cutscenes fade fog in and out (the intro's portal sky), and reading
           it every 64 frames made the sky appear in steps */
        static int tick;
        {
            tick++;
            typedef void *(__cdecl *PFN_GetVar)(const char *);
            typedef float (__cdecl *PFN_VarFloat)(void *);
            PFN_GetVar gv = *(PFN_GetVar *)(g_rs + 0x24);
            PFN_VarFloat vf = *(PFN_VarFloat *)(g_rs + 0x28);
            void *v = gv ? gv("Saturate") : NULL;
            int sat = v && vf ? vf(v) >= 0.5f : 0;
            if (sat != g_saturate) g_log("Saturate %d", sat);
            g_saturate = sat;
            /* fog: the same console variables the original renderer reads */
#define CVAR(name, def) ((gv && vf && (v = gv(name)) != NULL) ? vf(v) : (def))
            Fog nf;
            nf.on = CVAR("FogEnable", 0) >= 0.5f;
            nf.nearz = CVAR("FogNearZ", 0); nf.farz = CVAR("FogFarZ", 2000);
            if (nf.nearz == nf.farz) nf.on = 0;
            nf.rgb[0] = CVAR("FogR", 0) / 255.0f; nf.rgb[1] = CVAR("FogG", 0) / 255.0f; nf.rgb[2] = CVAR("FogB", 0) / 255.0f;
            nf.sky_near = CVAR("SkyFogNearZ", 0); nf.sky_far = CVAR("SkyFogFarZ", 2000);
            /* chrome (environment map) variables; the game sets EnvMapEnable 1 */
            g_env_enable = CVAR("EnvMapEnable", 1) >= 0.5f;
            g_portals = CVAR("DrawPortals", 1) >= 0.5f;
            g_env_all = CVAR("EnvMapAll", 0) >= 0.5f;
            g_env_scale = CVAR("EnvScale", 1.0f);
            g_env_pan = CVAR("EnvPanSpeed", 0.0005f);
            if (!(g_env_scale > 0.001f)) g_env_scale = 1.0f;
            {   /* underwater research (18 Dec): the original's warble and tint variables and the
                   scene's light scale / add, logged whenever they change */
                float w[7] = { CVAR("WarbleWorld", 0), CVAR("ModelWarble", 0), CVAR("WarbleScale", 0.92f),
                               CVAR("WarbleSpeed", 25), CVAR("WorldWarbleScale", 16), CVAR("WorldWarbleSpeed", 90),
                               CVAR("TintModels", 1) };
                static float lastw[7] = { -1, -1, -1, -1, -1, -1, -1 };
                static uint8_t lastd[0x30];     /* +38..+67 (not +68, the frame time) */
                static float lastfov[2];
                static int nlog;
                const uint8_t *dl = desc + 0x38;     /* global light colour, direction, scale, ... */
                const float *fv = (const float *)(desc + 0xb8);
                if (nlog < 60 && (memcmp(w, lastw, sizeof w) || memcmp(dl, lastd, sizeof lastd) ||
                                  fv[0] != lastfov[0] || fv[1] != lastfov[1])) {
                    nlog++;
                    memcpy(lastw, w, sizeof w); memcpy(lastd, dl, sizeof lastd);
                    lastfov[0] = fv[0]; lastfov[1] = fv[1];
                    const float *f = (const float *)dl;
                    g_log("water vars: WarbleWorld %g ModelWarble %g WarbleScale %g WarbleSpeed %g WorldWarbleScale %g "
                          "WorldWarbleSpeed %g TintModels %g; scene +38 %g %g %g | +44 %g %g %g | +50 %g %g %g | "
                          "+5c %g %g %g; fov %g %g", w[0], w[1], w[2], w[3], w[4], w[5], w[6],
                          f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], fv[0], fv[1]);
                }
            }
#undef CVAR
            if (!g_fog_setting) nf.on = 0;
            static int fog_logged_tick = -1000;
            if ((nf.on != g_fog.on || nf.nearz != g_fog.nearz || nf.farz != g_fog.farz || nf.sky_near != g_fog.sky_near || nf.sky_far != g_fog.sky_far ||
                 nf.rgb[0] != g_fog.rgb[0] || nf.rgb[1] != g_fog.rgb[1] || nf.rgb[2] != g_fog.rgb[2]) &&
                tick - fog_logged_tick >= 64 && (fog_logged_tick = tick, 1))
                g_log("fog: %s, %.0f-%.0f, colour %.0f %.0f %.0f; sky %.0f-%.0f",
                      nf.on ? "on" : "off", nf.nearz, nf.farz, nf.rgb[0] * 255, nf.rgb[1] * 255, nf.rgb[2] * 255,
                      nf.sky_near, nf.sky_far);
            g_fog = nf;
        }
    }
    if (logged < 2) {
        logged++;
        g_log("render: world %p bsp %p, %u polygons; camera (%.1f %.1f %.1f) fov %.3f/%.3f; viewport %d,%d %dx%d",
              (void *)world, (void *)bsp, npoly, *(float *)(desc + 0xc4), *(float *)(desc + 0xc8), *(float *)(desc + 0xcc),
              *(float *)(desc + 0xb8), *(float *)(desc + 0xbc), vx, vy, vw, vh);
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);     /* culling once the winding is confirmed on screen */
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glColor4f(1, 1, 1, 1);

    {
        const int *vr = (const int *)(desc + 0xa8);
        float aspect = (vr[3] - vr[1]) > 0 ? (float)(vr[2] - vr[0]) / (float)(vr[3] - vr[1]) : 0;
        g_cur_desc = desc; g_cur_aspect = aspect; g_cur_world = world;
        tm_go(TM_SKY); unsigned ns = draw_sky(desc, world, aspect); tm_go(TM_OTHER);
        static int sky_logged;
        if (ns && sky_logged < 2) { sky_logged++; g_log("sky: %u objects", ns); }
    }
    if (g_skybox_on) {      /* after the sky, before the level (RenderSceneBody 0x1001c270) */
        draw_skybox();
        glColor4f(1, 1, 1, 1);
    }

    {   /* animated chrome pan (object flags2 0x20): the frame time, as the original 0x1001d4ed */
        float dt = *(const float *)(desc + 0x68);
        if (!(dt >= 0.0f)) dt = 0.001f;
        else if (dt > 0.5f) dt = 0.5f;
        g_env_anim += dt;
        if (g_env_anim > 1000.0f) g_env_anim -= 1000.0f;
    }

    unsigned drawn = 0, lit = 0;
    tm_go(TM_WALK);
    dlights_collect(bsp);
    fog_apply(0, 0);
    tm_go(TM_LEVEL);
    draw_bsp(world, bsp, &drawn, &lit);
    tm_go(TM_LIGHTS);
    if (g_ndl) {
        unsigned nl = dlights_world(bsp);
        static int dl_logged;
        if (nl && dl_logged < 4) { dl_logged++; g_log("dynamic lights: %u world polygon passes", nl); }
    }
    tm_go(TM_OTHER);
    g_models_drawn = g_model_tris = 0;
    g_model_light = g_saturate ? 1.0f : 0.75f;
    g_nsprites = 0;
    g_nmirrors = 0;
    mirror_collect(bsp, NULL);
    /* level and world models, then mirrors / portals (marked against the level only), then
       models and effects, so models near a portal or mirror sort against it correctly */
    g_close_pass = 0; g_close_seen = 0;
    g_wm_phase = 1;
    unsigned nobj = draw_world_models(world, bsp, &drawn, &lit);
    g_wm_phase = 2;
    nobj += draw_world_models(world, bsp, &drawn, &lit);
    draw_mirrors(world, bsp);
    fog_apply(0, 0);             /* it ends with the fog off; the see-through frame round a portal is fogged like the rest */
    if (world != g_decal_world) { decals_reset(); g_decal_world = world; g_env_frames = 0; }
    chrome_fallback();
    {   /* Pass_PolygonDecals: after the solid scene, before the see-through models */
        tm_go(TM_DECALS); unsigned nd = draw_decals(); tm_go(TM_OTHER);
        static int dl; if (nd && dl < 2) { dl++; g_log("decals: %u drawn", nd); }
    }
    g_wm_phase = 5;
    draw_world_models(world, bsp, &drawn, &lit);
    g_wm_phase = 3;
    nobj += draw_world_models(world, bsp, &drawn, &lit);
    g_wm_phase = 4;
    nobj += draw_world_models(world, bsp, &drawn, &lit);
    g_wm_phase = 0;
    /* Sprites get the fog's own colour, added ones too: the original has one fog colour for everything (0x1001f230), so
       far flames in a pale fog are white. Fading them to black made smudges of the blended ones, such as lens flares. */
    fog_apply(0, 0);
    tm_go(TM_SPRITES); unsigned nspr = draw_sprites(); tm_go(TM_OTHER);
    glDisable(GL_FOG);
    if (g_close_seen) {
        /* the close pass: fresh depth over the view, then the close models and effects */
        glEnable(GL_SCISSOR_TEST);
        glScissor(vx, vy, vw, vh);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);
        glEnable(GL_TEXTURE_2D);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f);
        glColor4f(1, 1, 1, 1);
        g_close_pass = 1;
        set_weapon_projection();
        g_nsprites = 0;
        fog_apply(0, 0);
        g_wm_phase = 2;
        nobj += draw_world_models(world, bsp, &drawn, &lit);
        g_wm_phase = 3;
        nobj += draw_world_models(world, bsp, &drawn, &lit);
        g_wm_phase = 0;
        fog_apply(0, 0);
        nspr += draw_sprites();
        glDisable(GL_FOG);
        g_close_pass = 0;
        restore_projection();
        static int close_logged;
        if (close_logged < 3) { close_logged++; g_log("close pass: %d close objects", g_close_seen); }
    }
    {   /* the scene's light add (+0x5c..+0x64: underwater blue, pickup flashes): as the original
           (d3d.ren 0x1001c5e9), a quad over the view in that colour added to the picture,
           depth off, after everything including the weapon */
        const float *la = (const float *)(desc + 0x5c);
        if (la[0] > 0.001f || la[1] > 0.001f || la[2] > 0.001f) {
            glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1, 0, 1, -1, 1);
            glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
            glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST); glDisable(GL_FOG);
            glDepthMask(GL_FALSE);
            glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
            glColor4f(la[0] > 1 ? 1 : la[0], la[1] > 1 ? 1 : la[1], la[2] > 1 ? 1 : la[2], 1);
            glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(1, 0); glVertex2f(1, 1); glVertex2f(0, 1); glEnd();
            glColor4f(1, 1, 1, 1);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_BLEND);
            glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST);
            glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix();
            static int la_logged;
            if (la_logged < 4) { la_logged++; g_log("light add: %.3f %.3f %.3f over the view", la[0], la[1], la[2]); }
        }
    }
    {
        static unsigned fr2, last = 0xffffffff;
        if (++fr2 % 600 == 0 && nspr != last) { last = nspr; g_log("sprites: %u drawn", nspr); }
    }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    {
        static unsigned frames, last_models = 0xffffffff;
        if (++frames % 600 == 0 && g_models_drawn != last_models) {
            last_models = g_models_drawn;
            g_log("models: %u drawn (%u triangles)", g_models_drawn, g_model_tris);
        }
    }
    g_seen_models += g_models_drawn; tm_go(TM_OTHER);
    if (logged == 2) { logged++; g_log("render: drew %u polygons, %u lightmapped, %u world models, %u models (%u triangles)", drawn, lit, nobj, g_models_drawn, g_model_tris); }
    return 1;
}
