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
int rm_ui_filter(int k, int w, int h, float scale);
#endif
