#ifndef WORLD3D_H
#define WORLD3D_H
#include <stdint.h>
void w3d_init(uint8_t *rs, void (*log)(const char *fmt, ...), int invert_rotation, int hor_plus);
void w3d_forget_world(void);   /* level unloaded: drop the lightmap cache */
void w3d_gl_lost(void);        /* GL context going away: forget texture names */
void w3d_bind_texture(void *shared, int force);
void w3d_unbind_texture(void *shared);
/* Draws the level for one SceneDesc into the current GL back buffer.
   gw/gh = game screen size, ww/wh = window client size. Returns 1 if drawn. */
int  w3d_render_scene(const uint8_t *desc, int gw, int gh, int ww, int wh);
#endif
