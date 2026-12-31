#!/usr/bin/env python3
"""Offline tank model pipeline: turn GLB scans into hull/turret OBJ pairs that
the game renders with independent turret rotation.

Strategy: geometric, uniform across scans. Floor planes and scan artifacts are
dropped. Meshes are split by world-space centroid height — tracks/wheels/hull
live low, turret and gun live high — because scan node naming is unreliable.
Everything is decimated under raylib's u16 index ceiling."""
import json, struct, os, sys
import numpy as np
import trimesh
import fast_simplification

def parse_glb_json(path):
    with open(path, 'rb') as f:
        f.read(12)
        chunk_len, _ = struct.unpack('<II', f.read(8))
        return json.loads(f.read(chunk_len))

def node_world_transforms(gltf):
    nodes = gltf.get('nodes', [])
    def local_matrix(node):
        if 'matrix' in node:
            return np.array(node['matrix'], dtype=np.float64).reshape(4, 4).T
        m = np.eye(4)
        if 'translation' in node:
            m[:3, 3] = node['translation']
        if 'rotation' in node:
            x, y, z, w = node['rotation']
            rot = np.array([
                [1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
            m[:3, :3] = rot @ m[:3, :3]
        if 'scale' in node:
            m[:3, :3] = m[:3, :3] @ np.diag(node['scale'])
        return m
    world = {}
    def walk(idx, parent):
        m = parent @ local_matrix(nodes[idx])
        world[idx] = m
        for child in nodes[idx].get('children', []):
            walk(child, m)
    scene = gltf.get('scenes', [{}])[gltf.get('scene', 0)]
    for root in scene.get('nodes', []):
        walk(root, np.eye(4))
    return world

def process(src_path, out_base, target_tris=44000, turret_fraction=0.58):
    gltf = parse_glb_json(src_path)
    world = node_world_transforms(gltf)
    scene = trimesh.load(src_path, process=False)
    nodes = gltf.get('nodes', [])

    # Collect world-space meshes per geometry use.
    parts = []
    mesh_users = {}
    for idx, node in enumerate(nodes):
        if 'mesh' not in node: continue
        mesh_idx = node['mesh']
        mesh_name = gltf['meshes'][mesh_idx].get('name', f'mesh{mesh_idx}')
        mesh_users.setdefault(mesh_name, []).append(idx)

    for geom_name, mesh in scene.geometry.items():
        users = mesh_users.get(geom_name, [])
        for idx in users:
            node_name = nodes[idx].get('name', '').lower()
            if any(k in node_name for k in ('plane', 'floor', 'ground', 'mine', 'crew')):
                continue
            m = mesh.copy()
            m.apply_transform(world[idx])
            parts.append((node_name, m))
        if not users:
            parts.append(('unmatched', mesh.copy()))

    if not parts:
        print(f"  {out_base}: nothing usable")
        return None

    # Preferred path: the model's own node structure. Many game-ready models
    # carry named hull/turret/tracks groups — walking the scene graph gives a
    # perfect split instead of guessing by height.
    def node_classify():
        edges = scene.graph.to_edgelist()
        parent = {}
        local = {}
        for edge in edges:
            p, c, attrs = edge[0], edge[1], edge[2]
            parent[c] = p
            local[c] = np.array(attrs.get('matrix', np.eye(4)))

        def classify_node(node):
            n = node.lower()
            cur = node
            chain = [cur]
            while cur in parent:
                cur = parent[cur]
                chain.append(cur)
            text = ' '.join(chain).lower()
            if any(k in text for k in ('turret', 'canon', 'cannon', 'main_gun', 'gun')):
                return 'turret'
            if any(k in text for k in ('hull', 'body', 'track', 'wheel', 'chassis')):
                return 'hull'
            return None

        def world_matrix(node):
            m = np.eye(4)
            cur = node
            chain = []
            while cur in parent:
                chain.append(cur)
                cur = parent[cur]
            for nd in reversed(chain):
                m = m @ local.get(nd, np.eye(4))
            return m

        hull_parts = []
        turret_parts = []
        pivot_world = None
        for geom_node in scene.graph.nodes_geometry:
            cls = classify_node(geom_node)
            if cls is None:
                cls = 'hull'
            try:
                _, geom_name = scene.graph.get(geom_node)
            except Exception:
                continue
            mesh = scene.geometry.get(geom_name)
            if mesh is None:
                continue
            m = mesh.copy()
            xform = world_matrix(geom_node)
            m.apply_transform(xform)
            if cls == 'turret' and pivot_world is None:
                pivot_world = xform[:3, 3].copy()
            (turret_parts if cls == 'turret' else hull_parts).append((geom_node, m))
        return hull_parts, turret_parts, pivot_world

    everything = trimesh.util.concatenate([m for _, m in parts])
    total_bounds = everything.bounds

    # Pre-split override: hard-surface game models carry clean hull/turret
    # object naming that height cuts can never reproduce (low-slung cruisers
    # put the hull roof at ring height). A sibling pair of files exported by
    # the Blender split step bypasses all splitting here.
    stem = src_path.rsplit('.', 1)[0]
    pre_hull_path = stem + '_hullsrc.glb'
    pre_turret_path = stem + '_turretsrc.glb'
    presplit = None
    if os.path.exists(pre_hull_path) and os.path.exists(pre_turret_path):
        def load_flat(path):
            sc = trimesh.load(path, process=False)
            meshes = []
            for geom_node in sc.graph.nodes_geometry:
                try:
                    xform, geom_name = sc.graph.get(geom_node)
                except Exception:
                    continue
                gm = sc.geometry.get(geom_name)
                if gm is None:
                    continue
                cm = gm.copy()
                cm.apply_transform(xform)
                meshes.append(cm)
            if not meshes:
                meshes = list(sc.geometry.values())
            return trimesh.util.concatenate(meshes)
        presplit = (load_flat(pre_hull_path), load_flat(pre_turret_path))
        print(f"  {out_base}: using pre-split hull/turret source meshes")

    nh, nt, node_pivot = node_classify()
    has_structure = len(nt) > 0 and sum(len(m.faces) for _, m in nt) > 2000
    # Rigged pivots must sit near the vehicle centreline — scans bolt their
    # nodes anywhere, and a lateral pivot is worse than none.
    if has_structure and node_pivot is not None:
        approx_w = float(total_bounds[1][0] - total_bounds[0][0])
        if abs(node_pivot[0]) > approx_w*0.15:
            node_pivot = None

    height = total_bounds[1][1] - total_bounds[0][1]
    y_cut = total_bounds[0][1] + height*turret_fraction

    if presplit is not None:
        hull_mesh, turret_mesh = presplit
    elif has_structure:
        print(f"  {out_base}: using node-structure split")
        hull_mesh = trimesh.util.concatenate([m for _, m in nh]) if nh else None
        turret_mesh = trimesh.util.concatenate([m for _, m in nt])
        if hull_mesh is None:
            hull_mesh = turret_mesh.copy()
            hull_mesh.faces = hull_mesh.faces[:0]
    else:
        # Split faces by centroid height — works even for fully fused scans.
        merged = trimesh.util.concatenate([m for _, m in parts])
        centres = merged.triangles_center[:, 1]
        high = centres > y_cut
        hull_mesh = merged.submesh([np.where(~high)[0]], append=True)
        turret_mesh = merged.submesh([np.where(high)[0]], append=True)

        # Footprint refinement: the plain height cut sweeps upper-hull geometry
        # — fenders, deck, hull roof — into the turret, so rotating the turret
        # swings the whole upper body. The turret footprint is far narrower
        # than the hull: faces outside it return to the hull. The barrel is the
        # exception — narrow in x, reaching far forward or back — and stays.
        fp_cfg = {'sherman': (1.15, 1.5, 0.42), 'cruiser': (95.0, 120.0, 32.0)}
        fp = None
        for key, cfg in fp_cfg.items():
            if key in out_base:
                fp = cfg
                break
        if fp is not None and len(turret_mesh.faces) > 20:
            hw, zhalf, barrel_x = fp
            # The scan's length axis is whichever horizontal span is longer —
            # orientation normalisation happens later, so width/length axes are
            # chosen here, not assumed. Fenders are wide along the width axis;
            # the barrel is narrow along it.
            x_span = merged.bounds[1][0] - merged.bounds[0][0]
            z_span = merged.bounds[1][2] - merged.bounds[0][2]
            w_ax = 2 if x_span > z_span else 0   # width axis index
            l_ax = 0 if x_span > z_span else 2   # length axis index
            wc = (merged.bounds[0][w_ax] + merged.bounds[1][w_ax])*0.5
            lc = (merged.bounds[0][l_ax] + merged.bounds[1][l_ax])*0.5
            c = turret_mesh.triangles_center
            in_fp = (np.abs(c[:, w_ax] - wc) < hw) & (np.abs(c[:, l_ax] - lc) < zhalf)
            narrow = np.abs(c[:, w_ax] - wc) < barrel_x
            keep = in_fp | narrow
            moved = turret_mesh.submesh([np.where(~keep)[0]], append=True)
            turret_mesh = turret_mesh.submesh([np.where(keep)[0]], append=True)
            if len(moved.faces) > 0:
                hull_mesh = trimesh.util.concatenate([hull_mesh, moved])
            print(f"  {out_base}: footprint clip moved {len(moved.faces)} faces to hull")

    if len(turret_mesh.faces) < 20:
        print(f"  {out_base}: no high geometry — fused flat scan?")
        return None

    def decimate(mesh, tris):
        for _ in range(24):
            if len(mesh.faces) <= tris:
                break
            ratio = min(0.85, max(0.4, 1.0 - tris/len(mesh.faces)))
            verts, faces = fast_simplification.simplify(
                np.ascontiguousarray(mesh.vertices, dtype=np.float32),
                np.ascontiguousarray(mesh.faces, dtype=np.uint32),
                target_reduction=ratio, agg=9)
            mesh = trimesh.Trimesh(vertices=verts, faces=faces, process=False)
        # Recompute smooth vertex normals — simplification drops them and
        # raylib renders normal-less geometry flat.
        mesh.vertex_normals  # force computation — obj export embeds them
        return mesh

    def voxel_clean(mesh, reference_length):
        pitch = max(0.015, reference_length/260.0)
        try:
            vox = mesh.voxelized(pitch).fill()
            out = vox.marching_cubes
            # Marching cubes returns vertices in voxel-index space — carry them
            # back into the scan's world frame so hull and turret agree.
            out.apply_transform(vox.transform)
            return out
        except Exception as exc:
            print(f"  voxel clean failed: {exc}")
            return mesh

    # Solid-fill pass: scan shells leak — gaps and missing plates read as
    # see-through in game. Any part that is not watertight gets rebuilt as a
    # filled voxel shell so it is solid all the way through; watertight parts
    # keep their crisper original geometry.
    approx_len = float(hull_mesh.bounds[1][2] - hull_mesh.bounds[0][2])
    if not hull_mesh.is_watertight:
        hull_mesh = voxel_clean(hull_mesh, approx_len)
    if not turret_mesh.is_watertight:
        turret_mesh = voxel_clean(turret_mesh, approx_len)

    hull_mesh = decimate(hull_mesh, target_tris)
    turret_mesh = decimate(turret_mesh, target_tris//2)

    # Scans resist simplification — when a group stays oversized, rebuild it
    # as a voxel shell and simplify again.
    if len(hull_mesh.faces) > 46000 or len(turret_mesh.faces) > 46000:
        # Voxelise BOTH parts together — the voxel shell lives in its own grid
        # space, so mixing voxelised and original geometry breaks the pivot.
        hull_mesh = decimate(voxel_clean(hull_mesh, approx_len), target_tris)
        turret_mesh = decimate(voxel_clean(turret_mesh, approx_len), target_tris//2)

    # Hard clamp: nothing may ship past the engine's triangle-soup ceiling.
    # The engine's true ceiling is 65536 indexed vertices.
    hull_mesh = decimate(hull_mesh, 30000 if len(hull_mesh.vertices) > 60000 else len(hull_mesh.faces))
    turret_mesh = decimate(turret_mesh, 15000 if len(turret_mesh.vertices) > 60000 else len(turret_mesh.faces))

    # Hull origin: ground centre of the hull bbox.
    hb = hull_mesh.bounds
    centre = (hb[0] + hb[1])*0.5
    origin = np.array([centre[0], hb[0][1], centre[2]])
    hull_mesh.vertices -= origin

    # Turret pivot: centre of the turret footprint at its lowest extent — the
    # ring centre by construction. Rigged node origins are authoring-tool
    # artefacts, often metres off the ring, so they are never trusted.
    ty = turret_mesh.vertices[:, 1]
    ring_level = float(ty.min())
    band = turret_mesh.vertices[ty < ring_level + max(0.15, (ty.max() - ring_level)*0.2)]
    pivot = np.array([float(band[:, 0].mean()), ring_level, float(band[:, 2].mean())])
    pivot_local = pivot - origin
    # Force the ring dead-centre on the hull: scan footprints are contaminated
    # by split artifacts, so measured centres drift metres rearward — the
    # turret then orbits a point far aft instead of spinning in place.
    pivot_local[0] = 0.0
    pivot_local[2] = 0.0
    pivot = pivot_local + origin
    turret_mesh.vertices -= pivot

    # Normalise orientation: length must run along Z with the barrel pointing
    # at +Z, matching the game's hull-forward convention.
    def rot_y(mesh, pivot_arr, degrees):
        radians = np.radians(degrees)
        c, s = np.cos(radians), np.sin(radians)
        rot = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
        mesh.vertices = mesh.vertices @ rot.T
        return pivot_arr @ rot.T

    hb2 = hull_mesh.bounds
    x_extent = hb2[1][0] - hb2[0][0]
    z_extent = hb2[1][2] - hb2[0][2]
    if x_extent > z_extent:
        pivot_local = rot_y(hull_mesh, pivot_local, 90.0)
        rot_y(turret_mesh, np.zeros(3), 90.0)

    # Barrel direction: the barrel tip is the furthest horizontal reach from
    # the pivot — nothing else on a turret extends anywhere near as far.
    tv = turret_mesh.vertices
    zmax = float(tv[:, 2].max())
    zmin = float(tv[:, 2].min())
    if abs(zmin) > zmax:
        pivot_local = rot_y(hull_mesh, pivot_local, 180.0)
        rot_y(turret_mesh, np.zeros(3), 180.0)

    def write_obj(mesh, path):
        v = np.asarray(mesh.vertices)
        n = np.asarray(mesh.vertex_normals)
        faces = np.asarray(mesh.faces)
        with open(path, 'w') as out:
            for row in v:
                out.write(f"v {row[0]:.5f} {row[1]:.5f} {row[2]:.5f}\n")
            for row in n:
                out.write(f"vn {row[0]:.4f} {row[1]:.4f} {row[2]:.4f}\n")
            for face in faces:
                a, b, c = int(face[0]) + 1, int(face[1]) + 1, int(face[2]) + 1
                out.write(f"f {a}//{a} {b}//{b} {c}//{c}\n")

    # Barrel extension: scan gun tubes read stubby next to the real long
    # ordnance. Stretch the forward tube and thicken it slightly.
    barrel_stretch = {'tiger': 1.85, 'panzer': 1.6, 'kv1': 1.5, 'sherman': 1.5, 'kv2': 1.25, 'is2': 1.55, 'cruiser': 1.3}
    factor = 1.6
    for key, k in barrel_stretch.items():
        if key in out_base:
            factor = k
            break
    tv = turret_mesh.vertices
    zmax = float(tv[:, 2].max())
    zstart = zmax*0.34
    barrel_mask = tv[:, 2] > zstart
    if barrel_mask.any():
        barrel_y = float(np.median(tv[barrel_mask, 1]))
        sel = tv[barrel_mask]
        sel[:, 2] = zstart + (sel[:, 2] - zstart)*factor
        # Thicken the tube a touch around its own axis.
        sel[:, 0] *= 1.55
        sel[:, 1] = barrel_y + (sel[:, 1] - barrel_y)*1.55
        tv[barrel_mask] = sel
        turret_mesh.vertices = tv

    # Force consistent winding — scans mix face directions, scrambling normals.
    for mesh in (hull_mesh, turret_mesh):
        try:
            mesh.fix_normals()
        except Exception:
            pass
    _ = hull_mesh.vertex_normals
    _ = turret_mesh.vertex_normals
    # Strip scan colors and textures — the game paints camo itself. But the
    # engine's default shader has no directional lighting, so bake simple sun
    # shading into vertex colors — otherwise the shapes read flat.
    sun = np.array([0.45, 0.75, 0.35])
    sun = sun/np.linalg.norm(sun)
    # Nation camo schemes: base tone plus two disruptive colours, blotched by
    # trig noise at roughly real camo scale. Baked final colours — the game
    # renders these meshes with a white tint.
    camo_schemes = {
        'tiger':   [(178, 152, 96), (94, 102, 64), (112, 74, 52)],   # dunkelgelb + olive + red-brown
        'panzer':  [(178, 152, 96), (94, 102, 64), (112, 74, 52)],
        'kv1':     [(118, 144, 82), (88, 110, 62), (104, 92, 62)],   # 4BO green disruptive
        'kv2':     [(118, 144, 82), (88, 110, 62), (104, 92, 62)],
        'sherman': [(124, 130, 90), (92, 100, 68), (102, 88, 62)],   # olive drab disruptive
        'is2':     [(118, 144, 82), (88, 110, 62), (104, 92, 62)],   # 4BO green disruptive
        'cruiser': [(126, 118, 78), (84, 88, 58), (102, 76, 50)],    # British bronze green disruptive
    }
    scheme = [(150, 150, 145), (110, 110, 105), (90, 88, 80)]
    for key, val in camo_schemes.items():
        if key in out_base:
            scheme = val
            break

    def camo_noise(p, seed):
        return (np.sin(p[:, 0]*1.9 + p[:, 2]*1.1 + seed) +
                np.sin(p[:, 2]*1.5 - p[:, 1]*2.3 + seed*1.7) +
                np.sin((p[:, 0] - p[:, 2])*0.9 + p[:, 1]*1.3 + seed*2.3))/3.0

    for mi, mesh in enumerate((hull_mesh, turret_mesh)):
        n = np.asarray(mesh.vertex_normals)
        lam = np.clip(n @ sun, 0.0, 1.0)
        shade = 0.82 + 0.18*lam
        shade *= (0.82 + 0.18*np.clip(n[:, 1], 0.0, 1.0))
        p = np.asarray(mesh.vertices)
        nz = camo_noise(p, 1.3 + mi*4.1)
        base = np.array(scheme[0], dtype=float)
        tone2 = np.array(scheme[1], dtype=float)
        tone3 = np.array(scheme[2], dtype=float)
        rgb = np.repeat(base[None, :], len(p), axis=0)
        rgb[nz > 0.28] = tone2
        rgb[nz < -0.52] = tone3
        # Soft edge blend: intermediate noise mixes toward the neighbour tone.
        soft = (nz > 0.1) & (nz <= 0.28)
        rgb[soft] = base*0.55 + tone2*0.45
        soft2 = (nz < -0.34) & (nz >= -0.52)
        rgb[soft2] = base*0.55 + tone3*0.45
        rgb = rgb*shade[:, None]
        rgba = np.column_stack([np.clip(rgb, 0, 255).astype(np.uint8),
                                np.full(len(rgb), 255, dtype=np.uint8)])
        mesh.visual = trimesh.visual.ColorVisuals(mesh, vertex_colors=rgba)
    hull_mesh.export(out_base + '_hull.glb')
    turret_mesh.export(out_base + '_turret.glb')
    fb = hull_mesh.bounds
    meta = {
        'pivot': [float(x) for x in pivot_local],
        'hullLength': float(fb[1][2] - fb[0][2]),
        'hullWidth': float(fb[1][0] - fb[0][0]),
    }
    print(f"  {out_base}: hull {len(hull_mesh.vertices)}v/{len(hull_mesh.faces)}f  turret {len(turret_mesh.vertices)}v/{len(turret_mesh.faces)}f  pivot={np.round(pivot_local,2)} len={meta['hullLength']:.2f} ycut={y_cut:.2f}")
    with open(out_base + '.json', 'w') as jf:
        json.dump(meta, jf)
    return meta

if __name__ == '__main__':
    process(sys.argv[1], sys.argv[2])
