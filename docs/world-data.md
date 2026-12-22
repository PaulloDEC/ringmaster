# KPC (LithTech 1.5) world and texture data, as the renderer sees it

Mapped from the test-5 memory snapshot (work PC, level "Bad Streets 1") and
checked against what the original `d3d.ren` (US 1.13) reads. d_ren's LithTech 1.0
layouts were the starting hypothesis; differences from 1.0 are noted.

## Getting to the world

- `CreateContext(RenderContextInit *init)`: the original keeps only `init[0]`, the
  **main world**, storing it in its context at `+8` (context `+0xc` = 0xffff).
  The rest of `init` is stack leftovers.
- Each frame `SceneDesc +0x34` = the context we returned (see renderer-interface.md).

## Main world (1.5)

| Offset | Field |
|---|---|
| +0x08 | **main BSP** (the level geometry) — e.g. 12,823 polygons, 17,965 points, 78 textures |
| +0x54..+0x68 | extents and 1/extents (floats) |
| +0x6c..+0x98 | more extents (min/max, ±200) |
| +0xa4 | world models array (`WorldData*`), +0xa8/+0xac count ×2 (163) |
| +0xbc | world info string (`WorldName "Bad Streets 1"` …) |
| +0xc8 | self |
| +0xcc | render context (ours) |

Differs from d_ren's 1.0 MainWorld (world models 12 bytes later; BSP at +8, not +4).

`WorldData` (world model entry): `+0` BSP (original), `+4` BSP (transformed copy), `+8`, `+0xc` links, `+0x10` self.
World models are doors, lifts etc. (small BSPs, positioned by their objects).

## BSP (same layout as d_ren's 1.0 WorldBsp)

| Offset | Field |
|---|---|
| +0x00 | memory used |
| +0x04 | next section (file offset) |
| +0x08 / +0x0c | planes / count (plane = normal xyz + dist, 16 bytes) |
| +0x10 / +0x14 | nodes / count |
| +0x20 / +0x24 | surfaces / count |
| +0x30 / +0x34 | leaves / count |
| +0x44 | root node |
| +0x4c / +0x50 | **polygon pointer array** / count |
| +0x54 / +0x58 | **points** (vec4) / count |
| +0x5c / +0x60 | portals / count |
| +0x64 | texture name block ("textures\R1M1\…") |
| +0x68 / +0x6c | texture name pointers / count |

## Polygon (1.5 = 1.0 shifted by 4 bytes)

| Offset | Field |
|---|---|
| +0x00 | (new in 1.5; 0) |
| +0x04 | centre (vec3) |
| +0x10 | radius |
| +0x14 | surface |
| +0x30..+0x3c | lightmap page / info / data, frame code (to confirm) |
| +0x44 | vertex count (u16), extra vertex count (u16, T-junction fix-up set) |
| +0x48 | vertices, 24 bytes each: point pointer (vec4), texture UV (float ×2, in texels), lightmap UV (×2), colour (RGBA) |

Drawn as a triangle fan over the first `vertex count` vertices.

## Surface (1.5)

| Offset | Field |
|---|---|
| +0x00..+0x3f | texture mapping vectors (O, P, Q, lightmap P/Q …) |
| +0x40 | self pointer (list link?) |
| +0x44 | **SharedTexture*** (what the engine passes to BindTexture) |
| +0x48 | plane |
| +0x4c | flags (1.0 SurfaceFlags: 0x1 solid, 0x4 invisible, 0x8 transparent, 0x10 sky, 0x20 bright, 0x80 lightmap, 0x1000 directional light …) |
| +0x50 | u16 texture flags, u16 texture index |
| +0x54 | index |

## Textures

`BindTexture(SharedTexture *t, int force)` in the original:
1. if `t+0x10` (renderer's own handle) is set and not forced: nothing to do;
2. `TextureData *d = engine->GetTexture(t, &tmp)` (RenderStruct `+0x04`);
3. build the renderer's texture from `d` (`0x10025010`, `0x100242b0`), store the handle in `t+0x10`;
4. `engine->FreeTexture(t)` (RenderStruct `+0x08`) — the pixel data is gone afterwards.

`UnbindTexture(t)` releases `t+0x10`.

TextureData (as read by `0x100242b0` / `0x10025010`):

| Offset | Field |
|---|---|
| +0x0c / +0x0e | width / height (u16, DTX header) |
| +0x10 | mipmap count (u16) |
| +0x14 | flags: 0x1 full-bright, 0x2 **alpha mask present**, 0x20 … |
| +0x1c | mip bias / group (byte) |
| +0xb8 | **palette** (256 entries × 4 bytes after a header; colour bytes +1 R, +2 G, +3 B) |
| +0xc4 | flags (bit 2 checked) |
| +0xc8 + 20·i | mipmap i: width, height, stride, **pixels** (8-bit palette indices), **alpha** (4 bits per pixel, two per byte) |

## Still to map

- Lightmaps: per-polygon data and UV generation (`d3d.ren` near `0x100374c2` in 1.0 terms).
- Objects in the scene list: models, sprites, particles, line systems, poly grids.
- Sky, fog, environment map, global pans.
- Visibility (leaves/portals) — not needed at first: a modern GPU can draw the whole level.

## Lightmaps (confirmed on snapshot polygons)

- Polygon `+0x24`: lightmap origin (vec3). Polygon `+0x38`: lightmap data
  `{u8 width, u8 height, width*height RGB565}`, packed back to back per BSP.
- Lightmap axes: surface vectors at `+0x24` and `+0x30` (they carry the texture
  scale). Grid: main world `+0x04` (20.0 world units per texel).
- Texel position of a point: `dot(p - origin, axis) / grid + 0.5`.
- Size rule: `floor(max projection / grid) + 2` per axis (matches every polygon checked).
- Polygons without lightmaps use their vertex colour; surface flag `0x20` = full bright.

## Objects (KPC 1.5, verified in the Bad Streets 1 snapshot)

Objects are found the same way as in LithTech 1.0: each BSP node has a circular
object list at node `+0x28` (`ObjectList {prev, next, object*}`; walk `prev` from the
head until you are back at the head). 688 distinct objects were found this way.

KPC's object layout matches d_ren's 1.0 layout up to `+0x34`, then has 8 extra bytes:

| Offset | Field |
|---|---|
| `+40` | flags (bit 0 = visible) |
| `+44` | user flags |
| `+56` | colour (RGBA) |
| `+64` | position (vec3) |
| `+76` | rotation (quaternion x, y, z, w) |
| `+118` | object type (byte; 0 normal, 1 model, 2 world model, 3 sprite, 4 light, 5 camera, 6 particles, 7 polygrid, 8 line system, 9 container) |

Snapshot counts: 301 sprites, 162 models, 118 world models, 74 containers, 30 normal.

World models (doors, lifts and other moving brushwork):

- `+320` points to the WorldData entry (the same pointers as in the main world's world-model array).
- WorldData `+4` is the BSP in world space at the object's original placement. The engine does
  not move it (test 8 drew doors that never opened). `+0` is another copy, sometimes centred on the origin.
- `+324` holds a 4x4 matrix (row-major, translation in the last column) that maps the stored
  geometry to where the object is now; `+388` holds its inverse. A door at rest has an identity
  matrix plus a tiny offset (its position minus the centre of its geometry).

## Lightmap brightness

The original renderer combines texture and lightmap with MODULATE, or MODULATE2X when the
console variable `Saturate` is 1 (default 0). Ringmaster reads the same variable.

## Models (KPC 1.5, from the character-select snapshot, 14 Dec 2026)

Single-player keeps two copies of every object: the server's and the client's. Both are linked
into the BSP nodes. Only the client copy has a texture; for models, bit 2 (0x4) of the model
flags at `+360` is set on the server copy.

Model object (type 1):

| Offset | Field |
|---|---|
| `+92` | scale (vec3) |
| `+328` | SharedTexture* |
| `+352` | ModelData* (shared by every instance of a file) |
| `+360` | model flags (0xffff0000 high half; 2 = looping; 4 = server copy) |
| `+0x16c` / `+0x178` | previous / current {animation index, keyframe, time ms} |
| `+0x184` | float blend between the two keyframes |

ModelData (d_ren's 1.0 layout plus 4 bytes from `+0x80`): `+0x0c` file name, `+0x84` nodes[] /
`+0x88` count, `+0x8c` vertex-animated nodes[] / `+0x90` count, `+0x98` vertex count,
`+0x9c` vertices (28 bytes: pos, uv, normal[3], node index, 2 x u16 LOD), `+0xa0` vertices used
by the full-detail mesh, `+0xa4` face count, `+0xa8` faces (10 bytes: 3 x u16 index, normal[3], pad),
`+0xac` per-face UVs (6 floats), `+0xcc` node matrices (last evaluated pose), `+0xd4` command
string, `+0xfc` animations[] / `+0x100` count.

Animation: `+0x00` name, `+0x04` length ms, `+0x34` keyframes (44 bytes, time ms first) /
`+0x38` count, `+0x40` AnimNode*[node count]. The root's AnimNode sits inline at `+0x44`.

AnimNode (52 bytes): `+0x00` ModelNode*, `+0x04` animation, `+0x08` packed vertices (3 bytes
per vertex per keyframe, vertex-animated nodes only), `+0x10` scale vec3, `+0x1c` offset vec3
(position = byte * scale + offset), `+0x28` per-keyframe transform {vec3 pos, quat x,y,z,w}
(28 bytes) relative to the parent node, `+0x2c` parent AnimNode, `+0x30` next.

ModelNode: `+0x00` name, `+0x1c` deformed vertex indices (u16) / `+0x20` count, `+0x28` u16 index,
`+0x2a` u16 flags (1 null, 2 triangles, 4 vertex animated), `+0x30` children / `+0x34` child count.
Nodes are stored parent first, so parents follow from the child counts.

Rigid vertices are in their node's space. Vertex-animated nodes give positions in their
parent's space. The root's transform is a 180-degree turn about Y; the engine's evaluated node
matrices also mirror z. A Python version of the posing is in the snapshot tools.

Test 12 feedback: with the pre-root transform mirroring z, props and characters faced
backwards. Mirroring x instead (net effect with the root's half-turn: mirror in z) is the
default from test 13. Faces can use vertices past the `+0xa0` count, so all `+0x98` vertices
are posed.

SceneDesc `+0xa0` / `+0xa4` is a list of extra objects (3 world models with flags 0x1001 in the
intro scene: probably the sky). `+0xe0` / `+0xe4` is the object list used by draw mode 2.

Test 13 feedback and the F11 snapshot (white triangle):
- The white triangle is `MODELS\DEFAULT.ABC`, the default model on invisible game objects. Its
  object colour at `+56` is 0x00000000. The colour's top byte (`+59`) is alpha; 0 means don't
  draw. Ordinary objects have 0xff000000. Sprites show varying alpha (fading).
- Drums, mic stand and the fortune teller's table use textures with 4-bit alpha masks
  (texture flag 2). Alpha-testing them cut out pieces. On models the mask most likely marks
  the environment-mapped (shiny) areas, so models now ignore it.
- In a level, draw mode 2 also appears (object list of 5, extra list 5) after the world;
  this is probably the first-person weapon.

Hidden model nodes (cutscene snapshot, 15 Dec 2026): model object `+0x194` points to a list of
node indices ending in 0xff. The player's PABLO.ABC lists 9 8 6 5 2 7 4 3 (torso, head and arms),
because PABLO_TORSO.ABC and PABLO_HEAD.ABC are drawn on top; PABLO_TORSO hides its node 2.
Faces using a hidden node's vertices are skipped.

Sky (15 Dec 2026): SceneDesc `+0xa0` / `+0xa4` lists the sky's world models (flags 0x1001 /
0x3001), which sit in a separate box in the level. `+0x70` and `+0x7c` hold that box's min and
max; the objects are centred in it. `+0x88` and `+0x94` hold two more points, symmetric about the
centre (possibly limits for moving the sky view). Test 18 draws the sky from the box centre
with the player's view direction, then clears depth and draws the level.

## Sprites (first-weapon cutscene snapshot, 18 Dec 2026)

Object type 3. In the snapshot's level: 198 visible sprites, 6 line systems (type 8), no particle
systems (type 6) in the BSP node lists.

| Offset | Field |
|---|---|
| `+0x140` | SpriteData* {link[3], SpriteRaw*} |
| `+0x148` | SharedTexture*[frames] (same list as SpriteRaw +0x20) |
| `+0x14c` | time in the loop, ms |
| `+0x150` | control flags (3 = play, loop) |
| `+0x158` | SpriteControl vtable, `+0x15c` self |

SpriteRaw (60 bytes): name[32] ("Untitled" for every sprite here), `+0x20` SharedTexture*[],
`+0x24` frame count, `+0x28` loop length ms. Size on screen = texture size x scale (`+92`); the
sparkles are 32x32 textures at scale ~0.06-0.17. Colour `+56` is RGBA (alpha fades out).
Object flags seen: 0x10, 0x11, 0x18, 0x19, 0x218, 0x219, 0x4032011, 0xa2, 0xa3. Bit 0x8
sprites carry real rotations (decals/oriented sprites). 0xa3 sprites have no sprite data.

Line systems (type 8) in the 18 Dec snapshot: 6 visible ones around the player (flags 0x11),
but every one had an empty line list (`+0x128` / `+0x12c` both point back at `+0x128`, the
list head; d_ren's 1.0 layout has this sentinel at +304). `+0x140` points to a shared block
(0x140a7e8), `+0x144` = 1. Need a snapshot while the streaks are visible to see a line entry.

Line systems are ribbons in KPC (light-streak snapshots, 18 Dec): object `+0x1f0` and
`+0x1f4` each point 16 bytes into a run of 196-byte segments from a shared pool (pool
descriptor at `+0x140`: element size 196). Segment: `+0` SpriteRaw* (texture; "Untitled",
1 frame), `+4` pointer, `+8` 0, `+12` flags (3), `+16` segment count (17, first segment only),
`+20` four 40-byte vertices {pos[3], u, v, 0, r, g, b, a}; v0/v1 and v2/v3 are the two edges at
each end. Consecutive segments join end to end. Bounds at `+0x20c` (min), `+0x218` (max),
`+0x224` (centre), `+0x230` (radius). The old `+0x128` line list stays empty.

Ribbon follow-up (test 23 drew blocky, gappy streaks):
- Every segment has the same 20-byte header {SpriteRaw*, 0x168472c8, 0, 3, 0x11}; 0x11 is not
  a count. A "run of 17" was a wrong guess: consecutive pool elements belong to different
  ribbons (their v ranges overlap), so test 23 drew a scattering of other ribbons' pieces.
- Segments are 196-byte pool elements that start 0x20 before the 0x11 word:
  `E+0` pointer (often another line system), `E+4` / `E+8` links, `E+0xc` pointer, `E+0x10`
  SpriteRaw*, `E+0x20` 0x11, `E+0x24` four 40-byte vertices. Stored link values point at E+0x20.
- Some walks through `E+4` from `+0x1f0`, or `E+8` from `+0x1f4`, end exactly at the object's
  `+0x148` (d_ren's in-object sentinel line at +304, +24 for KPC) — so `+0x148` is the list
  sentinel and `+0x1f0` / `+0x1f4` are probably its first / last. Other walks hit invalid
  memory, so the link offsets are not fully right yet.
- Ribbon texture: 16 x 64 with alpha; u runs across the ribbon (0.031..0.969), v along it.
- Solved from the original d3d.ren (0x10027c40..0x10029030): the segment pointer is the 0x11
  word itself. Walk p = object [+0x1f4], p = [p+0xac], until p == object+0x148. Segment:
  +0 flags (bit 0 draw, bit 3 = vertices need the object transform), +4 four 40-byte vertices,
  +0xb4 SpriteRaw*, +0xb8 sprite data. In the snapshot each ribbon has 9-27 segments with v
  rising 0.031 -> 0.96 along it.

## Fog (18 Dec 2026)

The original d3d.ren reads console variables FogEnable, FogNearZ, FogFarZ, FogR, FogG, FogB
(0-255), SkyFogNearZ, SkyFogFarZ (and has a "CoolFog" option). cshell.dll sets them from the
level (ServerEnableFog, ServerFogR..., ServerSkyFog...) and its "EnableFog"/"FogClipping"
options. Test 25 applies linear fog by distance with those values; the sky pass uses the sky
fog values when SkyFog is on; additive glows fog towards black.

## Canvases: blood (18 Dec 2026)

Object type 10 appears when enemies bleed (5 -> 11 in the two snapshots). It's sprite-like
(texture list at `+0x144`/`+0x148`, SpriteControl at `+0x158`) plus `+0x164` a draw function in
cshell.dll (0x2006f590) and `+0x168` its data (a C++ object; its vtable[7] draws). The original
d3d.ren (0x10026760) calls `fn(&iface, object, data)` (cdecl) with iface at 0x1016a0d0, vtable
0x100422b0, nine thiscall methods:

| # | Method | Notes |
|---|---|---|
| 0 | DrawPoly(verts, count, flags) | world-space fan; 32-byte vertices {x,y,z,w, ARGB, specular, u, v} |
| 1 | DrawPoly(verts, count, flags) | camera-space fan |
| 2 | SetState(state, value) | 0 blend on, 1 z test, 2 z write, 3 src blend, 4 dst blend (D3DBLEND values) |
| 3 | GetState(state, &value) | |
| 4 | Get(&ptr) | returns iface+0x30 |
| 5 | GetViewport(&info) | width/height floats per camera, index at +0x20, count at +0x24 |
| 6 | SetTexture(x) | -1 none; 0 the object's own frame 0; else sprite struct with frames at +8 |
| 7 / 8 | SetTexture(0) / SetTexture(-1) | |

Defaults before each call: blend off, z test on, z write on, src alpha / inv src alpha.
Test 26 implements this interface in OpenGL.
- Test 27 crash: cshell.dll+0x6e69f read [ctx+0xc]+8, i.e. the canvas "Get" method's block
  must be real. The original (0x100259b0) fills iface+0x30 with seven pointers to its 4x4
  view matrices (0x101661a4 ... 0x10166324, 64 bytes apart), then copies 12 floats from
  0x10166518 (three axis vectors and the camera position), a float from 0x10166554, two bytes and
  two dwords. The blood code uses matrix 3 as world -> camera (row-major, translation in column 3).
  Matrix 6 is the full world -> clip transform (DrawPoly multiplies by its 4th row).
- GetTextureInfo scales are 1/width, 1/height: the blood code computes the far texture coordinate as (width - c) * scale (cshell 0x2006f6f0). Test 28 returned 1.0, so the blood texture tiled ~30 times per quad.
- Blood canvases never turn blending on (state 0 stays 0, as in the original default at 0x10025a80); they rely on the scene-wide alpha test to cut the card to the splat. Test 30 alpha-tests canvas polygons whenever blending is off.
- Some blood textures have no alpha mask (texture flags without 2). Test 31 gives canvas textures without alpha a black-keyed copy (black = transparent), on the assumption that the original colour-keys them.

Sky layers (flythrough snapshots, 18 Dec): the R1M1a sky list has 5 world models: floor (6 polys,
surface flags 0x141), backdrop box (54, 0x161), two cloud sheets (6 each, object flags 0x3001,
surface flags 0x169 = +0x8, textures with alpha) at y -584 and -512, and a 271-poly piece
(surfaces 0x1081, texture-flag high words 0-7). The 271-poly piece was drawn last and covered
the clouds; test 33 draws objects with flag 0x2000 after the rest. The cloud objects don't move
between snapshots (+324 transform and position unchanged) and the SetGlobalPan structs are
all zero. (Solved 22 Dec: the objects stay put, but their surfaces have the Pan effect, and the engine
rewrites the polygons' texture coordinates every frame; see findings.md, "Level survey".) cshell.dll has PanSky, PanSkyTexture,
PanSkyScaleX/Z, PanSkyOffsetX console variables; d3d.ren has SkyScale and EnvPanSpeed.

Sky, from the original d3d.ren (18 Dec, test 35):
- Sky camera (0x100197d0): t = (camera - level min) / (level max - level min) per axis, using the
  main BSP's bounds at `+0xe0` / `+0xec`; sky eye = SceneDesc `+0x88` + t x (`+0x94` - `+0x88`).
  In R1M1a that's a 168 x 102 x 504 box around the sky centre, so the near cloud sheets slide
  against the backdrop as the player moves. That is the cloud "movement"; nothing pans them.
- Drawing (0x1001eed0): z test and z write off; pieces in list order (floor, backdrop, cloud,
  cloud, city), so the city covers the clouds. A piece whose first polygon has surface flag 0x8
  blends (SRCALPHA / INVSRCALPHA); others are opaque. Each piece is walked back to front through
  its BSP, drawing only polygons that face the eye, with every vertex put through the piece's
  `+324` matrix (near identity for these pieces).
- Test 33/34 moved the clouds after the city, which hid the city behind them; with the camera
  fixed at the centre the clouds never moved, so they read as part of the backdrop.
- Facing check: (v1 - v0) x (v2 - v0) points to the front; from the sky eye only each cloud
  box's underside and the floor's top face pass.

## Sprite flags and lens flares (18 Dec, test 36)

From the original d3d.ren: sprites go into lists by object flags (0x1002fb90) and are drawn in
this order (0x1002fd00): no 0x10 / no 0x80 (normal transparency, depth tested); 0x10 (src alpha
+ one: glow); 0x10 + 0x80 (glow, no depth test); 0x80 (normal transparency, no depth test).
0x40 picks another set of lists used in a different mode. Sprite drawing (0x1002dfd0) branches
on 0x8 (oriented), 0x2 (0x1002e110) or plain.

Lens flares (first level, corridor ceiling light): flags 0xa3 = 0x80 | 0x20 | 0x2 | 0x1, a
32x32 one-frame sprite, colour white, scale 1. Hidden flares are 0xa2 with alpha 0 (the game
does the occlusion check). In 0x1002e110 with flag 0x20, with z = camera-space depth:
- size x z / 256 (constant size on screen),
- alpha x clamp(z / 768, 0, 0.75),
- angle = z x 2pi/1024 + pi x dot(unit vector to the sprite, camera right), turned about the
  view axis.
Without 0x200 the 0x2 path also lights the sprite from the light grid (not done yet).

## Debris (box-break snapshot, 18 Dec, test 37)

Breaking a box spawns ~100 line systems (type 8, object flags 0x1), each with one segment whose
flags are 13 = 0x1 draw | 0x4 | 0x8. In the original (0x10027c40): 0x8 = the vertices are in the
object's space (its position, rotation and scale move and spin the piece); 0x4 = only the first
fan is drawn, a triangle of vertices 0, 1, 3 (vertex 2 is junk). Texture from the segment's
SpriteRaw at +0xb4, UVs around -1..0. Line systems are drawn in two lists (0x10027890): additive
(dest ONE) for one, normal transparency for the other, with fog off while drawing if
0x101668c8 is set. Ringmaster picks additive by object flag 0x10, as for sprites (streaks are 0x11).
- Line-system texture (0x10027d7b): object flag 0x2 -> [object +0x23c], else [segment +0xb8]; either
  points at a SharedTexture* (the segment's +0xb8 equals SpriteRaw +0x20 frame 0). The sword trail
  (4 line systems, flags 0x43) has flag 0x2 and segments with no texture of their own; test 37
  reused the previously bound texture for it (test 38 fixes).

## Canvas particles: fire, frost, blood (fire-dog snapshot, 18 Dec, test 43)

Canvas objects (type 10, draw fn cshell 0x2006f590 -> data vtable[7] 0x2006e520) hold a particle
list: [[data+8]+0xc] first, next = [p+0x64] - 0x58. Particle: +0x10 position, +0x1c rotation
(quaternion), +0x28.. colour, +0x30 scale, +0x48 alpha?, +0x4c flags. Particle flag 0x8 -> drawn
in world space with its own rotation (0x2006f620); otherwise camera-facing (0x2006e5e0, DrawPoly
in camera space). Fireballs: canvas flags 0x211, particles 0x11. Ice-gun frost: canvas 0x2d1,
particles 0xd1. Both camera-facing.
- Camera-facing cards: position through ctx matrix 3 (world -> camera); the card's axes are the
  ctx up (+0x1c) and right (+0x28) vectors, spun about forward (+0x34), then through the 3x3 of
  ctx matrix 1. So matrix 1 must be world -> camera too. Tests 28-42 gave camera -> world there,
  turning each card by the camera's rotation (cards looked flat and fixed in the world).
- Particle flags pick the blend: 0x10 -> dest factor ONE (added glow), else inverse src alpha;
  source always src alpha; 0x80 -> no depth test. The game never touches state 0 (blending on):
  canvases without byte +0x134 bit 0x10 start with blending ON and depth writes OFF (0x10025b50);
  with it, blending off and depth writes on (0x10025a80). Object flag 0x80 turns fog off while
  the canvas draws. Test 43 applies all of this; glow cards use the texture as is (no black key).

## Mirrors (mirror snapshot, 18 Dec, test 44)

client.exe registers surface effects Pan, Rotate, Warble, Portal, Mirror (table 0x1d419d0, 16-byte
entries {name, handlers}). "Mirror" (0x1cc92b0) applies to surfaces with flag 0x80000 that aren't
invisible: it sets the surface's +0x58 word to 0x7ffe and +0x5a from its arguments. The original
d3d.ren finds mirrors by (+0x58 & 0x7fff) == 0x7ffe (0x10012021, 0x1001cc0c) and draws the
reflected view when the camera is in front of the plane. The snapshot's mirror: one 4-sided
polygon on a world model (two copies, server/client), surface flags 0x80108, +0x5a = 1, plane
z = 3052 facing -z, 128x128 texture with alpha. Test 44: stencil-masked reflected pass (level,
world models, models, effects), clipped to the room side, then the glass texture blended on top.

## Blood decals (corner snapshot, 18 Dec)

The game's splats are sprites (cshell/object.lto: sprites/surface/Splat1-5.spr, GreenSplat1-4.spr).
None existed in the snapshot: no sprite at floor height, none outside the node lists either
(memory scan for sprite objects: 495 found, 455 in node lists, the rest effects at the origin or
far away). So the game hadn't created any splats at that moment. Possibly they depend on a game
setting, or are short-lived. Next: check the original shows splats in the same situation, and
look at cshell's splat code ("BloodSplat Ticks", c_AllowBlood).
- Splat code traced (18 Dec): cshell 0x2005fc10 creates a splat when [this+0x21] == 0, the hit
  record's +0x14 != -1, c_AllowBlood (settings +0x1090, group 4 item 0) is exactly 1, and an engine
  value (client interface 0x201c8de4 vtable +0x48) equals the record's +0x10; it picks a random
  sprites/surface/SplatN.spr and creates (0x200661c0) a sprite object with flags 0xd (visible,
  0x4, rotateable 0x8). Blood canvases need c_AllowBlood == 1 too and the "CanvasParticles"
  console variable == 1, so the setting itself is fine. Test 45 logs "decal sprite" lines when
  any flags-0xd sprite exists, and offsets flat (0x8) sprites towards the camera.
- Mirror modifiers (client.exe 0x1cc9303): the Mirror effect's arguments set bits in the surface's
  +0x5a/+0x5b words: OVERLAY 0x1, ROTATE 0x2, ENVMAP 0x4, WARBLE 0x8, RAINBOW 0x10, UPSIDEDOWN 0x20,
  TRANSLUCENT 0x40, SCROLLX 0x80; +0x5b: SCROLLY 0x1, PULSATE 0x2, PULSATESLOW 0x4, CRAZYSPIN 0x8,
  FOVWARBLE 0x10. The bathroom mirror has OVERLAY (surface flags 0x80108). The fortune teller's
  portal (intro, 8-sided, x = -471, surface flags 0x81101, texture 0xace020) is ALSO a Mirror
  surface (+0x58 = 0x7ffe) with no modifiers, so +0x58 alone doesn't tell them apart; what the
  original does with it is still to be found (d3d.ren 0x100122a5 reads the modifier word).
- Objects in mirrors (d3d.ren 0x10036337): while the mirror flag (float 0x10166920) is set, an
  object is drawn if visible (0x1) OR flagged 0x400 - the player's own body (PABLO parts 0x488,
  0xac8a). Test 46 does the same and leaves out 0x40 (really close: first-person weapon).
- Portal (18 Dec, user's screenshot of the original): the fortune teller's portal shows the level's
  own sky (purple, stars, moving clouds) as through a window. Test 47 treats Mirror surfaces with
  no modifiers (+0x5a == 0) as sky windows: the sky pieces are painted inside the stencil from the
  sky camera, no depth clears. This rule was wrong for ordinary levels; the real one is in findings.md,
  "Mirrors: reflection or sky" (test 98).
- 18 Dec run (test 46): splat sprites ARE created in Ringmaster: flags 0xd, on the floor (y 0),
  colour 255 255 255 229, scale 0.11-0.50. But the same few addresses reappear with new positions
  every 20-30 ms, i.e. each splat is removed almost at once and the memory reused, so none stays
  on screen (the original keeps them for minutes). Test 48 logs each new splat in full (rotation,
  texture, frames, loop, time +0x14c, control +0x150), how many frames each lasts, and writes one
  automatic snapshot at the first splat when Snapshot=1.
- Test 48 run: every splat (flags 0xd, rotation (-0.271 -0.653 -0.653 0.271) = flat on the floor,
  32x32 or 64x64 textures with alpha, 1 frame, control 3) is deleted after exactly one frame,
  often a whole burst at once. Later F11 snapshots hold none. What deletes them is not found yet:
  cshell 0x2005fc10 passes 0x20066560 a local handle ([esp+0x68]) and doesn't keep it; the
  "BloodSplat Ticks" names belong to a profiling-counter list (0x201d7118; engine calls +0x1c8/
  +0x1cc start/stop a counter), not a splat manager. The automatic snapshot taken at the first
  splat (snapshot1 of that run) is the next thing to look at.
- Intro fog (portal): the cutscene fades fog in over ~3.5 s (sky fog 7-68 -> 100-1000, colour
  dark -> 255 108 255). Ringmaster read the fog variables every 64 frames, so sky layers appeared in
  steps; test 49 reads them every frame. Test 49 also leaves mirror/portal surfaces out of the
  normal pass (no polygon offset needed, so frame pieces in front of the glass stay in front).
- Splat clip polygon (18 Dec): the game calls client interface slot 0x36c (client.exe 0x1caf540)
  on each splat, which stores the hit polygon at sprite +0x154 (0x370 stores +0x160, rotation).
  Value = model index << 16 | polygon index, 0xffff = main level (here 0xffff1850). The original
  d3d.ren (0x1002f88e) clips flat sprites to that polygon (0x100301d0) and queues them per polygon.
  Nothing in cshell's data keeps a splat (memory search: only the engine's lists, cshell's "last
  created" 0x201d91fc, and Ringmaster's tracker). Test 50 wraps DeleteObject (slot 0x260) and logs
  the caller for flat sprites, to find what deletes them after one frame.
- Portal frame (test 50): the gold frame is three models (EXIT_A/B/C) just behind the portal
  surface. Drawing order is now level + world models, then mirrors/portals (stencil against the
  level only), then models and effects; portals leave their depth at the far plane.
- Test 50 run: no "splat delete" lines, so cshell never deletes splats through the client interface
  (slot 0x260); the engine removes them itself after one frame. Engine code touching sprite +0x154:
  0x1caf540 (set via interface), 0x1d03cb0 (another setter, sends an update if object +0xf4 & 4),
  0x1cee255 / 0x1cfc72e (reset to -1 at creation). Deletion point still to be found in client.exe.
- Portal frame, second try (test 51): the three frame models share one texture whose alpha marks
  shiny parts, not holes; EXIT_A (the plate, colour alpha 229-238) is semi-transparent and wrote no
  depth, so in test 49 the portal covered the rim, and in test 50 the plate covered the portal.
  Order now: world models, solid models, mirrors/portals (portal depth restored like a mirror's),
  then see-through models and effects.

## Blob shadow; sprite lighting (18 Dec, test 52)

- SetEnvironmentMap (RenderStruct +0xf0, d3d.ren 0x100209f0) stores a texture at 0x101671fc. Its
  only user is 0x10029f20, called from the model draw (0x1002af8b) when the object has flag 0x2
  (LithTech FLAG_SHADOW): it casts down into the world (0x10011290), samples the light there and
  draws one textured fan (blob shadow) with alpha blending. In the freezer snapshot only the
  player's own models (PABLO, flags 0xac8a / 0xe208a / 0x10d2c8b) carry 0x2. (Test 52's claim
  that there is no shine pass was wrong: see "Chrome" below.)
- Sprite lighting (plain 0x1002ec00, oriented 0x1002f350 and glow 0x1002e110 paths alike): unless
  object flag 0x200, colour = object colour x scene light scale (SceneDesc +0x50, copied to
  0x10166580..) + light grid at the position (0x10010af0) + dynamic lights (0x100164b0), each
  channel clamped to 255. Light grid at world +0x30: cells (4 bytes, B G R -), row stride +0x08,
  layer stride +0x20, max index +0x14/+0x18/+0x1c, 1/cell size +0x30.., origin +0x3c..; sampled
  trilinearly. Freezer level: 10 x 6 x 14 cells of 350 units, mostly 255 255 255, so the blue
  (0, 0, 255) frost sprites come out white. Test 52 does this (dynamic lights not yet).

## Chrome (environment mapping) (18 Dec, test 53)

- Renderer console variables (table at d3d.ren 0x10044498..): EnvMapEnable (int 0x101667dc,
  default 0; cshell sets "EnvMapEnable 1", or 0 for a low-detail option), EnvMapAll (0x10166820),
  EnvPanSpeed (float 0x1004431c, 0.0005), EnvScale (0x101667d0, 1.0). cshell also sets
  "EnvMap Textures\metal2.dtx"; the texture reaches the renderer as RenderStruct +0x100
  (SharedTexture*). Object +0x19c overrides it per object.
- Model draw 0x1000fae0: chrome on when (EnvMapAll or object flag 0x20) and EnvMapEnable and a
  texture (RenderStruct +0x100 or object +0x19c). Vertex callbacks 0x1000ee20 / 0x1000eeb0:
  normal = signed bytes vertex +0x14..+0x16, node = +0x17, through per-node matrices (node x
  object rotation/scale/position, built by 0x10034e90): u = row0.n / (254 x EnvScale) + 0.5 +
  EnvPanSpeed x camera.x, v = row1.n / (254 x EnvScale) + 0.5 + EnvPanSpeed x camera.z. Objects
  with flags2 (+0x2c) 0x20 also add a running time (frame time from SceneDesc +0x68, clamped
  0..0.5, negative -> 0.001) to both: the spinning black diamonds.
- Drawing (0x1002ac50): pass 1 the model with the environment texture; then, unless flags2 0x40,
  the model's skin over it with src alpha / inverse src alpha. So the skin's alpha marks where the
  chrome shows (the reason model alpha masks aren't holes).
- Freezer snapshot: THORNBLADE.ABC (first-person sword) flags 0x80061 and the black diamond
  pickups (0x14021, flags2 0x20) carry 0x20.

## Blob shadow and dynamic lights (18 Dec, test 54)

- Blob shadow (0x10029f20, from the model draw for object flag 0x2): skipped beyond 1500 units
  from the camera; 0x10011290 casts a line 3000 units down from the object's position through the
  world BSP (0x1000bb40) and returns the polygon and plane hit. Alpha = min(110, 0.255 x (1000 -
  distance)). The texture is SetEnvironmentMap's (RenderStruct +0xf0 -> 0x101671fc), which the
  engine fills from the game's "ShadowTexture textures\shadow.dtx" (cshell; client.exe "Unable to
  find shadow texture"). A frame is built on the hit plane and the texture projected with a scale
  from the object's width (object +0xc4 dims min, +0xd0 dims max; the player is +-20 x +-46 x +-20)
  divided by 1.5 x a value not fully decoded; blend src alpha / inverse src alpha; console variable
  ShadowZRange (17). Ringmaster: highest upward-facing visible polygon under the object (main BSP,
  convex test in x/z), a square 1.5 x width laid on it (approximate size, not clipped to the
  polygon). Freezer snapshot: floor found at y 512 under the player (position 558, dims -46).
- Dynamic lights: object type 4. Colour +56 (byte b -> (2b - 255), so 128 = none, < 128 darkens),
  position +64, radius +0x140, flags +40. The original walks its light list (0x10035980) only for
  objects with flag 0x1 (or 0x400 in mirrors); 0x10027460 adds each light without flag 0x20 to the
  model/sprite list (max 40, 0x1016664c, count 0x101665a0), then walks the BSP with the light's
  sphere and queues the polygons in reach (box test; flag 0x40 = only polygons whose plane faces
  the light) to have the light added to their lightmaps.
  - Sprites (0x100164b0): + (1 - d / r) x 0.7 x (2b - 255) per channel for each light in range.
  - Models (0x10014a90): up to 4 lights per model, the first a stand-in for the light grid.
  - Snapshots so far only hold switched-off lights (flags 0; e.g. a cyan radius-200 light in the
    fire-dog scene, a white radius-512 flag-0x40 light in the decal scene).
  - Ringmaster (test 54): lights collected from the BSP node object lists each frame (flag 0x1);
    sprites as the original; models get the sum at their centre (no per-vertex shading yet); world
    polygons in reach drawn again with their texture x a radial falloff texture x colour, added
    (darkening lights on the world since test 97; world models not lit).
