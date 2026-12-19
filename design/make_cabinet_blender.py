# Blender Reverb 63 - artwork pipeline
# Copyright (C) 2026 Vintage63 and contributors
# The amp itself for "Blender Reverb Unit 6G15": a 1963-style reverb cabinet seen from the front and
# above (orthographic camera tilted by layout.CAM_TILT_DEG), modelled in inches.
# Run: blender -b --factory-startup -P make_cabinet_blender.py -- <ABSOLUTE out_dir> <job> [samples]
#   job = cab_brown | cab_blonde | knobs_brown | knobs_blonde | test
# cab_<theme> writes cab_<theme>_on.png and cab_<theme>_off.png (power switch / jewel lamp states)
# plus cabinet_layout.json (screen positions in logical px); knobs_<theme> writes the 8x8 filmstrip
# knobs_<theme>.png (frame k = value k/63 of the 300 degree sweep), shadow included.
import bpy, bmesh, json, math, os, sys
from mathutils import Vector, Matrix
from bpy_extras.object_utils import world_to_camera_view

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import layout as L

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(HERE, "render")
JOB = argv[1] if len(argv) > 1 else "test"
SAMPLES = int(argv[2]) if len(argv) > 2 else 64
os.makedirs(OUT, exist_ok=True)

FONT_SCRIPT = os.path.join(HERE, "fonts", "Yellowtail-Regular.ttf")
FONT_SANS = os.path.join(HERE, "fonts", "Oswald.ttf")

TILT = math.radians(L.CAM_TILT_DEG)
VIEW_DIR = Vector((0.0, math.sin(TILT), -math.cos(TILT)))   # camera looks along this
CAM_UP = Vector((0.0, math.cos(TILT), math.sin(TILT)))
SCENE_W_IN = L.W / L.PX_PER_IN
SCENE_H_IN = L.CAB_H / L.PX_PER_IN
PZ = -L.PANEL_IN["depth"]          # height of the panel surface


# ------------------------------------------------------------------------------------------------
# helpers
# ------------------------------------------------------------------------------------------------
def reset_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.curves, bpy.data.materials, bpy.data.lights, bpy.data.cameras,
                 bpy.data.worlds):
        for d in list(coll):
            coll.remove(d)


def sc():
    return bpy.context.scene


def link(obj):
    sc().collection.objects.link(obj)
    return obj


def node(nt, kind, **inputs):
    n = nt.nodes.new(kind)
    for k, v in inputs.items():
        n.inputs[k].default_value = v
    return n


def new_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    return m, nt, nt.nodes["Principled BSDF"]


def simple(name, color, metallic=0.0, rough=0.5, spec=0.5, coat=0.0, emit=None, emit_strength=0.0):
    m, nt, b = new_mat(name)
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = rough
    b.inputs["Specular IOR Level"].default_value = spec
    if coat:
        b.inputs["Coat Weight"].default_value = coat
        b.inputs["Coat Roughness"].default_value = 0.2
    if emit is not None:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = emit_strength
    return m


def tolex_mat(theme):
    """vinyl 'rough' tolex: leathery creases (voronoi edges) + fine pebbles, darker dirt in the creases,
    lighter wear on the rounded edges, slow blotchy colour variation"""
    m, nt, b = new_mat("tolex_" + theme)
    if theme == "brown":
        ridge, crease, worn = (0.205, 0.120, 0.062), (0.135, 0.078, 0.040), (0.30, 0.20, 0.12)
    else:
        ridge, crease, worn = (0.74, 0.64, 0.46), (0.50, 0.41, 0.27), (0.80, 0.72, 0.56)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    creases = node(nt, "ShaderNodeTexVoronoi", Scale=8.0)
    creases.feature = "DISTANCE_TO_EDGE"
    warp = node(nt, "ShaderNodeTexNoise", Scale=3.0, Detail=4.0)
    pebble = node(nt, "ShaderNodeTexVoronoi", Scale=30.0)
    pebble.feature = "SMOOTH_F1"
    fine = node(nt, "ShaderNodeTexNoise", Scale=70.0, Detail=6.0)
    blot = node(nt, "ShaderNodeTexNoise", Scale=0.35, Detail=3.0)
    # warp the crease pattern a little so it is not a clean cell grid
    wmix = nt.nodes.new("ShaderNodeVectorMath")
    wmix.operation = "MULTIPLY_ADD"
    nt.links.new(warp.outputs["Color"], wmix.inputs[0])
    wmix.inputs[1].default_value = (0.08, 0.08, 0.08)
    nt.links.new(tc.outputs["Object"], wmix.inputs[2])
    nt.links.new(wmix.outputs[0], creases.inputs["Vector"])
    for n in (warp, pebble, fine, blot):
        nt.links.new(tc.outputs["Object"], n.inputs["Vector"])
    # crease mask: 0 in the crease, 1 on the plateau
    cr = nt.nodes.new("ShaderNodeMapRange")
    cr.inputs["From Min"].default_value = 0.0
    cr.inputs["From Max"].default_value = 0.03
    nt.links.new(creases.outputs["Distance"], cr.inputs["Value"])
    # height = crease mask + pebbles + fine
    h1 = nt.nodes.new("ShaderNodeMath"); h1.operation = "MULTIPLY_ADD"
    nt.links.new(pebble.outputs["Distance"], h1.inputs[0]); h1.inputs[1].default_value = 0.8
    nt.links.new(cr.outputs["Result"], h1.inputs[2])
    h2 = nt.nodes.new("ShaderNodeMath"); h2.operation = "MULTIPLY_ADD"
    nt.links.new(fine.outputs["Fac"], h2.inputs[0]); h2.inputs[1].default_value = 0.25
    nt.links.new(h1.outputs[0], h2.inputs[2])
    bump = node(nt, "ShaderNodeBump", Strength=1.0, Distance=0.015)
    nt.links.new(h2.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    # colour: crease -> ridge, then blotches, then wear on edges (pointiness)
    c1 = node(nt, "ShaderNodeMix", Factor=0.5)
    c1.data_type = "RGBA"
    nt.links.new(cr.outputs["Result"], c1.inputs["Factor"])
    c1.inputs["A"].default_value = (*crease, 1)
    c1.inputs["B"].default_value = (*ridge, 1)
    bl = nt.nodes.new("ShaderNodeMapRange")
    bl.inputs["From Min"].default_value = 0.35
    bl.inputs["From Max"].default_value = 0.65
    bl.inputs["To Min"].default_value = 0.82
    bl.inputs["To Max"].default_value = 1.12
    nt.links.new(blot.outputs["Fac"], bl.inputs["Value"])
    c2 = nt.nodes.new("ShaderNodeVectorMath"); c2.operation = "SCALE"
    nt.links.new(c1.outputs["Result"], c2.inputs[0])
    nt.links.new(bl.outputs["Result"], c2.inputs["Scale"])
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    wear = nt.nodes.new("ShaderNodeMapRange")
    wear.inputs["From Min"].default_value = 0.52
    wear.inputs["From Max"].default_value = 0.60
    wear.inputs["To Max"].default_value = 0.55
    nt.links.new(geo.outputs["Pointiness"], wear.inputs["Value"])
    wm = nt.nodes.new("ShaderNodeMath"); wm.operation = "MULTIPLY"
    nt.links.new(wear.outputs["Result"], wm.inputs[0])
    nt.links.new(cr.outputs["Result"], wm.inputs[1])
    c3 = node(nt, "ShaderNodeMix")
    c3.data_type = "RGBA"
    nt.links.new(wm.outputs[0], c3.inputs["Factor"])
    nt.links.new(c2.outputs[0], c3.inputs["A"])
    c3.inputs["B"].default_value = (*worn, 1)
    # dirt in concave corners (panel recess, handle)
    ao = node(nt, "ShaderNodeAmbientOcclusion", Distance=0.6)
    aor = nt.nodes.new("ShaderNodeMapRange")
    aor.inputs["From Min"].default_value = 0.2
    aor.inputs["From Max"].default_value = 1.0
    aor.inputs["To Min"].default_value = 0.45
    nt.links.new(ao.outputs["AO"], aor.inputs["Value"])
    c4 = nt.nodes.new("ShaderNodeVectorMath"); c4.operation = "SCALE"
    nt.links.new(c3.outputs["Result"], c4.inputs[0])
    nt.links.new(aor.outputs["Result"], c4.inputs["Scale"])
    nt.links.new(c4.outputs[0], b.inputs["Base Color"])
    # vinyl: a bit of sheen on the plateaus, rough in the creases
    rr = nt.nodes.new("ShaderNodeMapRange")
    rr.inputs["To Min"].default_value = 0.85
    rr.inputs["To Max"].default_value = 0.48
    nt.links.new(cr.outputs["Result"], rr.inputs["Value"])
    nt.links.new(rr.outputs["Result"], b.inputs["Roughness"])
    b.inputs["Specular IOR Level"].default_value = 0.45
    return m


def panel_mat():
    m, nt, b = new_mat("panel")
    b.inputs["Base Color"].default_value = (0.006, 0.006, 0.0065, 1)
    b.inputs["Specular IOR Level"].default_value = 0.35
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = node(nt, "ShaderNodeTexNoise", Scale=2.5, Detail=6.0)
    nt.links.new(tc.outputs["Object"], n.inputs["Vector"])
    rr = nt.nodes.new("ShaderNodeMapRange")
    rr.inputs["To Min"].default_value = 0.22
    rr.inputs["To Max"].default_value = 0.42
    nt.links.new(n.outputs["Fac"], rr.inputs["Value"])
    nt.links.new(rr.outputs["Result"], b.inputs["Roughness"])
    # fine hairline scratches
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0, 60.0, 1.0)
    mp.inputs["Rotation"].default_value = (0.0, 0.0, 0.35)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    s = node(nt, "ShaderNodeTexNoise", Scale=8.0, Detail=12.0)
    nt.links.new(mp.outputs["Vector"], s.inputs["Vector"])
    bump = node(nt, "ShaderNodeBump", Strength=0.05, Distance=0.002)
    nt.links.new(s.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


def leather_mat():
    m, nt, b = new_mat("leather")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    v = node(nt, "ShaderNodeTexVoronoi", Scale=14.0)
    v.feature = "DISTANCE_TO_EDGE"
    n = node(nt, "ShaderNodeTexNoise", Scale=4.0, Detail=5.0)
    for x in (v, n):
        nt.links.new(tc.outputs["Object"], x.inputs["Vector"])
    cr = nt.nodes.new("ShaderNodeMapRange")
    cr.inputs["From Max"].default_value = 0.06
    nt.links.new(v.outputs["Distance"], cr.inputs["Value"])
    bump = node(nt, "ShaderNodeBump", Strength=0.35, Distance=0.01)
    nt.links.new(cr.outputs["Result"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    mix = node(nt, "ShaderNodeMix")
    mix.data_type = "RGBA"
    nt.links.new(n.outputs["Fac"], mix.inputs["Factor"])
    mix.inputs["A"].default_value = (0.10, 0.045, 0.022, 1)
    mix.inputs["B"].default_value = (0.19, 0.095, 0.045, 1)
    nt.links.new(mix.outputs["Result"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.42
    b.inputs["Coat Weight"].default_value = 0.25
    b.inputs["Coat Roughness"].default_value = 0.3
    return m


def brushed(name, color, rough, strength=0.25):
    m, nt, b = new_mat(name)
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Metallic"].default_value = 1.0
    b.inputs["Roughness"].default_value = rough
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0, 300.0, 1.0)
    n = node(nt, "ShaderNodeTexNoise", Scale=4.0, Detail=10.0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], n.inputs["Vector"])
    bump = node(nt, "ShaderNodeBump", Strength=strength, Distance=0.002)
    nt.links.new(n.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


def mats(theme):
    M = {
        "tolex": tolex_mat(theme) if theme else None,
        "panel": panel_mat(),
        "paint": simple("silk", (0.82, 0.80, 0.74), 0.0, 0.55),
        "paint2": simple("silk2", (0.82, 0.80, 0.74), 0.0, 0.55),
        "chrome": simple("chrome", (0.90, 0.90, 0.92), 1.0, 0.14),
        "nickel": simple("nickel", (0.80, 0.78, 0.74), 1.0, 0.24),
        "alu": brushed("alu", (0.78, 0.78, 0.79), 0.26),
        "leather": leather_mat(),
        "thread": simple("thread", (0.80, 0.76, 0.66), 0.0, 0.75),
        "hole": simple("hole", (0.0, 0.0, 0.0), 0.0, 1.0, spec=0.0),
        "bakelite": simple("bakelite", (0.03, 0.028, 0.026), 0.0, 0.22, coat=0.5),
        "rubber": simple("rubber", (0.018, 0.018, 0.019), 0.0, 0.48, spec=0.4),
        "floor": simple("floor", (0.020, 0.019, 0.018), 0.0, 0.85, spec=0.2),
        "gold": simple("gold", (1.0, 0.74, 0.36), 1.0, 0.18),
        "plugbrown": simple("plugbrown", (0.055, 0.028, 0.014), 0.0, 0.34, spec=0.45, coat=0.2),
        "tweed": tweed_mat(),
    }
    return M


def box(name, size, loc, material, bevel=0.0, seg=4, rot=(0, 0, 0)):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    ob.scale = size
    ob.location = loc
    ob.rotation_euler = rot
    if bevel:
        m = ob.modifiers.new("bev", "BEVEL")
        m.width, m.segments, m.limit_method = bevel, seg, "ANGLE"
        m.use_clamp_overlap = True
        for p in me.polygons:
            p.use_smooth = True
    me.materials.append(material)
    return ob


def prism(name, radii, z0, z1, loc, material, taper=1.0, bevel=0.0, seg=3, smooth=True, rot_z=0.0):
    """closed prism over a polygon whose vertex radii are given (alternating radii -> knurling)"""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    n = len(radii)
    bot = [bm.verts.new((r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z0)) for i, r in enumerate(radii)]
    top = [bm.verts.new((v.co.x * taper, v.co.y * taper, z1)) for v in bot]
    bm.faces.new(list(reversed(bot)))
    bm.faces.new(top)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bot[i], bot[j], top[j], top[i]))
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    ob.location = loc
    ob.rotation_euler.z = rot_z
    if bevel:
        m = ob.modifiers.new("bev", "BEVEL")
        m.width, m.segments, m.limit_method = bevel, seg, "ANGLE"
        m.use_clamp_overlap = True
    if smooth:
        for p in me.polygons:
            p.use_smooth = True
    if material:
        me.materials.append(material)
    return ob


def cyl(name, r, z0, z1, loc, material, n=64, bevel=0.0, taper=1.0):
    return prism(name, [r] * n, z0, z1, loc, material, taper, bevel, 4)


def rrect(x0, y0, x1, y1, r, seg=10):
    pts = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for i in range(seg + 1):
            a = math.radians(a0 + 90 * i / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def text(body, x, y, size, M, font, align="CENTER", valign="CENTER", z=None, spacing=1.0, offset=0.0,
         name="txt", alternate=False):
    cu = bpy.data.curves.new(name, "FONT")
    cu.body = body
    cu.font = font
    cu.size = size
    cu.align_x = align
    cu.align_y = valign
    cu.space_character = spacing
    cu.offset = offset
    cu.extrude = 0.0 if alternate else 0.0008   # side walls of overlapping script letters showed as dark specks
    ob = link(bpy.data.objects.new(name, cu))
    ob.location = (x, y, (PZ if z is None else z) + 0.0012)
    cu.materials.append(M["paint"])
    if alternate:
        # Curve fill is computed per material: alternating the material slot from letter to letter
        # stops overlapping script letters from cancelling each other out (black gaps).
        cu.materials.append(M["paint2"])
        for i in range(len(body)):
            cu.body_format[i].material_index = i % 2
    return ob


def raster_logo(key, x, y, M):
    """plane carrying a FreeType-rendered logo line (see make_logo_png.py); (x, y) = baseline start"""
    d = os.path.join(HERE, "render_logo")
    meta = json.load(open(os.path.join(d, "logo.json")))
    ppi, m = meta["ppi"], meta[key]
    w, h = m["w"] / ppi, m["h"] / ppi
    cx = x - m["ox"] / ppi + w / 2
    cy = y + m["oy"] / ppi - h / 2
    bpy.ops.mesh.primitive_plane_add(size=1, location=(cx, cy, PZ + 0.0015))
    ob = bpy.context.active_object
    ob.name = key
    ob.scale = (w, h, 1)
    mt, nt, b = new_mat("logo_" + key)
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(os.path.join(d, key + ".png"))
    img.interpolation = "Cubic"
    b.inputs["Base Color"].default_value = (0.82, 0.80, 0.74, 1)
    b.inputs["Roughness"].default_value = 0.55
    nt.links.new(img.outputs["Alpha"], b.inputs["Alpha"])
    ob.data.materials.append(mt)
    return ob


def screw(x, y, z, r, M, rot=0.4, mat_key="nickel"):
    cyl("screw", r, z, z + 0.32 * r, (x, y, 0), M[mat_key], 32, bevel=0.3 * r)
    for a in (0.0, math.pi / 2):
        box("slot", (1.5 * r, 0.22 * r, 0.25 * r), (x, y, z + 0.33 * r), M["hole"], rot=(0, 0, rot + a))


# ------------------------------------------------------------------------------------------------
# cabinet parts
# ------------------------------------------------------------------------------------------------
def cabinet(M):
    w, d, h, er = L.CAB["w"], L.CAB["d"], L.CAB["h"], L.CAB["edge_r"]
    p = L.PANEL_IN
    cu = bpy.data.curves.new("cab", "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = h / 2 - er
    cu.bevel_depth = er
    cu.bevel_resolution = 8

    def add(pts):
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for i, (px, py) in enumerate(pts):
            sp.points[i].co = (px, py, 0.0, 1.0)
        sp.use_cyclic_u = True

    # the bevel grows the outline outwards (and the hole inwards) by er: compensate
    add(rrect(-w / 2 + er, er, w / 2 - er, d - er, 0.55))
    hole = rrect(p["x0"] - er, p["y0"] - er, p["x1"] + er, p["y1"] + er, 0.3 + er)
    add(list(reversed(hole)))
    ob = link(bpy.data.objects.new("cabinet", cu))
    ob.location.z = -h / 2
    cu.materials.append(M["tolex"])
    # recess floor: the chassis panel
    me = bpy.data.meshes.new("panel")
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, PZ)) for x, y in rrect(p["x0"] - 0.05, p["y0"] - 0.05, p["x1"] + 0.05, p["y1"] + 0.05, 0.3)]
    bm.faces.new(vs)
    bm.to_mesh(me)
    bm.free()
    pan = link(bpy.data.objects.new("panel", me))
    me.materials.append(M["panel"])
    # bright chassis lip along the front edge of the panel
    box("lip", (p["x1"] - p["x0"] - 0.5, 0.12, 0.05), (0, p["y0"] + 0.06, PZ + 0.02), M["alu"], bevel=0.02)
    return ob


def handle(M):
    cy = 5.05
    length, width, thick = 6.4, 1.05, 0.22
    nu = 90
    prof = []
    for i in range(28):
        a = 2 * math.pi * i / 28
        px = math.copysign(abs(math.cos(a)) ** 0.3, math.cos(a)) * width / 2
        pz = math.copysign(abs(math.sin(a)) ** 0.55, math.sin(a)) * thick / 2
        prof.append((px, pz))
    me = bpy.data.meshes.new("strap")
    bm = bmesh.new()
    rows = []
    for k in range(nu + 1):
        t = k / nu
        x = (t - 0.5) * length
        arch = 0.55 * math.sin(math.pi * t) ** 0.7
        # slight sag of the leather sideways
        rows.append([bm.verts.new((x, cy + py + 0.04 * math.sin(math.pi * t), arch + pz + thick / 2 + 0.02))
                     for py, pz in prof])
    for k in range(nu):
        for i in range(len(prof)):
            j = (i + 1) % len(prof)
            bm.faces.new((rows[k][i], rows[k][j], rows[k + 1][j], rows[k + 1][i]))
    bm.faces.new(list(reversed(rows[0])))
    bm.faces.new(rows[-1])
    bm.to_mesh(me)
    bm.free()
    strap = link(bpy.data.objects.new("strap", me))
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(M["leather"])
    # saddle stitching along both edges of the top face
    step = 0.16
    n = int(length * 0.80 / step)
    for side in (-1, 1):
        for k in range(n):
            x = -length * 0.40 + k * step + step / 2
            t = x / length + 0.5
            arch = 0.55 * math.sin(math.pi * t) ** 0.7
            slope = 0.55 * 0.7 * math.pi / length * math.cos(math.pi * t) * max(math.sin(math.pi * t), 1e-3) ** -0.3
            box("stitch", (0.095, 0.026, 0.02), (x, cy + side * (width / 2 - 0.11) + 0.04 * math.sin(math.pi * t),
                                                  arch + thick + 0.025), M["thread"], rot=(0, -math.atan(slope), 0))
    # nickel 'dog bone' end caps over the strap ends, two screws each
    for side in (-1, 1):
        bx = side * (length / 2 - 0.15)
        cap = box("cap", (0.62, 1.28, 0.34), (bx, cy, 0.12), M["nickel"], bevel=0.165, seg=10)
        for dy in (-0.38, 0.38):
            screw(bx, cy + dy, 0.27, 0.085, M, rot=0.3 + dy, mat_key="chrome")
    return strap


def toggle_switch(x, y, on, M):
    cyl("sw_washer", 0.30, PZ, PZ + 0.02, (x, y, 0), M["chrome"], 48, bevel=0.006)
    prism("sw_nut", [0.24] * 6, PZ + 0.02, PZ + 0.11, (x, y, 0), M["chrome"], bevel=0.02, smooth=False,
          rot_z=math.radians(30))
    cyl("sw_bush", 0.15, PZ + 0.11, PZ + 0.22, (x, y, 0), M["chrome"], 48, bevel=0.02)
    piv = link(bpy.data.objects.new("sw_piv", None))
    piv.location = (x, y, PZ + 0.2)
    lev = cyl("sw_lever", 0.045, 0.0, 0.58, (0, 0, 0), M["chrome"], 32, taper=1.7)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.085, location=(0, 0, 0.6))
    tip = bpy.context.active_object
    tip.scale.z = 1.25
    tip.data.materials.append(M["chrome"])
    for p in tip.data.polygons:
        p.use_smooth = True
    lev.parent = piv
    tip.parent = piv
    # bat lever tilts towards the viewer (front, -y) for ON, back for OFF
    piv.rotation_euler.x = math.radians(62 if on else -40)


def jewel(x, y, on, M):
    r = 0.36
    prism("jw_nut", [r * 1.35] * 6, PZ, PZ + 0.07, (x, y, 0), M["chrome"], bevel=0.015, smooth=False)
    bpy.ops.mesh.primitive_torus_add(major_radius=r * 1.05, minor_radius=r * 0.2, location=(x, y, PZ + 0.13),
                                     major_segments=64, minor_segments=16)
    bez = bpy.context.active_object
    bez.data.materials.append(M["chrome"])
    for p in bez.data.polygons:
        p.use_smooth = True
    bpy.ops.mesh.primitive_uv_sphere_add(segments=14, ring_count=8, radius=r * 0.97, location=(x, y, PZ + 0.07))
    dome = bpy.context.active_object
    dome.scale.z = 1.0
    bm = bmesh.new()
    bm.from_mesh(dome.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -0.01], context="VERTS")
    bm.to_mesh(dome.data)
    bm.free()
    g, nt, b = new_mat("ruby_" + ("on" if on else "off"))
    b.inputs["Base Color"].default_value = (0.55, 0.008, 0.006, 1)
    b.inputs["Roughness"].default_value = 0.03
    b.inputs["Transmission Weight"].default_value = 0.8
    b.inputs["IOR"].default_value = 1.55
    if on:
        # subdued: deep ruby with a warm glow from the bulb behind it, not a flat signal red
        b.inputs["Emission Color"].default_value = (0.85, 0.07, 0.03, 1)
        b.inputs["Emission Strength"].default_value = 0.1
    dome.data.materials.append(g)
    cyl("jw_back", r * 0.95, PZ, PZ + 0.06, (x, y, 0),
        simple("lampback_off", (0.02, 0.0, 0.0), 0.0, 0.5), 48)
    if on:
        # small warm bulb in the centre, so the rim of the jewel stays dark ruby
        cyl("jw_bulb", r * 0.5, PZ + 0.06, PZ + 0.075, (x, y, 0),
            simple("lampbulb_on", (0.6, 0.18, 0.06), 0.0, 0.5, emit=(1.0, 0.4, 0.16), emit_strength=0.42), 48)
    if on:
        # the lamp throws a little red light onto the plate
        ld = bpy.data.lights.new("jewel_light", "POINT")
        ld.energy = 0.9
        ld.color = (1.0, 0.3, 0.16)
        ld.shadow_soft_size = 0.2
        lo = link(bpy.data.objects.new("jewel_light", ld))
        lo.location = (x, y, PZ + 0.45)


def fuse_holder(x, y, M):
    prism("fz_nut", [0.27] * 6, PZ, PZ + 0.08, (x, y, 0), M["chrome"], bevel=0.015, smooth=False)
    radii = [0.21 if i % 2 == 0 else 0.195 for i in range(56)]
    prism("fz_cap", radii, PZ + 0.08, PZ + 0.42, (x, y, 0), M["bakelite"], taper=0.93, bevel=0.03)
    box("fz_slot", (0.26, 0.04, 0.03), (x, y, PZ + 0.425), M["hole"], rot=(0, 0, 0.5))


def tweed_mat():
    """woven tweed cable jacket: tan threads with dark brown diagonal twill, needs the tube UVs"""
    m, nt, b = new_mat("tweed")
    uv = nt.nodes.new("ShaderNodeUVMap")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uv.outputs["UV"], sep.inputs[0])

    def stripe(sign):
        # sin(2pi * (u*a + sign*v*b))
        m1 = nt.nodes.new("ShaderNodeMath"); m1.operation = "MULTIPLY"
        nt.links.new(sep.outputs["X"], m1.inputs[0]); m1.inputs[1].default_value = 22.0
        m2 = nt.nodes.new("ShaderNodeMath"); m2.operation = "MULTIPLY_ADD"
        nt.links.new(sep.outputs["Y"], m2.inputs[0]); m2.inputs[1].default_value = 12.0 * sign
        nt.links.new(m1.outputs[0], m2.inputs[2])
        m3 = nt.nodes.new("ShaderNodeMath"); m3.operation = "MULTIPLY"
        nt.links.new(m2.outputs[0], m3.inputs[0]); m3.inputs[1].default_value = 2 * math.pi
        m4 = nt.nodes.new("ShaderNodeMath"); m4.operation = "SINE"
        nt.links.new(m3.outputs[0], m4.inputs[0])
        return m4
    s1, s2 = stripe(1.0), stripe(-1.0)
    # dark brown twill where one thread family is on top
    dark = nt.nodes.new("ShaderNodeMath"); dark.operation = "GREATER_THAN"
    nt.links.new(s1.outputs[0], dark.inputs[0]); dark.inputs[1].default_value = 0.30
    col = node(nt, "ShaderNodeMix")
    col.data_type = "RGBA"
    nt.links.new(dark.outputs[0], col.inputs["Factor"])
    col.inputs["A"].default_value = (0.60, 0.45, 0.20, 1)
    col.inputs["B"].default_value = (0.13, 0.075, 0.035, 1)
    nt.links.new(col.outputs["Result"], b.inputs["Base Color"])
    h = nt.nodes.new("ShaderNodeMath"); h.operation = "MAXIMUM"
    nt.links.new(s1.outputs[0], h.inputs[0]); nt.links.new(s2.outputs[0], h.inputs[1])
    bump = node(nt, "ShaderNodeBump", Strength=0.6, Distance=0.01)
    nt.links.new(h.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Roughness"].default_value = 0.75
    b.inputs["Sheen Weight"].default_value = 0.3
    return m


def tube(name, pts, radius, material, samples=220, ring=20):
    """sweep a circle along a Catmull-Rom spline through pts, with UVs (u = length in inches, v = around)"""
    P = [Vector(p) for p in pts]
    P = [P[0] + (P[0] - P[1])] + P + [P[-1] + (P[-1] - P[-2])]
    path = []
    segs = len(P) - 3
    for i in range(samples + 1):
        t = i / samples * segs
        k = min(int(t), segs - 1)
        u = t - k
        p0, p1, p2, p3 = P[k], P[k + 1], P[k + 2], P[k + 3]
        path.append(0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u
                           + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u))
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    tang = (path[1] - path[0]).normalized()
    nrm = tang.orthogonal().normalized()
    rings, lens, L_acc = [], [], 0.0
    for i, c in enumerate(path):
        if i > 0:
            L_acc += (path[i] - path[i - 1]).length
            t_new = (path[min(i + 1, len(path) - 1)] - path[i - 1]).normalized()
            # parallel transport of the normal
            nrm = (nrm - t_new * nrm.dot(t_new)).normalized()
            tang = t_new
        bin_ = tang.cross(nrm)
        rings.append([bm.verts.new(c + radius * (math.cos(2 * math.pi * j / ring) * nrm
                                                 + math.sin(2 * math.pi * j / ring) * bin_)) for j in range(ring)])
        lens.append(L_acc)
    for i in range(len(rings) - 1):
        for j in range(ring):
            j2 = (j + 1) % ring
            f = bm.faces.new((rings[i][j], rings[i][j2], rings[i + 1][j2], rings[i + 1][j]))
            for lp, (ii, jj) in zip(f.loops, ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j))):
                lp[uvl].uv = (lens[ii], jj / ring)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(material)
    return ob


def jack_with_cable(x, y, M, bend_side):
    cyl("jk_washer", 0.33, PZ, PZ + 0.02, (x, y, 0), M["chrome"], 48, bevel=0.006)
    prism("jk_nut", [0.27] * 6, PZ + 0.02, PZ + 0.12, (x, y, 0), M["chrome"], bevel=0.02, smooth=False,
          rot_z=math.radians(12))
    # straight plug like a vintage tweed instrument cable: gold sleeve, dark brown moulded body
    z = PZ + 0.12
    cyl("pl_gold", 0.15, z, z + 0.10, (x, y, 0), M["gold"], 48, bevel=0.015)
    cyl("pl_ring", 0.21, z + 0.10, z + 0.16, (x, y, 0), M["gold"], 64, bevel=0.02)
    cyl("pl_body", 0.215, z + 0.16, z + 0.80, (x, y, 0), M["plugbrown"], 64, bevel=0.05, taper=0.86)
    cyl("pl_boot", 0.17, z + 0.80, z + 1.10, (x, y, 0), M["plugbrown"], 48, bevel=0.04, taper=0.72)
    top = z + 1.06
    pts = [
        (x, y, top - 0.05),
        (x, y, top + 0.12),
        (x + 0.30 * bend_side, y - 0.45, top + 0.02),
        (x + 0.55 * bend_side, y - 1.1, 0.55),
        (x + 0.62 * bend_side, -0.24, 0.22),
        (x + 0.66 * bend_side, -0.36, -1.2),
        (x + 0.68 * bend_side, -0.32, -5.0),
    ]
    tube("cable", pts, 0.11, M["tweed"])


def silkscreen(M, fonts):
    sans, script = fonts["sans"], fonts["script"]
    k = L.KNOB_IN
    for name in ("DWELL", "MIXER", "TONE"):
        cx = L.IN_X[name]
        for i in range(10):
            a = math.radians(L.SWEEP_START_DEG + L.SWEEP_DEG * i / 9.0)
            text(str(i + 1), cx + k["num_r"] * math.sin(a), k["y"] + k["num_r"] * math.cos(a), 0.2, M, sans)
        text(name, cx, k["y"] - 0.98, 0.21, M, sans, spacing=1.25)
    for name in ("INPUT", "OUTPUT"):
        text(name, L.IN_X[name], k["y"] - 0.98, 0.21, M, sans, spacing=1.25)
    sx = L.IN_X["switch"]
    text("OFF", sx, k["y"] + 0.66, 0.19, M, sans, spacing=1.2)
    text("ON", sx, k["y"] - 0.70, 0.19, M, sans, spacing=1.2)
    text("3/4 AMP.", L.IN_X["fuse"], k["y"] - 0.70, 0.17, M, sans, spacing=1.1)
    lx = L.IN_X["logo"]
    raster_logo("logo1", lx, 2.30, M)
    raster_logo("logo2", lx + 0.50, 1.52, M)
    text("UNIT  6G15", lx + 2.15, 1.14, 0.16, M, sans, spacing=1.6, name="logo3")
    # tapering swoosh from the end of 'Reverb' back underneath it
    cu = bpy.data.curves.new("swoosh", "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("BEZIER")
    pts = [(lx + 3.30, 1.70), (lx + 2.80, 1.37), (lx + 1.40, 1.32), (lx + 0.35, 1.47)]
    sp.bezier_points.add(len(pts) - 1)
    for bp, (px, py), r in zip(sp.bezier_points, pts, (0.5, 1.0, 0.7, 0.1)):
        bp.co = (px, py, PZ + 0.0012)
        bp.radius = r
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    cu.bevel_depth = 0.032
    cu.bevel_resolution = 2
    sw = link(bpy.data.objects.new("swoosh", cu))
    sw.scale.z = 0.05
    sw.location.z = PZ * (1 - 0.05)  # keep it on the plate despite the z-scale
    cu.materials.append(M["paint"])


def floor(M):
    bpy.ops.mesh.primitive_plane_add(size=80, location=(0, 10, -L.CAB["h"]))
    f = bpy.context.active_object
    f.data.materials.append(M["floor"])


# ------------------------------------------------------------------------------------------------
# lighting / camera
# ------------------------------------------------------------------------------------------------
def lights():
    s = sc()
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 4.2
    sun.angle = math.radians(14)
    sun.color = (1.0, 0.97, 0.92)
    so = link(bpy.data.objects.new("sun", sun))
    so.rotation_euler = Vector((0.45, 0.55, -1.0)).normalized().to_track_quat("-Z", "Y").to_euler()
    area = bpy.data.lights.new("key", "AREA")
    area.energy = 900
    area.size = 8
    area.color = (1.0, 0.95, 0.88)
    ao = link(bpy.data.objects.new("key", area))
    ao.location = (-9, -6, 12)
    ao.rotation_euler = (Vector((0, 3, 0)) - ao.location).normalized().to_track_quat("-Z", "Y").to_euler()
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    nt = w.node_tree
    bg = nt.nodes["Background"]
    # dim gradient environment: brighter above, dark below -> chrome reads as chrome
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Generated"], sep.inputs[0])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.45
    ramp.color_ramp.elements[0].color = (0.02, 0.02, 0.02, 1)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (0.55, 0.54, 0.52, 1)
    nt.links.new(sep.outputs["Z"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
    bg.inputs["Strength"].default_value = 0.45
    s.world = w
    # softboxes only seen in reflections
    for name, loc, size, strength in (("box_a", (-7, -9, 9), (10, 2.5), 5.0), ("box_b", (8, -7, 6), (6, 1.5), 1.5)):
        em = bpy.data.materials.new(name)
        em.use_nodes = True
        ent = em.node_tree
        for n in list(ent.nodes):
            if n.type != "OUTPUT_MATERIAL":
                ent.nodes.remove(n)
        e = ent.nodes.new("ShaderNodeEmission")
        e.inputs["Strength"].default_value = strength
        ent.links.new(e.outputs[0], ent.nodes["Material Output"].inputs["Surface"])
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=loc)
        bx = bpy.context.active_object
        bx.scale = (size[0], size[1], 1)
        bx.rotation_euler = (Vector((0, 2, 0)) - Vector(loc)).normalized().to_track_quat("Z", "Y").to_euler()
        bx.data.materials.append(em)
        bx.visible_camera = False
        bx.visible_shadow = False
        bx.visible_diffuse = False


def camera(center, width_in, res_x, res_y, transparent):
    s = sc()
    cd = bpy.data.cameras.new("cam")
    cd.type = "ORTHO"
    cd.ortho_scale = width_in
    cd.clip_end = 200
    cam = link(bpy.data.objects.new("cam", cd))
    cam.location = Vector(center) - VIEW_DIR * 40
    cam.rotation_euler = (TILT, 0, 0)
    s.camera = cam
    s.render.engine = "CYCLES"
    s.cycles.samples = SAMPLES
    s.cycles.use_denoising = True
    s.render.film_transparent = transparent
    s.render.resolution_x = res_x
    s.render.resolution_y = res_y
    s.render.resolution_percentage = 100
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    s.view_settings.view_transform = "Standard"
    s.view_settings.look = "None"
    return cam


def cab_camera():
    # back top edge 0.30 in below the top of the image
    v_top = L.CAB["d"] * math.cos(TILT) + 0.30
    v_mid = v_top - SCENE_H_IN / 2
    center = CAM_UP * v_mid
    return camera(center, SCENE_W_IN, L.W * L.SCALE, L.CAB_H * L.SCALE, False)


def project(cam, co):
    s = sc()
    v = world_to_camera_view(s, cam, Vector(co))
    return (v.x * L.W, (1.0 - v.y) * L.CAB_H)


# ------------------------------------------------------------------------------------------------
# jobs
# ------------------------------------------------------------------------------------------------
def build_cabinet(theme, on, fonts):
    reset_scene()
    M = mats(theme)
    lights()
    floor(M)
    cabinet(M)
    handle(M)
    k = L.KNOB_IN
    toggle_switch(L.IN_X["switch"], k["y"] + 0.05, on, M)
    fuse_holder(L.IN_X["fuse"], k["y"] + 0.05, M)
    jewel(L.IN_X["jewel"], k["y"] + 0.05, on, M)
    jack_with_cable(L.IN_X["INPUT"], k["y"], M, 1)
    jack_with_cable(L.IN_X["OUTPUT"], k["y"], M, 1)
    silkscreen(M, fonts)
    for sx in (-8.45, 8.45):
        screw(sx, 2.1, 0.0, 0.11, M)
        screw(sx, L.CAB["d"] - 0.6, 0.0, 0.11, M)
    cam = cab_camera()
    return cam


def export_layout(cam):
    bpy.context.view_layer.update()
    k = L.KNOB_IN
    out = {"knobs": {}, "hit_r": k["r"] * L.PX_PER_IN}
    for name in ("DWELL", "MIXER", "TONE"):
        out["knobs"][name] = project(cam, (L.IN_X[name], k["y"], PZ))
    out["switch"] = project(cam, (L.IN_X["switch"], k["y"] + 0.05, PZ + 0.25))
    out["jewel"] = project(cam, (L.IN_X["jewel"], k["y"] + 0.05, PZ + 0.1))
    with open(os.path.join(OUT, "cabinet_layout.json"), "w") as f:
        json.dump(out, f, indent=1)
    print("layout", out)


def render_to(name):
    sc().render.filepath = os.path.join(OUT, name)
    bpy.ops.render.render(write_still=True)


def knob_strip(theme):
    """8x8 filmstrip of the knob turning through the 300 degree sweep, shadow included"""
    reset_scene()
    M = mats(None)
    lights()
    bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
    bpy.context.active_object.is_shadow_catcher = True
    k = L.KNOB_IN
    r, h = k["r"], k["h"]
    if theme == "brown":
        kmat = simple("knob", (0.045, 0.021, 0.011), 0.0, 0.36, spec=0.4, coat=0.15)
    else:
        kmat = simple("knob", (0.76, 0.70, 0.56), 0.0, 0.36, spec=0.4, coat=0.15)
    piv = link(bpy.data.objects.new("piv", None))
    teeth = 64
    radii = [r if i % 2 == 0 else r * 0.955 for i in range(teeth * 2)]
    skirt = prism("skirt", radii, 0.0, h * 0.86, (0, 0, 0), kmat, taper=0.93, bevel=0.006, seg=2)
    top = cyl("top", r * 0.90, h * 0.84, h, (0, 0, 0), kmat, 128, bevel=0.06)
    paint = simple("ptr", (0.90, 0.88, 0.82), 0.0, 0.45) if theme == "brown" else simple("ptr", (0.04, 0.03, 0.025), 0.0, 0.45)
    ptr = box("pointer", (0.055, r * 0.72, 0.006), (0, r * 0.46, h + 0.003), paint)
    for o in (skirt, top, ptr):
        o.parent = piv
    canvas_in = L.KNOB_CANVAS / L.PX_PER_IN
    n = L.KNOB_GRID
    px = L.KNOB_CANVAS * L.SCALE
    camera((0, 0, 0), canvas_in, px, px, True)
    import numpy as np
    sheet = np.zeros((px * n, px * n, 4), dtype=np.float32)
    tmp = os.path.join(OUT, "_frame_%s.png" % theme)
    for f in range(L.KNOB_FRAMES):
        theta = L.SWEEP_START_DEG + L.SWEEP_DEG * f / (L.KNOB_FRAMES - 1)
        piv.rotation_euler.z = -math.radians(theta)
        sc().render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = bpy.data.images.load(tmp, check_existing=False)
        a = np.array(img.pixels[:], dtype=np.float32).reshape(px, px, 4)[::-1]
        bpy.data.images.remove(img)
        row, col = divmod(f, n)
        sheet[row * px:(row + 1) * px, col * px:(col + 1) * px] = a
    out = bpy.data.images.new("strip", px * n, px * n, alpha=True)
    out.pixels[:] = sheet[::-1].ravel()
    out.filepath_raw = os.path.join(OUT, "knobs_%s.png" % theme)
    out.file_format = "PNG"
    out.save()
    os.remove(tmp)


def main():
    fonts = {"script": bpy.data.fonts.load(FONT_SCRIPT), "sans": bpy.data.fonts.load(FONT_SANS)}
    if JOB.startswith("cab_"):
        theme = JOB[4:]
        for on in (True, False):
            cam = build_cabinet(theme, on, fonts)
            if on:
                export_layout(cam)
            render_to("cab_%s_%s.png" % (theme, "on" if on else "off"))
    elif JOB.startswith("knobs_"):
        knob_strip(JOB[6:])
    elif JOB == "test":
        cam = build_cabinet("brown", True, fonts)
        export_layout(cam)
        render_to("cab_test.png")
    print("done", JOB)


main()
