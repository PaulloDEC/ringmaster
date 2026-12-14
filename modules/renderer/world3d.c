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
typedef struct { uint16_t page, x, y, w, h; } LmSlot;
typedef struct {
    const uint8_t *world, *bsp;
    uint32_t npoly;
    LmSlot *slots;          /* per polygon; w == 0: no lightmap */
    GLuint *pages; int npages;
    float grid;
} LmCache;
static LmCache g_lm;

static void lm_free(void)
{
    if (g_lm.pages) { glDeleteTextures(g_lm.npages, g_lm.pages); free(g_lm.pages); }
    free(g_lm.slots);
    memset(&g_lm, 0, sizeof g_lm);
}

void w3d_forget_world(void) { lm_free(); }

static void lm_build(const uint8_t *world, const uint8_t *bsp, uint8_t **polys, uint32_t npoly)
{
    lm_free();
    g_lm.world = world; g_lm.bsp = bsp; g_lm.npoly = npoly;
    g_lm.grid = *(const float *)(world + 0x04);
    if (!(g_lm.grid > 1.0f && g_lm.grid < 256.0f)) g_lm.grid = 20.0f;
    g_lm.slots = calloc(npoly, sizeof(LmSlot));
    if (!g_lm.slots || !glActiveTex) return;
    /* shelf packing */
    int page = 0, x = 0, y = 0, shelf = 0, used = 0;
    uint8_t *rgb = calloc((size_t)LM_PAGE * LM_PAGE, 3);
    GLuint ids[64]; int nids = 0;
    if (!rgb) return;
    for (uint32_t i = 0; i < npoly; i++) {
        uint8_t *p = polys[i];
        if (!p) continue;
        const uint8_t *d = *(const uint8_t **)(p + 0x38);
        if (!d || !ok_ptr(d, 2)) continue;
        int lw = d[0], lh = d[1];
        if (lw == 0 || lh == 0 || !ok_ptr(d, 2 + (size_t)lw * lh * 2)) continue;
        if (x + lw > LM_PAGE) { x = 0; y += shelf; shelf = 0; }
        if (y + lh > LM_PAGE) {                      /* page full: upload, start the next */
            if (nids >= 64) break;
            glGenTextures(1, &ids[nids]);
            glBindTexture(GL_TEXTURE_2D, ids[nids]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, LM_PAGE, LM_PAGE, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
            nids++; page++; x = y = shelf = 0;
            memset(rgb, 0, (size_t)LM_PAGE * LM_PAGE * 3);
        }
        const uint16_t *src = (const uint16_t *)(d + 2);
        for (int r = 0; r < lh; r++)
            for (int c = 0; c < lw; c++) {
                uint16_t v = src[r * lw + c];
                uint8_t *o = rgb + ((size_t)(y + r) * LM_PAGE + x + c) * 3;
                int R = v >> 11, G = (v >> 5) & 63, B = v & 31;
                o[0] = (uint8_t)((R << 3) | (R >> 2)); o[1] = (uint8_t)((G << 2) | (G >> 4)); o[2] = (uint8_t)((B << 3) | (B >> 2));
            }
        g_lm.slots[i].page = (uint16_t)page; g_lm.slots[i].x = (uint16_t)x; g_lm.slots[i].y = (uint16_t)y;
        g_lm.slots[i].w = (uint16_t)lw; g_lm.slots[i].h = (uint16_t)lh;
        x += lw; if (lh > shelf) shelf = lh;
        used++;
    }
    if (nids < 64) {
        glGenTextures(1, &ids[nids]);
        glBindTexture(GL_TEXTURE_2D, ids[nids]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, LM_PAGE, LM_PAGE, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
        nids++;
    }
    free(rgb);
    g_lm.pages = malloc(sizeof(GLuint) * nids);
    if (g_lm.pages) { memcpy(g_lm.pages, ids, sizeof(GLuint) * nids); g_lm.npages = nids; }
    g_log("lightmaps: %d of %u polygons, %d atlas page(s), grid %.1f", used, npoly, nids, g_lm.grid);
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

    if (g_lm.world != world || g_lm.bsp != bsp || g_lm.npoly != npoly) lm_build(world, bsp, polys, npoly);
    int use_lm = glActiveTex && glMultiTC2f && g_lm.slots && g_lm.npages > 0;
    if (use_lm) {
        glActiveTex(GL_TEXTURE1_);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glActiveTex(GL_TEXTURE0_);
    }

    GLuint bound = (GLuint)-1; int lm_bound = -2;
    unsigned drawn = 0, lit = 0;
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
        const LmSlot *ls = use_lm ? &g_lm.slots[i] : NULL;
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
        else lit++;
        drawn++;
    }
    if (use_lm) { glActiveTex(GL_TEXTURE1_); glDisable(GL_TEXTURE_2D); glActiveTex(GL_TEXTURE0_); }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    if (logged == 2) { logged++; g_log("render: drew %u polygons, %u lightmapped", drawn, lit); }
    return 1;
}
