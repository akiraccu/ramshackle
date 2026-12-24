"""Models every Ramshackle prop from simple solids. Sizes are metres; +X is forward, Z is up.
Material names carry the paint: name|r|g|b|kind|glow, where kind is 0 planks, 1 blocks, 2 panels, 3 plain."""
import json, math, os, random, sys
import bpy
from mathutils import Euler, Matrix, Vector

OUT, SHOT = sys.argv[sys.argv.index("--") + 1:][:2]
random.seed(7341)
bpy.ops.wm.read_factory_settings(use_empty=True)

PAINT = dict(
    timber=(0.42, 0.20, 0.09, 0, 0), pale=(0.66, 0.46, 0.27, 0, 0), plaster=(0.78, 0.66, 0.50, 3, 0), brick=(0.45, 0.14, 0.08, 1, 0),
    basalt=(0.075, 0.065, 0.08, 3, 0), slate=(0.13, 0.15, 0.19, 1, 0), teal=(0.03, 0.27, 0.26, 2, 0), rust=(0.50, 0.16, 0.05, 2, 0),
    brass=(0.72, 0.42, 0.12, 2, 0), iron=(0.11, 0.11, 0.13, 2, 0), leaf=(0.03, 0.20, 0.17, 3, 0), leaf2=(0.06, 0.32, 0.25, 3, 0),
    ember=(0.80, 0.24, 0.04, 3, 0), ember2=(0.92, 0.42, 0.08, 3, 0), bark=(0.17, 0.10, 0.09, 0, 0), cloth=(0.86, 0.78, 0.62, 3, 0),
    glass=(0.30, 0.62, 0.60, 3, 0.15), fizz=(0.95, 0.35, 0.55, 3, 1.2), lamp=(1.0, 0.62, 0.22, 3, 4.0), grip=(0.20, 0.09, 0.05, 3, 0),
    canvas=(0.17, 0.155, 0.12, 3, 0))

json.dump(PAINT, open(os.path.join(OUT, "paints.json"), "w"))


def paint(name):
    r, g, b, kind, glow = PAINT[name]
    label = f"{name}|{r}|{g}|{b}|{kind}|{glow}"
    mat = bpy.data.materials.get(label)
    if not mat:
        mat = bpy.data.materials.new(label)
        mat.diffuse_color = (r, g, b, 1)
    return mat


class Prop:
    def __init__(self, name):
        self.name, self.parts = name, []

    def _add(self, colour, at, turn, bevel=0.0):
        ob = bpy.context.object
        ob.location, ob.rotation_euler = at, Euler([math.radians(a) for a in turn])
        ob.data.materials.append(paint(colour))
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        if bevel:
            mod = ob.modifiers.new("b", "BEVEL")
            mod.width, mod.segments = bevel, 1
            bpy.ops.object.modifier_apply(modifier="b")
        self.parts.append(ob)
        return self

    def box(self, colour, at, size, turn=(0, 0, 0), bevel=0.0):
        bpy.ops.mesh.primitive_cube_add(size=1)
        bpy.context.object.scale = size
        return self._add(colour, at, turn, bevel)

    def rod(self, colour, at, radius, length, turn=(0, 0, 0), top=None, sides=12, bevel=0.0):
        bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=radius if top is None else top, depth=length)
        return self._add(colour, at, turn, bevel)

    def ball(self, colour, at, size, turn=(0, 0, 0), detail=2):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=detail, radius=0.5)
        bpy.context.object.scale = size
        return self._add(colour, at, turn)

    def done(self):
        bpy.ops.object.select_all(action="DESELECT")
        for ob in self.parts:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = self.parts[0]
        bpy.ops.object.join()
        ob = bpy.context.object
        ob.name = ob.data.name = self.name
        bpy.context.scene.cursor.location = (0, 0, 0)
        bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        # Two UV units per tile of pattern, projected along each face's main direction.
        layer = ob.data.uv_layers.active or ob.data.uv_layers.new()
        for face in ob.data.polygons:
            n = face.normal
            axis = max(range(3), key=lambda i: abs(n[i]))
            for loop in face.loop_indices:
                v = ob.data.vertices[ob.data.loops[loop].vertex_index].co
                layer.data[loop].uv = ((v.y, v.z), (v.x, v.z), (v.x, v.y))[axis]
                layer.data[loop].uv = [c / 2 for c in layer.data[loop].uv]
        return ob


ACROSS, ALONG = (90, 0, 0), (0, 90, 0)

# --- Nature
tree = Prop("Tree_Spire").rod("bark", (0, 0, 1.6), 0.34, 3.4, top=0.2, sides=7)
for i, (r, h, z) in enumerate([(2.3, 2.2, 2.9), (1.9, 2.2, 4.3), (1.45, 2.1, 5.7), (0.95, 2.4, 7.2)]):
    tree.rod("leaf" if i % 2 else "leaf2", (0.12 * i, 0.07 * i, z), r, h, (4 * (-1) ** i, 5, i * 25), top=r * 0.12, sides=7)
tree.done()
tree = Prop("Tree_Parasol").rod("bark", (0, 0, 2.1), 0.3, 4.4, (0, 6, 0), top=0.17, sides=7)
for x, y, z, s in [(0.3, 0, 4.7, 4.6), (1.7, 0.9, 4.2, 2.6), (-1.3, -1.0, 4.2, 2.9), (-0.4, 1.5, 5.2, 2.3)]:
    tree.ball("ember" if s > 2.7 else "ember2", (x, y, z), (s, s * 0.94, s * 0.36), (0, 0, x * 40), detail=2)
tree.done()
for name, count, tall in (("Rock_Columns", 11, 3.6), ("Rock_Stubs", 7, 1.3)):
    rock = Prop(name)
    for i in range(count):
        a, d = i * 2.4, 0.38 * math.sqrt(i) * 1.35
        h = tall * random.uniform(0.45, 1.0) * (1 - d / 4)
        rock.rod("basalt", (math.cos(a) * d, math.sin(a) * d, h / 2 - 0.3), 0.5, h + 0.6, (random.uniform(-4, 4), random.uniform(-4, 4), 0), sides=6, bevel=0.04)
    rock.done()

# --- Loot
(Prop("Supply_Drum").rod("teal", (0, 0, 0.55), 0.42, 1.0, sides=16, bevel=0.05).rod("brass", (0, 0, 0.24), 0.45, 0.08, sides=16)
 .rod("brass", (0, 0, 0.86), 0.45, 0.08, sides=16).rod("lamp", (0, 0, 0.55), 0.435, 0.07, sides=16)
 .rod("brass", (0, 0, 1.10), 0.2, 0.1, sides=8).box("iron", (0, 0, 1.2), (0.5, 0.07, 0.07)).box("iron", (0, 0, 1.2), (0.07, 0.5, 0.07)).done())
(Prop("Ammo_Tin").box("rust", (0, 0, 0.17), (0.55, 0.32, 0.3), bevel=0.03).box("iron", (0, 0, 0.34), (0.58, 0.35, 0.05)).rod("brass", (0, 0, 0.42), 0.03, 0.3, ALONG).done())
(Prop("PatchKit").box("cloth", (0, 0, 0.13), (0.42, 0.28, 0.24), bevel=0.05).box("rust", (0, 0, 0.13), (0.44, 0.09, 0.25)).rod("brass", (0, 0, 0.28), 0.03, 0.2, ALONG).done())
(Prop("FizzTonic").rod("fizz", (0, 0, 0.13), 0.085, 0.24, sides=10, bevel=0.015).rod("glass", (0, 0, 0.30), 0.075, 0.11, top=0.03, sides=10)
 .rod("brass", (0, 0, 0.375), 0.04, 0.05, sides=8).rod("brass", (0, 0, 0.02), 0.092, 0.04, sides=10).done())

# --- Guns: barrel towards +X, grip at the origin
(Prop("Rattler").box("iron", (0.12, 0, 0.09), (0.46, 0.075, 0.12), bevel=0.012).rod("iron", (0.55, 0, 0.11), 0.021, 0.42, ALONG).rod("brass", (0.43, 0, 0.11), 0.042, 0.2, ALONG, sides=8)
 .rod("brass", (0.75, 0, 0.11), 0.034, 0.07, ALONG, sides=8).box("timber", (-0.26, 0, 0.055), (0.32, 0.055, 0.11), (0, -8, 0), 0.02).box("grip", (0, 0, -0.05), (0.06, 0.05, 0.16), (0, 14, 0), 0.01)
 .rod("teal", (0.2, 0, -0.05), 0.085, 0.07, ACROSS, sides=12, bevel=0.01).rod("glass", (0.1, 0, 0.19), 0.026, 0.12, ALONG, sides=8).done())
(Prop("Stitcher").box("teal", (0.08, 0, 0.07), (0.32, 0.07, 0.1), bevel=0.015).rod("iron", (0.31, 0, 0.08), 0.03, 0.18, ALONG, sides=8).box("grip", (0, 0, -0.05), (0.055, 0.045, 0.15), (0, 12, 0), 0.01)
 .rod("brass", (0.08, 0, 0.145), 0.03, 0.26, ALONG, sides=8).rod("iron", (-0.17, 0, 0.05), 0.012, 0.2, ALONG, sides=6).box("iron", (-0.27, 0, 0.03), (0.02, 0.05, 0.11)).box("grip", (0.2, 0, -0.01), (0.045, 0.04, 0.1)).done())
(Prop("Boiler").rod("brass", (0.14, 0, 0.09), 0.075, 0.34, ALONG, sides=12, bevel=0.02).rod("iron", (0.53, 0.032, 0.1), 0.03, 0.5, ALONG).rod("iron", (0.53, -0.032, 0.1), 0.03, 0.5, ALONG)
 .rod("rust", (0.46, 0, 0.05), 0.052, 0.18, ALONG, sides=8).box("timber", (-0.23, 0, 0.04), (0.34, 0.06, 0.12), (0, -10, 0), 0.02).box("grip", (0, 0, -0.05), (0.06, 0.05, 0.15), (0, 14, 0), 0.01)
 .rod("lamp", (0.14, 0, 0.17), 0.025, 0.05, sides=8).done())
(Prop("Longcase").box("timber", (0.05, 0, 0.055), (0.78, 0.06, 0.09), bevel=0.02).rod("iron", (0.72, 0, 0.1), 0.019, 0.86, ALONG).rod("brass", (1.12, 0, 0.1), 0.032, 0.1, ALONG, sides=8)
 .box("timber", (-0.44, 0, 0.0), (0.3, 0.06, 0.16), (0, -10, 0), 0.02).box("grip", (-0.06, 0, -0.05), (0.06, 0.05, 0.14), (0, 16, 0), 0.01).rod("brass", (0.1, 0, 0.2), 0.036, 0.34, ALONG, sides=10)
 .rod("glass", (0.28, 0, 0.2), 0.043, 0.03, ALONG, sides=10).box("iron", (0.1, 0, 0.14), (0.05, 0.025, 0.08)).done())
(Prop("SalvageHook").rod("timber", (0, 0, 0.3), 0.024, 0.8, sides=8).rod("brass", (0, 0, 0.72), 0.05, 0.14, sides=8).box("iron", (0.16, 0, 0.77), (0.34, 0.035, 0.07), (0, 16, 0), 0.01)
 .box("iron", (0.33, 0, 0.66), (0.05, 0.03, 0.17), (0, 28, 0), 0.01).box("teal", (-0.12, 0, 0.75), (0.16, 0.1, 0.1), bevel=0.015).done())

# --- The Magpie: an open cargo barge slung between two rotors
ship = Prop("Magpie").box("timber", (0, 0, 0.5), (15, 5, 0.5), bevel=0.1).box("teal", (0, 2.55, 1.2), (15, 0.25, 1.5), bevel=0.05).box("teal", (0, -2.55, 1.2), (15, 0.25, 1.5), bevel=0.05)
ship.box("rust", (8.6, 0, 1.0), (3.2, 4.4, 1.5), (0, -20, 0), 0.4).box("glass", (6.6, 0, 3.0), (2.0, 3.4, 1.6), (0, 0, 0), 0.25).box("cloth", (-9.4, 0, 3.0), (3.4, 0.2, 3.4), (0, 24, 0), 0.05)
for x in (-6.0, 4.0):
    ship.rod("iron", (x, 0, 4.2), 0.22, 6.0, sides=8).rod("brass", (x, 0, 7.3), 0.6, 0.6, sides=10, bevel=0.1)
for x in (-5, -2, 1):
    ship.rod("lamp", (x, 2.75, 2.1), 0.14, 0.3, sides=8).rod("lamp", (x, -2.75, 2.1), 0.14, 0.3, sides=8)
ship.done()


# Its blades are a piece of their own so that they can spin.
rotor = Prop("Rotor")
for a in range(0, 180, 60):
    rotor.box("cloth", (0, 0, 0), (9.0, 0.7, 0.07), (5, 0, a))
rotor.done()

# Ground cover, scattered by the terrain itself. Seven tapering blades leaning outwards.
tuft = Prop("Tuft")
for i in range(7):
    a, tall, lean = math.radians(i * 137.5), 0.30 + 0.05 * (i % 4), 9 + 5 * (i % 3)
    d = 0.03 + 0.018 * i
    tuft.rod("leaf2", (math.cos(a) * d, math.sin(a) * d, tall * 0.46), 0.026, tall, (-lean * math.sin(a), lean * math.cos(a), i * 40), top=0.002, sides=3)
tuft.done()


# --- Buildings. Walls are laid as strips so doors and windows are real openings.
def wall(prop, colour, length, height, base, centre, along_x, holes=(), thick=0.25):
    """holes: (start, end, sill, head) along the wall, measured from its left end."""
    def strip(a, b, z0, z1):
        if b - a < 0.02 or z1 - z0 < 0.02:
            return
        mid = (a + b) / 2 - length / 2
        at = (centre[0] + mid, centre[1], base + (z0 + z1) / 2) if along_x else (centre[0], centre[1] + mid, base + (z0 + z1) / 2)
        prop.box(colour, at, (b - a, thick, z1 - z0) if along_x else (thick, b - a, z1 - z0))
    x = 0.0
    for start, end, sill, head in sorted(holes):
        strip(x, start, 0, height)
        strip(start, end, 0, sill)
        strip(start, end, head, height)
        x = end
    strip(x, length, 0, height)


def shell(prop, colours, w, d, storeys, tall=3.2):
    door, win = (w / 2 - 0.75, w / 2 + 0.75, 0, 2.4), lambda c: (c - 0.7, c + 0.7, 0.95, 2.2)
    for s in range(storeys):
        z, c = 0.2 + s * tall, colours[s % len(colours)]
        front = [win(w * 0.2), win(w * 0.8)] + ([door] if s == 0 else [win(w / 2)])
        wall(prop, c, w, tall, z, (0, -d / 2), True, front)
        wall(prop, c, w, tall, z, (0, d / 2), True, [win(w * 0.25), win(w * 0.75)] if s else [door])
        wall(prop, c, d, tall, z, (-w / 2, 0), False, [win(d / 2)])
        wall(prop, c, d, tall, z, (w / 2, 0), False, [win(d / 2)])
        if s:  # upper floor with a stairwell along the left wall
            prop.box("pale", (0.9, 0, z - 0.08), (w - 2.2, d - 0.3, 0.16)).box("pale", (-w / 2 + 1.1, d / 2 - 0.9, z - 0.08), (1.9, 1.6, 0.16))
            steps, run = 11, d - 2.6
            for i in range(steps):
                h = tall * (i + 1) / steps
                prop.box("timber", (-w / 2 + 0.95, -d / 2 + 0.7 + run * (i + 0.5) / steps, z - tall + h - 0.1), (1.4, run / steps + 0.06, 0.2))
    prop.box("slate", (0, 0, 0.05), (w + 0.6, d + 0.6, 0.35))
    return 0.2 + storeys * tall


def gable(prop, colour, w, d, z, rise):
    slope, run = math.degrees(math.atan2(rise, d / 2)), math.hypot(rise, d / 2) + 0.6
    for side in (-1, 1):
        prop.box(colour, (0, side * d / 4 * 1.06, z + rise / 2), (w + 1.0, run, 0.2), (-side * slope, 0, 0))
    for x in (-w / 2, w / 2):
        for i in range(5):
            prop.box("pale", (x, 0, z + rise * (i + 0.5) / 5), (0.2, d * (1 - (i + 0.6) / 5), rise / 5))


house = Prop("House_Lantern")
top = shell(house, ["plaster", "teal"], 9, 7.5, 2)
gable(house, "rust", 9, 7.5, top, 2.6)
house.rod("lamp", (1.3, -4.1, 2.9), 0.18, 0.45, sides=8).box("iron", (1.3, -3.95, 3.2), (0.06, 0.5, 0.06)).done()
shed = Prop("Workshop")
top = shell(shed, ["brick"], 12, 9, 1, 4.2)
shed.box("teal", (0, 0, top + 0.5), (12.8, 9.9, 0.25), (7, 0, 0)).rod("rust", (4, 2.5, top + 2.2), 0.55, 4.5, sides=10).rod("brass", (4, 2.5, top + 4.5), 0.7, 0.35, sides=10).done()
glass = Prop("Glasshouse")
for x in range(7):
    for side in (-1, 1):
        glass.box("iron", (-9 + x * 3, side * 4, 1.6), (0.14, 0.14, 3.2)).box("iron", (-9 + x * 3, side * 2, 4.1), (0.14, 4.4, 0.14), (-side * 25, 0, 0))
for side in (-1, 1):
    glass.box("brick", (0, side * 4, 0.35), (18, 0.3, 0.7)).box("glass", (0, side * 2, 4.15), (18, 4.4, 0.04), (-side * 25, 0, 0)).box("glass", (0, side * 4, 2.0), (18, 0.04, 2.4))
for x in (-5, 0, 5):
    glass.box("timber", (x, 1.6, 0.5), (3.2, 1.3, 0.8)).ball("leaf2", (x, 1.6, 1.2), (2.8, 1.2, 1.0))
glass.done()
pump = Prop("Windpump")
for a in (45, 135, 225, 315):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    pump.rod("timber", (c * 1.3, s * 1.3, 5), 0.13, 10.3, (s * 9, -c * 9, 0), sides=6)
for z in (2.5, 5, 7.5):
    r = 2.2 - z * 0.17
    pump.box("iron", (0, 0, z), (r * 1.5, r * 1.5, 0.14))
pump.box("rust", (0, 0, 10.4), (2.4, 0.8, 0.9), bevel=0.1).box("cloth", (-2.6, 0, 10.5), (2.6, 0.08, 1.6))
for a in range(0, 360, 30):
    pump.box("teal" if a % 60 else "cloth", (1.4, math.sin(math.radians(a)) * 1.7, 10.5 + math.cos(math.radians(a)) * 1.7), (0.05, 0.55, 2.3), (-a, 0, 0))
pump.done()

# --- Salvager outfit. Modelled in place on a 1.8 m body that faces -Y with its feet at the origin.
(Prop("Gear_Head").ball("grip", (0, 0.012, 1.685), (0.235, 0.265, 0.25)).rod("grip", (0.112, 0.0, 1.645), 0.05, 0.035, ALONG, sides=10, bevel=0.008).rod("grip", (-0.112, 0.0, 1.645), 0.05, 0.035, ALONG, sides=10, bevel=0.008)
 .rod("brass", (0.052, -0.118, 1.735), 0.043, 0.04, ACROSS, sides=12, bevel=0.006).rod("brass", (-0.052, -0.118, 1.735), 0.043, 0.04, ACROSS, sides=12, bevel=0.006)
 .rod("lamp", (0.052, -0.137, 1.735), 0.031, 0.012, ACROSS, sides=12).rod("lamp", (-0.052, -0.137, 1.735), 0.031, 0.012, ACROSS, sides=12)
 .rod("iron", (0, 0.01, 1.733), 0.127, 0.032, sides=16).rod("teal", (0.135, 0.03, 1.79), 0.006, 0.24, (0, 10, 0), sides=6).ball("ember2", (0.156, 0.03, 1.91), (0.026, 0.026, 0.026), detail=1).done())
(Prop("Gear_Chest").box("canvas", (0, 0.004, 1.335), (0.35, 0.275, 0.25), bevel=0.06).box("canvas", (0, 0.0, 1.235), (0.33, 0.262, 0.09), bevel=0.035).rod("ember", (0, -0.005, 1.505), 0.125, 0.085, (6, 0, 0), top=0.098, sides=14, bevel=0.02).box("ember2", (0.1, 0.17, 1.37), (0.1, 0.03, 0.34), (-14, 8, 0), 0.01)
 .box("timber", (0, 0.245, 1.25), (0.34, 0.17, 0.42), bevel=0.035).box("teal", (0, 0.335, 1.18), (0.25, 0.05, 0.19), bevel=0.015).rod("cloth", (0, 0.25, 1.505), 0.075, 0.46, ALONG, sides=12, bevel=0.015)
 .rod("rust", (0.13, 0.25, 1.505), 0.079, 0.035, ALONG, sides=12).rod("rust", (-0.13, 0.25, 1.505), 0.079, 0.035, ALONG, sides=12).rod("brass", (0.215, 0.24, 1.2), 0.045, 0.25, sides=10, bevel=0.012)
 .box("grip", (0.105, -0.139, 1.32), (0.045, 0.02, 0.3), (0, -5, 0)).box("grip", (-0.105, -0.139, 1.32), (0.045, 0.02, 0.3), (0, 5, 0)).box("brass", (0.1, -0.152, 1.34), (0.055, 0.015, 0.04)).done())
(Prop("Gear_Waist").box("canvas", (0, 0.0, 1.15), (0.315, 0.25, 0.1), bevel=0.04).box("canvas", (0, 0.0, 1.075), (0.325, 0.255, 0.1), bevel=0.04).done())
belt = Prop("Gear_Belt").rod("grip", (0, 0.0, 1.02), 0.178, 0.055, sides=18).box("brass", (0, -0.18, 1.02), (0.08, 0.02, 0.065), bevel=0.008)
for x, y, kind in ((0.15, -0.1, "timber"), (-0.15, -0.1, "timber"), (0.175, 0.06, "teal"), (-0.12, 0.13, "rust")):
    belt.box(kind, (x, y, 0.975), (0.085, 0.085, 0.12), (0, 0, math.degrees(math.atan2(y, x))), 0.012)
belt.done()
(Prop("Gear_Shoulder").ball("brass", (0.205, 0.005, 1.455), (0.19, 0.2, 0.12), (0, 24, 0)).rod("iron", (0.225, 0.005, 1.43), 0.093, 0.03, (0, 24, 0), sides=12).done())
(Prop("Gear_Shin_L").box("teal", (0.105, -0.055, 0.33), (0.105, 0.045, 0.27), (4, 0, 0), 0.02).ball("brass", (0.105, -0.075, 0.5), (0.115, 0.07, 0.115)).done())
(Prop("Gear_Shin_R").box("rust", (-0.105, -0.055, 0.33), (0.105, 0.045, 0.27), (4, 0, 0), 0.02).ball("iron", (-0.105, -0.075, 0.5), (0.115, 0.07, 0.115)).done())

# The storm kite: a patched wing on a brass frame, carried overhead in the glide.
kite = Prop("Storm_Kite").rod("brass", (0, 0, 2.95), 0.03, 1.9, ACROSS, sides=8).box("timber", (0, -0.1, 2.12), (0.62, 0.035, 0.035))
for side in (-1, 1):
    for i, colour in enumerate(("ember", "cloth", "teal", "rust")):
        x0, drop, sweep = 0.27 + i * 0.5, 0.05 + 0.05 * i * i, 0.11 * i
        kite.box(colour, (side * x0, sweep, 2.96 - drop), (0.53, 1.62 - 0.27 * i, 0.022), (0, side * (6 + 9 * i), 0))
        kite.rod("brass", (side * (x0 + 0.25), sweep, 2.95 - drop - 0.05 * i), 0.012, 1.5 - 0.27 * i, ACROSS, sides=6)
    kite.rod("iron", (side * 0.52, -0.1, 2.5), 0.009, 0.92, (0, side * 27, 0), sides=6)
kite.box("ember2", (0, 1.25, 2.93), (0.42, 0.62, 0.02), (-8, 0, 0)).done()

# --- Export, then lay everything out for a picture
props = [ob for ob in bpy.data.objects if ob.type == "MESH"]
for ob in props:
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, ob.name + ".glb"), use_selection=True, export_format="GLB")
    size = ob.dimensions
    print(f"RAM {ob.name:15s} {size.x:5.1f} x {size.y:5.1f} x {size.z:5.1f} m  {sum(len(f.vertices) - 2 for f in ob.data.polygons):5d} tris")

gear = [ob for ob in props if ob.name.startswith("Gear_") or ob.name == "Storm_Kite"]
props = [ob for ob in props if ob not in gear]
for ob in gear:
    ob.hide_render = True
big = {"Magpie": (0, 34), "Rotor": (17, 30), "Tuft": (-30, 1), "House_Lantern": (-24, 14), "Workshop": (-6, 14), "Glasshouse": (15, 14), "Windpump": (31, 13), "Tree_Spire": (-26, 1), "Tree_Parasol": (-18, 1), "Rock_Columns": (-10, 1), "Rock_Stubs": (-4, 1)}
small = ["Supply_Drum", "Ammo_Tin", "PatchKit", "FizzTonic", "Rattler", "Stitcher", "Boiler", "Longcase", "SalvageHook"]
for ob in props:
    if ob.name in big:
        ob.location = (*big[ob.name], 0)
    else:
        i = small.index(ob.name)
        ob.scale = [6 if i > 3 else 3.4] * 3
        ob.location = (2 + (i % 5) * 7.5 if i > 3 else 3 + i * 6, -1 - (7 if i > 3 else 0), 1.2)
        if i > 3:
            ob.location.x = -22 + (i - 4) * 12
scene = bpy.context.scene
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.location = (3, -52, 30)
cam.rotation_euler = (Vector((3, 9, 3)) - cam.location).to_track_quat("-Z", "Y").to_euler()
cam.data.lens = 34
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light, scene.display.shading.color_type = "STUDIO", "MATERIAL"
scene.display.shading.show_shadows = scene.display.shading.show_cavity = True
scene.render.resolution_x, scene.render.resolution_y = 1700, 1000
scene.render.filepath = SHOT
bpy.ops.render.render(write_still=True)

# Second picture: the outfit on a plain dummy, front and back, with the kite.
for ob in props:
    ob.hide_render = True
dummy = Prop("Dummy").ball("iron", (0, 0, 1.68), (0.2, 0.23, 0.25)).rod("iron", (0, 0, 1.5), 0.055, 0.16).ball("slate", (0, 0, 1.28), (0.38, 0.24, 0.5)).ball("slate", (0, 0, 1.0), (0.33, 0.24, 0.26))
for side in (-1, 1):
    dummy.rod("slate", (side * 0.1, 0, 0.72), 0.085, 0.45, top=0.075).rod("slate", (side * 0.105, 0, 0.28), 0.055, 0.46, top=0.065).box("grip", (side * 0.105, -0.05, 0.04), (0.1, 0.26, 0.09), bevel=0.02)
    dummy.rod("slate", (side * 0.27, 0, 1.3), 0.05, 0.36, (0, -side * 32, 0)).rod("grip", (side * 0.42, -0.02, 1.04), 0.042, 0.32, (0, -side * 28, 0))
wearer = [dummy.done()] + [ob for ob in gear if ob.name != "Storm_Kite"]
for ob in gear:
    ob.hide_render = False
for ob in wearer:
    for x, turn in ((1.6, 180), (3.4, 125)):
        twin = ob.copy()
        scene.collection.objects.link(twin)
        twin.location, twin.rotation_euler = (x, 0, 0), (0, 0, math.radians(turn))
kite = next(ob for ob in gear if ob.name == "Storm_Kite")
kite.location = (6.6, 0.6, -1.3)
cam.location, cam.data.lens = (3.2, -8.6, 2.5), 40
cam.rotation_euler = (Vector((3.2, 0, 1.0)) - cam.location).to_track_quat("-Z", "Y").to_euler()
scene.render.filepath = SHOT.replace(".png", "_gear.png")
bpy.ops.render.render(write_still=True)
