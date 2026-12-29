#!/usr/bin/env python3
"""War Chaos aircraft model generator — parametric archetype aircraft built
with Blender's bpy and exported as .glb. Run headless:
    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P tools/blender_aircraft.py

Orientation contract (matches the game's procedural aircraft):
  nose toward Blender +Y  ->  glTF -Z forward after export conversion
  up   toward Blender +Z  ->  glTF +Y up
Scale contract: metres, fighter wingspan ~10m, length ~9-12m.

Colour-role contract: each role gets a pure key colour so the game can
classify materials without relying on names surviving the export:
  main fuselage  (255, 0,   0)   -> repainted per nation
  wing           (0,   255, 0)   -> repainted per nation
  underside      (0,   0,   255) -> repainted per nation
  canopy glass   (40,  90,  110) -> keeps glass role
  dark details   (20,  20,  20)  -> intakes, tyres, guns
  spinner/accent (255, 200, 0)   -> spinner / nose accent
The game reads MATERIAL_MAP_DIFFUSE colours at load, classifies the role by
the dominant channel signature and repaints at draw time.
"""
import bpy
import math
import os
import sys

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = "assets/models/aircraft"
os.makedirs(OUT, exist_ok=True)

# ----------------------------------------------------------------------------
# material helpers
# ----------------------------------------------------------------------------

def make_mat(name, rgb, metallic=0.35, roughness=0.55, alpha=1.0):
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (rgb[0]/255.0, rgb[1]/255.0, rgb[2]/255.0, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if alpha < 1.0:
        bsdf.inputs["Alpha"].default_value = alpha
        mat.blend_method = 'BLEND'
    return mat

MAT_MAIN = None
def mats():
    return {
        "main":      make_mat("wc_main",      (255, 0,   0),   0.42, 0.48),
        "wing":      make_mat("wc_wing",      (0,   255, 0),   0.42, 0.50),
        "underside": make_mat("wc_underside", (0,   0,   255), 0.30, 0.55),
        "canopy":    make_mat("wc_canopy",    (40,  90,  110), 0.10, 0.18, 0.85),
        "dark":      make_mat("wc_dark",      (20,  20,  20),  0.30, 0.60),
        "spinner":   make_mat("wc_spinner",   (255, 200, 0),   0.55, 0.35),
    }

# ----------------------------------------------------------------------------
# mesh construction helpers — all build nose +Y up +Z in Blender space
# ----------------------------------------------------------------------------

def new_obj(name, verts, faces, mat):
    mesh = bpy.data.meshes.new(name + "_mesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    for poly in mesh.polygons:
        poly.use_smooth = True
    return obj


def loft(name, rings, mat, cap_ends=True):
    """rings: list of (y, cx, cz, rx, rz, sides) cross sections along the body.
    cx/cz offset the ring centre so fuselages can droop or curve."""
    verts = []
    faces = []
    sides = rings[0][5]
    for (y, cx, cz, rx, rz, _s) in rings:
        for i in range(sides):
            a = 2.0*math.pi*i/sides
            verts.append((cx + rx*math.cos(a), y, cz + rz*math.sin(a)))
    for r in range(len(rings) - 1):
        for i in range(sides):
            a = r*sides + i
            b = r*sides + (i + 1)%sides
            c = (r + 1)*sides + (i + 1)%sides
            d = (r + 1)*sides + i
            faces.append((a, b, c, d))
    if cap_ends:
        faces.append(tuple(reversed(range(sides))))
        base = (len(rings) - 1)*sides
        faces.append(tuple(base + i for i in range(sides)))
    return new_obj(name, verts, faces, mat)


def wing_panel(name, span, root_chord, tip_chord, thickness, sweep, dihedral_deg,
               center_y, mat, mirror=True):
    """One wing half from root to tip; mirrored across X when mirror=True.
    sweep is measured at the leading edge in metres backwards. Blender X is
    the span axis here; the panel is built in the XY plane then rotated for
    dihedral."""
    dz = math.sin(math.radians(dihedral_deg))*span
    tip_x = span
    tip_z = dz
    # airfoil-ish: thickness tapering toward tip and toward the edges
    t_root = thickness
    t_tip = thickness*0.45
    verts = [
        # root section (upper/lower)
        (0, center_y + root_chord*0.5,  t_root*0.5),
        (0, center_y - root_chord*0.5,  t_root*0.5),
        (0, center_y - root_chord*0.5, -t_root*0.5),
        (0, center_y + root_chord*0.5, -t_root*0.5),
        # tip section — leading edge swept back
        (tip_x, center_y + root_chord*0.5 - sweep,  tip_z + t_tip*0.5),
        (tip_x, center_y + root_chord*0.5 - sweep - tip_chord, tip_z + t_tip*0.5),
        (tip_x, center_y + root_chord*0.5 - sweep - tip_chord, tip_z - t_tip*0.5),
        (tip_x, center_y + root_chord*0.5 - sweep,  tip_z - t_tip*0.5),
    ]
    faces = [
        (0, 1, 5, 4),   # upper
        (3, 7, 6, 2),   # lower
        (0, 4, 7, 3),   # leading edge
        (1, 2, 6, 5),   # trailing edge
        (4, 5, 6, 7),   # tip cap
    ]
    obj = new_obj(name, verts, faces, mat)
    if mirror:
        mod = obj.modifiers.new("mirror", 'MIRROR')
        mod.use_axis[0] = True
    return obj


def scaled_sphere(name, loc, scale, mat, segments=16, rings=12):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    bpy.ops.object.transform_apply(scale=True)
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj


def cylinder(name, loc, radius, depth, mat, rotation=(0, 0, 0), vertices=12):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth,
                                        location=loc, rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj


def cone(name, loc, r1, r2, depth, mat, rotation=(0, 0, 0), vertices=12):
    bpy.ops.mesh.primitive_cone_add(vertices=vertices, radius1=r1, radius2=r2, depth=depth,
                                    location=loc, rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)

# Fuselage loft ring helper: (y, cx, cz, rx, rz, sides)
def ring(y, rx, rz, cz=0.0, cx=0.0, sides=12):
    return (y, cx, cz, rx, rz, sides)

# ----------------------------------------------------------------------------
# archetype builders
# ----------------------------------------------------------------------------

def add_guns(sx_span, y, z, count, m, length=0.9, radius=0.045):
    """Gun barrels recessed into the wing leading edge, pairs per side."""
    for side in (-1, 1):
        for i in range(count):
            x = side*(sx_span*0.45 + i*sx_span*0.22)
            cylinder("gun", (x, y, z), radius, length, m["dark"],
                     rotation=(math.radians(90), 0, 0), vertices=6)


def add_pitot(x, y, z, m):
    """Pitot tube — the thin spear under the wing that reads as real aircraft."""
    cylinder("pitot", (x, y, z), 0.02, 0.75, m["dark"],
             rotation=(math.radians(90), 0, 0), vertices=5)


def add_antenna(y, z, m, height=0.55):
    """Radio mast behind the canopy."""
    cylinder("mast", (0, y, z + height*0.5), 0.025, height, m["dark"], vertices=5)


def add_exhaust_row(sx, y0, z, count, m):
    """A row of individual exhaust stubs — the piston-engine signature."""
    for i in range(count):
        cylinder("exstub", (sx, y0 - i*0.42, z), 0.055, 0.35, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=6)


def build_piston_monoplane(m):
    """WW2 inline-engine fighter: Spitfire/Bf109 silhouette."""
    # fuselage: nose at +Y 4.6, tail at -Y 4.4
    loft("fuselage", [
        ring(4.60, 0.02, 0.02, 0.30),   # spinner backplate / nose tip
        ring(4.35, 0.30, 0.34, 0.28),
        ring(3.60, 0.52, 0.56, 0.18),
        ring(2.40, 0.62, 0.64, 0.10),
        ring(1.00, 0.64, 0.62, 0.12),
        ring(0.00, 0.62, 0.58, 0.22),   # cockpit bulge area
        ring(-1.20, 0.55, 0.52, 0.30),
        ring(-2.60, 0.42, 0.40, 0.34),
        ring(-3.80, 0.24, 0.26, 0.36),
        ring(-4.40, 0.06, 0.08, 0.38),
    ], m["main"])
    # canopy: bubble over cockpit
    scaled_sphere("canopy", (0, -0.15, 0.78), (0.42, 1.15, 0.42), m["canopy"])
    # main wing: elliptical-ish — moderate taper, slight sweep, 6deg dihedral
    wing_panel("wing", 5.0, 2.3, 0.9, 0.16, 0.7, 6.0, 1.6, m["wing"])
    # tailplane
    wing_panel("tailplane", 1.9, 1.1, 0.5, 0.09, 0.4, 0.0, -3.6, m["wing"])
    # vertical fin: build as small wing rotated 90deg — simple tapered panel
    fin = wing_panel("fin", 1.25, 1.3, 0.55, 0.08, 0.65, 0.0, -3.7, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)  # spanwise now vertical
    fin.location = (0, -0.2, 0.35)
    # exhaust stack rows — the Merlin's six individual stubs per side
    for sx in (-1, 1):
        add_exhaust_row(sx*0.56, 2.9, 0.12, 6, m)
    # wing guns, pitot under the starboard wing, antenna mast
    add_guns(5.0, 1.35, 0.18, 2, m)
    add_pitot(3.4, 1.15, -0.15, m)
    add_antenna(-1.35, 0.52, m)
    return "piston_monoplane"


def build_piston_radial(m):
    """Radial-engine fighter: wide cowling — Fw190/Tempest/P-47 silhouette."""
    loft("fuselage", [
        ring(4.30, 0.06, 0.06, 0.10),   # cowling face behind spinner
        ring(4.05, 0.68, 0.70, 0.06),   # big radial cowling
        ring(3.30, 0.70, 0.70, 0.08),
        ring(2.20, 0.64, 0.64, 0.12),
        ring(0.80, 0.62, 0.60, 0.14),
        ring(-0.40, 0.58, 0.55, 0.24),
        ring(-1.80, 0.48, 0.44, 0.32),
        ring(-3.20, 0.30, 0.30, 0.36),
        ring(-4.20, 0.07, 0.09, 0.38),
    ], m["main"])
    scaled_sphere("canopy", (0, -0.5, 0.72), (0.40, 1.0, 0.40), m["canopy"])
    wing_panel("wing", 5.2, 2.5, 1.0, 0.17, 0.55, 5.0, 1.4, m["wing"])
    wing_panel("tailplane", 2.0, 1.15, 0.55, 0.09, 0.3, 0.0, -3.5, m["wing"])
    fin = wing_panel("fin", 1.35, 1.4, 0.6, 0.08, 0.55, 0.0, -3.6, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)
    fin.location = (0, -0.15, 0.34)
    add_guns(5.2, 1.3, 0.16, 2, m)
    add_pitot(3.6, 1.2, -0.12, m)
    add_antenna(-1.55, 0.48, m)
    return "piston_radial"


def build_biplane(m):
    """Interwar biplane: Gladiator silhouette — two wings, radial cowl, fixed gear."""
    loft("fuselage", [
        ring(3.60, 0.08, 0.08, 0.05),
        ring(3.35, 0.58, 0.60, 0.04),
        ring(2.60, 0.60, 0.60, 0.06),
        ring(1.40, 0.54, 0.54, 0.08),
        ring(0.00, 0.50, 0.48, 0.16),
        ring(-1.40, 0.40, 0.38, 0.24),
        ring(-2.70, 0.24, 0.24, 0.28),
        ring(-3.50, 0.06, 0.08, 0.30),
    ], m["main"])
    # open cockpit rim
    cylinder("cockpit_rim", (0, -0.35, 0.52), 0.34, 0.1, m["dark"], vertices=12)
    # upper wing (on cabane, slight stagger forward) and lower wing
    wing_panel("wing_upper", 4.9, 1.7, 1.1, 0.12, 0.1, 3.0, 0.9, m["wing"]).location = (0, 0, 0.95)
    wing_panel("wing_lower", 4.3, 1.5, 1.0, 0.12, 0.1, 4.0, 1.15, m["wing"]).location = (0, 0, -0.25)
    # interplane struts — simple angled cylinders
    for sx in (-1, 1):
        for sy in (0.75, 1.35):
            cylinder("strut", (sx*3.4, sy, 0.35), 0.035, 1.25, m["dark"], vertices=6)
    # tailplane + fin
    wing_panel("tailplane", 1.6, 0.95, 0.5, 0.08, 0.25, 0.0, -3.0, m["wing"])
    fin = wing_panel("fin", 1.0, 1.1, 0.5, 0.07, 0.5, 0.0, -3.0, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)
    fin.location = (0, -0.1, 0.28)
    # fixed spatted gear
    for sx in (-1, 1):
        scaled_sphere("spat", (sx*1.1, 1.3, -1.05), (0.28, 0.5, 0.42), m["main"], 10, 8)
        cylinder("gear_leg", (sx*1.1, 1.35, -0.45), 0.05, 1.0, m["dark"], vertices=6)
    return "biplane"


def build_early_jet(m):
    """First-generation straight-wing jet: Meteor/Me262/P-80 silhouette."""
    loft("fuselage", [
        ring(4.90, 0.03, 0.03, 0.10),   # rounded nose tip
        ring(4.40, 0.40, 0.42, 0.06),
        ring(3.20, 0.55, 0.56, 0.02),
        ring(1.60, 0.60, 0.58, 0.04),
        ring(0.00, 0.60, 0.56, 0.10),
        ring(-1.60, 0.52, 0.50, 0.14),
        ring(-3.00, 0.40, 0.38, 0.16),
        ring(-4.20, 0.24, 0.24, 0.16),
        ring(-4.60, 0.16, 0.16, 0.14),  # jet pipe
    ], m["main"])
    scaled_sphere("canopy", (0, 0.55, 0.66), (0.38, 0.95, 0.36), m["canopy"])
    # straight wings, mid-mounted
    wing_panel("wing", 5.4, 2.2, 1.2, 0.14, 0.15, 2.0, 0.9, m["wing"])
    # engine nacelles under wings
    for sx in (-1, 1):
        loft("nacelle", [
            ring(2.2, 0.10, 0.10, 0.0, sx*2.6),
            ring(1.6, 0.34, 0.34, 0.0, sx*2.6),
            ring(0.2, 0.36, 0.36, 0.0, sx*2.6),
            ring(-0.9, 0.28, 0.28, 0.0, sx*2.6),
            ring(-1.2, 0.20, 0.20, 0.0, sx*2.6),
        ], m["main"]).location = (0, 0, -0.55)
    wing_panel("tailplane", 2.1, 1.2, 0.6, 0.09, 0.3, 0.0, -3.6, m["wing"]).location = (0, 0, 0.3)
    fin = wing_panel("fin", 1.3, 1.4, 0.6, 0.08, 0.5, 0.0, -3.5, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)
    fin.location = (0, -0.1, 0.35)
    return "early_jet"


def build_swept_jet(m):
    """Swept-wing trans/supersonic fighter: Hunter/MiG-17/F-86 silhouette."""
    loft("fuselage", [
        ring(5.10, 0.03, 0.03, 0.05),   # pointed nose
        ring(4.60, 0.30, 0.32, 0.02),
        ring(3.40, 0.52, 0.52, 0.0),
        ring(1.80, 0.58, 0.55, 0.02),
        ring(0.20, 0.58, 0.54, 0.06),
        ring(-1.60, 0.52, 0.48, 0.08),
        ring(-3.20, 0.42, 0.38, 0.08),
        ring(-4.60, 0.30, 0.28, 0.06),
        ring(-5.00, 0.22, 0.20, 0.04),  # nozzle
    ], m["main"])
    # nozzle ring detail
    cylinder("nozzle", (0, -5.0, 0.04), 0.24, 0.25, m["dark"],
             rotation=(math.radians(90), 0, 0), vertices=12)
    scaled_sphere("canopy", (0, 0.9, 0.62), (0.36, 0.9, 0.34), m["canopy"])
    # swept wings: strong sweepback, slight anhedral-ish flat
    wing_panel("wing", 4.6, 2.5, 0.9, 0.13, 2.2, 3.0, 0.7, m["wing"])
    # swept tailplane
    wing_panel("tailplane", 1.9, 1.2, 0.5, 0.08, 0.9, 0.0, -3.9, m["wing"])
    fin = wing_panel("fin", 1.5, 1.6, 0.55, 0.08, 1.0, 0.0, -3.9, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)
    fin.location = (0, -0.1, 0.3)
    # intake cheeks
    for sx in (-1, 1):
        cylinder("intake", (sx*0.55, 2.2, -0.05), 0.22, 1.4, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=10)
    # wing fences — the little vertical blades that tame swept-wing spanwise flow
    for sx in (-1, 1):
        for fx in (2.6, 3.4):
            fence = wing_panel("fence", 0.28, 0.55, 0.35, 0.03, 0.3, 0.0, 0.55, m["main"], mirror=False)
            fence.rotation_euler = (math.radians(90), 0, 0)
            fence.location = (sx*fx, 0.55, 0.28)
    # nose guns + antenna
    for sx in (-1, 1):
        cylinder("nosegun", (sx*0.32, 4.5, -0.15), 0.045, 0.7, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=6)
    add_antenna(-1.3, 0.5, m)
    add_pitot(3.2, 0.6, -0.1, m)
    return "swept_jet"


def build_delta(m):
    """Delta-wing fighter: Lightning/MiG-21/Mirage/Typhoon silhouette."""
    loft("fuselage", [
        ring(5.60, 0.02, 0.02, 0.05),   # long pointed nose / pitot
        ring(5.10, 0.10, 0.10, 0.03),
        ring(4.20, 0.34, 0.34, 0.0),
        ring(2.60, 0.52, 0.50, 0.0),
        ring(1.00, 0.56, 0.52, 0.02),
        ring(-0.80, 0.55, 0.50, 0.04),
        ring(-2.60, 0.50, 0.44, 0.04),
        ring(-4.20, 0.38, 0.34, 0.02),
        ring(-4.80, 0.26, 0.24, 0.0),
    ], m["main"])
    cylinder("nozzle", (0, -4.8, 0.0), 0.27, 0.3, m["dark"],
             rotation=(math.radians(90), 0, 0), vertices=12)
    scaled_sphere("canopy", (0, 1.3, 0.60), (0.34, 0.85, 0.32), m["canopy"])
    # delta wing: big sweep, small taper — swept far back
    wing_panel("wing", 4.2, 3.4, 0.7, 0.11, 3.6, 2.0, -0.3, m["wing"])
    # tailless delta look: small fin only
    fin = wing_panel("fin", 1.6, 1.7, 0.5, 0.08, 1.1, 0.0, -3.4, m["main"], mirror=False)
    fin.rotation_euler = (math.radians(90), 0, 0)
    fin.location = (0, -0.1, 0.28)
    # chin intake cone — MiG-21 flavour nose shock cone
    cone("shockcone", (0, 5.35, 0.05), 0.02, 0.10, 0.5, m["spinner"],
         rotation=(math.radians(90), 0, 0), vertices=8)
    # leading-edge strakes and missile rail tips — the delta generation's look
    for sx in (-1, 1):
        cylinder("railtip", (sx*4.0, -0.4, -0.02), 0.05, 1.1, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=6)
    # nozzle petal ring — overlapping plates around the jet pipe
    for i in range(8):
        ang = i/8.0*2*math.pi
        px = math.cos(ang)*0.24
        pz = math.sin(ang)*0.24
        cylinder("petal", (px, -5.0, pz), 0.045, 0.42, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=4)
    add_antenna(-1.5, 0.52, m)
    return "delta"


def build_stealth(m):
    """Modern stealth fighter: F-35/F-22 flavour — faceted, canted fins."""
    # chined fuselage: keep ringloft but slightly flattened rz for stealth look
    loft("fuselage", [
        ring(5.50, 0.02, 0.02, 0.04),
        ring(4.80, 0.22, 0.20, 0.02),
        ring(3.60, 0.46, 0.38, 0.0),
        ring(2.20, 0.55, 0.44, 0.0),
        ring(0.60, 0.58, 0.46, 0.02),
        ring(-1.00, 0.55, 0.42, 0.02),
        ring(-2.80, 0.50, 0.38, 0.0),
        ring(-4.40, 0.40, 0.30, -0.02),
        ring(-5.00, 0.30, 0.22, -0.02),
    ], m["main"])
    # faceted canopy — low, blended
    scaled_sphere("canopy", (0, 1.7, 0.50), (0.32, 0.8, 0.28), m["canopy"], 12, 8)
    # trapezoidal swept wing — moderate sweep, cropped delta
    wing_panel("wing", 4.3, 2.9, 0.8, 0.10, 2.6, 0.0, 0.3, m["wing"])
    # tailplane swept
    wing_panel("tailplane", 2.2, 1.6, 0.6, 0.08, 1.2, 0.0, -3.8, m["wing"])
    # twin canted fins
    for sx in (-1, 1):
        fin = wing_panel("fin", 1.3, 1.5, 0.5, 0.07, 1.0, 0.0, -3.8, m["main"], mirror=False)
        fin.rotation_euler = (math.radians(90), 0, math.radians(sx*24))
        fin.location = (sx*0.5, -0.1, 0.25)
    # angular intake cheeks
    for sx in (-1, 1):
        box = new_obj("intake", [
            (sx*0.35, 2.4, -0.1), (sx*0.85, 2.2, -0.15), (sx*0.85, 0.8, -0.2), (sx*0.35, 0.9, -0.15),
            (sx*0.35, 2.4, 0.25), (sx*0.85, 2.2, 0.15), (sx*0.85, 0.8, 0.1), (sx*0.35, 0.9, 0.2),
        ], [(0,1,2,3), (4,7,6,5), (0,4,5,1), (1,5,6,2), (2,6,7,3), (3,7,4,0)], m["dark"])
    # EOTS sensor window under the nose + distributed-aperture bumps — the
    # fifth-generation sensor suite is half the silhouette
    scaled_sphere("eots", (0, 4.1, -0.28), (0.14, 0.3, 0.12), m["canopy"], 8, 6)
    for sx in (-1, 1):
        scaled_sphere("das", (sx*0.45, 1.1, 0.35), (0.05, 0.08, 0.04), m["canopy"], 6, 5)
    # internal gun port door hint
    cylinder("gunport", (0.42, 3.3, 0.28), 0.05, 0.4, m["dark"],
             rotation=(math.radians(90), 0, 0), vertices=6)
    return "stealth"


def build_future(m):
    """2040s concept: blended lifting body, minimal tail, hypersonic silhouette."""
    loft("fuselage", [
        ring(5.80, 0.02, 0.02, 0.03),
        ring(5.00, 0.16, 0.14, 0.02),
        ring(3.80, 0.40, 0.30, 0.0),
        ring(2.40, 0.52, 0.38, 0.0),
        ring(0.80, 0.56, 0.40, 0.0),
        ring(-0.80, 0.54, 0.38, 0.0),
        ring(-2.60, 0.48, 0.34, 0.0),
        ring(-4.40, 0.38, 0.26, 0.0),
        ring(-5.20, 0.26, 0.18, 0.0),
    ], m["main"])
    scaled_sphere("canopy", (0, 1.9, 0.44), (0.30, 0.75, 0.24), m["canopy"], 12, 8)
    # blended big-chord delta — the wing IS the body
    wing_panel("wing", 4.6, 4.2, 0.6, 0.09, 4.0, 0.0, 0.1, m["wing"])
    # conformal sensor strips along the chine lines — glowing apertures in
    # the 2040s skin, using the canopy glass key so nations tint them
    for sx in (-1, 1):
        box = new_obj("sensorstrip", [
            (sx*0.30, 3.6, 0.05), (sx*0.40, 3.5, 0.05), (sx*0.36, 1.6, 0.10), (sx*0.28, 1.7, 0.10),
            (sx*0.30, 3.6, 0.10), (sx*0.40, 3.5, 0.10), (sx*0.36, 1.6, 0.15), (sx*0.28, 1.7, 0.15),
        ], [(0,1,2,3), (4,7,6,5), (0,4,5,1), (1,5,6,2), (2,6,7,3), (3,7,4,0)], m["canopy"])
    # hypersonic nose probe array
    cone("noseprobe", (0, 5.95, 0.02), 0.01, 0.03, 0.5, m["dark"],
         rotation=(math.radians(90), 0, 0), vertices=5)
    # twin inward-canted fins at the rear corners
    for sx in (-1, 1):
        fin = wing_panel("fin", 1.1, 1.3, 0.45, 0.06, 0.9, 0.0, -4.2, m["main"], mirror=False)
        fin.rotation_euler = (math.radians(90), 0, math.radians(sx*30))
        fin.location = (sx*0.7, -0.1, 0.2)
    # dual nozzle bars
    for sx in (-1, 1):
        cylinder("nozzle", (sx*0.28, -5.2, 0.0), 0.16, 0.22, m["dark"],
                 rotation=(math.radians(90), 0, 0), vertices=10)
    return "future"


BUILDERS = {
    "piston_monoplane": build_piston_monoplane,
    "piston_radial": build_piston_radial,
    "biplane": build_biplane,
    "early_jet": build_early_jet,
    "swept_jet": build_swept_jet,
    "delta": build_delta,
    "stealth": build_stealth,
    "future": build_future,
}

for name, builder in BUILDERS.items():
    reset_scene()
    m = mats()
    archetype = builder(m)
    path = os.path.join(OUT, archetype + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB',
                              export_yup=True, export_apply=True)
    print("WROTE", path)

print("ALL-ARCHETYPES-DONE")
