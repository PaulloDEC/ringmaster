# Render-state map of the original renderer (d3d.ren, US 1.13)

Written 19 Dec 2026 from a Ghidra decompilation of the original `d3d.ren` (image base 0x10000000).
Every statement below cites the function it comes from. Where something is inferred rather than
read from code, it says so. Reference only: nothing here is compiled into Ringmaster.

How it was made (reproducible, see `tools/ghidra/README.md`): Ghidra 12.2 headless, auto-analysis,
then `ApplyNames.java` applies the names from `docs/findings.md` / `docs/world-data.md`, the
renderer's 109 console variables (table 0x100443d0..0x10044c54, 20-byte records
`{name, int*, float*, default (float bits), 0}`, labelled `cv_<Name>`) and Direct3D 6 interface
types, so device calls decompile as `g_D3DDevice->lpVtbl->SetRenderState(D3DRS_..., value)`.
`trace_states.py` / `state_table.py` then list every state write reachable from a function, following
direct calls and function pointers passed as arguments (most passes draw through
`VisList_ForEach(list, ctx, draw_fn)`). Decompiled excerpts of the frame path: `docs/decomp/d3d/`.

## Direct3D version and vertex format

- Direct3D **6**: the binary contains IID_IDirect3D3, IID_IDirectDraw4, IID_IDirect3DTexture2 and
  IID_IDirect3DHALDevice, and no Direct3D 7 IIDs. The device (`g_D3DDevice`, 0x1016722c) is an
  IDirect3DDevice3 (SetRenderState at vtable +0x58, SetTextureStageState +0xa0, DrawPrimitive +0x70).
- Every 3D draw found on the frame path uses `DrawPrimitive(..., FVF 0x1c4, ..., flags 0x1c)` or
  `flags 4`: pre-transformed vertices (XYZRHW | DIFFUSE | SPECULAR | TEX1, 32 bytes) and
  D3DDP_DONOTCLIP | DONOTUPDATEEXTENTS | DONOTLIGHT. The renderer transforms, lights and clips in
  software; the device only rasterises. So no D3D lighting, material or transform state matters for
  the 3D passes (SetTransform is called once per frame in `RenderSceneBody` 0x1001c270 with an
  identity world matrix, but it has no effect on XYZRHW vertices).

## Device defaults

Set once when the device is created (`TryD3DDevice` 0x1001f710, block after the viewport setup):

| State | Value |
|---|---|
| TEXCOORDINDEX stage 0 / 1 | 0 / 1 |
| FOGTABLEMODE | 3 (LINEAR) |
| FOGENABLE | 0 (switched per frame from `cv_FogEnable`, see 0x1001f230) |
| ANTIALIAS | 0 |
| CULLMODE | 1 (NONE) |
| COLORKEYENABLE | 0 |
| ZENABLE | `DAT_1016721c` (= 1, set just before in the same function) |
| ZWRITEENABLE | 1 |
| ZFUNC | 4 (LESSEQUAL) |
| SPECULARENABLE | 0 |
| SUBPIXEL | 1 |
| SHADEMODE | 2 (GOURAUD) |
| TEXTUREPERSPECTIVE | 1 |
| DITHERENABLE | 1 (later from `cv_Dither`) |
| TEXTUREADDRESSU / V | 1 (WRAP) |
| stage 0 colour / alpha | `SetStage0Modulate` (0x1001acd0): COLOROP MODULATE(TEXTURE, DIFFUSE), ALPHAOP MODULATE(TEXTURE, DIFFUSE). With `UseDX6Commands 0` (default 1) it sets the legacy TEXTUREMAPBLEND = MODULATEALPHA instead. |
| WRAPU / WRAPV | 0 |
| FILLMODE | 3 (SOLID) |
| MIPMAPLODBIAS | `cv_MipmapBias` |
| SRCBLEND / DESTBLEND | 5 SRCALPHA / 6 INVSRCALPHA |
| stage 1 COLOROP | probe MODULATE, then DISABLE (`0x1000c6b0` / `0x1000c6d0`, around ValidateDevice) |

Two capability probes follow: `0x1000c6b0` + ValidateDevice sets `DAT_10167054` (two-texture
modulate works: detail textures), and `State_AdditiveProbeBegin` (0x1001ad60: blend on, z writes off,
SRCALPHA / **ONE**) + ValidateDevice sets **`DAT_1016709c` = additive blending works**. Several passes
only switch to additive when `DAT_1016709c == 1`. `DAT_10167210 = cv_Force1Pass` (default 0): two-pass
lightmapping.

**States the renderer never writes** (searched over all 623 functions), so the Direct3D defaults
apply (DirectX SDK `D3DRENDERSTATETYPE` reference): ALPHAREF 0, **ALPHAFUNC D3DCMP_ALWAYS**,
STENCILENABLE FALSE, TEXTUREFACTOR, ZBIAS 0. Consequence: ALPHATESTENABLE, which `0x1001e2d0` and
the mirror code toggle, **never rejects a pixel in the original** (an alpha test with ALWAYS passes
everything). Texture holes in the original are made by **blending**, not by alpha testing.

ALPHATESTENABLE writes: 0 in `0x10011b10`, `0x100131a0`, start of `0x1001e2d0`; 1 at the end of
`0x1001e2d0`. Nothing else.

## Textures with an alpha mask

`Tex_Build` (0x10025010) picks a texture "kind" from TextureData flags (+0x14): flag 0x2 (alpha mask)
-> kind 0, else 1 (or 2 for the master palette). `ChooseTextureFormats` (0x10022d50) chooses each
kind's pixel format with `FindTextureFormat` (0x10023750) from the device's enumerated formats; for
kind 0 the request list is, first match wins: R8G8B8 with alpha (only when `cv_32BitTextures`), **R4G4B4
with alpha (ARGB4444)**, R5G5B5 with alpha (1555), R3G3B2 with alpha (8332). A format qualifies by
its R/G/B bit counts, DDPF_ALPHAPIXELS set and DDPF_LUMINANCE (0x20000) clear. So on any device that
offers 4444, alpha masks keep all 4 bits. `cv_Texture4444` is not read on this path.

## Legacy TEXTUREMAPBLEND in the model draw

(Corrected 19 Dec: these are the **model** triangle drawers, dispatched by `DrawModelTris`
0x10006710 from the model draw, not world drawers.) 0x10001180, 0x10001d80, 0x100042f0,
0x100069b0, 0x10007a90, 0x10008b40 switch TEXTUREMAPBLEND to 1 (DECAL) with blending on for a
blended pass, then back to **4 (MODULATEALPHA)** with blending off, whatever `UseDX6Commands` is.
They also cull back faces: the clipped ones by a screen-winding test per triangle (reversed while
mirroring, 0x10166554), the unclipped one (0x10008b40) with CULLMODE CCW around its draw. The DirectX
reference gives MODULATEALPHA as colour = diffuse x texture, alpha = diffuse alpha x texture alpha;
DECAL as colour = texture, alpha = texture alpha. MODULATEALPHA is the same combine as
`SetStage0Modulate`'s stage states, so after any world draw stage 0 is "texture x diffuse" for colour
and alpha, either way.

## Frame order and states

`r_RenderScene` (0x1001d420) -> `SetupSceneView` (0x100198c0, stores `g_SceneDesc`, sets
`TransWM_VertexAlpha` 0x101666f0 = 0xff) -> `RenderSceneBody` (0x1001c270):

1. SetTransform world/view/projection (identity-based; no effect on pre-transformed vertices).
2. Draw mode 2 (object list, SceneDesc +0xe0): object handlers only, fog forced off for the passes.
   Draw mode 1: visibility walk and world (`0x10036db0` -> `0x10036df0` -> `VisWalkNodeObjects`
   0x100362f0, which also calls each visible object's type handler), sky (`DrawSky` 0x1001eed0: z test
   and z write off, sky fog range; pieces in list order; a world model whose first polygon has
   surface flag 0x8, a polygrid with alpha byte (+0x3b) below 255, or a sprite is drawn between
   `State_BeginTranslucent` / `State_EndTranslucent`; going back to an opaque piece it first sets
   SRCALPHA / ONE, which then stays set with blending off until a later pass sets its factors;
   restores z and the fog range), mirrors/portals
   (`0x10011b10`: ZFUNC ALWAYS / NOTEQUAL tricks, restores LESSEQUAL and SRCALPHA / INVSRCALPHA),
   lightmaps (`DrawLightmapPass2` 0x1000c6f0: blend on, DESTCOLOR (or ZERO) x src + SRCCOLOR x dest,
   restores SRCALPHA / INVSRCALPHA and the saved blend enable; or `DrawLightmap1Pass` 0x100325d0).
3. Resting state entering the passes: **blend off, z test on, z write on, SRCALPHA / INVSRCALPHA,
   stage 0 texture x diffuse (colour and alpha), alpha test irrelevant, fog per `cv_FogEnable`.**
4. `DrawScenePasses` (0x1002bdc0), below.
5. Light add (SceneDesc +0x5c..+0x64 > 0.001 and `cv_LightAddPoly`): fog off, z off, z write off,
   blend on, **ONE / ONE**, 4-vertex fan over the view rect, colour = add x 255; then blend off, z on,
   z write on, SRCALPHA / INVSRCALPHA, fog back. (`RenderSceneBody`, after the passes.)

### DrawScenePasses (0x1002bdc0)

Between passes it calls RenderStruct +0x30 (a no-op in the engine). "Sets" lists the pass's own
writes, including its callees; "Leaves" is the state the next pass inherits.

| # | Function | Draws | Sets | Leaves |
|---|---|---|---|---|
| 1 | `SurfSprites_CheckReset` 0x100161c0 | nothing (resets the surface-sprite cache when `cv_SurfSprites` changed) | - | resting |
| 2 | `Pass_SolidModels` 0x1002b7d0 | VS_MODELS (or the close list) | SRCALPHA / INVSRCALPHA; per model: chrome second layer saves ALPHABLENDENABLE (GetRenderState), blends SRCALPHA / INVSRCALPHA, restores it; FILLMODE restored; blob shadow saves and restores blend, z write, fog | resting |
| 3 | `Pass_WorldModels` 0x10030aa0 | world models whose first polygon's surface lacks flag 0x8, drawn now (`0x10030900`); the others are only put in the translucent list (context +0x2b8) | none found in `0x10030900`'s call tree (texture binds only; how world-model lightmaps are added was not traced) | resting |
| 4 | `Pass_PolyGrids_a` 0x1002d8e0 | polygrids (opaque) | texture only | resting |
| 5 | `Pass_CanvasesSolid` 0x100268d0 | canvases without byte +0x134 bit 0x10 | `CanvasDefaults_Opaque` 0x10025a80 (blend off, z on, z write on, SRCALPHA / INVSRCALPHA) before each, then whatever the game's canvas code set through the interface (`0x1016a0d4..e4`); fog off while drawing | **whatever the last canvas set** (normally the opaque defaults) |
| 6 | `State_BeginTranslucent` 0x1001ade0 | - | **blend on, z write off, SRCALPHA / INVSRCALPHA** | translucent state |
| 7 | `Pass_PolygonDecals` 0x1002ba70 | flat sprites queued per visible world polygon (`QueuePolygonDecals` 0x1000d460 walks polygon +0x00 -> chain at +0x10c into 0x101208b8[1024]) | texture only | translucent |
| 8 | `Pass_TranslucentModels` 0x1002b840 | VS_MODELS_TRANSLUCENT | SRCALPHA / INVSRCALPHA; model internals as row 2 (saved and restored) | translucent |
| 9 | `Pass_Particles` 0x1002c150 | particle systems | none found | translucent |
| 10 | `Pass_PolyGrids_b` 0x1002d990 | polygrids (translucent list) | none found | translucent |
| 11 | `DrawLineSystemLists(0)` 0x10027890 | line systems, normal list | DESTBLEND INVSRCALPHA; fog off while drawing (if on), back on | translucent |
| 12 | `DrawLineSystemLists(1)` | line systems, additive list | DESTBLEND **ONE** if `DAT_1016709c`, else INVSRCALPHA; fog off/on; **DESTBLEND back to INVSRCALPHA** at the end | translucent |
| 13 | `DrawTranslucentWorldModels` 0x10030ce0 | the translucent world-model list (row 3), via `VisList_ForEach` -> `0x10030d00` -> `TranslucentWM_Walk` 0x10030db0 | **none** (texture only) | translucent |
| 14 | `Pass_CanvasesBlended` 0x10026980 | canvases with bit 0x10 | `CanvasDefaults_Blend` 0x10025b50 (blend on, z on, z write off, SRCALPHA / INVSRCALPHA) then the game's settings; fog off while drawing | last canvas's |
| 15 | `DrawSpriteLists` 0x1002fd00 | sprite lists, each depth-sorted by `0x1002fed0`: normal (z on); glow (SRCALPHA / ONE if `DAT_1016709c`); glow without z; normal without z | SRCALPHA, DESTBLEND ONE / INVSRCALPHA, ZENABLE 0 / restored | translucent |
| 16 | `State_EndTranslucent` 0x1001ae20 | - | **blend off, z write on** | resting |
| 17 | `DrawClosePass` 0x1002b9a0 (if `cv_ReallyClose` and not in a mirror, `DAT_1016655c`) | clears **depth** over the view rect (viewport Clear flags 2), `g_ReallyCloseActive` = 1, then: solid models, solid canvases, `State_BeginTranslucent`, line systems 0 and 1, translucent models, blended canvases, sprites, `State_EndTranslucent` | as the rows above | resting |

Close pass notes: no world models, polygrids, particles, decals or translucent world models; line
systems come before translucent models there (the reverse of the main sequence).

`VisList_ForEach` (0x10035980, previously named "WalkLights" in findings.md) calls the draw function
for each list entry in list order, with one filter: visible (flag 0x1), or flag 0x400 while drawing a
mirror (context +0x454), and not flags2 (+0x2c) 0x8 in a mirror. **It does not sort.** Only sprites
are sorted (0x1002fed0). The translucent world models are drawn in the order they were added.

## The translucent world-model walk (0x10030db0)

Per polygon of the model's BSP (walked from the root node with an explicit stack):
- skip polygons whose surface has flag **0x4** (invisible); skip portal polygons when portals are on
  (`DAT_10167220` and surface +0x58 != 0x7fff);
- vertices: position from the point, colour = the polygon vertex's colour bytes through
  `LightScaleTabR/G/B` (0x10166cac..: i x global light scale, rebuilt in `r_RenderScene`), alpha =
  `TransWM_VertexAlpha` (always 0xff), UV = the vertex's texture UV (scaled to the texture);
  no lightmap;
- transform and clip in software (`0x1000a8d0`, `0x1001e6a0`), bind the surface's texture, then
  `DrawPrimitive(TRIANGLEFAN, 0x1c4, ..., 0x1c)`.

The object's colour and alpha (+0x38..+0x3b) are not read anywhere in this path.

## Water surface blending: settled

State in effect when the water (a type-9 container, first polygon surface flags 0x1089) is drawn:

| | Value | From |
|---|---|---|
| Alpha blending | on | `State_BeginTranslucent` (row 6), nothing turns it off before row 13 |
| Blend factors | SRCALPHA / INVSRCALPHA | row 6; row 12 restores DESTBLEND to INVSRCALPHA after the additive line systems |
| Depth test / write | on / **off** | device default (ZENABLE 1) / row 6 |
| Stage 0 colour | texture x vertex colour | `SetStage0Modulate`, or legacy MODULATEALPHA after the world draw (same combine) |
| Stage 0 alpha | texture alpha x vertex alpha (0xff) = **texture alpha** | same |
| Texture alpha | ct_water1's 4-bit mask in an ARGB4444 texture | `ChooseTextureFormats` |
| Alpha test | no effect (ALPHAFUNC ALWAYS) | never written |
| Fog | on if the level's fog is on (vertex specular; line systems put it back on) | row 11/12 |
| Lightmap | none | `TranslucentWM_Walk` |
| Object alpha (178) | not used | `TranslucentWM_Walk` |

So the original's blending is exactly what test 68 intended: texture alpha only, src-alpha blend, no
depth writes, no lightmap. The blend states themselves are not why Ringmaster looks opaque.

### Why Ringmaster's water is opaque (confirmed with PaulloDEC's 19 Dec snapshot)

Snapshot: R1M1, on the pier looking down at the water, renderer test 68. Each water container is
two objects sharing one WorldData, for example at (208, -46, -48):

| Object | Flags | Colour / alpha | +0x13c | Original | Test 68 |
|---|---|---|---|---|---|
| 0x03722000 | 0x00000101 | 0 0 0 / 255 | 0 | **drawn**, translucent list (surface flag 0x8): texture alpha | solid, lightmapped (alpha 255 failed test 65's rule) |
| 0x256404e0 | 0x41210101 | 255 255 255 / 178 | non-zero | **never reached**: the walk stops at it | blended |

- In all 231 non-empty node lists, the objects with +0x13c = 0 come first; the original's walk
  (`VisWalkNodeObjects` 0x100362f0, `jne` at 0x10036335) stops at the first non-zero one.
- +0x13c marks the **server's** copy: every one of the 99 models with Ringmaster's server-copy model
  flag (+360 bit 2) has it set, and none of the 44 client models do. So findings.md's 18 Dec labels
  for the water were swapped: the white, alpha-178 object (flags 0x41210101) is the server's copy;
  the black, alpha-255 one is the client's, and it is the one the original draws.
- Test 65 made world models see-through only when the object alpha is below 255, and kept only
  flag-0x200000 objects in that pass. Both rules picked the server's copy: it was blended, while the
  client's copy (the one the original draws) was drawn solid and lightmapped underneath. That is the
  opaque water.

### Change made in renderer test 69 (19 Dec)

`modules/renderer/world3d.c`:
1. `node_list_end()`: the node object walks (`draw_world_models`, `dlights_collect`) stop at the first
   object with +0x13c != 0, as 0x100362f0. Objects with flag 0x1000 are skipped, also as 0x100362f0.
2. A world model is translucent when its first polygon's surface has flag 0x8 (0x10030aa0); object
   colour and alpha play no part. The flag-0x200000 filter is gone (the server copies never get there).
3. Unchanged: the translucent pass itself (test 68: texture alpha, src-alpha blend, no depth writes,
   no lightmap). Its alpha test (GREATER 0) only drops fully clear texels, which blending would not
   show anyway.

Effect in the snapshot (client copies only, visible): 4 water containers and 11 flag-0x8 world models
(pier and similar, object flags 0x2001) are now blended as in the original; 5 world models stay solid.
To check in game: the water from above and below, and the pier and fences (they now blend instead of
alpha-testing, with no depth writes, as the original), and doors (previously drawn twice: both copies).

## Fences and other cut-outs: a deliberate difference (test 106, 22 Dec)

Row 13 has no depth writes and no sorting, and fences, grates, gates and ladders go through it like the water. So in the original too, whatever
is drawn later shows on top of a nearer fence: flames and other sprites (row 15), or a further fence later in the list. Reported by PaulloDEC in R2M1
(TEXTURES\R2M1\GE_WOODFENCE). 295 textures across the levels are used this way.

Ringmaster draws each see-through world model in two parts (`draw_see_through`), split by the texture's alpha at `Tex.solid`:
- solid part: right after the decals, before row 8, blended as before but with depth writes;
- the rest: in row 13's place, without depth writes. A pixel is in exactly one part, so the surface itself looks the same.

`Tex.solid` is 0.5 for a cut-out (at least 5% fully clear, and more solid than soft texels), otherwise 0.94, so water, glass and cobwebs hide
nothing, except fully solid texels such as the lead in a window. Known limit: far away, where the mipmaps mix planks and gaps, a dense fence
hides things in its gaps too, and a thin one (chain-link) hides nothing.

Checked by drawing PaulloDEC's snapshot again with both versions (`test/wine/scene_replay.c`): the flame, two overlapping fences, and a fence with
nothing behind it (no pixel changed); and in `world_test.c` for a fence, glass, a leaded window and a cobweb.

## Draw mode 2 (object lists) and the skybox (19 Dec, character select and intermission snapshots)

- `RenderSceneBody` in draw mode 2: if the skybox is on, `BuildSkyBox` (0x1001dc90) + `DrawSkyBox`
  (0x1001e2d0); then every listed object goes through its type handler (lights, models, sprites,
  world models...), then the normal `DrawScenePasses`. No level, no sky list, fog forced off.
- Skybox: render table +0xf4 copies six SharedTexture pointers (0x1016724c), +0xf8 stores the
  on flag (0x10166fac). The box is 12 triangles, x and z +-2, y +-1.25, UVs 1/256..255/256, centred on
  the camera in world axes; two triangles per texture in the order DN, LF, FR, RT, BK, UP; white,
  z test, z write, alpha test and fog off. Draw mode 1 draws it after the sky and before the level.
  At character select the textures are `TEXTURES\SKYBOX\SKY_*.DTX`: the nebula backdrop.
- View: `SetupSceneView` hands fov x and fov y unchanged to `SetupProjection` (0x10016b60) with the
  rect (x2, y2 less 0.1) and a near plane of 7. No aspect correction.
- The original draws the view straight over the back buffer: whatever 2D the game drew earlier in
  the frame stays behind anything the 3D leaves empty (it clears colour only through r_Clear).
- The intermission's list also has four type-4 lights (white, red, green, blue) next to the player;
  the original lights the models with them. Ringmaster's object-list path uses a fixed light
  (0.9) for now.

- Models (type-table handler 0x1002b6a0, `ObjHandler_Model`; findings.md called it a close-object
  sorter): object alpha (+0x3b) 255 -> VS_MODELS, else VS_MODELS_TRANSLUCENT; flag 0x40 picks the
  CLOSE variants. So see-through models are always drawn after every solid one (rows 2 and 8),
  in draw mode 2 too. Ringmaster test 71 does the same in its object-list path.
- Projection (`SetupProjection` 0x10016b60): x scale 1 / tan(fov x / 2), y scale 1 / tan(fov y / 2)
  over the rect. Ringmaster matches this for part-screen views since test 70, so any crop left in
  the intermission portrait is the game's own framing at that screen shape (to compare with vanilla).

Ringmaster renderer test 70: skybox (both modes), no Hor+ for views that don't span the screen's
width (the intermission portrait at (32, 36)-(624, 624)), and object-list scenes get the 2D drawn
under their rectangle as their background (except the full-screen first-person weapon list).

## Model lighting, checked against the code (19 Dec, fortune teller snapshots)

`DrawModel` 0x1000fae0:
- Ambient A = object colour (+0x38..+0x3a; 0 when TintModels and flag 0x4 and alpha 255) + model add
  (SceneDesc +0x1c).
- **Without flag 0x200**: A = (A + dynamic lights at the model) x light scale, clamped; model hook;
  directional D = (light grid at the model, or 0 without a world) + model directional add, x light
  scale, capped at 255 - A; cloud shadow.
- **With flag 0x200**: A = A x light scale, clamped; model hook; **D = (255 - A) x light scale**: no
  light grid, no dynamic lights. (findings.md had D from the light grid for every model.)
- Then flag 0x8 clear: 16 bands A + D x k/16 by the normal against a fixed direction from above.
  Flag 0x8 set: `ModelLight_Flag8` 0x10014d90: lights = the grid colour 128 units from the model
  towards the camera (radius 512, r^2 262144) plus up to 3 dynamic lights within reach (radius **2 x**
  the light's, colour = its colour bytes / 255); `ModelLight_NodeDirections` 0x10014fb0 turns each
  light into one direction per model node (node origin to light); per vertex (0x10013f16..
  0x10014127): sum of colour x (1 - d^2 / r^2) x max(0, n . L_node), d from the vertex, n = normal
  bytes / 127, clamped to 1, x 255; alpha = object alpha. No ambient.

Ringmaster test 72: flag-0x200 models use D = (255 - A) x light scale (the gold portal frame and
the rest of the fortune teller's set), flag-0x8 dynamic lights as above, and back faces are culled
on all models (outside mirrors; `[Display] ModelCulling`). In the model files cross(v1 - v0, v2 - v0)
points outwards (checked on RAVENBALL, EXIT_A/B, CANDLE, RAVENHEAD, PABLO). The crystal ball
(RAVENBALL: flags 0x62a9, alpha 238) is see-through, so without culling its far side showed through.

## Line-system segments drawn as lines

`DrawLineSystemObject` (0x100279b0): a segment whose flag bit 0 is clear is a **line**, not a ribbon:
`DrawPrimitive(LINELIST, 2 vertices)` from vertex 0 to vertex 1 (the 40-byte vertices at +4 and
+0x2c), RGB from the vertices, alpha = object alpha x vertex alpha, object transform when flag 0x8;
no texture is bound for it. Direct3D lines are one pixel wide. Ringmaster skipped these segments
until test 71 (findings had bit 0 as "draw"); test 71 draws them, widened by view height / 480
unless `[Display] LineScale=0`.

The 19 Dec tracer snapshot (shooting, R1M1) holds no line segments: its tracers are ribbons (one
segment each, flags 3, about 930 units long, 0.6 to 6.7 units wide, vertex alpha 0.04 to 0.84,
additive), drawn by Ringmaster with the original's geometry, blending and no alpha test. Seen from
that camera they are 47 to 543 px wide at the near end and 1 to 10 px at the far end at 2160 lines,
the same proportions as the original at any resolution.

## Decals (polygon sprites), 19 Dec

- A flat sprite (flag 0x8) whose object +0x154 names a polygon (low 16 bits: node index in its BSP,
  node +4 = the polygon; high 16: world-model index into world +0xa4, or 0xffff = the main BSP at
  world +8) is clipped to that polygon before drawing (`ClipSpriteToPoly` 0x100301d0: one plane per
  edge, normal = N x (vertex - previous vertex), kept where n . p - d > 0; nothing at all if the
  camera is behind the polygon, camera . N - d <= 0.01).
- With object flag 0x4 as well (splats: flags 0xd), the clipped polygon is copied into a pool record
  (`DecalPool_Alloc` 0x10015ff0; 0x110 bytes: up to 8 vertices of x, y, z, colour, u, v; +0x100
  count, +0x104 polygon id, +0x108 texture, +0x10c next) and appended to the polygon's list
  (`Decal_LinkToPolygon` 0x10016130; the list head lives behind polygon +0x00, allocated through
  RenderStruct +0x34). Pool size = `cv_SurfSprites` (default 1024, at most 1024); when full the
  oldest record is unlinked and reused. Changing SurfSprites empties it (`SurfSprites_CheckReset`).
- Each frame `QueuePolygonDecals` (0x1000d460) collects the records of visible polygons and
  `Pass_PolygonDecals` (row 7) draws each as a fan with its stored colour, in the translucent state.
- The engine deletes splat sprites after one frame; the records are what keep them on the walls.

Ringmaster test 75 does the same with its own pool ([Display] Decals, default 1024), drawn every
frame before the see-through models with depth test, no depth writes and a small polygon offset.
Checks on the 19 Dec snapshots: Ringmaster's world pointer is the original's (renderer context +0
here, +8 in d3d.ren's own context layout); world +0xa4 / +0xa8 hold the world-model BSPs (6 in
R1M1's fortune teller room); node +4 polygons are sane; the edge-plane rule keeps every sampled
polygon's own centre (199 of 199).

## Other open items this settles or touches

- **Blood decals** (todo): the original draws flat sprites on world polygons from per-polygon lists
  (polygon +0x00, chained through +0x10c), queued by `QueuePolygonDecals` 0x1000d460 during the world
  draw and drawn by `Pass_PolygonDecals` (row 7) with the translucent state. Worth reading next,
  since Ringmaster's splats vanish after one frame.
- **Canvases and fences relying on alpha test** (Ringmaster tests 30/31): in the original the alpha
  test never cuts. Blood canvases with blending off would show their whole card unless the game's
  canvas code turns blending on through the interface. To check against `Pass_CanvasesSolid`'s
  interface state before changing anything.
- **Additive anything** depends on `DAT_1016709c` (the ValidateDevice probe). On hardware that
  failed it, glows fall back to normal blending; Ringmaster can treat it as always 1.
- findings.md calls 0x10166920 the "mirror flag"; the console-variable table names that float
  `VisInterval` (default 1). The walk's mirror test is `context +0x454`. To be reconciled when the
  mirror code is read.

## Model placement (19 Dec)
DrawModel's caller 0x1000f920 sets the model origin to object +0x40 + object +0x1a0 (an offset the
game sets, e.g. (0, -6, 0) on the player body in a cutscene), used for the world matrix, the light
grid sample, dynamic lights and the frustum test. Node matrices: 0x10034e90 -> 0x10034610, M(node)
= M(parent) x [slerp(qA, qB, t) | lerp(pA, pB, t)], keyframes 0x1c bytes (pos 3, quat 4); root row z
negated when model data +0xdc != 0.
Vertex-animated nodes (node +0x2a & 4): 0x10035430 decodes each deforming node's vertices into the
model's vertex array (anim +0x14 records: +0x08 data, +0x10 scale, +0x1c offset, count = node +0x20);
for the same animation it lerps the raw bytes and BuildNodeMatrices multiplies the node's matrix by
diag(scale)+offset; across two animations it decodes each and lerps, and the node keeps its plain
matrix. Every vertex is then transformed by the matrix of its node (vertex byte +0x17), 0x1000f8a0.
