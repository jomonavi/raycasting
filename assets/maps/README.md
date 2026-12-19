# 1897 — City Map

Shared 1897 map layout for the demos and game: a compact ward with a palace compound, a shrine compound, and four residential compounds arranged around broad straight streets and narrow compound alleys. It lives in `assets/maps/` so both the demos and `1897` can include it.

- **Size:** `41 × 31` cells
- **Spawn:** `(20.5, 28.5)` on the south end of the main north-south avenue, facing north (`angle = -π/2 ≈ -1.5707963` radians, i.e. `-y`)
- **Enclosed:** outer border wall everywhere; outside-map cells are solid
- **Files:**
  - `city_1897.h` — ready-to-include C constants and flat cell array
  - `city_1897.txt` — human-readable character grid
  - `preview.png` — colour-coded layout with legend and spawn marker
- **Regenerate:** `python3 tools/generate_map.py` (also validates that every open cell is reachable from spawn)
- **Include path:** the Makefiles pass `-I../assets/maps`, so demos include `"city_1897.h"` directly.

## Layout

- **Streets:** central north-south avenue is columns `19..21`; central east-west avenue is rows `14..16`; perimeter lane along the south is rows `28..29`. Narrow alleys (`x = 9..10`, `x = 30..31`, etc.) connect the compounds.
- **Palace compound (north-east):** banded outer wall (`B`), relief inner palace (`P`), brass accents (`R`) flanking gates and a brass backdrop inside the palace.
- **Shrine compound (south-west):** fluted outer wall (`F`), woven-mat shrine room (`M`), brass panel (`R`) at the back.
- **Residential compounds:** fluted (`F`) or plain laterite (`L`) compound walls; inner rooms use woven mat (`M`) or carved wood (`W`); each compound has an open 2-cell gate onto a street or alley.
- **Open cells:** `.` in the text map = `0` in the data; courtyards, rooms, streets, and gates are all empty cells for the engine.

## Wall IDs and textures

The IDs correspond to the generated texture set in `assets/textures/` (the texture array is `wall_id - 1`, same convention as `raycasting-c`):

| ID | Text map | Texture | Role |
| --- | --- | --- | --- |
| 0 | `.` | — | Empty / walkable |
| 1 | `L` | `laterite_wall.png` | Plain laterite compound walls |
| 2 | `F` | `laterite_fluted.png` | Fluted *agben* city/compound walls |
| 3 | `P` | `palace_relief.png` | Palace relief walls |
| 4 | `B` | `palace_banded.png` | Palace kaolin-banded walls |
| 5 | — | `courtyard_earth.png` | Reserved for floor plane |
| 6 | — | `thatch_roof.png` | Reserved for ceiling/roof plane |
| 7 | `W` | `carved_wood.png` | Wooden interior walls/rooms |
| 8 | `M` | `woven_mat.png` | Woven-mat interior/shrine walls |
| 9 | `R` | `brass_accent.png` | Brass gate flanks / palace-shrine accent |

## Use in C

```c
#include "map.h"
#include "city_1897.h"

Map map = { MAP_WIDTH, MAP_HEIGHT, MAP_CELLS };
Camera camera = {
    .x = MAP_SPAWN_X,
    .y = MAP_SPAWN_Y,
    .angle = MAP_SPAWN_ANGLE,
    .fov = 60.0f * (PI / 180.0f)
};
camera_update_vectors(&camera);
```

This is an original, playable distillation of the references: ordered compounds and courtyards, broad straight avenues, red laterite and fluted walls, thatched roof texture reserved for the ceiling, and status accents in the palace/shrine areas. Gate openings are passable gaps here; doors can replace those gate cells when demo 8 adds door mechanics.
