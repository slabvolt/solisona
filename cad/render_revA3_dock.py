"""Studio renders for the Rev A.3 sealed shell and the dry-and-charge dock.

Run from the repository root:
    cad run cad/render_revA3_dock.py

Uses the same Cycles setup, materials and #0B0F12 backdrop as render_studio.py.
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

CAD_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(CAD_DIR))
import render_studio as rs  # noqa: E402

STL = CAD_DIR / "stl"
WORK = Path("/workspace/cad-dock-work")


def matte(name, hex_col, rough=0.62):
    return rs.make_mat(name, hex_col, roughness=rough)


def silicone():
    return rs.make_mat("Silicone Gasket Cord", "#64E3D6", roughness=0.45)


def beads():
    m = rs.make_mat("Indicating Silica Gel", "#E08A2E", roughness=0.35)
    return m


def add_beads(mat, centre, count_seed=3):
    import random
    rnd = random.Random(count_seed)
    cx, cy, cz = centre
    pts = []
    for ix in range(-3, 4):
        for iy in range(-5, 6):
            x = cx + ix * 3.1 + rnd.uniform(-0.3, 0.3)
            y = cy + iy * 3.1 + rnd.uniform(-0.3, 0.3)
            if abs(x - cx) > 9.6 or abs(y - cy) > 15.6:
                continue
            pts.append((x, y, cz + rnd.uniform(-0.2, 0.3)))
    for i, p in enumerate(pts):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=0.00145,
                                             location=tuple(v * 0.001 for v in p))
        o = bpy.context.active_object
        o.name = f"bead_{i}"
        o.data.materials.append(mat)
        bpy.ops.object.shade_smooth()


def _rot_matrix(rot_deg):
    from mathutils import Euler
    return Euler(tuple(math.radians(a) for a in rot_deg), "XYZ").to_matrix().to_4x4()


def place_aid(side, yc, mats, floor_z=8.05, wall_x=6.99):
    """Lay an aid on its side: outer face up, sled bottom toward +X contact wall."""
    rot = (0, -90, 0) if side == "R" else (180, 90, 0)
    names = [
        (f"solisona_shell_sealed_revA3_outer_{side}.stl", mats["outer"], False),
        (f"solisona_shell_sealed_revA3_inner_{side}.stl", mats["inner"], False),
        ("sled_liion_120mah_body.stl", mats["sled"], side == "L"),
        ("sled_liion_120mah_cap.stl", mats["door"], side == "L"),
    ]
    import numpy as np
    import trimesh
    M = np.array(_rot_matrix(rot))
    pts = []
    for n, _, mirror in names:
        m = trimesh.load(STL / n)
        v = m.vertices.copy()
        if mirror:
            v[:, 0] *= -1
        v = trimesh.transform_points(v, M)
        pts.append(v)
    allp = np.vstack(pts)
    loc = np.array([
        wall_x - allp[:, 0].max(),
        yc - (allp[:, 1].min() + allp[:, 1].max()) / 2,
        floor_z - allp[:, 2].min(),
    ])
    for n, mat, mirror in names:
        o = rs.import_stl(STL / n, f"{side}_{n}", mat, tuple(loc), rot)
        if mirror:
            o.scale = (-0.001, 0.001, 0.001)


def render_sealed_shell():
    scene = rs.clear_scene()
    rs.setup_studio(scene, floor_z_mm=0.0)
    m = rs.materials()

    # 1. Assembled right aid standing upright, rear spine toward camera-left,
    #    showing the continuous zero-rocker spine and the concentric mark.
    off = (-24.0, -10.0, 20.4)
    rot = (0, 0, 235)
    rs.import_stl(STL / "solisona_shell_sealed_revA3_outer_R.stl", "AsmOuter", m["outer"], off, rot)
    rs.import_stl(STL / "solisona_shell_sealed_revA3_inner_R.stl", "AsmInner", m["inner"], off, rot)
    rs.import_stl(STL / "sled_liion_120mah_body.stl", "AsmSled", m["sled"], off, rot)
    rs.import_stl(STL / "sled_liion_120mah_cap.stl", "AsmCap", m["door"], off, rot)

    # 2. Outer half lying with its parting seam (X = 0) facing up: gasket channel.
    #    R outer occupies X >= 0, so rotate +90 about Y brings +X down.
    rs.import_stl(STL / "solisona_shell_sealed_revA3_outer_R.stl", "SeamOuter", m["outer"],
                  (0.0, -2.0, 4.2), (0, 90, 70))

    # 3. Inner half lying with its tongue facing up.
    #    R inner tongue protrudes toward +X, so rotate -90 about Y brings +X up.
    rs.import_stl(STL / "solisona_shell_sealed_revA3_inner_R.stl", "SeamInner", m["inner"],
                  (17.0, 8.0, 4.2), (0, -90, 70))

    rs.setup_camera(scene, loc_mm=(30, -105, 95), target_mm=(-3, 0, 16), lens=58, res=(1600, 1100))
    rs.save(scene, "sealed_shell_revA3.png")


def render_dock():
    scene = rs.clear_scene()
    rs.setup_studio(scene, floor_z_mm=0.0)
    m = rs.materials()
    dock_mat = matte("Matte Charcoal Dock", "#151B1F", 0.55)
    lid_mat = matte("Matte Charcoal Lid", "#1B2328", 0.5)
    cart_mat = rs.make_mat("Smoky Teal Cartridge", "#2F6F6B", roughness=0.38)
    gold = m["gold"]

    rs.import_stl(STL / "dry_dock_base.stl", "DockBase", dock_mat)
    place_aid("L", -8.9, m)
    place_aid("R", 8.9, m)

    # charge pads on contact walls
    for yc in (-8.9, 8.9):
        for sy in (-1, 1):
            rs.add_cylinder(f"pad_{yc}_{sy}", 1.2, 0.6,
                            (7.09 + 0.3, yc + sy * 2.27, 8.0 + 4.15), (0, 90, 0), gold)

    # cartridge seated in its bay, filled with beads
    rs.import_stl(STL / "dry_dock_silica_cartridge.stl", "Cartridge", cart_mat, (27.6, 0, 13.0))
    add_beads(beads(), (27.6, 0, 13.0 + 11.6))

    # lid standing behind, underside facing camera-ish
    rs.import_stl(STL / "dry_dock_lid.stl", "DockLid", lid_mat, (-12, 52, 9.2), (72, 0, 0))

    rs.setup_camera(scene, loc_mm=(100, -165, 135), target_mm=(0, 10, 17), lens=55, res=(1600, 1100))
    rs.save(scene, "dry_charge_dock.png")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    jobs = {"shell": render_sealed_shell, "dock": render_dock}
    for k in args or list(jobs):
        jobs[k]()
