import math
from pathlib import Path
import sys
import bpy
from mathutils import Vector

CAD_DIR = Path(__file__).resolve().parent
STL_DIR = CAD_DIR / "stl"
OUT_DIR = CAD_DIR / "renders"


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.cycles.denoiser = "OPENIMAGEDENOISE"
    scene.cycles.max_bounces = 10
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 4
    scene.cycles.transmission_bounces = 8
    scene.cycles.transparent_max_bounces = 8
    scene.cycles.caustics_reflective = False
    scene.cycles.caustics_refractive = False
    if hasattr(scene.render, "compositor_device"):
        scene.render.compositor_device = "CPU"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 0.0
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.cycles.film_transparent_glass = True
    scene.cycles.film_transparent_roughness = 0.3
    return scene


def hex_to_linear(h):
    h = h.lstrip("#")
    def lin(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b = [lin(int(h[i:i+2], 16) / 255.0) for i in (0, 2, 4)]
    return (r, g, b, 1.0)


def make_mat(name, hex_col, metallic=0.0, roughness=0.35, coat=0.0):
    m = bpy.data.materials.new(name)
    tree = m.node_tree
    bsdf = tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = hex_to_linear(hex_col)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Coat Weight"].default_value = coat
    return m


def texture(m, scale):
    tree = m.node_tree
    coord = tree.nodes.new("ShaderNodeTexCoord")
    mapping = tree.nodes.new("ShaderNodeVectorMath")
    mapping.operation = "MULTIPLY"
    mapping.inputs[1].default_value = scale
    tree.links.new(coord.outputs["Object"], mapping.inputs[0])
    noise = tree.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 1.0
    noise.inputs["Detail"].default_value = 2.0
    tree.links.new(mapping.outputs[0], noise.inputs["Vector"])
    return noise


def bump(m, noise, strength, distance):
    tree = m.node_tree
    b = tree.nodes.new("ShaderNodeBump")
    b.inputs["Strength"].default_value = strength
    b.inputs["Distance"].default_value = distance
    tree.links.new(noise.outputs["Fac"], b.inputs["Height"])
    tree.links.new(b.outputs["Normal"], tree.nodes.get("Principled BSDF").inputs["Normal"])


def materials(darker=False):
    shell = make_mat("Frosted Smoky-Teal Polycarbonate", "#2D7772" if darker else "#398E87",
                     roughness=0.24 if darker else 0.20, coat=0.18)
    bsdf = shell.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Transmission Weight"].default_value = 0.82 if darker else 0.88
    bsdf.inputs["IOR"].default_value = 1.58
    bsdf.inputs["Coat Roughness"].default_value = 0.24
    bump(shell, texture(shell, (18, 18, 18)), 0.10, 0.000003)

    inner = make_mat("Inner Frosted Smoky-Teal Polycarbonate", "#326F6D", roughness=0.26, coat=0.12)
    bsdf = inner.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Transmission Weight"].default_value = 0.78
    bsdf.inputs["IOR"].default_value = 1.58
    bump(inner, texture(inner, (18, 18, 18)), 0.10, 0.000003)

    for m_ in (shell, inner):
        tree = m_.node_tree
        surf = tree.nodes.get("Principled BSDF")
        out = tree.nodes.get("Material Output")
        transparent = tree.nodes.new("ShaderNodeBsdfTransparent")
        transparent.inputs["Color"].default_value = hex_to_linear("#8CCAC2")
        mix_ = tree.nodes.new("ShaderNodeMixShader")
        mix_.inputs[0].default_value = 0.18
        tree.links.new(surf.outputs["BSDF"], mix_.inputs[1])
        tree.links.new(transparent.outputs[0], mix_.inputs[2])
        tree.links.new(mix_.outputs[0], out.inputs["Surface"])

    titanium = make_mat("Brushed Titanium", "#B8BEC0", metallic=1.0, roughness=0.28)
    b = titanium.node_tree.nodes.get("Principled BSDF")
    b.inputs["Anisotropic"].default_value = 0.45
    tangent = titanium.node_tree.nodes.new("ShaderNodeTangent")
    tangent.direction_type = "RADIAL"
    tangent.axis = "Z"
    titanium.node_tree.links.new(tangent.outputs["Tangent"], b.inputs["Tangent"])
    bump(titanium, texture(titanium, (0.35, 12.0, 12.0)), 0.15, 0.000008)

    sled = make_mat("Matte Charcoal Battery Sled", "#181E22", metallic=0.15, roughness=0.52)
    door = make_mat("Dark Anodized Sled Cover", "#232A30", metallic=0.55, roughness=0.36)
    # Subtle seafoam line along the upper edge of each swappable sled cover.
    tree = door.node_tree
    b = tree.nodes.get("Principled BSDF")
    coord = tree.nodes.new("ShaderNodeTexCoord")
    sep = tree.nodes.new("ShaderNodeSeparateXYZ")
    # Object coordinates of imported STLs retain the original millimetre units.
    tree.links.new(coord.outputs["Object"], sep.inputs[0])
    upper = tree.nodes.new("ShaderNodeMath"); upper.operation = "LESS_THAN"
    upper.inputs[1].default_value = -0.95
    lower = tree.nodes.new("ShaderNodeMath"); lower.operation = "GREATER_THAN"
    lower.inputs[1].default_value = -1.30
    tree.links.new(sep.outputs["Z"], upper.inputs[0])
    tree.links.new(sep.outputs["Z"], lower.inputs[0])
    both = tree.nodes.new("ShaderNodeMath"); both.operation = "MULTIPLY"
    tree.links.new(upper.outputs[0], both.inputs[0])
    tree.links.new(lower.outputs[0], both.inputs[1])
    mix = tree.nodes.new("ShaderNodeMixRGB")
    mix.inputs[1].default_value = hex_to_linear("#232A30")
    mix.inputs[2].default_value = hex_to_linear("#4FD1C5")
    tree.links.new(both.outputs[0], mix.inputs[0])
    tree.links.new(mix.outputs[0], b.inputs["Base Color"])

    return {
        "outer": shell,
        "inner": inner,
        "titanium": titanium,
        "gold": make_mat("Gold Contact Pins", "#E0B95E", metallic=1.0, roughness=0.22),
        "sled": sled,
        "door": door,
        "pcb": make_mat("Deep Teal PCB", "#123D3B", metallic=0.20, roughness=0.40),
    }


def import_stl(path, name, mat, loc=(0, 0, 0), rot=(0, 0, 0)):
    bpy.ops.wm.stl_import(filepath=str(path))
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (0.001, 0.001, 0.001)
    obj.location = tuple(v * 0.001 for v in loc)
    obj.rotation_euler = tuple(math.radians(a) for a in rot)
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    bpy.ops.object.shade_flat()
    return obj


def add_cylinder(name, radius_mm, height_mm, loc_mm, rot_deg, mat):
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=32, radius=radius_mm * 0.001, depth=height_mm * 0.001,
        location=tuple(v * 0.001 for v in loc_mm),
        rotation=tuple(math.radians(a) for a in rot_deg),
    )
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    return obj


def add_screws(mat, dx_mm=0, offset_mm=(0, 0, 0), side_sign=1):
    for idx, (sy, sz) in enumerate([(3.4, 4.4), (3.0, 22.8)]):
        add_cylinder(
            f"screw_head_{side_sign}_{idx}", 1.2, 0.9,
            (side_sign * (4.2 - 0.65 + dx_mm) + offset_mm[0], sy + offset_mm[1], sz + offset_mm[2]),
            (0, 90, 0), mat)
        if abs(dx_mm) > 0.1:
            add_cylinder(
                f"screw_shank_{side_sign}_{idx}", 0.7, 4.5,
                (side_sign * (4.2 - 3.0 + dx_mm) + offset_mm[0], sy + offset_mm[1], sz + offset_mm[2]),
                (0, 90, 0), mat)


def add_pogo_pins(mat, dz_mm=0, offset_mm=(0, 0, 0)):
    for idx, py in enumerate([-1.8, 0.0, 1.8]):
        add_cylinder(f"pogo_{idx}", 0.48, 2.6,
                     (-0.2 + offset_mm[0], py + offset_mm[1], 1.4 + dz_mm + offset_mm[2]),
                     (0, 0, 0), mat)


def add_pcb(m, loc=(0, 0, 0), rot=(0, 0, 0)):
    import tempfile, subprocess
    with tempfile.TemporaryDirectory(prefix="solisona-pcb-") as tmp:
        out = Path(tmp) / "pcb.stl"
        subprocess.run(["openscad", "--backend=Manifold", "-D", 'part="pcb"',
                        "-D", 'side="R"', "-o", str(out), str(CAD_DIR / "solisona_shell.scad")],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return import_stl(out, "PcbRef", m["pcb"], loc, rot)

def setup_studio(scene, floor_z_mm=-11.0):
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = hex_to_linear("#6D8586")
    bg.inputs["Strength"].default_value = 0.32

    bpy.ops.mesh.primitive_plane_add(size=1.2, location=(0, 0, floor_z_mm * 0.001))
    floor = bpy.context.active_object
    floor.name = "StudioFloor"
    floor.data.materials.append(make_mat("Deep Charcoal Floor", "#0B0F12", roughness=0.95))
    floor.is_shadow_catcher = True

    def add_area(name, loc, target, energy, size, size_y, color=(1, 1, 1)):
        data = bpy.data.lights.new(name, type="AREA")
        data.shape = "RECTANGLE"
        data.energy = energy
        data.size = size
        data.size_y = size_y
        data.color = color
        obj = bpy.data.objects.new(name, data)
        scene.collection.objects.link(obj)
        obj.location = loc
        obj.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        return obj

    target = (0, 0, 0.008)
    add_area("KeyLight", (0.14, -0.12, 0.15), target, 1.65, 0.10, 0.15, (0.96, 1.0, 1.0))
    add_area("FillLight", (0.04, -0.16, 0.05), target, 0.65, 0.12, 0.12, (0.85, 0.96, 1.0))
    add_area("LeftRim", (-0.09, 0.12, 0.12), target, 2.20, 0.035, 0.15, (0.61, 1.0, 0.94))
    add_area("RightRim", (0.07, 0.15, 0.06), target, 1.80, 0.035, 0.14, (0.90, 0.96, 1.0))
    add_area("BackFill", (-0.15, -0.05, 0.08), target, 1.00, 0.10, 0.12, (0.70, 1.0, 0.95))


def setup_camera(scene, loc_mm, target_mm, lens=72, res=(1600, 1100)):
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.resolution_percentage = 100
    data = bpy.data.cameras.new("Cam")
    data.lens = lens
    data.clip_start = 0.001
    data.clip_end = 10.0
    obj = bpy.data.objects.new("Cam", data)
    scene.collection.objects.link(obj)
    obj.location = tuple(v * 0.001 for v in loc_mm)
    direction = Vector(tuple(v * 0.001 for v in target_mm)) - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = obj
    return obj


def save(scene, filename):
    import tempfile
    from PIL import Image
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="solisona-render-") as tmp:
        path = Path(tmp) / "render.png"
        scene.render.filepath = str(path)
        bpy.ops.render.render(write_still=True)
        with Image.open(path) as im:
            rgba = im.convert("RGBA")
            base = Image.new("RGBA", rgba.size, "#0B0F12")
            base.alpha_composite(rgba)
            base.save(OUT_DIR / filename)
    print("Rendered:", OUT_DIR / filename, flush=True)


def render_hero(theme="silver"):
    scene = clear_scene()
    darker = theme == "carbon"
    setup_studio(scene, floor_z_mm=-9.6)
    m = materials(darker)
    for side, off, rot in [("R", (0, -8, 0), (0, 0, 0)), ("L", (-6.0, 14.0, 0.0), (0, 0, 150))]:
        import_stl(STL_DIR / f"solisona_shell_outer_{side}.stl", f"Outer{side}", m["outer"], off, rot)
        import_stl(STL_DIR / f"solisona_shell_inner_{side}.stl", f"Inner{side}", m["inner"], off, rot)
        import_stl(STL_DIR / "solisona_rocker_button.stl", f"Rocker{side}", m["titanium"], off, rot)
        kind, cap = ("sled_zinc_air_13_body", "sled_zinc_air_13_door")
        import_stl(STL_DIR / f"{kind}.stl", f"SledB{side}", m["sled"], off, rot)
        import_stl(STL_DIR / f"{cap}.stl", f"SledD{side}", m["door"], off, rot)
    add_screws(m["titanium"], offset_mm=(0, -8, 0))

    setup_camera(scene, loc_mm=(122, -84, 34), target_mm=(-2, 2, 8.5), lens=75, res=(1600, 1100))
    save(scene, "hero_matte_carbon.png" if darker else "hero_field_series_silver.png")


def render_exploded():
    scene = clear_scene()
    setup_studio(scene, floor_z_mm=-25.0)
    m = materials()
    import_stl(STL_DIR / "solisona_shell_outer_R.stl", "OuterR", m["outer"], (13.0, 0, 0))
    import_stl(STL_DIR / "solisona_shell_inner_R.stl", "InnerR", m["inner"], (-13.0, 0, 0))
    add_pcb(m)
    import_stl(STL_DIR / "solisona_rocker_button.stl", "Rocker", m["titanium"], (0.0, -9.5, 0))
    import_stl(STL_DIR / "sled_zinc_air_13_body.stl", "SledB", m["sled"], (0.0, 0, -11.5))
    import_stl(STL_DIR / "sled_zinc_air_13_door.stl", "SledD", m["door"], (6.0, 0, -11.5))
    add_screws(m["titanium"], dx_mm=20.5)
    add_pogo_pins(m["gold"], dz_mm=-6.0)
    setup_camera(scene, loc_mm=(112, -135, 44), target_mm=(2, -1, 4.0), lens=72, res=(1600, 1100))
    save(scene, "exploded_assembly.png")


def render_sleds_comparison():
    scene = clear_scene()
    setup_studio(scene, floor_z_mm=-20.5)
    m = materials()
    for name, body, cap, off in [
        ("Z13", "sled_zinc_air_13_body", "sled_zinc_air_13_door", (0, -22, -10.8)),
        ("Z675", "sled_zinc_air_675_body", "sled_zinc_air_675_door", (0, 0, -7.0)),
        ("Li", "sled_liion_120mah_body", "sled_liion_120mah_cap", (0, 22, 0.0)),
    ]:
        import_stl(STL_DIR / f"{body}.stl", name + "B", m["sled"], off)
        import_stl(STL_DIR / f"{cap}.stl", name + "D", m["door"], off)
        add_pogo_pins(m["gold"], dz_mm=0.8, offset_mm=off)
    setup_camera(scene, loc_mm=(148, -42, 22), target_mm=(0, 1, -11.0), lens=72, res=(1600, 1000))
    save(scene, "sled_comparison_all3.png")


def render_orthographic():
    import subprocess
    from PIL import Image, ImageDraw, ImageFont
    scene = clear_scene()
    setup_studio(scene, floor_z_mm=-9.6)
    # Remove the ground from the technical inspection views.
    bpy.data.objects["StudioFloor"].hide_render = True
    m = materials()
    import_stl(STL_DIR / "solisona_shell_outer_R.stl", "OuterR", m["outer"])
    import_stl(STL_DIR / "solisona_shell_inner_R.stl", "InnerR", m["inner"])
    import_stl(STL_DIR / "solisona_rocker_button.stl", "Rocker", m["titanium"])
    import_stl(STL_DIR / "sled_zinc_air_13_body.stl", "SledB", m["sled"])
    import_stl(STL_DIR / "sled_zinc_air_13_door.stl", "SledD", m["door"])
    add_screws(m["titanium"])
    add_pogo_pins(m["gold"])
    views = [
        ("OUTER FACE (+X INDUSTRIAL)", (150, 0, 8.8)),
        ("INNER FACE (-X SKIN-FACING)", (-150, 0, 8.8)),
        ("REAR SPINE (ROCKER / MICS)", (0, -150, 8.8)),
        ("FRONT NOSE (RIC EXIT)", (0, 150, 8.8)),
    ]
    try:
        font_path = subprocess.check_output(["fc-match", "-f", "%{file}", "JetBrains Mono"], text=True).strip()
        font = ImageFont.truetype(font_path, 17)
    except (OSError, subprocess.CalledProcessError):
        font = ImageFont.load_default()
    grid = Image.new("RGBA", (1600, 1600), "#0B0F12")
    for i, (label, loc) in enumerate(views):
        cam = setup_camera(scene, loc, (0, 0, 8.8), res=(800, 800))
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = 0.045
        # Additional light on the viewed side keeps all orthographic views readable.
        data = bpy.data.lights.new("OrthoFill", "AREA")
        data.energy = 1.1
        data.size = 0.10
        light = bpy.data.objects.new("OrthoFill", data)
        scene.collection.objects.link(light)
        light.location = tuple(v * 0.001 for v in (loc[0] * 0.8, loc[1] * 0.8, 90))
        light.rotation_euler = (Vector((0, 0, 0.0088)) - light.location).to_track_quat("-Z", "Y").to_euler()
        save(scene, f"_ortho_tmp.png")
        tmp_path = OUT_DIR / "_ortho_tmp.png"
        with Image.open(tmp_path) as im:
            tile = im.copy()
        tmp_path.unlink()
        bpy.data.objects.remove(light, do_unlink=True)
        bpy.data.objects.remove(cam, do_unlink=True)
        draw = ImageDraw.Draw(tile)
        draw.rectangle([0, 0, 800, 48], fill="#11171B")
        draw.text((18, 14), f"SOLISONA REV A.2  |  {label}", fill="#4FD1C5", font=font)
        grid.paste(tile, ((i % 2) * 800, (i // 2) * 800))
    grid.save(OUT_DIR / "orthographic_views.png")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ([] if Path(sys.argv[0]).name.startswith("blender") else sys.argv[1:])
    jobs = {
        "silver": lambda: render_hero("silver"),
        "carbon": lambda: render_hero("carbon"),
        "exploded": render_exploded,
        "sleds": render_sleds_comparison,
        "ortho": render_orthographic,
    }
    for key in args or list(jobs):
        jobs[key]()
