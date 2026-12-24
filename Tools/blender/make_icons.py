"""Renders a see-through icon of each carried item from the game's own models."""
import json, math, os, sys
import bpy
from mathutils import Vector

MODELS, OUT = sys.argv[sys.argv.index("--") + 1:][:2]
paints = json.load(open(os.path.join(MODELS, "paints.json")))
ITEMS = ["SalvageHook", "Rattler", "Stitcher", "Boiler", "Longcase", "PatchKit", "FizzTonic"]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = "ORTHO"
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light, scene.display.shading.color_type = "STUDIO", "MATERIAL"
scene.display.shading.show_cavity = True
scene.display.shading.show_object_outline = True
scene.render.film_transparent = True
scene.render.resolution_x, scene.render.resolution_y = 256, 160
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"

for name in ITEMS:
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(MODELS, name + ".glb"))
    added = [ob for ob in bpy.data.objects if ob not in before]
    meshes = [ob for ob in added if ob.type == "MESH"]
    for ob in meshes:
        for slot in ob.material_slots:
            r, g, b = paints[slot.material.name.split("|")[0]][:3]
            slot.material.diffuse_color = (min(r * 1.7, 1), min(g * 1.7, 1), min(b * 1.7, 1), 1)
    bpy.context.view_layer.update()
    look = Vector((0.35, 1.0, -0.38)).normalized()
    cam.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
    if name == "SalvageHook":
        cam.rotation_euler.rotate_axis("Z", math.radians(-55))
    # Fit the model as seen from the camera, not its world box.
    turn = cam.rotation_euler.to_matrix().transposed()
    points = [turn @ (ob.matrix_world @ v.co) for ob in meshes for v in ob.data.vertices]
    low = Vector([min(p[i] for p in points) for i in range(3)])
    high = Vector([max(p[i] for p in points) for i in range(3)])
    cam.data.ortho_scale = max(high.x - low.x, (high.y - low.y) * 256 / 160) * 1.1
    cam.location = turn.transposed() @ ((low + high) / 2) - look * 10
    scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    for ob in added:
        bpy.data.objects.remove(ob)
print("RAM icons done")
