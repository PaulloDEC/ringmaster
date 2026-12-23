/* GLSL helpers of ren_main.c, for the other files. */
#ifndef RINGMASTER_RMGL_H
#define RINGMASTER_RMGL_H
#include <windows.h>
#include <GL/gl.h>
GLuint rm_make_program(const char *fs, const char *what);    /* texture "t" on unit 0; 0 if the driver can't */
GLint rm_uniform(GLuint prog, const char *name);
void rm_use_program(GLuint prog);
void rm_uniform1f(GLint loc, float v);
/* starts the 2D layer's enlarging filter k (1 smooth, 2 crisp pixels) on a whole w x h texture; texture
   coordinates are then in texels. 0 = not available */
int rm_ui_filter(int k, int w, int h, float scale, int dither);
/* RM_DITHER_HEAD <a fragment program> RM_DITHER_TAIL: spreads what 8 bits can't hold over neighbouring pixels.
   The pattern stands still and stays under 3/8 of a step either way, so a colour 8 bits can hold comes out unchanged. */
#define RM_DITHER_HEAD "#define main undithered\n"
#define RM_DITHER_TAIL "\n#undef main\n" \
    "float grain(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n" \
    "void main() { undithered(); vec2 p = floor(gl_FragCoord.xy);\n" \
    "  gl_FragColor.rgb += (vec3(grain(p), grain(p + vec2(47.0, 17.0)), grain(p + vec2(13.0, 71.0))) - 0.5) * (0.75 / 255.0); }\n"
#endif
