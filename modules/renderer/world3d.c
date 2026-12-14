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
static uint8_t *g_rs;          /* engine RenderStruct */
static int g_invertRot;

typedef void *(__cdecl *PFN_GetTexture)(void *shared, void *out);
typedef void  (__cdecl *PFN_FreeTexture)(void *shared);
typedef uint8_t *(__cdecl *PFN_PalColours)(void *pal);

typedef struct { GLuint id; int w, h, alpha; } Tex;

void w3d_init(uint8_t *rs, void (*log)(const char *, ...), int invert_rotation)
{
    g_rs = rs; g_log = log; g_invertRot = invert_rotation;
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

static void set_camera(const uint8_t *desc)
{
    float fovx = *(const float *)(desc + 0xb8), fovy = *(const float *)(desc + 0xbc);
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
    set_camera(desc);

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

    GLuint bound = (GLuint)-1;
    unsigned drawn = 0;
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
        float iw = t ? 1.0f / t->w : 0, ih = t ? 1.0f / t->h : 0;
        glBegin(GL_TRIANGLE_FAN);
        const uint8_t *v = p + 0x48;
        for (unsigned k = 0; k < nv; k++, v += 24) {
            const float *pt = *(const float **)v;
            const float *uv = (const float *)(v + 4);
            glTexCoord2f(uv[0] * iw, uv[1] * ih);
            glVertex3f(pt[0], pt[1], pt[2]);
        }
        glEnd();
        drawn++;
    }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    if (logged == 2) { logged++; g_log("render: drew %u polygons", drawn); }
    return 1;
}
