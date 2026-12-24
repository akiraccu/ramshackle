"""Builds Ramshackle's materials. Everything is procedural, so there are no texture files."""
import sys
import unreal

FOLDER = "/Game/Ramshackle/Materials"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
P = unreal.MaterialProperty


def material(name):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        old = unreal.EditorAssetLibrary.load_asset(path)
        lib.delete_all_material_expressions(old)
        return old
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def node(mat, cls, x, y, **props):
    made = lib.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        made.set_editor_property(key, value)
    return made


def code(mat, text, inputs, kind, x=-300, y=0):
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made = node(mat, unreal.MaterialExpressionCustom, x, y, code=text, inputs=pins, output_type=kind)
    for name, source in inputs.items():
        lib.connect_material_expressions(source, "", made, name)
    return made


def finish(mat):
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    stats = lib.get_statistics(mat)
    unreal.log(f"RAM material {mat.get_name()}: {stats.num_pixel_shader_instructions} pixel instructions")


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
HASH = """
struct Ram {
  float h(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
  float n(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h(i), h(i + float2(1,0)), f.x), lerp(h(i + float2(0,1)), h(i + 1), f.x), f.y); }
  float f(float2 p) { return n(p) * 0.55 + n(p * 2.1 + 7) * 0.3 + n(p * 4.3 + 19) * 0.15; }
}; Ram r;
"""


# Ground colour at any point, shared by the terrain and the grass that grows from it.
GROUND = HASH + """
    float2 m = WP.xy / 100.0;
    float broad = r.f(m / 46.0), fine = r.f(m / 3.2), z = WP.z / 100.0;
    float3 grass = lerp(float3(0.27, 0.185, 0.055), float3(0.43, 0.31, 0.105), fine);
    float3 scrub = lerp(float3(0.022, 0.115, 0.095), float3(0.055, 0.21, 0.165), fine);
    float3 c = lerp(grass, scrub, smoothstep(0.52, 0.60, broad));
"""


def M_Island():
    # Ground: ochre grass, teal scrub, pale sand at the shore, black basalt where it is steep.
    ground = material("M_Island")
    where = node(ground, unreal.MaterialExpressionWorldPosition, -800, 0)
    normal = node(ground, unreal.MaterialExpressionVertexNormalWS, -800, 200)
    colour = code(ground, GROUND + """
    float3 sand = lerp(float3(0.68, 0.53, 0.36), float3(0.80, 0.66, 0.47), fine);
    float3 rock = lerp(float3(0.035, 0.03, 0.04), float3(0.12, 0.10, 0.125), fine);
    c *= lerp(0.78, 1.12, r.f(m / 0.45));
    c = lerp(sand, c, smoothstep(2.2, 4.2, z + fine * 1.4));
    c = lerp(c, rock, smoothstep(0.86, 0.74, N.z + (fine - 0.5) * 0.12));
    return c * lerp(0.86, 1.1, r.f(m / 14.0));
    """, {"WP": where, "N": normal}, F3)
    lib.connect_material_property(colour, "", P.MP_BASE_COLOR)
    lib.connect_material_property(node(ground, unreal.MaterialExpressionConstant, -300, 300, r=0.92), "", P.MP_ROUGHNESS)
    lib.connect_material_property(node(ground, unreal.MaterialExpressionConstant, -300, 400, r=0.15), "", P.MP_SPECULAR)

    # Where tufts grow: off the sand and the bare rock, thinning out in patches.
    path = f"{FOLDER}/GT_Tuft"
    grown = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset("GT_Tuft", FOLDER, unreal.LandscapeGrassType, None)
    unreal.EditorAssetLibrary.save_loaded_asset(grown)
    entry = unreal.GrassInput()
    entry.set_editor_property("name", "Tuft")
    entry.set_editor_property("grass_type", grown)
    tufts = node(ground, unreal.MaterialExpressionLandscapeGrassOutput, 0, 500, grass_types=[entry])
    spread = code(ground, HASH + """
    float2 m = WP.xy / 100.0;
    return smoothstep(3.6, 5.0, WP.z / 100.0) * smoothstep(0.82, 0.90, N.z) * smoothstep(0.34, 0.56, r.f(m / 9.0));
    """, {"WP": where, "N": normal}, F1, -300, 500)
    if not lib.connect_material_expressions(spread, "", tufts, "Tuft"):
        unreal.log_error("RAM the grass output is not connected")
    finish(ground)


def M_Cloth():
    cloth = material("M_Cloth")
    lib.set_material_usage(cloth, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    # The resting position only exists per vertex, so carry it across to the pixels.
    at = node(cloth, unreal.MaterialExpressionVertexInterpolator, -650, 0)
    lib.connect_material_expressions(node(cloth, unreal.MaterialExpressionPreSkinnedPosition, -800, 0), "", at, "")
    coat = node(cloth, unreal.MaterialExpressionVectorParameter, -800, 200, parameter_name="Color", default_value=unreal.LinearColor(0.10, 0.12, 0.16, 1))
    colour = code(cloth, HASH + """
    float side = abs(P.x), z = P.z;
    float weave = lerp(0.82, 1.14, r.n(float2(P.x + P.y, z) * 5.0));
    float folds = lerp(0.72, 1.12, r.f(float2(P.x * 0.12 + P.y * 0.1, z * 0.34)));
    float3 jacket = C.rgb * folds;
    // Sleeve cuffs and quilting along the arms, where the rig stretches out to the sides.
    float arm = smoothstep(18, 22, side) * step(96, z);
    jacket *= 1 - arm * 0.45 * smoothstep(0.78, 1.0, abs(sin(side * 0.62)));
    float3 trousers = lerp(float3(0.075, 0.066, 0.055), C.rgb * 0.35 + 0.03, 0.35) * folds;
    trousers *= 1 - 0.5 * smoothstep(0.7, 0.2, abs(side - 16.5)) * step(z, 92);
    float3 c = lerp(trousers, jacket, smoothstep(97, 98, z));
    c = lerp(c, float3(0.085, 0.04, 0.022) * lerp(0.8, 1.2, folds), smoothstep(47, 48, side));
    c = lerp(c, float3(0.045, 0.026, 0.018), smoothstep(23, 22, z));
    c = lerp(c, float3(0.012, 0.010, 0.010), smoothstep(6, 5, z));
    c = lerp(c, float3(0.055, 0.05, 0.05) * lerp(0.6, 1.3, 0.5 + 0.5 * sin(z * 2.2)), smoothstep(148, 149, z) * step(side, 13));
    return c * weave;
    """, {"P": at, "C": coat}, F3)
    lib.connect_material_property(colour, "", P.MP_BASE_COLOR)
    lib.connect_material_property(node(cloth, unreal.MaterialExpressionConstant, -300, 300, r=0.93), "", P.MP_ROUGHNESS)
    lib.connect_material_property(node(cloth, unreal.MaterialExpressionConstant, -300, 400, r=0.12), "", P.MP_SPECULAR)
    finish(cloth)


def M_Grass():
    # Tufts take the colour of the ground they stand on, brighten towards the tip and lean with the wind.
    grass = material("M_Grass")
    lib.set_material_usage(grass, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    lib.set_material_usage(grass, unreal.MaterialUsage.MATUSAGE_NANITE)
    grass.set_editor_property("two_sided", True)
    grass.set_editor_property("tangent_space_normal", False)
    where = node(grass, unreal.MaterialExpressionWorldPosition, -800, 0)
    uv = node(grass, unreal.MaterialExpressionTextureCoordinate, -800, 200)
    time = node(grass, unreal.MaterialExpressionTime, -800, 300)
    tip = "float tip = saturate((1 - UV.y) * 2 / 0.42);"
    colour = code(grass, GROUND + tip + " return c * lerp(0.75, 1.55, tip);", {"WP": where, "UV": uv}, F3)
    lib.connect_material_property(colour, "", P.MP_BASE_COLOR)
    lib.connect_material_property(node(grass, unreal.MaterialExpressionConstant3Vector, -300, 200, constant=unreal.LinearColor(0, 0, 1, 0)), "", P.MP_NORMAL)
    lib.connect_material_property(node(grass, unreal.MaterialExpressionConstant, -300, 300, r=0.9), "", P.MP_ROUGHNESS)
    lib.connect_material_property(node(grass, unreal.MaterialExpressionConstant, -300, 350, r=0.1), "", P.MP_SPECULAR)
    sway = code(grass, tip + """
    float gust = sin(T * 1.7 + WP.x / 310.0 + WP.y / 470.0) + 0.5 * sin(T * 3.9 + WP.x / 90.0);
    return float3(1, 0.6, 0) * gust * 5.0 * tip * tip;
    """, {"WP": where, "UV": uv, "T": time}, F3, -300, 450)
    lib.connect_material_property(sway, "", P.MP_WORLD_POSITION_OFFSET)
    finish(grass)


def M_Spark():
    # Tracers, flashes and debris: a flat colour and brightness carried by each instance.
    spark = material("M_Spark")
    lib.set_material_usage(spark, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    spark.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    tint = node(spark, unreal.MaterialExpressionPerInstanceCustomData3Vector, -600, 0, data_index=0)
    glow = node(spark, unreal.MaterialExpressionPerInstanceCustomData, -600, 200, data_index=3)
    lib.connect_material_property(code(spark, "return C * G;", {"C": tint, "G": glow}, F3), "", P.MP_EMISSIVE_COLOR)
    finish(spark)


def M_Surface():
    # Built pieces and props. Kind: 0 planks, 1 blocks, 2 riveted panels, 3 plain.
    surface = material("M_Surface")
    lib.set_material_usage(surface, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    lib.set_material_usage(surface, unreal.MaterialUsage.MATUSAGE_NANITE)
    lib.set_material_usage(surface, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    uv = node(surface, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    tint = node(surface, unreal.MaterialExpressionVectorParameter, -900, 200, parameter_name="Color", default_value=unreal.LinearColor(0.42, 0.17, 0.07, 1))
    kind = node(surface, unreal.MaterialExpressionScalarParameter, -900, 400, parameter_name="Kind", default_value=0.0)
    glow = node(surface, unreal.MaterialExpressionScalarParameter, -900, 500, parameter_name="Glow", default_value=0.0)
    pattern = code(surface, HASH + """
    float2 p = UV; float shade = 1;
    if (K < 0.5) {
      float row = floor(p.y * 7.5); float along = p.x * 1.6 + r.h(float2(row, 3)) * 5;
      float seam = min(frac(p.y * 7.5), 1 - frac(p.y * 7.5)), butt = min(frac(along), 1 - frac(along));
      shade = lerp(0.62, 1.3, r.h(float2(row, floor(along)))) * lerp(0.85, 1.1, r.n(float2(p.x * 5, p.y * 90)));
      shade *= smoothstep(0.0, 0.09, seam) * smoothstep(0.0, 0.012, butt) * 0.75 + 0.25;
    } else if (K < 1.5) {
      float row = floor(p.y * 4); float2 b = float2(p.x * 2.2 + 0.5 * fmod(abs(row), 2), p.y * 4);
      float2 e = min(frac(b), 1 - frac(b));
      shade = lerp(0.75, 1.35, r.h(floor(b))) * lerp(0.85, 1.15, r.f(p * 14)) * (smoothstep(0.02, 0.09, min(e.x * 1.8, e.y)) * 0.65 + 0.35);
    } else if (K < 2.5) {
      float2 b = p * 1.5; float2 e = min(frac(b), 1 - frac(b));
      float rivet = smoothstep(0.035, 0.02, length(frac(b * 4) - 0.5) / 4) * step(min(e.x, e.y), 0.16);
      shade = lerp(0.85, 1.2, r.h(floor(b))) * (smoothstep(0.0, 0.03, min(e.x, e.y)) * 0.7 + 0.3) + rivet * 0.5;
    }
    return shade;
    """, {"UV": uv, "K": kind}, F1)
    painted = node(surface, unreal.MaterialExpressionMultiply, -200, 100)
    lib.connect_material_expressions(tint, "", painted, "A")
    lib.connect_material_expressions(pattern, "", painted, "B")
    lib.connect_material_property(painted, "", P.MP_BASE_COLOR)
    lib.connect_material_property(code(surface, "return K > 1.5 && K < 2.5 ? 0.38 : 0.85;", {"K": kind}, F1, -300, 300), "", P.MP_ROUGHNESS)
    lib.connect_material_property(code(surface, "return K > 1.5 && K < 2.5 ? 0.75 : 0.0;", {"K": kind}, F1, -300, 400), "", P.MP_METALLIC)
    shine = node(surface, unreal.MaterialExpressionMultiply, -200, 500)
    lib.connect_material_expressions(tint, "", shine, "A")
    lib.connect_material_expressions(glow, "", shine, "B")
    lib.connect_material_property(shine, "", P.MP_EMISSIVE_COLOR)
    finish(surface)


def M_Ghost():
    # Placement ghost: a warm see-through blueprint with bright edges of tile.
    ghost = material("M_Ghost")
    ghost.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    ghost.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    ghost.set_editor_property("two_sided", True)
    uv = node(ghost, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    tint = node(ghost, unreal.MaterialExpressionVectorParameter, -900, 200, parameter_name="Color", default_value=unreal.LinearColor(1, 0.62, 0.18, 1))
    grid = code(ghost, "float2 e = abs(frac(UV * 3) - 0.5); return 0.22 + 0.5 * smoothstep(0.44, 0.5, max(e.x, e.y));", {"UV": uv}, F1)
    lib.connect_material_property(tint, "", P.MP_EMISSIVE_COLOR)
    lib.connect_material_property(grid, "", P.MP_OPACITY)
    finish(ghost)


def M_Sea():
    # Sea. It works out its own light: real-time reflections left a grainy patch that followed the camera.
    sea = material("M_Sea")
    sea.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    where = node(sea, unreal.MaterialExpressionWorldPosition, -800, 0)
    time = node(sea, unreal.MaterialExpressionTime, -800, 200)
    colour = code(sea, HASH + """
    float2 m = WP.xy / 100.0;
    float a = r.f(m / 9 + T * 0.05), b = r.f(m / 23 - T * 0.03), near = saturate(1 - D / 45000.0);
    float2 e = float2(0.35, 0), w = m / 2.6 + T * float2(0.35, 0.22);
    float h = r.n(w) + 0.5 * r.n(w * 2.3 - T * 0.4);
    float2 slope = float2(r.n(w + e.xy) + 0.5 * r.n((w + e.xy) * 2.3 - T * 0.4), r.n(w + e.yx) + 0.5 * r.n((w + e.yx) * 2.3 - T * 0.4)) - h;
    float3 up = normalize(float3(-slope * lerp(0.05, 0.42, near), 1));
    float3 sun = float3(0.498, -0.638, 0.588);
    float sky = pow(1 - saturate(dot(V, up)), 5);
    float glint = pow(saturate(dot(reflect(-V, up), sun)), 220) * (0.4 + near);
    float crest = smoothstep(0.72, 0.80, a * 0.6 + b * 0.5) * near;
    float3 water = lerp(float3(0.006, 0.075, 0.125), float3(0.014, 0.165, 0.205), b) * lerp(0.86, 1.16, saturate(h));
    water = lerp(water, float3(0.40, 0.56, 0.54), crest * 0.3);
    return lerp(water, float3(0.27, 0.35, 0.39), sky * 0.75) + glint * float3(1.6, 1.25, 0.85);
    """, {"WP": where, "T": time, "D": node(sea, unreal.MaterialExpressionPixelDepth, -800, 400), "V": node(sea, unreal.MaterialExpressionCameraVectorWS, -800, 500)}, F3)
    lib.connect_material_property(colour, "", P.MP_EMISSIVE_COLOR)
    finish(sea)


def M_Ashfall():
    # The Ashfall: a drifting curtain, darker at the foot and lit by embers.
    ash = material("M_Ashfall")
    ash.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    ash.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    ash.set_editor_property("two_sided", True)
    where = node(ash, unreal.MaterialExpressionWorldPosition, -800, 0)
    time = node(ash, unreal.MaterialExpressionTime, -800, 200)
    colour = code(ash, HASH + """
    float2 m = float2((WP.x + WP.y) / 1800.0, WP.z / 2600.0 - T * 0.05);
    float a = r.f(m), ember = smoothstep(0.80, 0.9, r.n(m * 26 + T * 0.3));
    return lerp(float3(0.05, 0.035, 0.045), float3(0.34, 0.20, 0.16), a) + ember * float3(3.2, 0.8, 0.12);
    """, {"WP": where, "T": time}, F3)
    lib.connect_material_property(colour, "", P.MP_EMISSIVE_COLOR)
    veil = code(ash, HASH + "return lerp(0.42, 0.72, r.f(float2((WP.x - WP.y) / 2600.0 + T * 0.02, WP.z / 3400.0)));", {"WP": where, "T": time}, F1)
    lib.connect_material_property(veil, "", P.MP_OPACITY)
    finish(ash)


# Name materials to rebuild just those; with no names, build them all.
for build in (M_Island, M_Surface, M_Ghost, M_Sea, M_Ashfall, M_Cloth, M_Grass, M_Spark):
    if not sys.argv[1:] or build.__name__ in sys.argv[1:]:
        build()
unreal.log("RAM materials done")
