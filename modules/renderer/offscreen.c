/* Ringmaster renderer: 3D resolution and antialiasing (docs/resolution-plan.md).
 *
 * The 3D views are drawn into a picture of their own (a framebuffer object) of any size and scaled to
 * the window before the 2D layer goes on top, so menus, HUD and text keep the window's full
 * resolution. At exactly the window's size nothing is gained by it, and the views are drawn straight
 * into the window as before.
 *   larger  -> each screen pixel is the exact average of the area it covers
 *   smaller -> enlarged with the 2D layer's filters: smooth (sharp-edged cubic) or crisp pixels
 * Antialiasing: the views are drawn into a second, multisampled picture of the same size, resolved into the
 * first at the end. Used at the window's own size too. (Not through the window's pixel format: that can be
 * set only once, and would not combine with a size.)
 * Two such pictures: one for the levels, and, when that is smaller than the window, one of the window's size for
 * views laid over a menu page's or panel's own artwork, which must stay as sharp as the page around them.
 * Dithering: the picture has 10 bits a colour (the same memory as 8) and is dithered to the window's 8, so dark fog
 * and shading have no visible steps. The original asked Direct3D for dithering too. Used at the window's own size as well.
 * If the driver refuses, fewer samples are tried, then smaller sizes, then none.
 */
#include <windows.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "offscreen.h"
#include "res3d.h"
#include "rmgl.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#define FB 0x8D40            /* GL_FRAMEBUFFER */
#define RB 0x8D41            /* GL_RENDERBUFFER */

typedef void (APIENTRY *PFN_Gen)(GLsizei, GLuint *);
typedef void (APIENTRY *PFN_Del)(GLsizei, const GLuint *);
typedef void (APIENTRY *PFN_Bind)(GLenum, GLuint);
typedef void (APIENTRY *PFN_RbStore)(GLenum, GLenum, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_FbRb)(GLenum, GLenum, GLenum, GLuint);
typedef void (APIENTRY *PFN_FbTex)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef GLenum (APIENTRY *PFN_Status)(GLenum);
typedef void (APIENTRY *PFN_RbStoreMs)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_Blit)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
static PFN_Gen gen_fb, gen_rb; static PFN_Del del_fb, del_rb; static PFN_Bind bind_fb, bind_rb;
static PFN_RbStore rb_store; static PFN_FbRb fb_rb; static PFN_FbTex fb_tex; static PFN_Status fb_status;
static PFN_RbStoreMs rb_store_ms; static PFN_Blit fb_blit;     /* may be missing: no antialiasing */

static void (*g_log)(const char *, ...);
static char g_spec[32] = "100";
static int g_filter = 1;
static int g_loaded;                 /* 0 not looked, 1 usable, -1 not */
typedef struct {
    GLuint fb, ds, tex;
    GLuint msfb, msc;                /* antialiasing: the picture drawn to (then ds belongs to it) */
    int got;                         /* samples it has */
    int fine;                        /* 10 bits a colour, to be dithered */
    int w, h;                        /* its size; 0 = none made */
    int forw, forh;                  /* the window it was made for */
    int direct;                      /* no picture for this window (its own size, or refused) */
} Pic;
static Pic g_pic[2], *g_p = g_pic;   /* 0: levels; 1: views on a page, when 0 is smaller than the window */
static int g_aa;                     /* samples asked for */
static int g_dither;
static GLuint g_plain; static int g_plain_state;     /* same size, dithered */
static GLuint g_copy;
static int g_copyw, g_copyh;
static int g_active, g_windrawn;     /* this frame: views are going into the picture; the window holds 3D already */
static int g_lastw, g_lasth, g_lastaa;
static GLuint g_shrink; static int g_shrink_n, g_shrink_d; static GLint g_loc[4];

static int load(void)
{
    if (g_loaded) return g_loaded > 0;
    g_loaded = -1;
#define G(v, t, n) v = (t)(void *)wglGetProcAddress(n)
    G(gen_fb, PFN_Gen, "glGenFramebuffers"); G(del_fb, PFN_Del, "glDeleteFramebuffers"); G(bind_fb, PFN_Bind, "glBindFramebuffer");
    G(gen_rb, PFN_Gen, "glGenRenderbuffers"); G(del_rb, PFN_Del, "glDeleteRenderbuffers"); G(bind_rb, PFN_Bind, "glBindRenderbuffer");
    G(rb_store, PFN_RbStore, "glRenderbufferStorage"); G(fb_rb, PFN_FbRb, "glFramebufferRenderbuffer");
    G(fb_tex, PFN_FbTex, "glFramebufferTexture2D"); G(fb_status, PFN_Status, "glCheckFramebufferStatus");
    G(rb_store_ms, PFN_RbStoreMs, "glRenderbufferStorageMultisample"); G(fb_blit, PFN_Blit, "glBlitFramebuffer");
#undef G
    if (!gen_fb || !del_fb || !bind_fb || !gen_rb || !del_rb || !bind_rb || !rb_store || !fb_rb || !fb_tex || !fb_status) {
        g_log("3D resolution: this OpenGL driver has no framebuffer objects; drawing at the window's size");
        return 0;
    }
    g_loaded = 1;
    return 1;
}

static void drop(void)
{
    if (g_p->fb || g_p->msfb) bind_fb(FB, 0);
    if (g_p->fb) del_fb(1, &g_p->fb);
    if (g_p->msfb) del_fb(1, &g_p->msfb);
    if (g_p->msc) del_rb(1, &g_p->msc);
    if (g_p->ds) del_rb(1, &g_p->ds);
    if (g_p->tex) glDeleteTextures(1, &g_p->tex);
    g_p->fb = g_p->ds = g_p->tex = g_p->msfb = g_p->msc = 0; g_p->got = g_p->fine = 0; g_p->w = g_p->h = 0;
}

void os_init(const char *spec, int filter, int aa, int dither, void (*log)(const char *, ...))
{
    g_log = log;
    snprintf(g_spec, sizeof g_spec, "%s", spec && *spec ? spec : "100");
    g_filter = filter == 2 ? 2 : 1;
    g_aa = aa >= 8 ? 8 : aa >= 4 ? 4 : aa >= 2 ? 2 : 0;
    g_dither = dither;
    for (int i = 0; i < 2; i++) g_pic[i].forw = g_pic[i].forh = 0;
    g_active = g_windrawn = 0;
}

void os_gl_lost(void)
{
    for (int i = 0; i < 2; i++) { g_p = &g_pic[i]; if (g_loaded > 0) drop(); g_p->forw = g_p->forh = 0; }
    g_p = g_pic;
    if (g_copy) glDeleteTextures(1, &g_copy);
    g_copy = 0; g_copyw = g_copyh = 0;
    g_shrink = 0; g_shrink_n = 0; g_plain = 0; g_plain_state = 0; g_loaded = 0; g_active = g_windrawn = 0;
}

static void plain_tex(GLint f)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static int make_as(int w, int h, int aa, int fine)
{
    GLenum col = fine ? 0x8059 /* GL_RGB10_A2 */ : GL_RGBA8;
    drop();
    while (glGetError() != GL_NO_ERROR) { }
    glGenTextures(1, &g_p->tex);
    glBindTexture(GL_TEXTURE_2D, g_p->tex);
    plain_tex(GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)col, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    gen_fb(1, &g_p->fb); bind_fb(FB, g_p->fb);
    fb_tex(FB, 0x8CE0 /* colour 0 */, GL_TEXTURE_2D, g_p->tex, 0);
    GLenum st = 0x8CD5;
    if (aa) {
        st = fb_status(FB);
        gen_fb(1, &g_p->msfb); bind_fb(FB, g_p->msfb);
        gen_rb(1, &g_p->msc); bind_rb(RB, g_p->msc);
        rb_store_ms(RB, aa, col, w, h);
        fb_rb(FB, 0x8CE0, RB, g_p->msc);
    }
    gen_rb(1, &g_p->ds); bind_rb(RB, g_p->ds);
#define DS 0x88F0            /* GL_DEPTH24_STENCIL8: mirrors need the stencil */
    if (aa) rb_store_ms(RB, aa, DS, w, h); else rb_store(RB, DS, w, h);
    fb_rb(FB, 0x821A /* depth + stencil */, RB, g_p->ds);
    if (st == 0x8CD5) st = fb_status(FB);
    GLint got = 0;
    if (aa) glGetIntegerv(0x80A9 /* GL_SAMPLES */, &got);
    GLenum er = glGetError();
    bind_fb(FB, 0);
    if (st != 0x8CD5 || er != GL_NO_ERROR) {
        g_log("3D resolution: the driver refused %dx%d%s with antialiasing %d (status %x, error %x)", w, h, fine ? ", 10-bit colour," : "", aa, st, er);
        drop();
        return 0;
    }
    g_p->w = w; g_p->h = h; g_p->got = got; g_p->fine = fine;
    return 1;
}
static int make(int w, int h, int aa) { return (g_dither && make_as(w, h, aa, 1)) || make_as(w, h, aa, 0); }

/* Free memory on the graphics card in MB, or 0 if the driver doesn't say. Not every driver refuses a picture
   that doesn't fit; some move it to the PC's own memory, and the game crawls. */
static double card_mb(void)
{
    const char *ext = (const char *)glGetString(GL_EXTENSIONS);
    GLint kb[4] = { 0 };
    if (ext && strstr(ext, "GL_NVX_gpu_memory_info")) glGetIntegerv(0x9049, kb);
    else if (ext && strstr(ext, "GL_ATI_meminfo")) glGetIntegerv(0x87FC, kb);
    while (glGetError() != GL_NO_ERROR) { }
    return kb[0] > 0 ? kb[0] / 1024.0 : 0;
}

/* the picture for this window size */
static void prepare(Pic *pic, const char *spec, int ww, int wh)
{
    if (pic->forw == ww && pic->forh == wh) return;
    if (g_active) os_end(ww, wh);
    g_p = pic;
    g_p->forw = ww; g_p->forh = wh; g_p->direct = 1;
    int w, h, aa = g_aa;
    const char *what = pic == g_pic ? "3D resolution" : "3D on menu pages and panels";
    res3d_size(spec, ww, wh, &w, &h);
    if (w == ww && h == wh && !aa && !g_dither) {
    own:
        if (g_loaded > 0) drop();
        g_log("%s: %dx%d, the window's own (setting %s), no antialiasing", what, ww, wh, spec);
        return;
    }
    if (!load()) return;
    drop();                                     /* its memory counts as free */
    GLint mt = 0, mr = 0, ms = 0, mv[2] = { 0, 0 };
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mt); glGetIntegerv(0x84E8 /* GL_MAX_RENDERBUFFER_SIZE */, &mr);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, mv);
    if (aa && rb_store_ms && fb_blit) glGetIntegerv(0x8D57 /* GL_MAX_SAMPLES */, &ms);
    while (glGetError() != GL_NO_ERROR) { }
    if (aa > ms) {
        g_log("antialiasing: %dx asked, this graphics card has up to %dx", aa, ms);
        while (aa > ms) aa = aa > 2 ? aa / 2 : 0;
    }
    int mw = mt < mr ? mt : mr, mh = mw;
    if (mv[0] < mw) mw = mv[0];
    if (mv[1] < mh) mh = mv[1];
    if (w > mw || h > mh) {
        double k = fmin((double)mw / w, (double)mh / h);
        g_log("%s: %dx%d is more than this graphics card's largest picture (%dx%d)", what, w, h, mw, mh);
        w = (int)(w * k); h = (int)(h * k);
    }
    double room = aa ? card_mb() : 0;
    while (room > 0 && aa && (double)w * h * (8.0 * aa + 4) / 1048576 > room * 0.75) {
        g_log("antialiasing: %dx at %dx%d needs %.0f MB, the graphics card has %.0f free", aa, w, h, (double)w * h * (8.0 * aa + 4) / 1048576, room);
        aa = aa > 2 ? aa / 2 : 0;
    }
    int up = w > ww, most = aa;
    for (;;) {
        if (w == ww && h == wh && !aa) {            /* nothing but dithering to gain */
            if (g_dither && make_as(w, h, 0, 1)) break;
            goto own;
        }
        if (make(w, h, aa)) break;
        if (aa) { aa = aa > 2 ? aa / 2 : 0; continue; }
        w = w * 3 / 4; h = h * 3 / 4;
        if (up && w <= ww) { w = ww; h = wh; up = 0; aa = most; }       /* no larger size works: the window's own */
        else if (w < 64) goto own;
    }
    g_p->direct = 0;
    char q[60] = "no antialiasing";
    if (aa) snprintf(q, sizeof q, "antialiasing %dx (asked for %dx)", g_p->got, g_aa);
    g_log("%s: %dx%d for a %dx%d window (setting %s), %s, %s%s", what, w, h, ww, wh, spec,
          w == ww ? "the window's own" : w > ww ? "averaged down" : g_filter == 2 ? "enlarged, crisp pixels" : "enlarged, smooth", q, g_p->fine ? ", 10-bit colour, dithered" : "");
}

static void flat_state(int vw, int vh)
{
    glViewport(0, 0, vw, vh);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST); glDisable(GL_FOG); glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glMatrixMode(GL_TEXTURE); glLoadIdentity();
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4f(1, 1, 1, 1);
}
static void quad(float u, float v)
{
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(u, 0); glVertex2f(1, -1);
    glTexCoord2f(u, v); glVertex2f(1, 1);
    glTexCoord2f(0, v); glVertex2f(-1, 1);
    glEnd();
}

/* [Display] LateClear: the window isn't cleared right after the swap but only before the first drawing into it, and
   not at all when the 3D view's picture covers it. */
static int g_black;
void os_black_due(void) { g_black = 1; }
void os_black_now(void)
{
    if (!g_black) return;
    g_black = 0;
    glDisable(GL_SCISSOR_TEST); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
}

void os_begin(int ww, int wh, int full, int *rw, int *rh)
{
    *rw = ww; *rh = wh;
    prepare(&g_pic[0], g_spec, ww, wh);
    Pic *want = &g_pic[0];
    if (full && !want->direct && want->w < ww) { want = &g_pic[1]; prepare(want, "100", ww, wh); }
    if (g_active && (g_p != want || want->direct)) os_end(ww, wh);     /* over what the other picture holds so far */
    g_p = want;
    if (want->direct) {                         /* straight into the window */
        os_black_now();
        g_windrawn = 1;
        if (!full) { g_lastw = ww; g_lasth = wh; g_lastaa = 0; }
        return;
    }
    *rw = g_p->w; *rh = g_p->h;
    if (!full) { g_lastw = g_p->w; g_lasth = g_p->h; g_lastaa = g_p->got; }
    if (g_active) return;
    if (g_windrawn) {                           /* carry on from the window */
        if (!g_copy) glGenTextures(1, &g_copy);
        glBindTexture(GL_TEXTURE_2D, g_copy);
        if (g_copyw != ww || g_copyh != wh) {
            plain_tex(GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, ww, wh, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            g_copyw = ww; g_copyh = wh;
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, ww, wh);
    }
    bind_fb(FB, g_p->msfb ? g_p->msfb : g_p->fb);
    g_active = 1;
    glDisable(GL_SCISSOR_TEST); glDepthMask(GL_TRUE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glStencilMask(~0u);
    glClearColor(0, 0, 0, 1); glClearDepth(1.0); glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (g_windrawn) { flat_state(g_p->w, g_p->h); glBindTexture(GL_TEXTURE_2D, g_copy); quad(1, 1); glDisable(GL_TEXTURE_2D); }
}

/* Every texel under the pixel, weighted by how much of it the pixel covers. */
static int shrink_program(double rx, double ry, int dither)
{
    int n = (int)ceil((rx > ry ? rx : ry) - 1e-4) + 1;
    if (g_shrink_n == n && g_shrink_d == dither) return g_shrink != 0;
    g_shrink_n = n; g_shrink_d = dither;
    char src[1500];
    snprintf(src, sizeof src, "%s"
        "uniform sampler2D t; uniform float w, h, rx, ry;\n"
        "void main() { vec2 p = gl_TexCoord[0].st, r = vec2(rx, ry), a = p - r * 0.5, b = p + r * 0.5, o = floor(a + 0.001);\n"
        "  vec3 c = vec3(0.0); float s = 0.0;\n"
        "  for (int y = 0; y < %d; y++) for (int x = 0; x < %d; x++) {\n"
        "    vec2 q = o + vec2(float(x), float(y)), k = max(min(b, q + 1.0) - max(a, q), 0.0);\n"
        "    c += texture2D(t, (q + 0.5) / vec2(w, h)).rgb * (k.x * k.y); s += k.x * k.y; }\n"
        "  gl_FragColor = vec4(c / s, 1.0); }\n%s", dither ? RM_DITHER_HEAD : "", n, n, dither ? RM_DITHER_TAIL : "");
    g_shrink = rm_make_program(src, "3D filter (average)");
    static const char *nm[4] = { "w", "h", "rx", "ry" };
    for (int i = 0; i < 4 && g_shrink; i++) g_loc[i] = rm_uniform(g_shrink, nm[i]);
    return g_shrink != 0;
}

static int plain_program(void)
{
    if (!g_plain_state) {
        g_plain = rm_make_program(RM_DITHER_HEAD "uniform sampler2D t;\nvoid main() { gl_FragColor = vec4(texture2D(t, gl_TexCoord[0].st).rgb, 1.0); }\n" RM_DITHER_TAIL, "3D dithering");
        g_plain_state = g_plain ? 1 : -1;
    }
    return g_plain_state > 0;
}

void os_end(int ww, int wh)
{
    if (!g_active) return;
    g_active = 0; g_windrawn = 1; g_black = 0;     /* covers the whole window */
    if (g_p->msfb) {                               /* the samples of each pixel -> their average */
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        bind_fb(0x8CA8 /* read */, g_p->msfb); bind_fb(0x8CA9 /* draw */, g_p->fb);
        fb_blit(0, 0, g_p->w, g_p->h, 0, 0, g_p->w, g_p->h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    bind_fb(FB, 0);
    flat_state(ww, wh);
    glDepthMask(GL_FALSE);
    glBindTexture(GL_TEXTURE_2D, g_p->tex);
    double rx = (double)g_p->w / ww, ry = (double)g_p->h / wh;
    if (g_p->w > ww && shrink_program(rx, ry, g_p->fine)) {
        const float v[4] = { (float)g_p->w, (float)g_p->h, (float)rx, (float)ry };
        rm_use_program(g_shrink);
        for (int i = 0; i < 4; i++) rm_uniform1f(g_loc[i], v[i]);
        quad((float)g_p->w, (float)g_p->h);
        rm_use_program(0);
    } else if (g_p->w < ww && rm_ui_filter(g_filter, g_p->w, g_p->h, (float)(1.0 / ry), g_p->fine)) {
        quad((float)g_p->w, (float)g_p->h);
        rm_use_program(0);
    } else if (g_p->w == ww && g_p->fine && plain_program()) {
        rm_use_program(g_plain); quad(1, 1); rm_use_program(0);
    } else quad(1, 1);                          /* same size: pixel for pixel; or no shaders: the card's own stretching */
    glDepthMask(GL_TRUE);
    glDisable(GL_TEXTURE_2D);
}

void os_new_frame(void) { g_active = g_windrawn = 0; }
void os_last(int *w, int *h, int *aa) { *w = g_lastw; *h = g_lasth; *aa = g_lastaa; }
int os_samples(void) { return g_active ? g_p->got : 0; }
