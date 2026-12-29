# Resolution, supersampling and antialiasing: research (22 Dec 2026)

**Built 22 Dec 2026: part A in renderer test 99/100 (confirmed by PaulloDEC), part B in renderer test 101, launcher test 21 (see the end).** Read: ren_main.c (window, present), world3d.c, launcher settings; measured with a throwaway prototype under Wine
(llvmpipe) and a small numeric test of shrinking filters.

## How it is now
- Fullscreen = borderless window over the monitor; the 3D view is drawn straight into the window at its size. Windowed = the game's
  ScreenWidth x ScreenHeight. No multisampling. The 2D layer (menus, HUD, movies) is separate and laid over at the end.
- Order in a frame: each RenderScene (level, first-person weapon list, portraits; with `draw_2d_under` first for object lists) ->
  `present`: 2D layer -> `shot_keep` (thumbnail) -> gamma -> F12 -> monitor -> swap -> clear for the next frame.
- The 3D code takes the size as arguments (`w3d_render_scene(desc, gw, gh, ww, wh)`) and reads nothing from the window.
  Sizes in pixels: only line width (`g_line_px`, from the view height). Lens flares, sprites and offsets follow the view.

## Design
1. An off-screen picture (framebuffer object): colour RGBA8 + depth/stencil D24S8 at scale x window size, N samples. All RenderScene
   drawing and `draw_2d_under` go there. At the start of `present`: resolve (`glBlitFramebuffer`), then draw it into the window
   through a scaling shader; the 2D layer and everything after stay at the window's own resolution, so HUD and text stay sharp.
2. 3D views in part of a menu page (portraits, character select) use at least 100%, or their background art would be blurrier than
   the page around it.
3. Shrinking: average exactly the area each screen pixel covers. RMS error against a 256-sample reference (0-255):

   | Scale | one bilinear tap | area average | Lanczos-2 |
   |---|---|---|---|
   | none | 17.0 | | |
   | 125% | 11.3 | 10.1 | 10.8 |
   | 150% | 9.8 | 8.8 | 8.5 |
   | 200% | 6.3 | 6.3 | 5.5 |
   | 300% | 17.2 | 3.7 | 4.0 |
   | 400% | 10.0 | 1.7 | 3.0 |

   A plain stretch (one tap) skips pixels above 200%. Synthetic pattern; only the order matters.
4. Enlarging: the sharp filter the 2D layer already has (Catmull-Rom, limited to neighbouring colours), and optionally square pixels.
   AMD's FSR 1 (MIT) is a possible later addition; it expects an antialiased picture, before the UI is drawn. Its official
   shaders need GLSL 4.50, so it would be a port.
5. Multisampling 2x / 4x / 8x in the off-screen picture, not through the pixel format: a window's pixel format can be set only once, and
   the format route can't be combined with a scale. Prototype: fixed-function drawing, alpha test and stencil (mirrors) work in
   it; `GL_STENCIL_BITS` still reports 8. A driver may give more samples than asked.
6. Cut-out textures (alpha test) are not smoothed inside by multisampling. Prototype, smoothed pixels on a grate: 255 plain, 1289 with
   `glMinSampleShading(1)`, 1827 with alpha-to-coverage. Take sample shading (GL 4.0 / ARB_sample_shading), only for textures that
   really have see-through texels: many wall textures have an alpha mask that marks shine, and alpha-to-coverage would make those
   half see-through (28,773 surfaces in the levels use textures with a mask). Needs a flag set at upload.
7. Fall back a step at a time when the driver refuses (`glCheckFramebufferStatus`, GL_MAX_SAMPLES, GL_MAX_TEXTURE_SIZE), down to today's
   direct drawing, with a log line.

Memory of the off-screen picture (MB, estimate: 8 bytes per sample + 4 per pixel for the resolve):

| Screen | 100% | 100% 4x | 100% 8x | 200% | 200% 4x | 200% 8x |
|---|---|---|---|---|---|---|
| 3840x2160 | 63 | 285 | 538 | 253 | 1139 | 2152 |
| 3440x1440 | 38 | 170 | 321 | 151 | 680 | 1285 |
| 1920x1080 | 16 | 71 | 134 | 63 | 285 | 538 |
| 1280x800 | 8 | 35 | 66 | 31 | 141 | 266 |

## Changing the monitor's real mode
Not recommended. It brings back exclusive-style switching (the alt-tab faults of tests 56 to 62), can move other windows and
leaves the desktop changed after a crash. A borderless window with a scaled picture gives the same choice of 3D size.

## Windows display scaling
Neither client.exe (no manifest entry) nor Ringmaster's DLLs declare DPI awareness. By default Windows then reports a scaled-down monitor
and stretches the window. PaulloDEC's log (RTX 3080 Ti, 4K) shows 3840x2160, so something there already makes the game aware; other PCs may
not have that. Fix: declare it in dinput.dll's DllMain (client.exe imports it, so it runs before any window exists, as Microsoft requires).
SetProcessDpiAwarenessContext, else SetProcessDPIAware; log which.

## In-game resolution menu
Lists `GetSupportedModes`; in fullscreen the choice changes nothing visible, only restarts the renderer. Leave.

## Order of work
A. Off-screen picture, 3D resolution, shrink / enlarge filters, launcher setting, DPI awareness; frame monitor shows the 3D size.
B. Antialiasing with cut-outs, launcher setting; graphics-card time on the monitor (GL_TIME_ELAPSED).
Tests: extend `test/wine/world_test.c` (same picture at 100%, sizes, mirrors, cut-outs); `wideui_test` unchanged.
Not measurable here: speed on a real card.

## Decisions (PaulloDEC, 22 Dec)
Fullscreen never changes the monitor's mode. Defaults: 100% with 2x antialiasing. Crisp pixels for low 3D resolutions as an option,
to be removed if it has no good use.

## Part A as built
- `modules/renderer/offscreen.c`; `[Display] Resolution3D` = percent ("150") or lines ("480p"), size rule in `res3d.h` (shared with the
  launcher); `Filter3D` 1 smooth / 2 crisp pixels, only for enlarging. At exactly the window's size there is no off-screen picture.
- Views that are part of a menu page or panel (object lists not over the whole screen) are drawn at 100% at least: below 100% the level's
  picture is put on the window first and the panel's view goes straight over it.
- F10 monitor: 3D size, and the graphics card's time per frame (GL_TIME_ELAPSED, only while the monitor is on).
- Input proxy: `[Proxy] DpiAware=1` declares DPI awareness in DllMain and logs what was the case before.
- Tests: `test/wine/offscreen_test.c` (125 to 400% against exact averages: at most 1 of 255 off; crisp blocks; panels; refused sizes),
  `world_test.exe fbo` (mirrors and the rest inside an off-screen picture), `wideui_test` at 100, 200, 50 and 480p.
- Not run in the game or on a real graphics card yet.

**Test 99's fault, fixed in test 100.** `os_end` left the off-screen picture bound, and `present()` had bound the 2D
layer's texture before calling it, so the 3D picture was drawn a second time in place of the 2D layer: opaque and upside
down (the 2D layer is stored top row first), hence no HUD. The tests had checked the picture alone, and the only 3D scene
in a whole frame was black. `offscreen_test.c` now runs whole frames through `present()` at five sizes, and
`wideui_test.c` checks a HUD marker beside a 3D view.

## Part B as built (antialiasing)
- `[Display] Antialiasing` 0, 2 (default), 4, 8. `offscreen.c`: the views go into a multisampled picture (renderbuffers), averaged with
  `glBlitFramebuffer` into the picture part A already had, also at 100%. Everything after is unchanged.
- Fallbacks, each logged: more samples than GL_MAX_SAMPLES; more than 3/4 of the card's free memory (NVX_gpu_memory_info / ATI_meminfo,
  when the driver has them); refused by the driver -> fewer samples, then without, then smaller sizes, then straight into the window.
- Cut-outs: `Tex.cut` is set at upload when any texel fails the level's alpha test (alpha < 128); `cut_smooth()` turns sample shading on
  for those textures in `draw_mesh` / `draw_bsp` only. Models never use the alpha test; see-through surfaces are blended.
- Lightmaps have a border of two repeated texels on their page (`LM_BORDER`): with multisampling the card shades pixels whose middle is
  just outside a polygon, which would read the neighbouring lightmap. The test shows the leak without the border and none with it.
- Test 102, below 100%: views laid over a page's or panel's artwork get a second picture of the window's size, antialiased (they went
  straight into the window, jagged). Views with a skybox (character select) bring their whole background, so they follow the 3D
  resolution like a level; the page around them is drawn into the small picture too, so enlarging leaves no dark rim.
- F10 monitor: samples beside the 3D size.
- Tests: `offscreen_test.c` (203 checks), `world_test.exe aa`. The software renderer here gives 4 samples whatever is asked, so 2x and 8x
  themselves, and speed, are first seen on a real card.
