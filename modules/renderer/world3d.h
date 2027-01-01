#ifndef WORLD3D_H
#define WORLD3D_H
#include <stdint.h>
void w3d_init(uint8_t *rs, void (*log)(const char *fmt, ...), int hor_plus);
void w3d_forget_world(void);   /* level unloaded: drop the lightmap cache */
void w3d_level_reset(void);    /* a level starts, or starts again: no decals */
void w3d_gl_lost(void);        /* GL context going away: forget texture names */
void w3d_bind_texture(void *shared, int force);
void w3d_unbind_texture(void *shared);
void w3d_set_skybox(void *const *tex6);   /* render table +0xf4: six textures */
int  w3d_skybox_is_on(void);
void w3d_skybox_enable(int on);           /* render table +0xf8 */
/* Draws the level for one SceneDesc into the current GL back buffer.
   gw/gh = game screen size, ww/wh = window client size. Returns 1 if drawn. */
extern int g_aa_samples;       /* antialiasing samples of the picture the next view is drawn to; 0 = none */
extern float w3d_clear_rgb[3]; extern int w3d_clear_due, w3d_clear_asked;      /* what a level's view is cleared to; set once a frame */
int  w3d_render_scene(const uint8_t *desc, int gw, int gh, int ww, int wh);
void w3d_parts_log(void);         /* a line in the log: where the 3D view's time went since the last one */
#endif
