/* What OpenGL is set to, kept here for world3d.c. Asking the driver (glGet, glIsEnabled) can make it finish everything handed to it
 * before it answers: up to test 116 some 70 to 500 questions a view, one or two for every character and six for every shadow. gls_sync() sets
 * a known state at the start of a view; after that every change made in the file goes through here. Include after GL/gl.h and before the first use.
 * -DGLS_CHECK compares every answer with the driver's (test builds). */
#ifndef GLSTATE_H
#define GLSTATE_H
#include <string.h>
static struct { GLboolean fog, alpha, blend, cull, depth_mask; GLint depth_func; GLfloat fog_rgba[4], alpha_ref; GLenum mode; int top; GLfloat mv[32][16]; } gls;
#ifdef GLS_CHECK
static void (*gls_wrong)(const char *what);
#endif
static GLboolean *gls_cap(GLenum e) { return e == GL_FOG ? &gls.fog : e == GL_ALPHA_TEST ? &gls.alpha : e == GL_BLEND ? &gls.blend : e == GL_CULL_FACE ? &gls.cull : NULL; }
/* the state every view starts from (it was found so in all of them) */
static void gls_sync(void)
{
    static const GLfloat black[4] = { 0, 0, 0, 0 };
    memset(&gls, 0, sizeof gls);
    glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    gls.depth_mask = GL_TRUE; glDepthMask(GL_TRUE); gls.depth_func = GL_LEQUAL; glDepthFunc(GL_LEQUAL);
    gls.alpha_ref = 0.5f; glAlphaFunc(GL_GREATER, 0.5f); glFogfv(GL_FOG_COLOR, black);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity(); gls.mode = GL_MODELVIEW; gls.mv[0][0] = gls.mv[0][5] = gls.mv[0][10] = gls.mv[0][15] = 1;
}
static const GLfloat *gls_modelview(void)
{
#ifdef GLS_CHECK
    GLfloat m[16]; glGetFloatv(GL_MODELVIEW_MATRIX, m);
    for (int i = 0; i < 16; i++) { GLfloat d = m[i] - gls.mv[gls.top][i], a = m[i] < 0 ? -m[i] : m[i]; if (d > 0.002f * (1 + a) || d < -0.002f * (1 + a)) { if (gls_wrong) gls_wrong("matrix"); break; } }
#endif
    return gls.mv[gls.top];
}
static GLboolean gls_is(GLenum e)
{
    GLboolean *c = gls_cap(e);
#ifdef GLS_CHECK
    if (c && !*c != !glIsEnabled(e) && gls_wrong) gls_wrong("switch");
    GLboolean dm; GLint df; GLfloat f[4], r; glGetBooleanv(GL_DEPTH_WRITEMASK, &dm); glGetIntegerv(GL_DEPTH_FUNC, &df); glGetFloatv(GL_FOG_COLOR, f); glGetFloatv(GL_ALPHA_TEST_REF, &r);
    if (gls_wrong) { if (!dm != !gls.depth_mask) gls_wrong("depth mask"); if (df != gls.depth_func) gls_wrong("depth func"); if (memcmp(f, gls.fog_rgba, 12)) gls_wrong("fog colour"); if (r - gls.alpha_ref > 0.01f || gls.alpha_ref - r > 0.01f) gls_wrong("alpha ref"); }
#endif
    return c ? *c : glIsEnabled(e);
}
static void gls_enable(GLenum e) { GLboolean *c = gls_cap(e); if (c) *c = GL_TRUE; glEnable(e); }
static void gls_disable(GLenum e) { GLboolean *c = gls_cap(e); if (c) *c = GL_FALSE; glDisable(e); }
static void gls_depth_mask(GLboolean on) { gls.depth_mask = on; glDepthMask(on); }
static void gls_depth_func(GLenum f) { gls.depth_func = (GLint)f; glDepthFunc(f); }
static void gls_alpha_func(GLenum f, GLfloat r) { gls.alpha_ref = r < 0 ? 0 : r > 1 ? 1 : r; glAlphaFunc(f, r); }
static void gls_fogfv(GLenum p, const GLfloat *v) { if (p == GL_FOG_COLOR) memcpy(gls.fog_rgba, v, sizeof gls.fog_rgba); glFogfv(p, v); }
static void gls_mode(GLenum m) { gls.mode = m; glMatrixMode(m); }
static void gls_mul(GLfloat *o, const GLfloat *a, const GLfloat *b)          /* o = a x b, columns first; o may be a */
{
    GLfloat t[16];
    for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) t[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
    memcpy(o, t, sizeof t);
}
static void gls_load(const GLfloat *m) { if (gls.mode == GL_MODELVIEW) memcpy(gls.mv[gls.top], m, 16 * sizeof *m); glLoadMatrixf(m); }
static void gls_identity(void) { static const GLfloat I[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; if (gls.mode == GL_MODELVIEW) memcpy(gls.mv[gls.top], I, sizeof I); glLoadIdentity(); }
static void gls_mult(const GLfloat *m) { if (gls.mode == GL_MODELVIEW) gls_mul(gls.mv[gls.top], gls.mv[gls.top], m); glMultMatrixf(m); }
static void gls_scale(GLfloat x, GLfloat y, GLfloat z) { if (gls.mode == GL_MODELVIEW) { GLfloat s[16] = { x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1 }; gls_mul(gls.mv[gls.top], gls.mv[gls.top], s); } glScalef(x, y, z); }
static void gls_push(void) { if (gls.mode == GL_MODELVIEW && gls.top < 31) { memcpy(gls.mv[gls.top + 1], gls.mv[gls.top], sizeof gls.mv[0]); gls.top++; } glPushMatrix(); }
static void gls_pop(void) { if (gls.mode == GL_MODELVIEW && gls.top > 0) gls.top--; glPopMatrix(); }
#define glEnable gls_enable
#define glDisable gls_disable
#define glIsEnabled gls_is
#define glDepthMask gls_depth_mask
#define glDepthFunc gls_depth_func
#define glAlphaFunc gls_alpha_func
#define glFogfv gls_fogfv
#define glMatrixMode gls_mode
#define glLoadMatrixf gls_load
#define glLoadIdentity gls_identity
#define glMultMatrixf gls_mult
#define glScalef gls_scale
#define glPushMatrix gls_push
#define glPopMatrix gls_pop
#define glTranslatef use_glMultMatrixf_instead
#define glRotatef use_glMultMatrixf_instead
#endif
