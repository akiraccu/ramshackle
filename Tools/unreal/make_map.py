"""Builds the island level: terrain, sea, sky and light. Then checks ground heights and takes a picture."""
import json
import unreal

ROOT = "R:/Ramshackle/Tools"
LEVEL = "/Game/Ramshackle/Maps/Island"
layout = json.load(open(f"{ROOT}/island/layout.json"))
load = unreal.EditorAssetLibrary.load_asset
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
lands = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)


def spawn(cls, x, y, z, pitch=0.0, yaw=0.0, label=""):
    made = actors.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
    made.set_actor_label(label or cls.__name__)
    return made


if unreal.EditorAssetLibrary.does_asset_exist(LEVEL):
    levels.load_level(LEVEL)
    for old in actors.get_all_level_actors():
        actors.destroy_actor(old)
else:
    levels.new_level(LEVEL)

land = lands.create_landscape(unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), unreal.Vector(200, 200, 100),
                              unreal.IntPoint(8, 8), 2, 63, load("/Game/Ramshackle/Materials/M_Island"))
unreal.log(f"RAM landscape resolution {lands.get_landscape_resolution(land)}")
lands.import_heightmap_from_file(land, "Layer", f"{ROOT}/island/height.r16")

sun = spawn(unreal.DirectionalLight, 0, 0, 40000, pitch=-36, yaw=128, label="Sun")
light = sun.get_component_by_class(unreal.DirectionalLightComponent)
light.set_mobility(unreal.ComponentMobility.MOVABLE)
light.set_editor_property("intensity", 7.0)
light.set_editor_property("light_color", unreal.Color(r=255, g=226, b=190, a=255))
light.set_editor_property("atmosphere_sun_light", True)
spawn(unreal.SkyAtmosphere, 0, 0, 0, label="Air")
sky = spawn(unreal.SkyLight, 0, 0, 30000, label="SkyGlow").get_component_by_class(unreal.SkyLightComponent)
sky.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.set_editor_property("real_time_capture", True)
fog = spawn(unreal.ExponentialHeightFog, 0, 0, 0, label="Haze").get_component_by_class(unreal.ExponentialHeightFogComponent)
fog.set_editor_property("fog_density", 0.006)
fog.set_editor_property("fog_height_falloff", 0.08)

sea = spawn(unreal.StaticMeshActor, 0, 0, -10, label="Sea").static_mesh_component
sea.set_static_mesh(load("/Engine/BasicShapes/Plane"))
sea.set_world_scale3d(unreal.Vector(120000, 120000, 1))
sea.set_material(0, load("/Game/Ramshackle/Materials/M_Sea"))
# Only a picture of water: fighters stand on the shelf below it, waist deep.
# This has to be a profile. Switching collision off alone is undone by the mesh's own default when the level loads.
sea.set_collision_profile_name("NoCollision")
sea.set_editor_property("cast_shadow", False)
for flag in ("affect_dynamic_indirect_lighting", "affect_distance_field_lighting"):
    sea.set_editor_property(flag, False)

home = next(p for p in layout["places"] if p["name"] == "Lantern Row")
spawn(unreal.PlayerStart, home["x"] * 100, home["y"] * 100, home["ground"] * 100 + 150, label="Start")
camera = spawn(unreal.CameraActor, 95000, 95000, 62000, pitch=-24, yaw=-135, label="Overlook")

lobby = spawn(unreal.CameraActor, 21000, 33000, 5200, pitch=-3, yaw=-134, label="LobbyCamera")
lobby.set_editor_property("tags", ["LobbyCamera"])

frames = 0


def step(_):
    """The terrain settles over a few frames, so wait before measuring, saving and photographing it."""
    global frames
    frames += 1
    if frames == 150:
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        worst = 0.0
        for p in layout["places"]:
            x, y = p["x"] * 100, p["y"] * 100
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 50000), unreal.Vector(x, y, -50000),
                                                         unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
            found = hit.to_tuple()[4].z / 100 if hit else float("nan")
            worst = max(worst, abs(found - p["ground"])) if hit else 999.0
            unreal.log(f"RAM height {p['name']}: expected {p['ground']} m, found {found:.1f} m")
        unreal.log(f"RAM worst height error {worst:.2f} m")
        levels.save_current_level()
        unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, f"{ROOT}/shots/island.png", camera)
    if frames == 420:
        unreal.log("RAM map done")
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
