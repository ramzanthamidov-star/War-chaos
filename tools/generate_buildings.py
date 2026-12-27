#!/usr/bin/env python3
"""Generate War Chaos' original CC0 low-poly building GLBs.

The meshes are procedural original geometry created for this project: no scanned
or third-party model data is involved. Run with:
    pipeenv/bin/python tools/generate_buildings.py
"""
import os
import numpy as np
import trimesh
from trimesh.transformations import rotation_matrix

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = "assets/models/buildings"
os.makedirs(OUT, exist_ok=True)


def coloured(mesh, colour):
    mesh.visual = trimesh.visual.ColorVisuals(
        mesh,
        face_colors=np.tile(np.array(colour, dtype=np.uint8), (len(mesh.faces), 1)),
    )
    return mesh


def box(size, pos, colour, rot_z=0.0):
    mesh = trimesh.creation.box(extents=size)
    if rot_z:
        mesh.apply_transform(rotation_matrix(rot_z, [0.0, 0.0, 1.0]))
    mesh.apply_translation(pos)
    return coloured(mesh, colour)


def cyl(radius, height, pos, colour, sections=8):
    mesh = trimesh.creation.cylinder(radius=radius, height=height, sections=sections)
    # trimesh cylinders are z-axis aligned; glTF and raylib use y as up.
    mesh.apply_transform(rotation_matrix(-np.pi/2.0, [1.0, 0.0, 0.0]))
    mesh.apply_translation(pos)
    return coloured(mesh, colour)


def prism(cross_section, depth, z_center, colour):
    """Extrude an x/y polygon along z and cap both ends."""
    n = len(cross_section)
    verts = []
    for z in (-depth/2.0 + z_center, depth/2.0 + z_center):
        verts.extend([[x, y, z] for x, y in cross_section])
    faces = []
    for i in range(n):
        j = (i + 1) % n
        faces.append([i, j, n + j])
        faces.append([i, n + j, n + i])
    # Triangle-fan caps; trimesh requires triangular faces.
    for i in range(1, n - 1):
        faces.append([0, i + 1, i])
        faces.append([n, n + i, n + i + 1])
    return coloured(trimesh.Trimesh(np.array(verts), faces, process=False), colour)


def normalise(mesh):
    """Centre x/z, put the base at y=0 and scale each axis into a unit cube."""
    v = mesh.vertices
    v[:, 0] -= (v[:, 0].min() + v[:, 0].max())/2.0
    v[:, 2] -= (v[:, 2].min() + v[:, 2].max())/2.0
    v[:, 1] -= v[:, 1].min()
    spans = np.maximum(v.max(axis=0) - v.min(axis=0), 1e-6)
    v[:, 0] /= spans[0]
    v[:, 1] /= spans[1]
    v[:, 2] /= spans[2]
    return mesh


def combine(parts):
    return trimesh.util.concatenate(parts)


def make_hangar():
    steel = (82, 102, 88, 255)
    roof_c = (52, 70, 68, 255)
    dark = (20, 28, 30, 255)
    concrete = (106, 108, 96, 255)
    parts = [
        box((1.0, 0.44, 0.06), (0.0, 0.22, -0.58), steel),      # back wall
        box((0.06, 0.44, 1.2), (-0.48, 0.22, 0.0), steel),
        box((0.06, 0.44, 1.2), (0.48, 0.22, 0.0), steel),
        box((1.06, 0.05, 1.28), (0.0, 0.025, 0.0), concrete),
        box((0.68, 0.34, 0.035), (0.0, 0.17, 0.61), dark),      # open door shadow
        box((0.05, 0.36, 0.045), (-0.36, 0.18, 0.62), steel),
        box((0.05, 0.36, 0.045), (0.36, 0.18, 0.62), steel),
    ]
    # Shallow segmented barrel roof, extruded along the hangar length.
    arc = []
    for i in range(9):
        a = np.pi*i/8.0
        arc.append((0.53*np.cos(a), 0.43 + 0.27*np.sin(a)))
    parts.append(prism(arc, 1.22, 0.0, roof_c))
    return normalise(combine(parts))


def make_radar_tower():
    steel = (72, 82, 78, 255)
    dark = (32, 42, 45, 255)
    panel = (92, 118, 112, 255)
    concrete = (100, 102, 94, 255)
    parts = [
        box((0.52, 0.08, 0.52), (0.0, 0.04, 0.0), concrete),
        cyl(0.055, 0.76, (0.0, 0.46, 0.0), steel, 8),
        box((0.32, 0.035, 0.035), (0.0, 0.28, 0.0), steel, 0.65),
        box((0.32, 0.035, 0.035), (0.0, 0.52, 0.0), steel, -0.65),
        box((0.28, 0.12, 0.22), (0.0, 0.78, 0.0), dark),
        box((0.86, 0.24, 0.045), (0.0, 0.91, 0.0), panel),
        box((0.74, 0.035, 0.06), (0.0, 0.91, 0.04), dark),
        cyl(0.025, 0.18, (0.0, 1.06, 0.0), dark, 6),
    ]
    return normalise(combine(parts))


def make_bunker():
    concrete = (103, 105, 94, 255)
    dark = (20, 25, 25, 255)
    earth = (75, 72, 54, 255)
    cross = [
        (-0.52, 0.0), (0.52, 0.0), (0.43, 0.52), (-0.43, 0.52),
    ]
    parts = [
        prism(cross, 0.84, 0.0, concrete),
        box((0.9, 0.08, 0.92), (0.0, 0.54, 0.0), earth),
        box((0.62, 0.09, 0.025), (0.0, 0.31, 0.43), dark),
        box((0.16, 0.22, 0.04), (-0.34, 0.14, 0.43), dark),
    ]
    return normalise(combine(parts))


def make_city_block():
    brick = (112, 88, 70, 255)
    brick2 = (96, 78, 66, 255)
    window = (28, 45, 54, 255)
    roof = (58, 54, 50, 255)
    parts = [
        box((0.82, 0.9, 0.82), (0.0, 0.45, 0.0), brick),
        box((0.88, 0.06, 0.88), (0.0, 0.93, 0.0), roof),
        box((0.24, 0.12, 0.24), (-0.18, 1.0, -0.15), brick2),
    ]
    for side_z in (-0.421, 0.421):
        for row in range(3):
            for col in range(3):
                x = -0.24 + col*0.24
                y = 0.22 + row*0.23
                parts.append(box((0.10, 0.12, 0.018), (x, y, side_z), window))
    for side_x in (-0.421, 0.421):
        for row in range(3):
            y = 0.22 + row*0.23
            parts.append(box((0.018, 0.12, 0.10), (side_x, y, -0.18), window))
            parts.append(box((0.018, 0.12, 0.10), (side_x, y, 0.18), window))
    return normalise(combine(parts))


def make_factory():
    wall = (92, 88, 78, 255)
    roof_c = (56, 62, 60, 255)
    window = (30, 48, 54, 255)
    chimney_c = (92, 62, 48, 255)
    dark = (26, 30, 30, 255)
    parts = [
        box((1.0, 0.52, 0.78), (0.0, 0.26, 0.0), wall),
        box((0.98, 0.28, 0.025), (0.0, 0.30, 0.40), window),
        box((0.32, 0.34, 0.035), (-0.26, 0.17, 0.41), dark),
    ]
    # Three simple saw-tooth roof ridges.
    for i in range(3):
        x = -0.33 + i*0.33
        cross = [(-0.17, 0.52), (0.17, 0.52), (0.17, 0.72), (-0.17, 0.60)]
        tooth = prism(cross, 0.80, 0.0, roof_c)
        tooth.apply_translation((x, 0.0, 0.0))
        parts.append(tooth)
    parts.extend([
        cyl(0.07, 0.72, (0.38, 0.66, -0.22), chimney_c, 8),
        cyl(0.085, 0.08, (0.38, 1.03, -0.22), dark, 8),
    ])
    return normalise(combine(parts))


def export_glb_u16(mesh, path):
    """Export with normals and 16-bit indices.

    trimesh always writes uint32 indices. These meshes have only a few hundred
    vertices, and raylib warns when it has to convert uint32 indices at load
    time, so rewrite the small index bufferViews to uint16 in the finished GLB.
    """
    from trimesh.exchange import gltf
    data = gltf.export_glb(mesh, include_normals=True)

    import struct, json
    magic, version, _total = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67 or version != 2:
        raise ValueError("not a GLB2 file")
    json_len, json_type = struct.unpack_from("<II", data, 12)
    if json_type != 0x4E4F534A:
        raise ValueError("first GLB chunk is not JSON")
    tree = json.loads(data[20:20 + json_len])
    bin_start = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", data, bin_start)
    if bin_type != 0x004E4942:
        raise ValueError("second GLB chunk is not BIN")
    old_bin = data[bin_start + 8:bin_start + 8 + bin_len]

    index_accessors = {
        primitive["indices"]
        for mesh_node in tree.get("meshes", [])
        for primitive in mesh_node.get("primitives", [])
        if "indices" in primitive
    }
    index_views = {tree["accessors"][i]["bufferView"] for i in index_accessors}

    new_bin = bytearray()
    ordered = sorted(range(len(tree["bufferViews"])), key=lambda i: tree["bufferViews"][i].get("byteOffset", 0))
    for view_index in ordered:
        view = tree["bufferViews"][view_index]
        old_offset = view.get("byteOffset", 0)
        old_length = view["byteLength"]
        payload = old_bin[old_offset:old_offset + old_length]
        if view_index in index_views:
            matching = [tree["accessors"][i] for i in index_accessors if tree["accessors"][i]["bufferView"] == view_index]
            if len(matching) != 1 or matching[0].get("byteOffset", 0) != 0 or matching[0]["componentType"] != 5125:
                raise ValueError("unexpected shared or non-u32 index bufferView")
            accessor = matching[0]
            count = accessor["count"]
            values = struct.unpack("<" + "I"*count, payload[:count*4])
            if max(values) > 65535:
                raise ValueError("mesh does not fit u16 indices")
            payload = struct.pack("<" + "H"*count, *values)
            accessor["componentType"] = 5123
        while len(new_bin) % 4:
            new_bin.append(0)
        view["byteOffset"] = len(new_bin)
        while len(payload) % 4:
            payload += b"\0"
        view["byteLength"] = len(payload)
        new_bin.extend(payload)

    tree["buffers"][0]["byteLength"] = len(new_bin)
    json_payload = json.dumps(tree, separators=(",", ":")).encode("utf-8")
    while len(json_payload) % 4:
        json_payload += b" "
    bin_payload = bytes(new_bin)
    while len(bin_payload) % 4:
        bin_payload += b"\0"
    total = 12 + 8 + len(json_payload) + 8 + len(bin_payload)
    output = struct.pack("<III", 0x46546C67, 2, total)
    output += struct.pack("<II", len(json_payload), 0x4E4F534A) + json_payload
    output += struct.pack("<II", len(bin_payload), 0x004E4942) + bin_payload
    with open(path, "wb") as handle:
        handle.write(output)


MODELS = {
    "hangar.glb": make_hangar,
    "radar_tower.glb": make_radar_tower,
    "bunker.glb": make_bunker,
    "city_block.glb": make_city_block,
    "factory.glb": make_factory,
}

for filename, maker in MODELS.items():
    mesh = maker()
    path = os.path.join(OUT, filename)
    export_glb_u16(mesh, path)
    print(f"{filename}: {len(mesh.vertices)} vertices, {len(mesh.faces)} faces")
print("building generation complete")
