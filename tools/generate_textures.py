#!/usr/bin/env python3
"""Generate the 128x128 1897 City texture set (hybrid CC0 scans + motifs).

Loads CC0 photogrammetry diffuse scans from 1897/art/raw/ (with a deterministic
procedural fallback if a raw file is absent), performs toroidal (wrapped)
downsampling and macro-lighting normalization so every tile wraps seamlessly,
remaps into the shared 1897 palette, composites periodic relief motifs,
writes 128x128 RGBA8 PNGs to assets/textures/, builds 1x and 2x2-tiled contact
sheets, and verifies tile dimensions, mode, alpha, and wrap-seam continuity.
"""
import math
import os
import random
import sys
from PIL import Image

SIZE = 128
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW_DIR = os.path.join(ROOT, "1897", "art", "raw")
ART_DIR = os.path.join(ROOT, "1897", "art")
OUT_DIR = os.path.join(ROOT, "assets", "textures")

# Shared 1897 City material color ramps
LATERITE = [
    (0.00, (48, 22, 17)),
    (0.22, (84, 35, 24)),
    (0.46, (124, 51, 32)),
    (0.68, (156, 71, 42)),
    (0.86, (184, 98, 56)),
    (1.00, (212, 134, 82)),
]
KAOLIN = [
    (0.00, (148, 132, 106)),
    (0.35, (186, 173, 145)),
    (0.70, (216, 206, 180)),
    (1.00, (238, 230, 207)),
]
EARTH = [
    (0.00, (48, 30, 21)),
    (0.26, (82, 50, 33)),
    (0.52, (116, 73, 45)),
    (0.76, (146, 98, 59)),
    (1.00, (178, 128, 79)),
]
THATCH = [
    (0.00, (36, 29, 17)),
    (0.25, (68, 56, 30)),
    (0.52, (108, 90, 46)),
    (0.76, (148, 125, 66)),
    (0.92, (178, 153, 86)),
    (1.00, (204, 179, 106)),
]
WOOD = [
    (0.00, (20, 13, 10)),
    (0.28, (42, 27, 18)),
    (0.56, (69, 44, 28)),
    (0.80, (98, 64, 40)),
    (1.00, (128, 86, 53)),
]
MAT_WARP = [
    (0.00, (50, 36, 21)),
    (0.32, (88, 66, 37)),
    (0.64, (128, 100, 56)),
    (0.86, (166, 134, 78)),
    (1.00, (198, 166, 102)),
]
MAT_WEFT = [
    (0.00, (44, 30, 18)),
    (0.32, (78, 55, 31)),
    (0.64, (116, 86, 47)),
    (0.86, (152, 118, 67)),
    (1.00, (184, 149, 89)),
]
BRASS = [
    (0.00, (38, 28, 15)),
    (0.24, (74, 54, 24)),
    (0.50, (126, 94, 40)),
    (0.74, (176, 137, 62)),
    (0.90, (208, 173, 92)),
    (1.00, (234, 204, 128)),
]


def clamp_byte(value):
    return max(0, min(255, int(round(value))))


def clamp01(value):
    return 0.0 if value < 0.0 else (1.0 if value > 1.0 else value)


def mix(a, b, t):
    t = clamp01(t)
    return (
        a[0] + (b[0] - a[0]) * t,
        a[1] + (b[1] - a[1]) * t,
        a[2] + (b[2] - a[2]) * t,
    )


def gradient(t, stops):
    t = clamp01(t)
    for i in range(len(stops) - 1):
        t0, c0 = stops[i]
        t1, c1 = stops[i + 1]
        if t <= t1:
            local = (t - t0) / (t1 - t0) if t1 > t0 else 0.0
            return mix(c0, c1, local)
    return stops[-1][1]


def smoothstep(edge0, edge1, x):
    if edge1 == edge0:
        return 0.0 if x < edge0 else 1.0
    t = clamp01((x - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def periodic_noise(seed, cells, size=SIZE):
    rng = random.Random(seed)
    grid = [[rng.random() for _ in range(cells)] for _ in range(cells)]
    out = [[0.0] * size for _ in range(size)]
    for y in range(size):
        v = (y + 0.5) / size * cells
        j0 = int(math.floor(v)) % cells
        j1 = (j0 + 1) % cells
        ty = v - math.floor(v)
        ty = ty * ty * (3.0 - 2.0 * ty)
        for x in range(size):
            u = (x + 0.5) / size * cells
            i0 = int(math.floor(u)) % cells
            i1 = (i0 + 1) % cells
            tx = u - math.floor(u)
            tx = tx * tx * (3.0 - 2.0 * tx)
            a = grid[j0][i0] * (1.0 - tx) + grid[j0][i1] * tx
            b = grid[j1][i0] * (1.0 - tx) + grid[j1][i1] * tx
            out[y][x] = a * (1.0 - ty) + b * ty
    return out


def fbm(seed, octaves=None, size=SIZE):
    if octaves is None:
        octaves = [(4, 0.30), (8, 0.25), (16, 0.22), (32, 0.14), (64, 0.09)]
    out = [[0.0] * size for _ in range(size)]
    total = 0.0
    for idx, (cells, amp) in enumerate(octaves):
        n = periodic_noise(seed + idx * 1013, cells, size)
        total += amp
        for y in range(size):
            row = out[y]
            nrow = n[y]
            for x in range(size):
                row[x] += nrow[x] * amp
    for y in range(size):
        for x in range(size):
            out[y][x] /= total
    return out


def toroidal_blur(field, radius, passes=2):
    """Separable wrapped box blur on a SIZE x SIZE float grid."""
    h = len(field)
    w = len(field[0])
    cur = [row[:] for row in field]
    span = 2 * radius + 1
    for _ in range(passes):
        horiz = [[0.0] * w for _ in range(h)]
        for y in range(h):
            row = cur[y]
            s = sum(row[(x % w)] for x in range(-radius, radius + 1))
            for x in range(w):
                horiz[y][x] = s / span
                s += row[(x + radius + 1) % w] - row[(x - radius) % w]
        vert = [[0.0] * w for _ in range(h)]
        for x in range(w):
            s = sum(horiz[(y % h)][x] for y in range(-radius, radius + 1))
            for y in range(h):
                vert[y][x] = s / span
                s += horiz[(y + radius + 1) % h][x] - horiz[(y - radius) % h][x]
        cur = vert
    return cur


def normalize_field(field, target_mean=0.5, target_std=0.19):
    h = len(field)
    w = len(field[0])
    n = h * w
    mean = sum(sum(r) for r in field) / n
    var = sum((v - mean) ** 2 for r in field for v in r) / n
    std = math.sqrt(var) if var > 1e-9 else 1.0
    scale = target_std / std
    return [
        [clamp01(target_mean + (field[y][x] - mean) * scale) for x in range(w)]
        for y in range(h)
    ]


def load_raw_field(filename, fallback_seed, rotate_90=False, delight_radius=14,
                   delight_strength=0.82, target_std=0.19):
    """Toroidally downsample a seamless raw CC0 scan to SIZE x SIZE luminance."""
    path = os.path.join(RAW_DIR, filename)
    if not os.path.exists(path):
        fallback = fbm(fallback_seed, [(8, 0.25), (16, 0.25), (32, 0.28), (64, 0.22)])
        return normalize_field(fallback, 0.5, target_std)

    im = Image.open(path).convert("RGB")
    if rotate_90:
        im = im.transpose(Image.Transpose.ROTATE_90)

    # Tile 3x3, resize 3*SIZE x 3*SIZE, and crop the center tile so the
    # Lanczos filter wraps cleanly across every edge with zero clamping seam.
    sw, sh = im.size
    tiled = Image.new("RGB", (sw * 3, sh * 3))
    for ty in range(3):
        for tx in range(3):
            tiled.paste(im, (tx * sw, ty * sh))
    scaled = tiled.resize((SIZE * 3, SIZE * 3), Image.Resampling.LANCZOS)
    center = scaled.crop((SIZE, SIZE, SIZE * 2, SIZE * 2))

    raw = [[0.0] * SIZE for _ in range(SIZE)]
    px = center.load()
    for y in range(SIZE):
        for x in range(SIZE):
            r, g, b = px[x, y]
            raw[y][x] = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0

    if delight_radius > 0 and delight_strength > 0.0:
        low = toroidal_blur(raw, delight_radius, passes=2)
        mean = sum(sum(r) for r in low) / (SIZE * SIZE)
        for y in range(SIZE):
            for x in range(SIZE):
                raw[y][x] = raw[y][x] - delight_strength * (low[y][x] - mean)

    return normalize_field(raw, 0.5, target_std)


def relief_normals(height_grid, strength=1.0):
    """Compute wrapped zenithal normal (ny) and Laplacian cavity factor."""
    ny_grid = [[0.0] * SIZE for _ in range(SIZE)]
    cav_grid = [[0.0] * SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        ym = (y - 1) % SIZE
        yp = (y + 1) % SIZE
        for x in range(SIZE):
            xm = (x - 1) % SIZE
            xp = (x + 1) % SIZE
            c = height_grid[y][x]
            # Positive ny when surface slopes upward toward top of wall (catches sky light)
            ny = (height_grid[ym][x] - height_grid[yp][x]) * 0.5 * strength
            nx = (height_grid[y][xm] - height_grid[y][xp]) * 0.5 * strength
            avg_nb = 0.25 * (
                height_grid[ym][x] + height_grid[yp][x]
                + height_grid[y][xm] + height_grid[y][xp]
            )
            # Negative when center is a sunken groove relative to neighbors
            cavity = (c - avg_nb) * strength
            ny_grid[y][x] = ny + 0.22 * nx
            cav_grid[y][x] = cavity
    return ny_grid, cav_grid


def apply_relief_shading(rgb, height_val, ny, cavity, hi_color, shadow_color,
                         bevel_gain=0.55, ao_gain=0.65):
    c = rgb
    # Cavity / groove ambient occlusion
    if height_val < 0.0:
        c = mix(c, shadow_color, min(0.72, -height_val * ao_gain))
    if cavity < 0.0:
        c = mix(c, shadow_color, min(0.55, -cavity * 0.9))
    # Subtle zenithal bevel
    light = ny * bevel_gain + max(0.0, cavity) * 0.35
    if light > 0.0:
        c = mix(c, hi_color, min(0.58, light))
    elif light < 0.0:
        c = mix(c, shadow_color, min(0.62, -light))
    return c


def build_base_materials():
    plaster_v = load_raw_field("red_plaster_weathered_diff_1k.jpg", 11, rotate_90=False, delight_radius=8, delight_strength=0.88, target_std=0.15)
    plaster_h = load_raw_field("red_plaster_weathered_diff_1k.jpg", 17, rotate_90=True, delight_radius=8, delight_strength=0.88, target_std=0.15)
    plaster = [
        [clamp01(0.55 * plaster_v[y][x] + 0.45 * plaster_h[y][x]) for x in range(SIZE)]
        for y in range(SIZE)
    ]
    plaster = normalize_field(plaster, 0.5, 0.16)
    cracks = load_raw_field("worn_cracked_plaster_diff_1k.jpg", 29, delight_radius=9, delight_strength=0.88, target_std=0.19)
    laterite_soil = load_raw_field("red_laterite_soil_stones_diff_1k.jpg", 47, delight_radius=8, delight_strength=0.90, target_std=0.15)
    thatch = load_raw_field("thatch_roof_angled_diff_1k.jpg", 211, delight_radius=9, delight_strength=0.88, target_std=0.20)
    wood_fine = load_raw_field("dark_wood_diff_1k.jpg", 271, rotate_90=True, delight_radius=12, delight_strength=0.86, target_std=0.17)
    wood_rough = load_raw_field("rough_wood_diff_1k.jpg", 283, delight_radius=10, delight_strength=0.86, target_std=0.18)
    straw_h = load_raw_field("tatami_mat_borderless_diff_1k.jpg", 337, rotate_90=True, delight_radius=8, delight_strength=0.88, target_std=0.17)
    straw_v = load_raw_field("tatami_mat_borderless_diff_1k.jpg", 353, rotate_90=False, delight_radius=8, delight_strength=0.88, target_std=0.17)
    metal_raw = load_raw_field("rust_coarse_01_diff_1k.jpg", 401, delight_radius=4, delight_strength=0.94, target_std=0.11)
    metal = [
        [0.5 + 0.24 * math.tanh((metal_raw[y][x] - 0.5) * 3.2) for x in range(SIZE)]
        for y in range(SIZE)
    ]
    return {
        "plaster": plaster,
        "cracks": cracks,
        "soil": laterite_soil,
        "thatch": thatch,
        "wood_fine": wood_fine,
        "wood_rough": wood_rough,
        "straw_h": straw_h,
        "straw_v": straw_v,
        "metal": metal,
    }


def sample_laterite_plaster(mats, x, y, ochre_mottle):
    p = mats["plaster"][y][x]
    cr = mats["cracks"][y][x]
    grit = mats["soil"][y][x]
    # Preserve dark hairline mud-crack valleys without turning wall into crazed pavement
    crack_dip = max(0.0, 0.36 - cr) * 0.72
    t = clamp01(p * 0.74 + grit * 0.26 - crack_dip)
    c = gradient(t, LATERITE)
    # Warm ochre mineral mottling
    m = ochre_mottle[y][x]
    if m > 0.54:
        c = mix(c, (172, 96, 52), (m - 0.54) * 0.75)
    # Tiny dark ironstone grit flecks
    if grit < 0.20:
        c = mix(c, (44, 21, 16), (0.20 - grit) * 1.4)
    return c, crack_dip


def make_laterite_wall(mats):
    mottle = fbm(19, [(4, 0.45), (8, 0.35), (16, 0.20)])

    def fn(x, y):
        c, _ = sample_laterite_plaster(mats, x, y, mottle)
        return c
    return fn


def make_laterite_fluted(mats):
    """Horizontal agben fluted mud wall (smooth hand-moulded clay ribs)."""
    mottle = fbm(23, [(4, 0.45), (8, 0.35), (16, 0.20)])
    wobble = fbm(61, [(4, 0.45), (8, 0.35), (16, 0.20)])
    swell = fbm(67, [(4, 0.6), (8, 0.4)])

    # 16 horizontal rounded clay ribs per 128px tile (period = 8 px, divides 128).
    period = 8.0
    h_grid = [[0.0] * SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        for x in range(SIZE):
            dy = (wobble[y][x] - 0.5) * 1.15
            phase = 2.0 * math.pi * ((y + dy) / period)
            # Rounded crown, slightly pinched groove between ribs
            wave = 0.5 + 0.5 * math.cos(phase)
            rib = (wave ** 0.80) * 2.0 - 1.0
            amp = 0.85 + 0.30 * (swell[y][x] - 0.5)
            h_grid[y][x] = rib * amp + (mats["plaster"][y][x] - 0.5) * 0.18

    ny_grid, cav_grid = relief_normals(h_grid, strength=0.95)

    def fn(x, y):
        base, _ = sample_laterite_plaster(mats, x, y, mottle)
        return apply_relief_shading(
            base,
            h_grid[y][x] * 0.45,
            ny_grid[y][x],
            cav_grid[y][x],
            hi_color=(224, 152, 98),
            shadow_color=(34, 15, 12),
            bevel_gain=0.58,
            ao_gain=0.72,
        )
    return fn


def make_palace_relief(mats):
    """2x2 coffered 64x64 mud-relief wall panels with shared single moldings."""
    mottle = fbm(31, [(4, 0.45), (8, 0.35), (16, 0.20)])
    wobble = fbm(79, [(8, 0.5), (16, 0.5)])
    h_grid = [[0.0] * SIZE for _ in range(SIZE)]

    for y in range(SIZE):
        for x in range(SIZE):
            # Local coordinates inside 64x64 coffer, symmetric around (31.5, 31.5)
            wx = (wobble[y][x] - 0.5) * 0.55
            wy = (wobble[(y + 37) % SIZE][(x + 19) % SIZE] - 0.5) * 0.55
            px = (x % 64) + wx
            py = (y % 64) + wy
            dx = abs(px - 31.5)
            dy = abs(py - 31.5)
            edge_x = 31.5 - dx
            edge_y = 31.5 - dy
            edge = min(edge_x, edge_y)

            h = -0.18  # recessed panel ground
            # Shared outer coffer rib (3px half-width -> 6px single rib across tile seams)
            if edge < 3.2:
                h = 0.65 * math.cos((edge / 3.2) * (math.pi * 0.5))
            elif edge < 5.6:
                h = -0.52  # deep channel framing the panel
            elif edge < 8.0:
                h = 0.25   # inner frame fillet

            # Stepped concentric lozenges + central cross strapwork
            d_loz = dx + dy
            if d_loz < 27.0 and edge >= 6.5:
                # Concentric stepped lozenge ribs
                for r_lo, r_hi, lvl in ((21.5, 25.5, 0.46), (13.5, 17.5, 0.58), (0.0, 8.5, 0.68)):
                    if r_lo <= d_loz <= r_hi:
                        mid = 0.5 * (r_lo + r_hi)
                        half = 0.5 * (r_hi - r_lo)
                        profile = 1.0 - ((d_loz - mid) / max(0.5, half)) ** 2
                        h = max(h, lvl * max(0.2, profile))
                # Grooves between lozenge steps
                if 17.5 < d_loz < 21.5 or 8.5 < d_loz < 13.5:
                    h = -0.46
                # Central raised boss & sunken pupil
                if d_loz < 3.6:
                    h = -0.35 if d_loz < 1.7 else 0.72

            # Corner clay relief studs inside the coffer
            if dx > 17.5 and dy > 17.5 and edge >= 8.2:
                cd = abs(dx - 21.0) + abs(dy - 21.0)
                if cd < 3.2:
                    h = 0.48 * (1.0 - cd / 3.6)
                elif cd < 4.6:
                    h = -0.38

            h_grid[y][x] = h + (mats["plaster"][y][x] - 0.5) * 0.22

    ny_grid, cav_grid = relief_normals(h_grid, strength=1.25)

    def fn(x, y):
        base, _ = sample_laterite_plaster(mats, x, y, mottle)
        return apply_relief_shading(
            base,
            h_grid[y][x] * 0.55,
            ny_grid[y][x],
            cav_grid[y][x],
            hi_color=(222, 148, 94),
            shadow_color=(32, 14, 11),
            bevel_gain=0.62,
            ao_gain=0.75,
        )
    return fn


def make_palace_banded(mats):
    """Laterite compound wall painted with ritual kaolin chalk-white bands."""
    mottle = fbm(71, [(4, 0.45), (8, 0.35), (16, 0.20)])
    brush = fbm(73, [(4, 0.25), (8, 0.35), (16, 0.25), (32, 0.15)])

    def fn(x, y):
        clay, crack_dip = sample_laterite_plaster(mats, x, y, mottle)
        band = y % 64
        wobble = (brush[y][x] - 0.5) * 3.8
        lo = 18.0 + wobble
        hi = 46.0 + wobble

        # Smooth brushy transition into the kaolin lime wash
        in_band = smoothstep(lo - 1.4, lo + 1.4, band) * (1.0 - smoothstep(hi - 1.4, hi + 1.4, band))
        if in_band > 0.01:
            plaster_t = clamp01(mats["plaster"][y][x] * 0.65 + brush[y][x] * 0.35 - crack_dip * 0.85)
            chalk = gradient(plaster_t, KAOLIN)
            # Underlying red earth faintly telegraphs through thin brush strokes & cracks
            opacity = clamp01((0.78 + 0.18 * mats["plaster"][y][x] - crack_dip * 0.55) * in_band)
            c = mix(clay, chalk, opacity)
        else:
            c = clay

        # Ochre/charcoal pigment border accent along band edges
        edge_dist = min(abs(band - lo), abs(band - hi))
        if 1.1 <= edge_dist < 3.2:
            c = mix(c, (58, 26, 20), (1.0 - abs(edge_dist - 2.1) / 1.1) * 0.36)
        return c
    return fn


def make_courtyard_earth(mats):
    """Compacted red-ochre laterite courtyard earth with fine ironstone pebbles."""
    macro = fbm(97, [(4, 0.45), (8, 0.35), (16, 0.20)])

    def fn(x, y):
        s = mats["soil"][y][x]
        cr = mats["cracks"][y][x]
        crack_dip = max(0.0, 0.33 - cr) * 0.45
        t = clamp01(s * 0.80 + macro[y][x] * 0.20 - crack_dip)
        c = gradient(t, EARTH)
        # Warm red laterite undertone + tiny pebble highlights
        if macro[y][x] > 0.52:
            c = mix(c, (148, 82, 48), (macro[y][x] - 0.52) * 0.55)
        if s > 0.78:
            c = mix(c, (196, 148, 96), (s - 0.78) * 1.3)
        elif s < 0.22:
            c = mix(c, (38, 22, 16), (0.22 - s) * 1.4)
        return c
    return fn


def make_thatch_roof(mats):
    """Dense overlapping raffia palm & grass thatch in 4 wrapped courses (period 32)."""
    fringe_noise = fbm(223, [(16, 0.35), (32, 0.40), (64, 0.25)])
    bundle_wave = fbm(229, [(8, 0.55), (16, 0.45)])

    # Anisotropic vertical straw streaks (periodic in x and y)
    rng = random.Random(241)
    col_tone = [rng.uniform(-0.10, 0.10) for _ in range(SIZE)]
    straw_grid = [[0.0] * SIZE for _ in range(SIZE)]
    for x in range(SIZE):
        phase = rng.uniform(0.0, 2.0 * math.pi)
        freq = rng.choice((2, 3, 4))
        for y in range(SIZE):
            vertical_fiber = 0.5 + 0.5 * math.sin(2.0 * math.pi * freq * y / SIZE + phase)
            straw_grid[y][x] = clamp01(
                mats["thatch"][y][x] * 0.72
                + vertical_fiber * 0.18
                + col_tone[x]
                + (col_tone[(x - 1) % SIZE] * 0.35)
            )

    def fn(x, y):
        t = straw_grid[y][x]
        c = gradient(t, THATCH)

        # Ragged overlapping horizontal thatch course every 32 px (4 courses, offset +16
        # so lips land at y=16,48,80,112 and wrap cleanly across y=127->0).
        ragged = (fringe_noise[y][x] - 0.5) * 3.2 + (bundle_wave[y][x] - 0.5) * 1.8
        cy = (y + 16.0 + ragged) % 32.0

        if cy >= 28.5:
            # Thick cut-straw overhanging lip with smooth roll into the drop-shadow at cy=0
            if cy < 30.8:
                lip_t = smoothstep(28.5, 30.2, cy)
                c = mix(c, (212, 186, 110), 0.34 * lip_t)
            else:
                roll_t = smoothstep(30.8, 32.0, cy)
                c = mix(c, (212, 186, 110), 0.22 * (1.0 - roll_t))
                c = mix(c, (26, 20, 12), 0.62 * roll_t)
        elif cy < 5.5:
            # Deep stepped overhang drop-shadow beneath upper thatch apron
            shadow_t = 1.0 - (cy / 5.5)
            c = mix(c, (24, 19, 11), 0.64 * (shadow_t ** 1.35))
        elif 14.5 <= cy < 16.5:
            # Subtle horizontal raffia binding lath impression mid-course
            lath_t = 1.0 - abs(cy - 15.5)
            c = mix(c, (54, 43, 24), 0.22 * lath_t)
        return c
    return fn


def make_carved_wood(mats):
    """Dark carved iroko/ebony palace planks with chip-carved guilloche relief."""
    h_grid = [[0.0] * SIZE for _ in range(SIZE)]

    for y in range(SIZE):
        for x in range(SIZE):
            # 4 vertical planks of 32 px; seam symmetric across px=0 and px=31
            px = x % 32
            py = y % 32
            seam_d = min(px, 31 - px)

            h = 0.15
            if seam_d < 1.6:
                h = -0.85 + 0.30 * seam_d  # bevelled plank joint
            else:
                # Chip-carved diamond/guilloche interlace repeating every 32px vertically
                cx = px - 15.5
                cy = py - 15.5
                ax, ay = abs(cx), abs(cy)

                # Raised plank border stile on left/right of each plank
                if ax > 11.5:
                    h = 0.36
                elif ax > 9.8:
                    h = -0.45  # vertical chisel groove framing the carved band
                else:
                    # Interlaced diagonal ribbons (chip-carved lozenge chain)
                    d1 = abs((ax + ay) - 10.5)
                    d2 = abs( abs(ax - ay) - 0.0 )
                    ribbon = min(d1, abs((ax + (16.0 - ay)) - 10.5))
                    if ribbon < 2.4:
                        h = 0.55 * (1.0 - ribbon / 2.4)
                    else:
                        h = -0.42
                    # Central carved diamond boss inside each 32x32 link
                    loz = ax + ay
                    if loz < 5.2:
                        h = 0.62 * (1.0 - loz / 5.6) if loz > 1.6 else -0.35
                    elif loz < 6.8:
                        h = -0.50

            grain = (mats["wood_fine"][y][x] * 0.6 + mats["wood_rough"][y][x] * 0.4 - 0.5) * 0.20
            h_grid[y][x] = h + grain

    ny_grid, cav_grid = relief_normals(h_grid, strength=1.30)

    def fn(x, y):
        wf = mats["wood_fine"][y][x]
        wr = mats["wood_rough"][y][x]
        plank_id = (x // 32) % 4
        plank_shift = (-0.05, 0.03, -0.02, 0.05)[plank_id]
        t = clamp01(wf * 0.62 + wr * 0.38 + plank_shift)
        base = gradient(t, WOOD)
        return apply_relief_shading(
            base,
            h_grid[y][x] * 0.55,
            ny_grid[y][x],
            cav_grid[y][x],
            hi_color=(152, 104, 64),
            shadow_color=(12, 8, 6),
            bevel_gain=0.60,
            ao_gain=0.78,
        )
    return fn


def make_woven_mat(mats):
    """Hand-woven raffia & split palm-rib mat (over-2-under-2 twill, 16x8px ribbons)."""
    strip_noise = periodic_noise(349, 16, size=16)

    def fn(x, y):
        strip = 8  # 16 strips across 128px; 16 % 4 == 0 so 2/2 twill wraps seamlessly
        ix, iy = x // strip, y // strip
        lx, ly = x % strip, y % strip
        phase = (ix - iy) % 4

        if phase in (0, 1):
            # Horizontal weft ribbon spans 2*strip = 16px continuously before diving under
            across = (ly + 0.5) / strip
            along = ((phase * strip) + lx + 0.5) / (2.0 * strip)
            fiber = mats["straw_h"][y][x]
            # Longitudinal split-palm fiber striations
            rib = 0.5 + 0.5 * math.sin((ly + 0.5) * math.pi * 3.0 / strip)
            ramp = MAT_WARP if (iy % 2 == 0) else MAT_WEFT
            tone_jitter = (strip_noise[iy % 16][0] - 0.5) * 0.14
        else:
            # Vertical warp ribbon: as iy increases by +1, phase steps 3 -> 2
            v_half = 0 if phase == 3 else 1
            across = (lx + 0.5) / strip
            along = ((v_half * strip) + ly + 0.5) / (2.0 * strip)
            fiber = mats["straw_v"][y][x]
            rib = 0.5 + 0.5 * math.sin((lx + 0.5) * math.pi * 3.0 / strip)
            ramp = MAT_WEFT if (ix % 2 == 0) else MAT_WARP
            tone_jitter = (strip_noise[0][ix % 16] - 0.5) * 0.14

        arch_across = math.sin(across * math.pi)
        arch_along = math.sin(along * math.pi)

        t = clamp01(fiber * 0.68 + rib * 0.16 + 0.08 + tone_jitter)
        c = gradient(t, ramp)

        # Warm straw sheen along the raised middle of the 16x8 ribbon
        crown = (arch_across ** 1.2) * (0.40 + 0.60 * (arch_along ** 0.7))
        c = mix(c, (218, 186, 118), crown * 0.24)

        # Crisp side seam between parallel strips + deep tuck shadow at the two ends
        edge_shadow = (1.0 - arch_across) ** 2.6
        tuck_shadow = (1.0 - arch_along) ** 3.2
        dark = clamp01(edge_shadow * 0.55 + tuck_shadow * 0.62)
        c = mix(c, (30, 20, 12), dark)
        return c
    return fn


def ebe_ame_rosette_height(dx, dy):
    """Four-petal river-leaf rosette (ebe ame) incised/embossed on Berlin plaques."""
    r = math.hypot(dx, dy)
    if r > 12.0:
        return None
    if r < 1.5:
        return 0.42
    if r < 2.7:
        return -0.36
    # Rotate into 45-degree diagonal petals (4 leaves)
    ang = math.atan2(dy, dx)
    petal_cos = abs(math.cos(2.0 * (ang - math.pi * 0.25)))
    petal_reach = 2.6 + 8.2 * (petal_cos ** 1.7)
    if r <= petal_reach:
        edge = (petal_reach - r) / max(1.0, petal_reach - 2.6)
        # Incised central vein along each diagonal leaf
        vein = petal_cos > 0.965 and 3.4 < r < (petal_reach - 1.2)
        if vein:
            return -0.22
        if edge < 0.20:
            return -0.34  # incised outline around leaf
        return 0.34 * math.sin(min(1.0, edge * 1.25) * math.pi * 0.5)
    return None


def make_brass_accent(mats):
    """2x2 coffered 64x64 cast brass plaques with ebe-ame rosettes & stippled ground."""
    patina = fbm(433, [(4, 0.40), (8, 0.35), (16, 0.25)])
    h_grid = [[0.0] * SIZE for _ in range(SIZE)]

    for y in range(SIZE):
        for x in range(SIZE):
            px = x % 64
            py = y % 64
            dx = px - 31.5
            dy = py - 31.5
            ax, ay = abs(dx), abs(dy)
            edge = 31.5 - max(ax, ay)

            # Default recessed ground with periodic ring-punch stippling (oto)
            # Punch grid every 4px, staggered every row
            sx = (px + (2 if ((py // 4) % 2) else 0)) % 4 - 1.5
            sy = (py % 4) - 1.5
            sr = math.hypot(sx, sy)
            h = -0.30 if sr < 0.85 else (-0.08 if sr < 1.55 else -0.16)

            # Shared single-width cast frame + corner rivet bosses (zero double seam when tiled!)
            if edge < 2.6:
                # Beaded border molding across seam
                bead = 0.5 + 0.5 * math.cos(2.0 * math.pi * ((px if ax > ay else py) / 4.0))
                h = 0.44 + 0.16 * bead
            elif edge < 4.4:
                h = -0.48  # crisp chased channel inside frame
            elif edge < 5.8:
                h = 0.26

            # Central raised stepped-lozenge & interlaced ring medallion
            loz = ax + ay
            rad = math.hypot(dx, dy)
            if loz < 18.5:
                if 14.2 <= loz < 18.0:
                    h = 0.56 * (1.0 - abs(loz - 16.1) / 2.1)
                elif 11.8 <= loz < 14.2:
                    h = -0.45
                elif rad < 9.6:
                    if 6.2 <= rad < 9.2:
                        h = 0.64 * (1.0 - abs(rad - 7.7) / 1.7)
                    elif 3.6 <= rad < 6.2:
                        h = -0.42
                    else:
                        h = 0.72 * (1.0 - rad / 4.0)

            # Four quadrant ebe-ame (river-leaf) quatrefoil rosettes
            if edge >= 5.8 and loz >= 18.2:
                for rx, ry in ((14.0, 14.0), (49.0, 14.0), (14.0, 49.0), (49.0, 49.0)):
                    rh = ebe_ame_rosette_height(px - rx, py - ry)
                    if rh is not None:
                        h = rh
                        break

            h_grid[y][x] = h + (mats["metal"][y][x] - 0.5) * 0.16

    ny_grid, cav_grid = relief_normals(h_grid, strength=1.25)

    def fn(x, y):
        m = mats["metal"][y][x]
        c = gradient(m, BRASS)
        # Olive-umber oxidized bronze patina in recesses
        p = patina[y][x]
        if p > 0.52 or h_grid[y][x] < -0.15:
            pat_amt = max(0.0, (p - 0.50) * 0.85) + max(0.0, (-h_grid[y][x] - 0.10) * 0.45)
            c = mix(c, (54, 53, 36), min(0.55, pat_amt))

        return apply_relief_shading(
            c,
            h_grid[y][x] * 0.55,
            ny_grid[y][x],
            cav_grid[y][x],
            hi_color=(244, 216, 142),
            shadow_color=(26, 18, 10),
            bevel_gain=0.62,
            ao_gain=0.72,
        )
    return fn


def render_rgba_image(fn, size=SIZE):
    img = Image.new("RGBA", (size, size))
    data = []
    for y in range(size):
        for x in range(size):
            r, g, b = fn(x, y)
            data.append((clamp_byte(r), clamp_byte(g), clamp_byte(b), 255))
    img.putdata(data)
    return img


def measure_seams(img):
    px = img.load()
    w, h = img.size

    def col_diff(x0, x1):
        s = 0.0
        for y in range(h):
            a, b = px[x0, y], px[x1, y]
            s += (abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2])) / 3.0
        return s / h

    def row_diff(y0, y1):
        s = 0.0
        for x in range(w):
            a, b = px[x, y0], px[x, y1]
            s += (abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2])) / 3.0
        return s / w

    seam_lr = col_diff(0, w - 1)
    int_lr = sum(col_diff(x, x + 1) for x in range(w - 1)) / (w - 1)
    seam_tb = row_diff(0, h - 1)
    int_tb = sum(row_diff(y, y + 1) for y in range(h - 1)) / (h - 1)
    return seam_lr, int_lr, seam_tb, int_tb


def verify_textures(names):
    failures = []
    print("\nVerification (128x128 RGBA8 + wrap-seam continuity):")
    for name in names:
        path = os.path.join(OUT_DIR, name)
        im = Image.open(path)
        w, h = im.size
        alphas = {im.getpixel((x, y))[3] for y in (0, 63, 127) for x in (0, 63, 127)}
        seam_lr, int_lr, seam_tb, int_tb = measure_seams(im)
        ratio_lr = seam_lr / max(1.0, int_lr)
        ratio_tb = seam_tb / max(1.0, int_tb)
        status = "OK"
        if (w, h) != (SIZE, SIZE) or im.mode != "RGBA" or alphas != {255}:
            status = "FAIL(format)"
            failures.append(name)
        elif (seam_lr > max(18.0, int_lr * 2.6)) or (seam_tb > max(18.0, int_tb * 2.6)):
            status = "FAIL(seam)"
            failures.append(name)
        print(
            f"  {name:20s} {w}x{h} {im.mode} "
            f"L-R={seam_lr:5.1f} (avg {int_lr:4.1f}, {ratio_lr:4.2f}x) | "
            f"T-B={seam_tb:5.1f} (avg {int_tb:4.1f}, {ratio_tb:4.2f}x) [{status}]"
        )
    if failures:
        raise RuntimeError(f"Texture verification failed for: {', '.join(failures)}")


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    os.makedirs(ART_DIR, exist_ok=True)

    mats = build_base_materials()
    specs = [
        ("laterite_wall.png", make_laterite_wall(mats)),
        ("laterite_fluted.png", make_laterite_fluted(mats)),
        ("palace_relief.png", make_palace_relief(mats)),
        ("palace_banded.png", make_palace_banded(mats)),
        ("courtyard_earth.png", make_courtyard_earth(mats)),
        ("carved_wood.png", make_carved_wood(mats)),
        ("woven_mat.png", make_woven_mat(mats)),
        ("brass_accent.png", make_brass_accent(mats)),
        ("thatch_roof.png", make_thatch_roof(mats)),
    ]

    names = []
    rendered = {}
    for name, fn in specs:
        img = render_rgba_image(fn)
        path = os.path.join(OUT_DIR, name)
        img.save(path)
        names.append(name)
        rendered[name] = img
        print(path)

    # 1x contact sheet (3x3 = 384x384)
    sheet_1x = Image.new("RGBA", (SIZE * 3, SIZE * 3), (24, 24, 24, 255))
    # 2x2-tiled contact sheet (3x3 cells of 256x256 with thin 4px gutters)
    gutter = 4
    cell = SIZE * 2
    sheet_2x = Image.new(
        "RGBA",
        (cell * 3 + gutter * 2, cell * 3 + gutter * 2),
        (20, 20, 20, 255),
    )
    for i, name in enumerate(names):
        tile = rendered[name]
        gx, gy = i % 3, i // 3
        sheet_1x.paste(tile, (gx * SIZE, gy * SIZE))
        ox = gx * (cell + gutter)
        oy = gy * (cell + gutter)
        for dy in (0, SIZE):
            for dx in (0, SIZE):
                sheet_2x.paste(tile, (ox + dx, oy + dy))

    preview_path = os.path.join(OUT_DIR, "preview.png")
    sheet_1x.save(preview_path)
    print(preview_path)

    tiled_path = os.path.join(ART_DIR, "preview_tiled_2x2.png")
    sheet_2x.save(tiled_path)
    print(tiled_path)

    verify_textures(names)


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
