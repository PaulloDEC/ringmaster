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
#include <string.h>
#include "world3d.h"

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
#define GL_ARRAY_BUFFER_ 0x8892
#define GL_STATIC_DRAW_ 0x88E4
static int g_horPlus;
static uint8_t *g_rs;          /* engine RenderStruct */
static int g_invertRot;

typedef void *(__cdecl *PFN_GetTexture)(void *shared, void *out);
typedef void  (__cdecl *PFN_FreeTexture)(void *shared);
typedef uint8_t *(__cdecl *PFN_PalColours)(void *pal);

typedef struct { GLuint id; int w, h, alpha; } Tex;

void w3d_init(uint8_t *rs, void (*log)(const char *, ...), int invert_rotation, int hor_plus)
{
    g_rs = rs; g_log = log; g_invertRot = invert_rotation; g_horPlus = hor_plus;
    glActiveTex = (PFN_ActiveTex)(void *)wglGetProcAddress("glActiveTexture");
    glMultiTC2f = (PFN_MultiTC2f)(void *)wglGetProcAddress("glMultiTexCoord2f");
    glClientActiveTex = (PFN_ActiveTex)(void *)wglGetProcAddress("glClientActiveTexture");
    glGenBuffers_ = (PFN_GenBuffers)(void *)wglGetProcAddress("glGenBuffers");
    glDeleteBuffers_ = (PFN_GenBuffers)(void *)wglGetProcAddress("glDeleteBuffers");
    glBindBuffer_ = (PFN_BindBuffer)(void *)wglGetProcAddress("glBindBuffer");
    glBufferData_ = (PFN_BufferData)(void *)wglGetProcAddress("glBufferData");
    if (!glGenBuffers_ || !glDeleteBuffers_ || !glBindBuffer_ || !glBufferData_) glGenBuffers_ = NULL;
    g_log("GL vertex arrays: %s, buffers: %s", glClientActiveTex ? "yes" : "no", glGenBuffers_ ? "yes" : "no");
    g_log("GL multitexture: %s", glActiveTex && glMultiTC2f ? "yes" : "NO (lightmaps off)");
}

/* ------------------------------------------------------------ textures */
static int ok_ptr(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return 0;
    return (const uint8_t *)p + n <= (const uint8_t *)mi.BaseAddress + mi.RegionSize;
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
    int has_alpha = (flags & 2) && ok_ptr(am, (size_t)w * h / 2);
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
    Tex *t = calloc(1, sizeof *t);
    if (t) {
        t->w = w; t->h = h; t->alpha = has_alpha;
        glGenTextures(1, &t->id);
        glBindTexture(GL_TEXTURE_2D, t->id);
        glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        *slot = t;
    }
    free(rgba);
    if (ft) ft(shared);
}

void w3d_unbind_texture(void *shared)
{
    if (!shared) return;
    Tex **slot = (Tex **)((uint8_t *)shared + 0x10);
    if (*slot) {
        glDeleteTextures(1, &(*slot)->id);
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
typedef struct { void *shared; int lm; int first, count, polys; } Batch;
typedef struct { int built; GLuint vbo; Vtx *mem; Batch *b; int nb; } Mesh;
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
        free(g_lm.bsps[i].slots);
    }
    memset(&g_lm, 0, sizeof g_lm);
}

void w3d_forget_world(void) { lm_free(); }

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

/* Copy one lightmap into the atlas; returns 0 when out of space. */
static int lm_add(const uint8_t *d, LmSlot *out)
{
    int lw = d[0], lh = d[1];
    if (!g_lm.npages && !lm_new_page()) return 0;
    if (g_lm.x + lw > LM_PAGE) { g_lm.x = 0; g_lm.y += g_lm.shelf; g_lm.shelf = 0; }
    if (g_lm.y + lh > LM_PAGE && !lm_new_page()) return 0;
    static uint8_t rgb[256 * 256 * 3];
    const uint16_t *src = (const uint16_t *)(d + 2);
    for (int i = 0; i < lw * lh; i++) {
        uint16_t v = src[i];
        int R = v >> 11, G = (v >> 5) & 63, B = v & 31;
        rgb[i * 3 + 0] = (uint8_t)((R << 3) | (R >> 2));
        rgb[i * 3 + 1] = (uint8_t)((G << 2) | (G >> 4));
        rgb[i * 3 + 2] = (uint8_t)((B << 3) | (B >> 2));
    }
    glBindTexture(GL_TEXTURE_2D, g_lm.pages[g_lm.npages - 1]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, g_lm.x, g_lm.y, lw, lh, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    out->page = (uint16_t)(g_lm.npages - 1); out->x = (uint16_t)g_lm.x; out->y = (uint16_t)g_lm.y;
    out->w = (uint16_t)lw; out->h = (uint16_t)lh;
    g_lm.x += lw; if (lh > g_lm.shelf) g_lm.shelf = lh;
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
    double sa = (double)gw / gh, wa = (double)ww / wh;
    int fw = ww, fh = wh;
    if (wa > sa) fw = (int)(wh * sa + 0.5); else fh = (int)(ww / sa + 0.5);
    int fx = (ww - fw) / 2, fy = (wh - fh) / 2;
    double s = (double)fw / gw;
    *vx = fx + (int)(rect[0] * s + 0.5);
    *vw = (int)((rect[2] - rect[0]) * s + 0.5);
    *vh = (int)((rect[3] - rect[1]) * s + 0.5);
    *vy = fy + (int)((gh - rect[3]) * s + 0.5);   /* GL's y goes up */
}

static void set_camera(const uint8_t *desc, float aspect)
{
    float fovx = *(const float *)(desc + 0xb8), fovy = *(const float *)(desc + 0xbc);
    if (g_horPlus && aspect > 0.1f) {
        /* keep the vertical view a 4:3 screen would have, widen sideways */
        float ty43 = tanf(fovx * 0.5f) * 0.75f;
        fovy = 2.0f * atanf(ty43);
        fovx = 2.0f * atanf(ty43 * aspect);
    }
    float farz = *(const float *)(desc + 0xc0);
    const float *pos = (const float *)(desc + 0xc4);
    const float *q = (const float *)(desc + 0xd0);     /* x, y, z, w */
    if (!(farz > 10.0f && farz < 1e7f)) farz = 10000.0f;
    float nearz = 2.0f;
    float tx = tanf(fovx * 0.5f), ty = tanf(fovy * 0.5f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-nearz * tx, nearz * tx, -nearz * ty, nearz * ty, nearz, farz);

    float x = q[0], y = q[1], z = q[2], w = q[3];
    if (g_invertRot) { x = -x; y = -y; z = -z; }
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
typedef struct { uintptr_t shared; int lm; uint32_t idx; } PolyKey;
static int cmp_key(const void *a, const void *b)
{
    const PolyKey *x = a, *y = b;
    if (x->shared != y->shared) return x->shared < y->shared ? -1 : 1;
    if (x->lm != y->lm) return x->lm < y->lm ? -1 : 1;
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
        unsigned nv = *(uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256) continue;
        const LmSlot *ls = use_lm ? &bl->slots[i] : NULL;
        keys[nk].shared = (uintptr_t)(surf ? *(void **)(surf + 0x44) : NULL);
        keys[nk].lm = (ls && ls->w && !(sflags & 0x20)) ? ls->page : -1;   /* 0x20 = full bright */
        keys[nk].idx = i;
        nk++; ntri += nv - 2;
    }
    qsort(keys, nk, sizeof *keys, cmp_key);
    Vtx *vb = malloc(sizeof(Vtx) * ntri * 3 + 1);
    Batch *bt = malloc(sizeof(Batch) * (nk + 1));
    if (!vb || !bt) { free(vb); free(bt); free(keys); return; }
    int nb = 0; size_t nvtx = 0;
    float ig = 1.0f / g_lm.grid, ip = 1.0f / LM_PAGE;
    for (uint32_t k = 0; k < nk; k++) {
        if (!nb || bt[nb - 1].shared != (void *)keys[k].shared || bt[nb - 1].lm != keys[k].lm) {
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
        for (unsigned j = 1; j + 1 < nv; j++) {
            vb[nvtx++] = pv[0]; vb[nvtx++] = pv[j]; vb[nvtx++] = pv[j + 1];
        }
        bt[nb - 1].count = (int)nvtx - bt[nb - 1].first;
        bt[nb - 1].polys++;
    }
    free(keys);
    m->b = bt; m->nb = nb;
    if (glGenBuffers_ && nvtx) {
        glGenBuffers_(1, &m->vbo);
        glBindBuffer_(GL_ARRAY_BUFFER_, m->vbo);
        glBufferData_(GL_ARRAY_BUFFER_, (ptrdiff_t)(sizeof(Vtx) * nvtx), vb, GL_STATIC_DRAW_);
        glBindBuffer_(GL_ARRAY_BUFFER_, 0);
        free(vb);
    } else {
        m->mem = vb;
    }
}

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

/* Draw one BSP's polygons (level geometry or a world model's world-space copy). */
static void draw_bsp(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit)
{
    uint32_t npoly = *(const uint32_t *)(bsp + 0x50);
    uint8_t **polys = *(uint8_t ***)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return;
    BspLm *bl = lm_for_bsp(world, bsp, polys, npoly);
    LmSlot *slots = bl ? bl->slots : NULL;
    int use_lm = glActiveTex && glMultiTC2f && slots && g_lm.npages > 0;
    if (bl && glClientActiveTex && use_lm) {
        if (!bl->mesh.built) build_mesh(bl, polys, npoly, use_lm);
        if (bl->mesh.b) {
            set_lightmap_env();
            draw_mesh(&bl->mesh, drawn, lit);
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
        unsigned nv = *(uint16_t *)(p + 0x44);
        if (nv < 3 || nv > 256) continue;
        Tex *t = NULL;
        void *shared = surf ? *(void **)(surf + 0x44) : NULL;
        if (shared) t = *(Tex **)((uint8_t *)shared + 0x10);
        GLuint id = t ? t->id : 0;
        if (id != bound) {
            if (id) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, id); }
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

/* Objects hang off the level BSP's nodes (node +0x28: circular ObjectList {prev, next, object}).
   KPC object: +40 flags (1 = visible), +64 position, +76 rotation, +118 type (2 = world model);
   world model +320 -> WorldData {+4 BSP in world space at its original placement}. */
static unsigned draw_world_models(const uint8_t *world, const uint8_t *bsp, unsigned *drawn, unsigned *lit)
{
    static const uint8_t *seen[8192];
    memset(seen, 0, sizeof seen);
    unsigned count = 0;
    const uint8_t *nodes = *(const uint8_t **)(bsp + 0x10);
    uint32_t nn = *(const uint32_t *)(bsp + 0x14);
    if (!nodes || nn > 2000000 || !ok_ptr(nodes, (size_t)nn * 0x34)) return 0;
    for (uint32_t i = 0; i < nn; i++) {
        const uint8_t *head = *(const uint8_t **)(nodes + (size_t)i * 0x34 + 0x28);
        if (!head) continue;
        const uint8_t *cur = *(const uint8_t **)head;
        for (int guard = 0; cur && cur != head && guard < 4096; guard++, cur = *(const uint8_t **)cur) {
            const uint8_t *o = *(const uint8_t **)(cur + 8);
            if (!o || o[118] != 2 || !(*(const uint32_t *)(o + 40) & 1)) continue;
            unsigned h = (unsigned)(((uintptr_t)o >> 3) * 2654435761u) & 8191;
            while (seen[h] && seen[h] != o) h = (h + 1) & 8191;
            if (seen[h] == o) continue;
            seen[h] = o;
            const uint8_t *wd = *(const uint8_t **)(o + 320);
            if (!wd || !ok_ptr(wd, 8)) continue;
            const uint8_t *wbsp = *(const uint8_t **)(wd + 4);
            if (!wbsp || wbsp == bsp || !ok_ptr(wbsp, 0x70)) continue;
            /* +324: 4x4 row-major transform from the stored geometry to where the object is now
               (+388 holds its inverse). The engine does not move the geometry itself. */
            const float *a = (const float *)(o + 324);
            if (g_door_xform && ok_ptr(a, 64) && a[15] == 1.0f) {
                float m[16];
                for (int r = 0; r < 4; r++)
                    for (int c = 0; c < 4; c++) m[c * 4 + r] = a[r * 4 + c];
                static int moved_logged;
                if (moved_logged < 8 && (fabsf(a[3]) > 1.0f || fabsf(a[7]) > 1.0f || fabsf(a[11]) > 1.0f || a[0] < 0.999f)) {
                    moved_logged++;
                    g_log("world model %p moved: offset (%.1f %.1f %.1f), x axis (%.3f %.3f %.3f)",
                          (const void *)o, a[3], a[7], a[11], a[0], a[4], a[8]);
                }
                glMatrixMode(GL_MODELVIEW);
                glPushMatrix();
                glMultMatrixf(m);
                draw_bsp(world, wbsp, drawn, lit);
                glPopMatrix();
            } else {
                draw_bsp(world, wbsp, drawn, lit);
            }
            count++;
        }
    }
    return count;
}


int w3d_render_scene(const uint8_t *desc, int gw, int gh, int ww, int wh)
{
    static int logged;
    if (!desc || !ok_ptr(desc, 0xf0)) return 0;
    uint8_t *ctx = *(uint8_t **)(desc + 0x34);
    uint8_t *world = (ctx && ok_ptr(ctx, 4)) ? *(uint8_t **)ctx : NULL;
    if (!world || !ok_ptr(world, 0xd0)) return 0;
    uint8_t *bsp = *(uint8_t **)(world + 0x08);
    if (!bsp || !ok_ptr(bsp, 0x70)) return 0;
    uint32_t npoly = *(uint32_t *)(bsp + 0x50);
    uint8_t **polys = *(uint8_t ***)(bsp + 0x4c);
    if (!npoly || npoly > 1000000 || !ok_ptr(polys, npoly * 4)) return 0;

    int vx, vy, vw, vh;
    viewport_for((const int *)(desc + 0xa8), gw, gh, ww, wh, &vx, &vy, &vw, &vh);
    glViewport(vx, vy, vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, vy, vw, vh);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    {
        const int *vr = (const int *)(desc + 0xa8);
        float aspect = (vr[3] - vr[1]) > 0 ? (float)(vr[2] - vr[0]) / (float)(vr[3] - vr[1]) : 0;
        set_camera(desc, aspect);
    }

    {   /* engine console variable "Saturate" (the original's lightmap x2 option) */
        static int tick;
        if ((tick++ & 63) == 0) {
            typedef void *(__cdecl *PFN_GetVar)(const char *);
            typedef float (__cdecl *PFN_VarFloat)(void *);
            PFN_GetVar gv = *(PFN_GetVar *)(g_rs + 0x24);
            PFN_VarFloat vf = *(PFN_VarFloat *)(g_rs + 0x28);
            void *v = gv ? gv("Saturate") : NULL;
            int sat = v && vf ? vf(v) >= 0.5f : 0;
            if (sat != g_saturate) g_log("Saturate %d", sat);
            g_saturate = sat;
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

    unsigned drawn = 0, lit = 0;
    draw_bsp(world, bsp, &drawn, &lit);
    unsigned nobj = draw_world_models(world, bsp, &drawn, &lit);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    if (logged == 2) { logged++; g_log("render: drew %u polygons, %u lightmapped, %u world models", drawn, lit, nobj); }
    return 1;
}
