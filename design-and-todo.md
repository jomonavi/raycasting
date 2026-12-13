# Raycasting: Design and TODO

## Goals

- Reusable C engine (`engine/`) that demos and the game compose from.
- Demos (`demos/`) follow Permadi's seven-step progression, one technique each.
- The game (`1897/`) grows the engine toward Emre Aki's raycast.js feature set.
- Best-practice raycasting. Where a reference is better or faster, take the idea, not the code.
- We write our own code. Pseudocode and short snippets only, unless it's a C syntax question.
- This document is the whole spec. Anything needed to implement the engine is written here, with the reason behind it. Nothing is left as an unstated detail.

## The Four Architectures

### 1. Lode (lodev.org/cgtutor/raycasting)

- **Structure:** a single-file tutorial program. Globals for the map, camera vectors, and screen buffer. No modules.
- **Camera:** vectors `pos`, `dir`, `plane`. FOV comes from `|plane| / |dir|`.
- **Per frame:** loop over each screen column `x`. Build `rayDir = dir + plane * cameraX`, run DDA, draw one stripe.
- **Wall finding:** DDA on grid cells. Keep `sideDist` and `deltaDist` per axis and step into the nearer side. No trig per ray.
- **Distance:** `perpWallDist = sideDist - deltaDist`. Fisheye correction is built in.
- **Rotation:** rotation matrix once per frame.
- **Texturing:** `wallX`, `texX`, and an affine `texPos` step per pixel. Darken y-sides with a shift-and-mask trick.
- **Performance notes:** stripes are cache-unfriendly with row-major buffers. Texture transposition helps. Measure before optimizing.
- **Part II (floor and ceiling):** floors and ceilings are drawn by horizontal scanline, not per column. Row distance is `posZ / p`, where `p` is the row's offset from the horizon. Texture coordinates step linearly across the row, because a flat floor is affine. The vertical version (per column, after each wall stripe) is also covered, but it needs a division per pixel.
- **Part III (sprites):** a 1D Z-buffer stores each wall column's distance. Sprites are sorted far to near, then projected with the inverse of the camera matrix `[planeX dirX; planeY dirY]`. Each sprite is drawn column by column, and a column is skipped if it's behind the wall at that column. Scaling, vertical offset, and translucency are covered.
- **Part IV (extensions, described rather than coded):** pitch and jump as vertical offsets, doors with timer maps, thin and diagonal walls, transparent walls with a 2D Z-buffer, animated textures, fog, enemies, weapons, portals and mirrors, and collision by sweeping a ray from the old position to the new one. It ends with raytracing.

### 2. Ours (`raycasting-c/src/`, working tree)

- **Structure:** modular C, but mostly global state.
  - `graphics`: SDL window, `colorBuffer`, `drawPixel`, `drawRect`, `drawLine`.
  - `map`: static grid, `mapHasWallAt`, `getMapAt`, minimap grid.
  - `player`: global `player_t`, `movePlayer`, minimap dot.
  - `ray`: global `rays[NUM_RAYS]`, `castRay` (horizontal and vertical intersections), `castAllRays`.
  - `wall`: `renderWallProjection`, fisheye `cos` correction, texture lookup, `changeColorIntensity` for vertical hits.
  - `sprite`: six global sprites, visibility by `atan2`, bubble sort, per-pixel depth check against `rays[x].distance`.
  - `texture`: 14 global `upng_t*`. `utils`: `normalizeAngle`, `distanceBetweenPoints`.
- **Camera:** angle (`rotationAngle`). Ray angle is `rotationAngle + atan((col - NUM_RAYS/2) / DIST_PROJ_PLANE)`.
- **Wall finding:** two loops, horizontal and vertical grid intersections, each stepping with `xstep`/`ystep` computed from `tan`. Trig per ray.
- **Distance:** Euclidean, then `cos(rayAngle - rotationAngle)` for fisheye.
- **Pixel format:** `color_t = uint32_t`. Texture bytes are read as `uint32`. The frame is `SDL_PIXELFORMAT_RGBA32`.
- **Frame loop:** `processInput` → `update` (delta time, `movePlayer`, `castAllRays`) → `render` (clear, walls, sprites, minimap, present).
- **Known weak spots:** global state everywhere, trig per ray, duplicated horizontal/vertical code, minimap and world rendering are coupled, no doors, flat floor and ceiling.

### 3. Permadi (permadi.com tutorial, `permadi-com/ray-cast`, JS)

- **Structure:** seven standalone demos, each one self-contained `sampleN.js`. Each file is a `GameWindow` constructor plus a prototype with `init`, `drawLine`, `drawFillRectangle`, and a wall-slice drawer. Each demo copies and extends the previous one. There is no shared engine.
- **Camera:** integer angle index over 320 columns, 60° FOV. Angles are table indices, not floats.
- **Lookup tables:** `sin`, `isin`, `cos`, `icos`, `tan`, `itan`, `fish` (`1/cos` per column), `xStep`, `yStep`. Built once in `init`.
- **Wall finding:** horizontal and vertical intersections using the step tables, so no trig per ray. Same method as ours, with tables instead of `tan` calls.
- **Distance:** Euclidean, divided by the fish table.
- **Rendering by demo:**
  - Demo 1: flat walls, static floor and sky, movement.
  - Demo 2: wall texture slices via canvas `drawImage`.
  - Demo 3: offscreen double buffer, brightness-tinted slices, Bresenham-based scaling, collision.
  - Demo 4: floor casting via `getImageData` pixel writes.
  - Demo 5: panoramic sky.
  - Demo 6: ceiling casting.
  - Demo 7: vertical look, crouch, fly.
- **Pixel format:** canvas RGBA `ImageData` bytes. Brightness is a per-channel multiply.

### 4. Emre (`emre-aki/raycast.js`, JS, feature-complete)

- **Structure:** two generations in the repo.
  - `src/engine/raycast.js` (about 3200 lines) is the working engine. It's one IIFE around a big `game` object holding `res`, `map`, `player`, `keyState`, `assets`, `const`, `util` (math, collision, drawing helpers), `render` (`col_wall`, `col_floor`, `col_ceiling`, `col_thing`, `col_freeformTile`, `minimap`), and `exec` (setup, `movePlayer`, interaction).
  - `src/refactor/` is a modular rewrite in progress. It uses a `__import__X` module pattern. Its ray-casting functions (`R_CastRay`, `R_DrawColumn`) are empty stubs, so it isn't the live renderer yet.
  - `src/level-editor/` is a separate tool.
- **Camera:** angle in radians. FOV 60°. `VIEW_DIST = (cols/2) / tan(FOV/2)`. Per column: `atan((col - cols/2) / VIEW_DIST) + rotation`, then `cos` and `sin`.
- **Wall finding:** two grid-line tracers. One follows the next vertical grid line and one the next horizontal grid line, and the engine advances whichever is closer. Each tracer's position comes from world-space intersections, so it's not pure DDA.
- **Objects along the ray:** diagonal walls, doors (animated state), freeform tiles (sloped heights, found by segment intersection), things (sprites via a rotated segment). Non-solid hits go into a depth list and are drawn back to front.
- **Distance:** Euclidean, times `cos(rayAngle - rotation)`.
- **Textures:** transposed at load (`getBitmap` → `transposeBitmap`), so columns are contiguous. Sky is also transposed and indexed by angle.
- **Floors and ceilings:** cast per column and per screen row. Each row's distance comes from the same screen-to-world formula as the walls. Shading is by distance.
- **Buffer:** an offscreen RGBA `ImageData`, then `putImageData` to the canvas.
- **Movement and collision:** `vectorVsMap` sweeps the movement vector through the grid with tracers, checking four AABB corners. `collisionResponse` slides along the hit normal and recurses until it's resolved.
- **Player:** elevation (`feet`, `head`), pitch via y-shear (called "1.5 degrees of freedom"), and interaction with doors and pickables.
- **Loop:** `setInterval` at 30 FPS in the refactor's `g_run.js`, which calls update and then render.

### 5. Extras: `wernsey/lodev-enhance` (C++, SDL1, Lode Part III plus extensions)

- **Structure:** one `raycaster.cpp` (about 1100 lines) on Lode's Part III sprite code, plus `quickcg` (SDL1 wrapper). Each README step is a commit. Step 8 says the 1D Z-buffer was replaced by a 2D depth buffer, but the final code draws walls and sprites through a per-column strip stack instead.
- **Transparency and glass:** each column collects wall strips in a `std::stack`, nearest first, then draws them back to front. Sprites are interleaved by distance from a sorted list, so the stack replaces the 2D Z-buffer. Glass blends each pixel 50/50 with what's behind it.
- **Doors:** one `Door` struct per door, with a counter from 0 to 32 (`texWidth`). Opening and closing change the counter. A ray that hits a door takes a half-step back to check whether it's still in the door's cell, then draws the door's sliding texture offset.
- **Push walls:** a state machine per wall (`closed`, `opening`, `open`, `closing`). Each tick moves the wall one cell, and it stops at the first blocked cell.
- **Diagonal walls:** a line intersection (`wallIntersect`) on grid cell diagonals. The sign of the offset picks which half of the cell is solid. Shading uses a third `side` value.
- **Fog:** `color_lerp` toward a fog color, with `t = distance / FOG_CONSTANT`. Floors, ceilings, walls, and sprites all use it.
- **Skybox:** two `atan2` calls per frame, on the two screen-edge rays. Texture X is then interpolated across columns, so there's no trig per column.
- **Look and crouch:** `lookVert` shifts the horizon. `eyePos / perpWallDist` shifts wall strips, the same as Lode Part IV's jump.
- **Fixed-step updates:** door and push-wall updates run on a fixed timer (`doorTime > 1/texWidth`), not once per frame.
- **Assets:** the Wolfenstein textures were swapped for CC0 Dungeon Crawl tiles, for licensing reasons.

## Comparison

| Topic | Lode | Ours (C) | Permadi (JS) | Emre (JS) |
| --- | --- | --- | --- | --- |
| Camera | Vectors | Angle | Angle index | Angle (radians) |
| Ray direction per column | `dir + plane * cameraX`, no trig | `atan` per column | Table lookup | `atan` per column, then `cos`/`sin` |
| Wall finding | DDA, one step per cell | Horizontal and vertical intersections | Horizontal and vertical intersections, tables | Two grid-line tracers, world-space hits |
| Trig per ray | None | `tan`, `cos` per ray | None (tables) | `atan`, `cos`, `sin` per column |
| Fisheye correction | Built into `sideDist - deltaDist` | `cos` correction | Fish table (`1/cos`) | `cos` correction |
| Texture storage | Row-major, transposable | Row-major (`upng`) | Canvas images | Transposed at load |
| Pixel format | `0xRRGGBB` ints | `uint32`, RGBA32 frame | RGBA bytes | RGBA bytes |
| Floor and ceiling | Not in the flat version | Flat colors | Demos 4 and 6 | Textured, per column per row |
| Objects | None | Six sprites with depth check | Demo 7 only | Doors, diagonals, freeform, things |
| Collision | Point test | Point test (demo-style) | Point test, then demo 3 circle | Sweep with sliding response |
| Structure | One file | Modules with globals | Copy per demo | Monolithic engine, modular rewrite in progress |

### Similarities

- All four cast one ray per screen column and draw one vertical stripe per column.
- All four correct fisheye, either by design (Lode) or with a `cos` term or table (the others).
- Permadi, Emre, and ours use angles. Lode is the only one using vectors.

### Differences that matter for us

- **Trig cost:** Lode and Permadi (via tables) avoid per-ray trig. Ours and Emre's do not.
- **Wall finding:** DDA (Lode) and intersections (ours, Permadi) are two different methods, and Emre's tracers are a mix. We plan to implement both DDA and vector intersection, so we can compare them.
- **Texture layout:** Lode and Emre both use column-major access for textures. Ours is row-major.
- **Architecture:** nobody has a reusable engine. Permadi copies code per demo, Emre's refactor is still unfinished, and ours has globals. Our engine split is a real improvement over all three.

## Core Math

Vectors (Lode's camera):

- `pos`: player position in map units. One cell = 1.0.
- `dir`: looking direction. Keep its length fixed, usually 1.0.
- `plane`: camera plane, perpendicular to `dir`. Its length sets the FOV.
- FOV: `2 * atan(|plane| / |dir|)`. A ratio of 0.66 gives about 66°.

Per screen column `x` (width `w`):

```
cameraX = 2 * x / w - 1          -- -1 (left edge) to +1 (right edge)
rayDir  = dir + plane * cameraX  -- vector add, no trig
```

DDA setup (Lode):

```
deltaDistX = |1 / rayDir.x|      -- distance between x-sides along the ray
deltaDistY = |1 / rayDir.y|      -- distance between y-sides along the ray
step and sideDist from pos and the first cell boundary
loop: step into the nearer side; stop when the cell is a wall
perpWallDist = sideDist - deltaDist  (for the side that was hit)
```

Rotation (once per frame, not per ray):

```
c = cos(angle), s = sin(angle)
dir   = (dir.x * c - dir.y * s,   dir.x * s + dir.y * c)
plane = (plane.x * c - plane.y * s, plane.x * s + plane.y * c)
```

## Engine Decisions (Proposed)

- **Camera:** angle first, then vectors (Lode) as the primary model. Phase 1 builds the angle camera in the engine and demo 1 runs on it. Phase 2 adds the vector camera and switches the default once it matches the angle version's output.
- **Wall finding:** `cast_ray()` with two implementations, DDA and vector intersection. Both return the same `Hit`, and demos choose at compile time.
- **Texture storage:** column-major, transposed at load (Lode and Emre).
- **Floor and ceiling:** horizontal scanline casting (Lode Part II), not per column (Emre). Ceiling is the mirror of the floor, drawn from the same row distance.
- **Pitch and jump:** a vertical offset added to wall drawing and floor and ceiling rows (Lode Part IV). Belongs to demo 7.
- **Sprites:** 1D Z-buffer, sorted far to near, inverse camera matrix projection (Lode Part III). Needs the vector camera, so it comes after phase 2 in demo 9 (`9-sprites`).
- **Collision:** start with a point test (demo 1). Move to a sliding circle, AABB, or ray sweep in demo 3 (Lode Part IV / Emre's approach).
- **Frame format:** RGBA32, matching `upng` output and SDL streaming textures. One packing helper.
- **Frame layout:** row-major to start. Measure before changing to column-major.
- **Object drawing:** depth list of non-solid hits, drawn back to front (Emre) or per-column strip stack (lodev-enhance). Used for glass in demo 8 and sprites in demo 9.
- **Structure:** one header per module in `engine/`, no globals in the engine. Each demo owns its SDL loop.

## Engine Layout & Phase 1 Signatures

```
engine/
  vec2.h        Vec2 type and ops (add, scale, dot, rotate) -- Phase 2
  map.h/.c      Map struct, cell query with bounds check, wall test at a world position
  camera.h/.c   Camera struct, set FOV, rotate, move with collision
  raycast.h/.c  cast_ray_angle() (Phase 1), cast_ray_dda() and cast_ray_vec() (Phase 2)
  texture.h/.c  Texture struct (w, h, pixels), column-major, load from PNG (reuse upng) -- Phase 2
  frame.h/.c    Frame struct, clear, draw pixel, draw vertical stripe
```

All coordinates and distances are in normalized map units (`1.0` = one grid cell).

### `engine/map.h`

```c
#define MAP_OUT_OF_BOUNDS (-1)   // map_get() returns this for any cell outside the map

typedef struct {
    int width;
    int height;
    const int *cells;   // flat row-major: cells[y * width + x], 0 = empty, >0 = wall id
} Map;

int  map_get(const Map *map, int x, int y);            // cell value, by cell index
bool map_is_wall(const Map *map, float x, float y);    // is this world position inside a wall?
bool map_is_inbounds(const Map *map, int x, int y);    // is this cell index inside the map?
```

Rules:

- **Cell values:** `0` is empty, `>0` is a wall id, and `MAP_OUT_OF_BOUNDS` is any cell outside the map.
- **Outside the map is solid.** A ray can then step until it finds a non-zero cell, with no separate test for leaving the map, and the player can't walk off the edge.
- **There are two kinds of input.** The raycaster steps cell by cell, so it asks by cell index (`int`). Movement checks where the player stands, so it asks by world position (`float`), such as `(3.5, 7.2)`.
- **A world position belongs to the cell you get by rounding down.** `(3.5, 7.2)` is in cell `(3, 7)`. Rounding down also sends a position just outside the west or north edge, such as `x = -0.5`, to cell `-1`, where it reads as out of bounds.
- **The engine doesn't own the grid.** Each demo declares its grid as a `static const int` array and points `cells` at it.

### `engine/camera.h`

```c
typedef struct {
    float x, y;         // position in map units (1 cell = 1.0)
    float angle;        // Phase 1: heading in radians
    float fov;          // Phase 1: field of view in radians
} Camera;

void camera_rotate(Camera *cam, float delta_angle);
void camera_move(Camera *cam, const Map *map, float forward_step, float strafe_step);
```

### `engine/raycast.h`

```c
typedef struct {
    float perp_dist;    // perpendicular (fisheye-corrected) distance in map units
    int   map_x;        // grid cell X that was hit
    int   map_y;        // grid cell Y that was hit
    int   side;         // 0 = vertical grid line (X-side), 1 = horizontal grid line (Y-side)
    int   wall_id;      // map cell value (> 0 for a wall, or MAP_OUT_OF_BOUNDS if the ray left the map)
    float wall_x;       // fractional hit offset along the wall in [0.0, 1.0)
} Hit;

Hit cast_ray_angle(const Map *map, const Camera *cam, int col, int screen_width);
```

### `engine/frame.h`

```c
typedef uint32_t color_t;

typedef struct {
    int      width;
    int      height;
    color_t *pixels;    // RGBA32, row-major: pixels[y * width + x]
} Frame;

color_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
void    frame_clear(Frame *f, color_t color);
void    frame_draw_pixel(Frame *f, int x, int y, color_t color);
void    frame_draw_vline(Frame *f, int x, int y0, int y1, color_t color);
```

### Phase 2 Additions (Draft)

```c
Texture  { int width, height; color_t *pixels; }   // column-major: pixels[x * height + y]
Camera   { Vec2 pos, dir, plane; ... }             // vector camera added alongside/replacing angle fields
```

## Demo Plan (Final: Nine Demos)

Each demo is a folder under `demos/` with its own `main.c` (SDL loop, input) that uses `engine/`. Permadi's progression is the spine. Lode and lodev-enhance features are merged into the demo where they fit.

1. **`1-basic`**: walls, perpendicular distance (no fisheye), flat wall shading, static floor and sky, movement with a point collision test.
2. **`2-textures`**: wall texture mapping, `wallX`, `texX`, affine `texPos`, y-side darkening.
3. **`3-texture-scaling-collision`**: distance-based scaling, cheap shading, circle collision. Fog is the distance-shading step (lerp to a fog color by distance).
4. **`4-floor-casting`**: textured floor by horizontal scanline (Lode Part II): row distance `posZ / p`, linear texture steps across the row.
5. **`5-panoramic-background`**: skybox. Two `atan2` calls per frame on the screen-edge rays, then texture X interpolated across columns. Replaces the angle-indexed panorama as the default. Keep the angle-indexed version as a comparison.
6. **`6-ceiling-casting`**: textured ceiling, mirror of the floor from demo 4.
7. **`7-vertical-motion`**: pitch and jump as vertical offsets (Lode Part IV), crouch, fly.
8. **`8-walls`**: doors (counters, half-step check), push walls (state machine on a fixed tick), diagonal walls (line intersection), glass (per-column strip stack, blended with what's behind).
9. **`9-sprites`**: sprites with a 1D Z-buffer, sorted far to near, projected with the inverse camera matrix. Needs the vector camera, so it comes after phase 2.

## What lodev-enhance Changes

- **Transparency:** the per-column stack is an option next to our planned 2D Z-buffer (Lode Part IV). It avoids a full-screen depth buffer, but it draws walls in strict back-to-front order, so it fits thin walls and glass better than many overlapping translucent sprites. Keep both options, and decide with a benchmark.
- **Doors:** counters on each door replace the per-cell timer maps we planned from Lode Part IV. Same behavior, less memory. Demo 8 uses counters.
- **Fixed-step updates:** door, push-wall, and animation updates run on a fixed clock, not per frame. The engine needs this, so it goes in the engine design.
- **Assets:** Wolfenstein textures can't be redistributed. Check whether `raycasting-c/images/` has them before this repo is public.
- **Language and library:** their code is C++ with SDL1 and `quickcg`. We're in C with SDL2, so only ideas carry over. `raycaster.cpp` carries Lode's BSD license header. I haven't checked the license of the other files, so if we ever port code, check the license first and keep the notice.

## Open Decisions

1. **Frame layout.** Row-major to start, column-major if a benchmark says so.
2. **Texture loader.** Reuse `upng` from `raycasting-c/src/`.
3. **Default wall-finding method.** Keep both. The demo picks one. Choose the default after a benchmark.
4. **Emre's `refactor/`.** Not finished, so we use its ideas, not its code. Revisit later.
5. **Collision in demo 3.** When the player has a size and touches a wall, does the move stop there, slide along the wall (Emre), or get checked along its whole path first (Lode)?
6. **How the vector camera stores its vectors.** Recompute `dir` and `plane` from the angle on each turn, or rotate both with a matrix on each turn (Lode)? The TODO under Phase 2 describes both.

## TODO

Each item says what to build, what the work involves, and why it's done that way. An item is done when the demo shows what its **Done when** line describes.

### Engine: Phase 1, Angle Camera

- [x] **Map** (`map.h`, `map.c`): holds the grid and answers two questions: what is in this cell, and is this position inside a wall. The rules are in the `engine/map.h` section above.
  - **"Load grid" means setting up a `Map`.** Nothing is read from a file in Phase 1. The demo declares its grid as a `static const int` array, written in source as rows of values so it reads like a 2D grid. It then fills a `Map` with the width, the height, and a pointer to that array.
  - **Why a flat array:** C can't put a 2D array of varying width in a struct, or pass one to a function, without a fixed column count. A pointer and a width work for any map size, and the `y * width + x` arithmetic appears only in `map_get`.
  - **Why there are three functions:** `map_is_inbounds` and `map_get` work in cell indices. `map_is_wall` takes a world position, so movement code never has to convert one.

- [ ] **Camera, angle version** (`camera.h`, `camera.c`)
  - **What:** a `Camera` with a position, a heading, and a field of view, plus `camera_rotate` and `camera_move`.
  - **Work:** `camera_rotate` adds to the angle. `camera_move` takes a forward step and a sideways step and works out the position they lead to. Forward runs along `(cos angle, sin angle)`, and sideways runs along the same line turned a quarter turn. The camera moves only if `map_is_wall` says the new position is not inside a wall.
  - **Why the demo passes step lengths:** the engine shouldn't know about keyboards or frame time. The demo turns key presses and elapsed time into a distance, and the engine only moves.
  - **Done when:** in demo 1, turning changes the view, and walking into a wall stops the player.

- [ ] **Raycast, angle version** (`raycast.h`, `raycast.c`)
  - **What:** `cast_ray_angle`, which takes a screen column and returns the wall that the column's ray hits, as a `Hit`.
  - **Work:**
    1. Find the ray's angle. The screen sits at a distance of `(screen_width / 2) / tan(fov / 2)`, so the ray for column `col` points at `angle + atan2(col - screen_width / 2, that distance)`.
    2. Find the nearest wall along the ray with two searches. One follows the vertical grid lines and the other follows the horizontal grid lines. Each search steps from line to line until `map_get` returns a non-zero cell. The nearer of the two hits wins.
    3. Convert to the distance the renderer needs: the straight-line distance to the hit, times `cos(ray angle - camera angle)`.
  - **Why the `cos`:** the screen is flat, so a wall's height on screen depends on how far ahead the wall is, not on how long the slanted ray is. Without this factor, flat walls look curved (fisheye).
  - **Why two searches:** a ray crosses both kinds of grid line, and the nearest wall can be behind either kind.
  - **Watch for:** a ray that runs parallel to a grid line never crosses it. Skip that search, because stepping by zero or by an endless distance never finds a wall.
  - **What the `Hit` carries:** the corrected distance, which side of the wall was hit, the cell, the wall id, and how far along the wall the hit is. Demo 1 uses the distance, the side, and the wall id. Demo 2 uses the position along the wall, and demo 8 uses the cell.
  - **Why this method comes first:** it is the method `raycasting-c` uses, so demo 1 can be compared against it. DDA arrives in Phase 2.

- [ ] **Frame** (`frame.h`, `frame.c`)
  - **What:** a `Frame` with a width, a height, and one `uint32_t` per pixel, plus `rgba`, `frame_clear`, `frame_draw_pixel`, and `frame_draw_vline`.
  - **Work:** `rgba` packs four bytes into one pixel value, as `(a << 24) | (b << 16) | (g << 8) | r`. `frame_clear` fills every pixel with one color. `frame_draw_vline` fills one column between two rows, and leaves out the part that falls above or below the screen.
  - **Why RGBA32:** it is the format `upng` produces and a format SDL can upload without conversion. The demo copies the frame to the screen with one call per frame.
  - **Why pixels are stored row by row:** pixel `(x, y)` is at `y * width + x`, the same indexing as the map. Whether storing them column by column would be faster is a Phase 2 benchmark.
  - **Why the line is cut off inside the engine:** a wall next to the player is taller than the screen, so every caller would otherwise repeat the same check.
  - **Done when:** demo 1 draws.

- [ ] **Demo 1 runs on the four modules above.** The demo is listed under Demos.

### Engine: Phase 2, Vector Camera

The camera keeps its angle and gains two vectors computed from it. `dir` is the direction it faces. `plane` runs across the view, and its length against the length of `dir` sets the field of view. A ray's direction then needs no trigonometry: `ray_dir = dir + plane * cameraX`, where `cameraX` runs from -1 at the left edge of the screen to +1 at the right.

- [ ] **`vec2`** (`vec2.h`): a pair of floats with add, scale by a number, rotate, `dot`, and `cross` (the 2D cross product, which gives a number). `add`, `scale`, and `rotate` serve the camera and the ray directions. `cross` has a confirmed caller: the sprite projection in demo 9 uses it three times. `dot` is used by Emre's sliding collision, and it can also give the corrected distance in `cast_ray_vec` as an alternative to the `cos` formula. Both are included on purpose. The engine offers them, and each demo or the game decides which to call.

- [ ] **Camera, vector version** (`camera.h`, `camera.c`): add `dir` and `plane` to `Camera`. With the first option in Open Decision 6, both are recomputed whenever the angle changes. `dir` is `(cos angle, sin angle)`. `plane` is `dir` turned a quarter turn and scaled by `tan(fov / 2)`. This costs a few trig calls per turn and keeps the two vectors exact. With Lode's option, each turn rotates both vectors by a matrix, which lets small rounding errors build up.

- [ ] **Raycast, DDA** (`raycast.h`, `raycast.c`): `cast_ray_dda`, which takes a position and a ray direction and returns the same `Hit`. It moves from cell to cell along the ray by always crossing whichever of the next vertical and the next horizontal grid line is nearer. The corrected distance is the distance to the next line minus the distance between lines, so no `cos` is needed. The setup is under Core Math.

- [ ] **Raycast, vector intersection** (`raycast.h`, `raycast.c`): `cast_ray_vec`. It makes the same two searches as Phase 1, but each step comes from the ray direction's x and y instead of from `tan` of an angle. The corrected distance is still the straight-line distance times `cos` of the angle between the ray and `dir`. Compared against DDA, this version differs only in how it finds the wall, which makes the benchmark a fair test.

- [ ] **Check that the two agree**: switch demo 1 between the Phase 1 and the Phase 2 raycaster and confirm that the picture doesn't change. A key that swaps between them while the demo runs is the simplest way to see it.

- [ ] **Texture** (`texture.h`, `texture.c`): a `Texture` with a width, a height, and its pixels stored column by column. Copy `upng` from `raycasting-c/src/` into `engine/` to decode PNG files, and store each image so that one column is contiguous in memory. Wall drawing works down a column, so this reads memory in order. A pixel is sampled by its column (`texX`) and its row (`texY`).

- [ ] **Benchmark**: time the rendering of demo 1's frame with each wall-finding method, and with the frame stored by row and by column. Use the same scene and average over many frames. The results settle Open Decisions 1 and 3.

### Demos

Each demo is a folder under `demos/` with its own `main.c`. Each one keeps everything the demo before it had and adds one technique, which the Demo Plan section describes. Engine code for a technique goes in `engine/`, not in the demo.

- [ ] `1-basic`: the first demo on the engine. Its `main.c` opens an SDL window, updates a screen texture from the `Frame` every frame, and reads input. For every column it casts a ray and draws the wall as a solid vertical line, in one of two shades so that the two sides of a wall can be told apart. The area above the walls is a flat sky color and the area below is a flat floor color. **Done when:** a wall that is straight in the map looks straight on screen, and the player can move and turn without passing through walls.
- [ ] `2-textures`: replace the solid wall colors with pixels from a PNG texture. **Done when:** the texture lines up across neighboring wall cells, and a wall seen at an angle doesn't stretch.
- [ ] `3-texture-scaling-collision`: darken walls with distance until they fade into a fog color. Give the player a size for collision instead of a single point, following Open Decision 5. **Done when:** far walls fade out, and the player can't stand partly inside a wall.
- [ ] `4-floor-casting`: draw the floor with a texture, one screen row at a time. **Done when:** the floor texture meets the bottom of every wall, and it gets finer with distance.
- [ ] `5-panoramic-background`: draw the sky from a wide texture. **Done when:** the sky moves when the player turns and stays still when the player walks.
- [ ] `6-ceiling-casting`: draw the ceiling with a texture, the same way as the floor. **Done when:** the ceiling texture meets the top of every wall.
- [ ] `7-vertical-motion`: add looking up and down, jumping, crouching, and flying. **Done when:** looking up and down moves the horizon, jumping and crouching raise and lower the viewpoint, and flying lets the player change height.
- [ ] `8-walls`: add doors, push walls, diagonal walls, and glass to the engine and show them in one map. Doors and push walls update on a fixed clock, not once per frame. **Done when:** all four can be seen working.
- [ ] `9-sprites`: add sprites to the engine, with a per-column depth check against the walls. **Done when:** sprites are hidden behind walls, overlap in the right order, and shrink with distance.

### Game (`1897/`)

- [ ] **Start after demo 9**, on the engine as it stands then.
- [ ] **Add features one at a time, in the same way as the demos:** minimap, lighting, then the remaining features from Emre's engine.
