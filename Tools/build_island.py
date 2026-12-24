"""Shapes the Ramshackle island: a crescent volcanic isle around a flooded crater bay.
Writes a height grid (metres), a layout file the game reads, and a preview picture."""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
N, CELL, SEED = 1009, 2.0, 7341            # 2016 m square, 2 m per sample; 1009 suits Unreal landscapes
HALF = (N - 1) * CELL / 2
axis = np.linspace(-HALF, HALF, N)
X, Y = np.meshgrid(axis, axis)             # +X east, +Y south
rng = np.random.default_rng(SEED)

def noise(cells):
    grid = rng.random((cells + 3, cells + 3)).astype(np.float32)
    big = Image.fromarray(grid).resize((N, N), Image.BICUBIC)
    return np.asarray(big, dtype=np.float64) * 2 - 1

def fbm(cells, octaves):
    total, amp, norm = np.zeros((N, N)), 1.0, 0.0
    for i in range(octaves):
        total += noise(cells * 2 ** i) * amp
        norm += amp
        amp *= 0.5
    return total / norm

def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)

wx, wy = X + fbm(4, 3) * 130, Y + fbm(4, 3) * 130
r, theta = np.hypot(wx, wy), np.arctan2(wy, wx)
MOUTH = np.radians(42)                      # the bay opens to the south-east
off_mouth = np.abs(np.angle(np.exp(1j * (theta - MOUTH))))
ring = 545 + fbm(3, 2) * 60
width = 300 + 70 * np.cos(theta - MOUTH - np.pi)
land = 1 - ((r - ring) / width) ** 2 - 1.9 * (1 - smooth(np.radians(14), np.radians(36), off_mouth))
land = land + fbm(10, 4) * 0.30

hills = 0.5 + 0.5 * fbm(8, 5)
height = np.where(land > 0, 2.0 + 30 * np.clip(land, 0, 1) ** 1.3 * (0.35 + hills), land * 16)
inland = smooth(0.05, 0.45, land)

# Cinder Crown: the volcano, with a bowl in the top.
cr = np.hypot(wx + 400, wy + 400)
cone = 175 * np.clip(1 - cr / 330, 0, 1) ** 1.55
cone -= 48 * np.clip(1 - cr / 62, 0, 1) ** 0.8
height += cone * inland

# The Stub: a basalt islet in the middle of the bay.
sr = np.hypot(X + fbm(12, 2) * 25, Y - 10 + fbm(12, 2) * 25)
height = np.maximum(height, 26 * (1 - (sr / 95) ** 2))

edge = HALF - np.maximum(np.abs(X), np.abs(Y))
height -= 40 * (1 - smooth(0, 110, edge))

PLACES = [("Cinder Crown", -400, -400, 46), ("Kettle Harbor", -255, 175, 80), ("Lantern Row", -640, 60, 85),
          ("Foundry Steps", -90, -560, 80), ("Glasshouse Terraces", 270, -500, 80), ("Windpump Flats", 590, -290, 85),
          ("Saltpan Works", 640, 40, 60), ("Rustwater Yard", -480, 420, 80), ("Pinwheel Orchard", -170, 610, 80),
          ("The Stub", 0, 10, 38)]
places = []
for name, px, py, rad in PLACES:
    d = np.hypot(X - px, Y - py)
    level = max(4.0, float(np.median(height[d < rad])))
    blend = 1 - smooth(rad * 0.8, rad * 1.7, d)
    height = height * (1 - blend) + level * blend
    places.append(dict(name=name, x=px, y=py, radius=rad, ground=round(level, 1)))

gy, gx = np.gradient(height, CELL)
slope = np.degrees(np.arctan(np.hypot(gx, gy)))
dry = height > 0
np.save(os.path.join(OUT, "height.npy"), height.astype(np.float32))
# Unreal stores height as 16 bits: 32768 is sea level and 128 steps make a metre.
np.clip(np.round(32768 + height * 128), 0, 65535).astype("<u2").tofile(os.path.join(OUT, "height.r16"))
json.dump(dict(samples=N, cell_m=CELL, sea_level=0, places=places), open(os.path.join(OUT, "layout.json"), "w"), indent=1)

woods = fbm(14, 4) > 0.12


def at(grid, x, y):
    return float(grid[int(round((y + HALF) / CELL)), int(round((x + HALF) / CELL))])


def scatter(spacing, accept):
    spots = []
    for gy_ in np.arange(-HALF + spacing, HALF - spacing, spacing):
        for gx_ in np.arange(-HALF + spacing, HALF - spacing, spacing):
            x, y = gx_ + rng.uniform(-0.42, 0.42) * spacing, gy_ + rng.uniform(-0.42, 0.42) * spacing
            if at(height, x, y) > 3.8 and all(np.hypot(x - p["x"], y - p["y"]) > p["radius"] * 0.95 for p in places) and accept(x, y):
                spots.append([round(x, 2), round(y, 2), round(at(height, x, y) - 0.15, 2), int(rng.integers(360)), round(float(rng.uniform(0.8, 1.3)), 2)])
    return spots


wooded = scatter(12.5, lambda x, y: at(woods, x, y) and at(slope, x, y) < 30)
lone = scatter(38, lambda x, y: not at(woods, x, y) and at(slope, x, y) < 24)
crags = scatter(46, lambda x, y: at(slope, x, y) < 50 and rng.random() < (0.9 if at(slope, x, y) > 14 else 0.35))
split = int(len(wooded) * 0.78)
rng.shuffle(wooded)
props = [dict(mesh="Tree_Spire", tag="Wood", health=100, at=wooded[:split]), dict(mesh="Tree_Parasol", tag="Wood", health=80, at=wooded[split:] + lone),
         dict(mesh="Rock_Columns", tag="Stone", health=160, at=crags[::2]), dict(mesh="Rock_Stubs", tag="Stone", health=100, at=crags[1::2])]

H, W, G, V = "House_Lantern", "Workshop", "Glasshouse", "Windpump"
TOWNS = {"Kettle Harbor": [W, H, W, H, W, H, V], "Lantern Row": [H] * 9, "Foundry Steps": [W] * 7 + [H], "Glasshouse Terraces": [G] * 7 + [H, H],
         "Windpump Flats": [V, V, V, V, H, W, H], "Saltpan Works": [W, W, V, H], "Rustwater Yard": [W, W, W, W, H, V], "Pinwheel Orchard": [H, V, H, V, W],
         "Cinder Crown": [W], "The Stub": [H]}
LOOT = {H: [(0.8, -1.0, 0.7), (2.2, 0.4, 3.9)], W: [(2.0, -1.0, 0.8), (-3.4, 1.2, 0.8)], G: [(3.0, 1.4, 0.7)], V: []}
TAGS = {H: "Wood", W: "Stone", G: "Metal", V: "Wood"}
buildings, loot = [], []
for p in places:
    reach = int(p["radius"] * 0.78 // 25)
    slots = [(i * 25, j * 25) for i in range(-reach, reach + 1) for j in range(-reach, reach + 1) if j and np.hypot(i, j) * 25 < p["radius"] * 0.82] or [(0, 0)]
    slots.sort(key=lambda s: np.hypot(*s) + rng.uniform(0, 18))
    assert len(slots) >= len(TOWNS[p["name"]]), p["name"]
    for mesh, (dx, dy) in zip(TOWNS[p["name"]], slots):
        yaw = 90 * int(rng.integers(4)) if mesh != G else 0
        x, y = p["x"] + dx, p["y"] + dy
        z = at(height, x, y)
        buildings.append(dict(mesh=mesh, tag=TAGS[mesh], x=x, y=y, z=round(z, 2), yaw=yaw))
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        loot += [[round(x + lx * c - ly * s, 2), round(y + lx * s + ly * c, 2), round(z + lz, 2)] for lx, ly, lz in LOOT[mesh]]
    if p["name"] == "Pinwheel Orchard":  # rows of parasol trees between the houses
        props[1]["at"] += [[p["x"] + i * 12.5 + 6, p["y"] + j * 25 + 12, round(p["ground"] - 0.1, 2), int(rng.integers(360)), 0.85] for i in range(-5, 5) for j in range(-3, 3) if np.hypot(i * 12.5 + 6, j * 25 + 12) < p["radius"] * 0.9]
json.dump(dict(props=props, buildings=buildings, loot=loot), open(os.path.join(OUT, "scenery.json"), "w"))
print("scattered", {k["mesh"]: len(k["at"]) for k in props}, "buildings", len(buildings), "indoor loot", len(loot))

# Preview: ochre grass, teal woodland, black basalt.
col = np.zeros((N, N, 3))
col[:] = (24, 74, 92)
col[(height > -5) & ~dry] = (52, 128, 138)
col[dry] = (205, 160, 82)
col[dry & woods & (slope < 28)] = (38, 112, 104)
col[dry & (height < 3.2)] = (236, 214, 176)
col[dry & (slope > 36)] = (62, 56, 64)
shade = np.clip(1 + (-gx - gy) * 0.55, 0.55, 1.35)
col[dry] *= shade[dry][:, None]
img = Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))
img.save(os.path.join(OUT, "map.png"))  # unlabelled, for the in-game map
draw = ImageDraw.Draw(img)
font = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 19)
for p in places:
    cx, cy = (p["x"] + HALF) / CELL, (p["y"] + HALF) / CELL
    draw.ellipse([cx - 4, cy - 4, cx + 4, cy + 4], fill=(255, 250, 235))
    draw.text((cx, cy - 18), p["name"], font=font, anchor="mm", fill=(255, 250, 235), stroke_width=3, stroke_fill=(30, 26, 34))
img.save(os.path.join(OUT, "preview.png"))

print(f"land area {dry.mean() * (2 * HALF / 1000) ** 2:.2f} km2, peak {height.max():.0f} m, deepest {height.min():.0f} m")
print(f"walkable land (under 45 deg): {(slope[dry] < 45).mean() * 100:.1f}%")
for p in places:
    d = np.hypot(X - p["x"], Y - p["y"]) < p["radius"] * 0.8
    print(f"{p['name']:20s} ground {p['ground']:6.1f} m  dry {dry[d].mean() * 100:5.1f}%  max slope {slope[d].max():4.1f}")
