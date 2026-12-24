"""Brings the Blender props into Unreal, paints every part, and gives them real collision."""
import glob, json, os, re, sys
import unreal

ROOT = "R:/Ramshackle/Tools/models"
PROPS, INBOX, PAINT = "/Game/Ramshackle/Props", "/Game/Ramshackle/_Inbox", "/Game/Ramshackle/Materials/Paint"
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
paints = json.load(open(f"{ROOT}/paints.json"))
base = lib.load_asset("/Game/Ramshackle/Materials/M_Surface")
made = {}


def paint(name):
    if name not in made:
        path = f"{PAINT}/MI_{name}"
        inst = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(f"MI_{name}", PAINT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        r, g, b, kind, glow = paints[name]
        edit = unreal.MaterialEditingLibrary
        edit.set_material_instance_parent(inst, base)
        edit.set_material_instance_vector_parameter_value(inst, "Color", unreal.LinearColor(r, g, b, 1))
        edit.set_material_instance_scalar_parameter_value(inst, "Kind", kind)
        edit.set_material_instance_scalar_parameter_value(inst, "Glow", glow)
        lib.save_loaded_asset(inst)
        made[name] = inst
    return made[name]


good = 0
files = [f for f in sorted(glob.glob(f"{ROOT}/*.glb")) if len(sys.argv) < 2 or os.path.basename(f).startswith(tuple(sys.argv[1:]))]
for file in files:
    name = os.path.splitext(os.path.basename(file))[0]
    if lib.does_directory_exist(INBOX):
        lib.delete_directory(INBOX)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=INBOX, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    meshes = [a for a in (lib.load_asset(p) for p in lib.list_assets(INBOX, recursive=True)) if isinstance(a, unreal.StaticMesh)]
    if len(meshes) != 1:
        unreal.log_error(f"RAM {name}: expected one mesh, got {len(meshes)}")
        continue
    if lib.does_asset_exist(f"{PROPS}/{name}"):
        lib.delete_asset(f"{PROPS}/{name}")
    lib.rename_asset(meshes[0].get_path_name().split(".")[0], f"{PROPS}/{name}")
    mesh = lib.load_asset(f"{PROPS}/{name}")
    unknown = []
    for i, slot in enumerate(mesh.static_materials):
        key = re.match(r"[a-z]+2?", str(slot.material_slot_name).lower())
        if key and key.group(0) in paints:
            mesh.set_material(i, paint(key.group(0)))
        else:
            unknown.append(str(slot.material_slot_name))
    if name == "Tuft":
        # The terrain's grass type scatters this one.
        mesh.set_material(0, lib.load_asset("/Game/Ramshackle/Materials/M_Grass"))
        kind = unreal.GrassVariety()
        for key, value in dict(grass_mesh=mesh, grass_density=unreal.PerPlatformFloat(42.0), start_cull_distance=unreal.PerPlatformInt(3200), end_cull_distance=unreal.PerPlatformInt(5200),
                               scale_x=unreal.FloatInterval(0.8, 1.7), random_rotation=True, align_to_surface=True, cast_dynamic_shadow=False).items():
            kind.set_editor_property(key, value)
        grown = lib.load_asset("/Game/Ramshackle/Materials/GT_Tuft")
        grown.set_editor_property("grass_varieties", [kind])
        lib.save_loaded_asset(grown)
    mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    lib.save_loaded_asset(mesh)
    size = mesh.get_bounding_box()
    span = size.max - size.min
    unreal.log(f"RAM {name}: {span.x / 100:.1f} x {span.y / 100:.1f} x {span.z / 100:.1f} m, {len(mesh.static_materials)} paints" + (f", UNKNOWN {unknown}" if unknown else ""))
    good += not unknown
if lib.does_directory_exist(INBOX):
    lib.delete_directory(INBOX)
unreal.log(f"RAM imported {good} of {len(files)} props cleanly")
