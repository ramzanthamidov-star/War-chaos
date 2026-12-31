#!/usr/bin/env python3
"""War Chaos tank asset pipeline — canonical frame, track-loop UV unwrap,
COLOR_0 injection, authentic camo bake. Run with pipeenv python:
    pipeenv/bin/python tools/rebuild_tanks.py
Idempotent: always starts from assets/models/backup_orig originals.
"""
import trimesh, numpy as np, json, os, shutil
from trimesh.visual import TextureVisuals
from pygltflib import GLTF2, BufferView, Accessor, UNSIGNED_BYTE, VEC4

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

PARAMS = {
    "tiger":   dict(xCut=1.15, yCut=1.62),
    "panzer":  dict(xCut=1.15, yCut=1.55),
    "kv1":     dict(xCut=1.08, yCut=1.35),
    "kv2":     dict(xCut=1.05, yCut=1.28),
    "sherman": dict(xCut=1.55, yCut=1.05),
    "is2":     dict(xCut=1.0, yCut=1.25, unit=100.0),
    "cruiser": dict(xCut=0.82, yCut=0.95, unit=100.0),
}
SCHEMES = {
    "tiger":   ((0x9E,0x8B,0x63), (0x4B,0x53,0x3B), (0x6B,0x3E,0x2E), 0.9, 0.45),
    "panzer":  ((0x9E,0x8B,0x63), (0x4B,0x53,0x3B), (0x6B,0x3E,0x2E), 1.1, 0.50),
    "sherman": ((88,96,62), (70,78,50), None, 0.8, 0.18),
    "kv1":     ((92,100,58), (78,86,50), None, 0.8, 0.15),
    "kv2":     ((92,100,58), (78,86,50), None, 0.8, 0.15),
    "is2":     ((92,100,58), (78,86,50), None, 0.8, 0.15),
    "cruiser": ((102,96,64), (68,72,48), (88,66,44), 0.9, 0.35),
}
PAD_PITCH = 0.28

def load_baked(path):
    sc = trimesh.load(path)
    return sc.dump(concatenate=True) if hasattr(sc, 'dump') else sc

def canon(m, rotate90):
    v = m.vertices
    if rotate90:
        x = v[:,0].copy()
        v[:,0] = v[:,2]
        v[:,2] = -x
    low = v[v[:,1] < v[:,1].min() + 1.2]
    v[:,0] -= (low[:,0].min() + low[:,0].max())/2
    v[:,2] -= (low[:,2].min() + low[:,2].max())/2
    v[:,1] -= v[:,1].min()
    return m

def vnoise3(x, y, z, seed):
    xi = np.floor(x).astype(np.int64); yi = np.floor(y).astype(np.int64); zi = np.floor(z).astype(np.int64)
    h = (xi*374761393 + yi*668265263 + zi*2246822519 + seed*974634) & 0xFFFFFFFF
    h = (h ^ (h >> 13))*1274126177 & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF)/65535.0

for name in PARAMS:
    p = PARAMS[name]
    m = load_baked(f"assets/models/backup_orig/{name}_hull.glb")
    unit = p.get('unit', 1.0)
    if unit != 1.0:
        m.vertices = m.vertices/unit
    v = m.vertices
    spanX = v[:,0].max() - v[:,0].min()
    spanZ = v[:,2].max() - v[:,2].min()
    rotated = spanX > spanZ
    m = canon(m, rotated)
    v = m.vertices

    # loop extents measured from the scan itself
    lowmask = v[:,1] < p['yCut']
    lowv = v[lowmask & (np.abs(v[:,0]) > p['xCut']*0.7)]
    trackZHalf = float(np.percentile(np.abs(lowv[:,2]), 92))*0.94 if len(lowv) else spanZ*0.42
    yTop = float(np.percentile(lowv[:,1], 96)) if len(lowv) else p['yCut']
    R = max(0.28, min(0.55, (yTop)*0.5))
    zHalf = max(0.4, trackZHalf - R)
    yAxle = R
    straight = 2.0*zHalf
    arc = np.pi*R
    perimeter = 2.0*straight + 2.0*arc

    halfW = max(abs(v[:,0].min()), abs(v[:,0].max()))

    # zone per vertex, then TRIANGLE-CONSISTENT expansion: any triangle with a
    # vertex in the zone pulls all its verts in — no straddled faces sampling
    # halfway between tread strip and neutral white.
    inzone = (np.abs(v[:,0]) > p['xCut']*0.85) & (v[:,1] < p['yCut'])
    fzone = inzone[m.faces].any(axis=1)
    vertzone = np.zeros(len(v), dtype=bool)
    vertzone[m.faces[fzone].ravel()] = True

    def loop_uv(i):
        x, y, z = v[i]
        if z > zHalf:
            ang = np.arctan2((z - zHalf)/max(R, 1e-3), (y - yAxle)/max(R, 1e-3))
            s = straight/2 + (ang/np.pi + 0.5)*arc*0.5
        elif z < -zHalf:
            ang = np.arctan2((z + zHalf)/max(R, 1e-3), (y - yAxle)/max(R, 1e-3))
            s = straight + arc + straight/2 + (ang/np.pi + 0.5)*arc*0.5
        else:
            if y < yAxle:
                s = zHalf - z
            else:
                s = straight + arc + (z + zHalf)
        u = (s % perimeter)/p.get('pad', PAD_PITCH)
        wfrac = (abs(x) - p['xCut']*0.85)/max(0.01, halfW - p['xCut']*0.85)
        return (u % 1.0, 0.02 + np.clip(wfrac, 0.0, 1.0)*0.42)

    uv = np.zeros((len(v), 2))
    uv[:,0] = 0.5
    uv[:,1] = 0.92
    for i in np.where(vertzone)[0]:
        uv[i] = loop_uv(i)

    try:
        m.fix_normals()
    except Exception:
        pass
    m.visual = TextureVisuals(uv=uv)
    m.export(f"assets/models/{name}_hull.glb")

    jp = f"assets/models/{name}.json"
    meta = {}
    for candidate in (f"assets/models/backup_orig/{name}.json", jp):
        try:
            meta = json.load(open(candidate))
            break
        except Exception:
            pass
    if unit != 1.0 and "pivot" in meta:
        meta["pivot"] = [float(x)/unit for x in meta["pivot"]]
    meta["hullWidth"] = float(v[:,0].max() - v[:,0].min())
    meta["hullLength"] = float(v[:,2].max() - v[:,2].min())
    meta["padPitch"] = p.get('pad', PAD_PITCH)
    json.dump(meta, open(jp, "w"))

    # turret — canonical frame, neutral UVs
    t = load_baked(f"assets/models/backup_orig/{name}_turret.glb")
    if unit != 1.0:
        t.vertices = t.vertices/unit
    tv = t.vertices
    if rotated:
        x = tv[:,0].copy()
        tv[:,0] = tv[:,2]
        tv[:,2] = -x
    try:
        t.fix_normals()
    except Exception:
        pass
    tuv = np.zeros((len(tv), 2))
    tuv[:,0] = 0.5
    tuv[:,1] = 0.92
    t.visual = TextureVisuals(uv=tuv)
    t.export(f"assets/models/{name}_turret.glb")
    print(f"{name}: uv+frame done")

# ── COLOR_0 injection + offline camo bake ─────────────────────────────────
for name in PARAMS:
    base, camo1, camo2, camoScale, coverage = SCHEMES[name]
    for part in ["hull", "turret"]:
        path = f"assets/models/{name}_{part}.glb"
        g = GLTF2().load_binary(path)
        blob = bytearray(g.binary_blob())
        for mesh in g.meshes:
            for prim in mesh.primitives:
                posAcc = g.accessors[prim.attributes.POSITION]
                count = posAcc.count
                # ensure COLOR_0 exists
                if prim.attributes.COLOR_0 is None:
                    while len(blob) % 4:
                        blob.append(0)
                    data = (np.ones((count, 4), dtype=np.uint8)*255).tobytes()
                    g.bufferViews.append(BufferView(buffer=0, byteOffset=len(blob), byteLength=len(data)))
                    blob.extend(data)
                    g.accessors.append(Accessor(bufferView=len(g.bufferViews)-1, byteOffset=0,
                                                componentType=UNSIGNED_BYTE, count=count,
                                                type=VEC4, normalized=True))
                    prim.attributes.COLOR_0 = len(g.accessors)-1
                colAcc = g.accessors[prim.attributes.COLOR_0]
                posBv = g.bufferViews[posAcc.bufferView]
                off = posBv.byteOffset + (posAcc.byteOffset or 0)
                pos = np.frombuffer(bytes(blob[off:off+count*12]), dtype=np.float32).reshape(-1,3)
                unit = PARAMS[name].get('unit', 1.0)
                x, y, z = pos[:,0]/unit, pos[:,1]/unit, pos[:,2]/unit
                minY, maxY = y.min(), y.max()
                span = max(0.01, maxY - minY)
                panel = vnoise3(x*2.3, y*2.3, z*2.3, 777)
                bright = 0.90 + panel*0.18
                col = np.zeros((count, 4), dtype=np.float32)
                for c in range(3):
                    col[:,c] = base[c]*bright
                cn1 = vnoise3(x*camoScale, y*camoScale, z*camoScale, 4242)
                cn2 = vnoise3(x*camoScale*1.13 + 7.7, y*camoScale*1.13, z*camoScale*1.13 + 3.1, 9191)
                thr = 1.0 - coverage
                m1 = cn1 > thr
                edge1 = (cn1 > thr - 0.10) & ~m1
                for c in range(3):
                    col[m1,c] = camo1[c]*bright[m1]
                    col[edge1,c] = (col[edge1,c] + camo1[c]*bright[edge1])/2
                if camo2 is not None:
                    m2 = cn2 > thr + 0.08
                    edge2 = (cn2 > thr - 0.02) & ~m2
                    for c in range(3):
                        col[m2,c] = camo2[c]*bright[m2]
                        col[edge2,c] = (col[edge2,c] + camo2[c]*bright[edge2])/2
                hFrac = (y - minY)/span
                dustMask = np.clip(1.0 - hFrac*2.6, 0, 1)**1.6
                dustN = vnoise3(x*3.1 + 40, y*3.1, z*3.1, 5150)
                dustAmt = dustMask*(0.25 + dustN*0.4)
                dustCol = np.array([128, 106, 74], dtype=np.float32)
                for c in range(3):
                    col[:,c] = col[:,c]*(1 - dustAmt*0.5) + dustCol[c]*dustAmt*0.5
                chipN = vnoise3(x*9.0, y*9.0, z*9.0, 31337)
                chip = chipN > 0.93
                col[chip,0:3] *= 0.72
                col[:,3] = 255
                col = np.clip(col, 0, 255).astype(np.uint8)
                colBv = g.bufferViews[colAcc.bufferView]
                coff = colBv.byteOffset + (colAcc.byteOffset or 0)
                blob[coff:coff + count*4] = col.tobytes()
        g.buffers[0].byteLength = len(blob)
        g.set_binary_blob(bytes(blob))
        g.save_binary(path)
        print(f"{name}_{part}: camo baked")
print("PIPELINE DONE")
