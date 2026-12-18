# Blender Reverb 63 - artwork pipeline
# Copyright (C) 2026 Vintage63 and contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Renders the GUI artwork for "Blender Reverb Unit 6G15" in Blender (Cycles), top-down orthographic.
# Run: blender -b --factory-startup -P make_gui_blender.py -- <out_dir> <job> [samples]
#   job = bg_brown | bg_blonde | sprites | all
# Outputs (2x resolution): bg_<theme>.png (880x624 logical), knob_brown.png, knob_cream.png,
# jewel_on.png, jewel_off.png, switch_on.png, switch_off.png, fuse.png
import bpy, bmesh, math, os, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import layout as L

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(HERE, "render")
JOB = argv[1] if len(argv) > 1 else "all"
SAMPLES = int(argv[2]) if len(argv) > 2 else 96
os.makedirs(OUT, exist_ok=True)

FONT_SCRIPT = os.path.join(HERE, "fonts", "Yellowtail-Regular.ttf")
FONT_SANS = os.path.join(HERE, "fonts", "Oswald.ttf")
U = 0.01  # blender units per logical pixel


def P(x, y, z=0.0):
    return Vector((x * U, -y * U, z))


# ------------------------------------------------------------------------------------------------
# scene helpers
# ------------------------------------------------------------------------------------------------
def reset_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.curves, bpy.data.materials, bpy.data.lights, bpy.data.cameras):
        for d in list(coll):
            coll.remove(d)


def scene():
    return bpy.context.scene


def link(obj):
    scene().collection.objects.link(obj)
    return obj


_mats = {}


def mat(name, color, metallic=0.0, rough=0.5, emit=None, emit_strength=0.0, aniso=0.0, coat=0.0,
        bump=None, sheen=0.0, spec=0.5):
    key = name
    if key in _mats:
        return _mats[key]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = rough
    if "Specular IOR Level" in b.inputs:
        b.inputs["Specular IOR Level"].default_value = spec
    if aniso and "Anisotropic" in b.inputs:
        b.inputs["Anisotropic"].default_value = aniso
    if coat and "Coat Weight" in b.inputs:
        b.inputs["Coat Weight"].default_value = coat
        b.inputs["Coat Roughness"].default_value = 0.15
    if sheen and "Sheen Weight" in b.inputs:
        b.inputs["Sheen Weight"].default_value = sheen
    if emit is not None:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = emit_strength
    if bump:
        bump(nt, b)
    _mats[key] = m
    return m


def bump_tolex(scale_cells, strength, color_lo, color_hi):
    """pebbled vinyl grain: voronoi cells + fine noise, slight colour mottling"""
    def f(nt, b):
        tc = nt.nodes.new("ShaderNodeTexCoord")
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = "SMOOTH_F1" if hasattr(vor, "feature") else vor.feature
        vor.inputs["Scale"].default_value = scale_cells
        if "Randomness" in vor.inputs:
            vor.inputs["Randomness"].default_value = 1.0
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = scale_cells * 2.6
        noise.inputs["Detail"].default_value = 6.0
        mottle = nt.nodes.new("ShaderNodeTexNoise")
        mottle.inputs["Scale"].default_value = 6.0
        mottle.inputs["Detail"].default_value = 3.0
        nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])
        nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
        nt.links.new(tc.outputs["Object"], mottle.inputs["Vector"])
        mix = nt.nodes.new("ShaderNodeMath")
        mix.operation = "MULTIPLY_ADD"
        nt.links.new(noise.outputs["Fac"], mix.inputs[0])
        mix.inputs[1].default_value = 0.35
        nt.links.new(vor.outputs["Distance"], mix.inputs[2])
        bmp = nt.nodes.new("ShaderNodeBump")
        bmp.inputs["Strength"].default_value = strength
        bmp.inputs["Distance"].default_value = 0.01
        nt.links.new(mix.outputs[0], bmp.inputs["Height"])
        nt.links.new(bmp.outputs["Normal"], b.inputs["Normal"])
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].color = (*color_lo, 1)
        ramp.color_ramp.elements[1].color = (*color_hi, 1)
        # cells: the high points of the grain are a little lighter (worn tops)
        cmix = nt.nodes.new("ShaderNodeMath")
        cmix.operation = "MULTIPLY_ADD"
        nt.links.new(mottle.outputs["Fac"], cmix.inputs[0])
        cmix.inputs[1].default_value = 0.7
        nt.links.new(vor.outputs["Distance"], cmix.inputs[2])
        clamp = nt.nodes.new("ShaderNodeMapRange")
        clamp.inputs["From Min"].default_value = 0.25
        clamp.inputs["From Max"].default_value = 1.15
        nt.links.new(cmix.outputs[0], clamp.inputs["Value"])
        nt.links.new(clamp.outputs["Result"], ramp.inputs["Fac"])
        nt.links.new(ramp.outputs["Color"], b.inputs["Base Color"])
    return f


def bump_fine(scale, strength):
    def f(nt, b):
        tc = nt.nodes.new("ShaderNodeTexCoord")
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = scale
        noise.inputs["Detail"].default_value = 8.0
        nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
        bmp = nt.nodes.new("ShaderNodeBump")
        bmp.inputs["Strength"].default_value = strength
        bmp.inputs["Distance"].default_value = 0.005
        nt.links.new(noise.outputs["Fac"], bmp.inputs["Height"])
        nt.links.new(bmp.outputs["Normal"], b.inputs["Normal"])
    return f


def bump_brushed(strength):
    """horizontal brushing for aluminium"""
    def f(nt, b):
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (2.0, 400.0, 1.0)
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 3.0
        noise.inputs["Detail"].default_value = 10.0
        nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], noise.inputs["Vector"])
        bmp = nt.nodes.new("ShaderNodeBump")
        bmp.inputs["Strength"].default_value = strength
        bmp.inputs["Distance"].default_value = 0.002
        nt.links.new(noise.outputs["Fac"], bmp.inputs["Height"])
        nt.links.new(bmp.outputs["Normal"], b.inputs["Normal"])
    return f


def rrect_pts(x, y, w, h, r, seg=8):
    """rounded rectangle in logical px -> list of blender (x, y) points, counter-clockwise"""
    pts = []
    corners = [(x + w - r, y + r, -90), (x + r, y + r, 180 + 90), (x + r, y + h - r, 90 + 90), (x + w - r, y + h - r, 0 + 90)]
    # go around: top-right, top-left, bottom-left, bottom-right in screen space
    centers = [(x + w - r, y + r, 0), (x + r, y + r, 90), (x + r, y + h - r, 180), (x + w - r, y + h - r, 270)]
    for cx, cy, a0 in centers:
        for i in range(seg + 1):
            a = math.radians(a0 + 90 * i / seg)
            px = cx + r * math.cos(a)
            py = cy - r * math.sin(a)
            pts.append((px * U, -py * U))
    return pts


def plate(name, outer, holes, z_top, thick, material, bevel=0.0, radius=6.0, hole_radius=5.0):
    """flat extruded 2D shape with rounded rectangle holes; top face at z_top"""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = thick / 2.0
    cu.bevel_depth = bevel
    cu.bevel_resolution = 5

    def add(pts):
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for i, (px, py) in enumerate(pts):
            sp.points[i].co = (px, py, 0.0, 1.0)
        sp.use_cyclic_u = True

    add(rrect_pts(*outer, radius))
    for h in holes:
        r = h[4] if len(h) > 4 else hole_radius
        add(list(reversed(rrect_pts(h[0], h[1], h[2], h[3], r))))
    ob = link(bpy.data.objects.new(name, cu))
    ob.location.z = z_top - thick / 2.0 - bevel
    cu.materials.append(material)
    return ob


def text(body, x, y, size, material, font, align="CENTER", valign="CENTER", z=0.0, spacing=1.0,
         offset=0.0, extrude=0.0004, name="txt"):
    cu = bpy.data.curves.new(name, "FONT")
    cu.body = body
    cu.font = font
    cu.size = size * U
    cu.align_x = align
    cu.align_y = valign
    cu.space_character = spacing
    cu.offset = offset * U
    cu.extrude = extrude
    ob = link(bpy.data.objects.new(name, cu))
    ob.location = P(x, y, z)
    cu.materials.append(material)
    return ob


def ring_mesh(name, radii, z0, z1, r_top_scale=1.0):
    """closed prism over a polygon whose vertices alternate through radii (knurling); optional taper"""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    n = len(radii)
    bot = [bm.verts.new((r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z0)) for i, r in enumerate(radii)]
    top = [bm.verts.new((v.co.x * r_top_scale, v.co.y * r_top_scale, z1)) for v in bot]
    bm.faces.new(list(reversed(bot)))
    bm.faces.new(top)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bot[i], bot[j], top[j], top[i]))
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


def cyl(name, r, z0, z1, n=64, material=None, bevel=0.0, taper=1.0):
    ob = ring_mesh(name, [r] * n, z0, z1, taper)
    if bevel:
        m = ob.modifiers.new("bev", "BEVEL")
        m.width, m.segments, m.limit_method = bevel, 4, "ANGLE"
    for p in ob.data.polygons:
        p.use_smooth = True
    if material:
        ob.data.materials.append(material)
    return ob


def smooth(ob, angle=40):
    for p in ob.data.polygons:
        p.use_smooth = True
    try:
        ob.modifiers.new("autosmooth", "NODES")
        ob.modifiers.remove(ob.modifiers[-1])
    except Exception:
        pass
    return ob


def setup_render(res_x, res_y, ortho, center, transparent):
    sc = scene()
    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = ortho
    cam_data.clip_end = 100
    cam = link(bpy.data.objects.new("cam", cam_data))
    cam.location = (center[0], center[1], 20)
    sc.camera = cam
    sc.render.engine = "CYCLES"
    sc.cycles.samples = SAMPLES
    sc.cycles.use_denoising = True
    sc.render.film_transparent = transparent
    sc.render.resolution_x = res_x
    sc.render.resolution_y = res_y
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    sc.view_settings.exposure = 0.0
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dev_type in ("OPTIX", "CUDA", "HIP", "ONEAPI"):
            try:
                prefs.compute_device_type = dev_type
                prefs.get_devices()
                gpus = [d for d in prefs.devices if d.type == dev_type]
                if gpus:
                    for d in prefs.devices:
                        d.use = d.type == dev_type
                    sc.cycles.device = "GPU"
                    print("render device", dev_type)
                    break
            except Exception:
                continue
    except Exception as e:
        print("gpu setup failed", e)


def lights():
    sc = scene()
    sun_data = bpy.data.lights.new("sun", "SUN")
    sun_data.energy = 3.1
    sun_data.angle = math.radians(9)
    sun = link(bpy.data.objects.new("sun", sun_data))
    d = Vector((0.55, -0.75, -1.25)).normalized()   # light travels to lower-right: comes from upper-left
    sun.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    fill_data = bpy.data.lights.new("fill", "SUN")
    fill_data.energy = 0.5
    fill_data.angle = math.radians(30)
    fill = link(bpy.data.objects.new("fill", fill_data))
    fill.rotation_euler = Vector((-0.4, 0.5, -1.0)).normalized().to_track_quat("-Z", "Y").to_euler()
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (0.55, 0.53, 0.50, 1)
    bg.inputs[1].default_value = 0.30
    sc.world = world
    # softboxes: seen only in reflections (chrome bevels, knob tops), never by the camera
    for name, loc, size, strength in (("box_key", (-6.0, 8.0, 9.0), (14.0, 3.0), 6.0),
                                      ("box_fill", (10.0, -6.0, 7.0), (10.0, 2.0), 1.6)):
        em = bpy.data.materials.new(name)
        em.use_nodes = True
        nt = em.node_tree
        for n in list(nt.nodes):
            if n.type != "OUTPUT_MATERIAL":
                nt.nodes.remove(n)
        e = nt.nodes.new("ShaderNodeEmission")
        e.inputs["Strength"].default_value = strength
        nt.links.new(e.outputs[0], nt.nodes["Material Output"].inputs["Surface"])
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=loc)
        bx = bpy.context.active_object
        bx.name = name
        bx.scale = (size[0], size[1], 1)
        bx.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).normalized().to_track_quat("Z", "Y").to_euler()
        bx.data.materials.append(em)
        bx.visible_camera = False
        bx.visible_shadow = False
        bx.visible_diffuse = False


def shadow_catcher(size=20):
    bpy.ops.mesh.primitive_plane_add(size=size, location=(0, 0, 0))
    g = bpy.context.active_object
    g.is_shadow_catcher = True
    return g


# ------------------------------------------------------------------------------------------------
# materials
# ------------------------------------------------------------------------------------------------
def materials(theme):
    M = {}
    if theme == "brown":
        M["tolex"] = mat("tolex_brown", (0.16, 0.10, 0.06), 0.0, 0.66,
                         bump=bump_tolex(38.0, 0.6, (0.070, 0.036, 0.016), (0.255, 0.150, 0.072)))
    else:
        M["tolex"] = mat("tolex_blonde", (0.70, 0.62, 0.48), 0.0, 0.62,
                         bump=bump_tolex(38.0, 0.45, (0.47, 0.39, 0.27), (0.70, 0.62, 0.47)))
    M["panel"] = mat("panel_black", (0.0025, 0.0025, 0.003), 0.0, 0.2, spec=0.12, bump=bump_fine(900.0, 0.03))
    M["rubber"] = mat("rail_black", (0.005, 0.0045, 0.0045), 0.0, 0.6, spec=0.08, bump=bump_fine(500.0, 0.2))
    M["well"] = mat("well", (0.005, 0.005, 0.005), 0.0, 0.9)
    M["alu"] = mat("alu", (0.80, 0.80, 0.80), 1.0, 0.28, bump=bump_brushed(0.08))
    M["chrome"] = mat("chrome", (0.92, 0.92, 0.94), 1.0, 0.26)
    M["paint"] = mat("silkscreen", (0.80, 0.79, 0.75), 0.0, 0.55)
    M["leather"] = mat("leather", (0.085, 0.036, 0.018), 0.0, 0.45, coat=0.2, bump=bump_fine(260.0, 0.18))
    M["thread"] = mat("thread", (0.78, 0.74, 0.64), 0.0, 0.7)
    M["hole"] = mat("hole", (0.0, 0.0, 0.0), 0.0, 1.0)
    M["bakelite"] = mat("bakelite", (0.035, 0.032, 0.030), 0.0, 0.22, coat=0.5)
    M["steel"] = mat("steel", (0.46, 0.47, 0.49), 1.0, 0.30, bump=bump_brushed(0.3))
    M["copper"] = mat("copper", (0.42, 0.20, 0.09), 1.0, 0.36, bump=bump_brushed(0.6))
    M["blackpaint"] = mat("blackpaint", (0.03, 0.03, 0.032), 0.0, 0.45)
    return M


# ------------------------------------------------------------------------------------------------
# parts
# ------------------------------------------------------------------------------------------------
def screw(x, y, z, r, M):
    head = cyl("screw", r * U, z, z + 0.6 * r * U, 32, M["chrome"], bevel=0.35 * r * U)
    head.location = P(x, y)
    for a in (0, 90):
        slot = bpy.data.objects.new("slot", bpy.data.meshes.new("slot"))
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bm.to_mesh(slot.data)
        bm.free()
        link(slot)
        slot.scale = (1.4 * r * U, 0.28 * r * U, 0.3 * r * U)
        slot.location = P(x, y, z + 0.62 * r * U)
        slot.rotation_euler.z = math.radians(a + 20)
        slot.data.materials.append(M["hole"])


def handle(M):
    h = L.HANDLE
    length, width = h["length"] * U, h["width"] * U
    thick = 0.06
    n_u, prof = 80, []
    # rounded cross-section of the strap
    for i in range(24):
        a = 2 * math.pi * i / 24
        px = math.cos(a)
        pz = math.sin(a)
        px = math.copysign(abs(px) ** 0.35, px) * width / 2
        pz = math.copysign(abs(pz) ** 0.6, pz) * thick / 2
        prof.append((px, pz))
    me = bpy.data.meshes.new("strap")
    bm = bmesh.new()
    rows = []
    for k in range(n_u + 1):
        t = k / n_u
        x = (t - 0.5) * length
        arch = 0.09 * math.sin(math.pi * t) ** 0.8
        rows.append([bm.verts.new((x, py, arch + pz + thick / 2 + 0.01)) for py, pz in prof])
    for k in range(n_u):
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
    strap.location = P(h["cx"], h["cy"])
    me.materials.append(M["leather"])
    # stitching along both edges
    step = 0.05
    nst = int(length * 0.86 / step)
    for side in (-1, 1):
        for k in range(nst):
            x = -length * 0.43 + k * step
            t = x / length + 0.5
            arch = 0.09 * math.sin(math.pi * t) ** 0.8
            st = bpy.data.objects.new("stitch", bpy.data.meshes.new("stitch"))
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bm.to_mesh(st.data)
            bm.free()
            link(st)
            st.scale = (0.03, 0.009, 0.01)
            st.location = P(h["cx"], h["cy"]) + Vector((x, side * (width / 2 - 0.042), arch + thick + 0.012))
            st.data.materials.append(M["thread"])
    # chrome end brackets with two screws each
    for side in (-1, 1):
        bx = h["cx"] + side * (h["length"] / 2 - 4)
        br = bpy.data.objects.new("bracket", bpy.data.meshes.new("bracket"))
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bm.to_mesh(br.data)
        bm.free()
        link(br)
        br.scale = (0.30, 0.36, 0.07)
        br.location = P(bx, h["cy"], 0.035)
        m = br.modifiers.new("bev", "BEVEL")
        m.width, m.segments = 0.06, 8
        br.data.materials.append(M["chrome"])
        for p in br.data.polygons:
            p.use_smooth = True
        for dy in (-9, 9):
            screw(bx, h["cy"] + dy, 0.066, 3.2, M)


def jack(x, y, z, M):
    washer = cyl("washer", 0.13, z, z + 0.008, 64, M["chrome"], bevel=0.003)
    washer.location = P(x, y)
    nut = ring_mesh("nut", [0.105] * 6, z + 0.008, z + 0.045)
    nut.location = P(x, y)
    nut.rotation_euler.z = math.radians(15)
    m = nut.modifiers.new("bev", "BEVEL")
    m.width, m.segments, m.limit_method = 0.008, 3, "ANGLE"
    nut.data.materials.append(M["chrome"])
    sleeve = cyl("sleeve", 0.068, z + 0.045, z + 0.06, 48, M["chrome"], bevel=0.006)
    sleeve.location = P(x, y)
    hole = cyl("hole", 0.042, z + 0.05, z + 0.0615, 48, M["hole"])
    hole.location = P(x, y)


def silkscreen(M, fonts, z):
    paint = M["paint"]
    sans = fonts["sans"]
    # knob numbers 1..10 and labels
    for name, cx in L.KNOBS_MAIN:
        for i in range(10):
            a = math.radians(L.knob_angle_deg(i / 9.0))
            nx = cx + L.NUM_R * math.cos(a)
            ny = L.KNOB_Y + L.NUM_R * math.sin(a)
            text(str(i + 1), nx, ny, 10.5, paint, sans, z=z)
        text(name, cx, L.LABEL_Y, 12.5, paint, sans, z=z, spacing=1.25)
    for name, cx in L.JACKS:
        text(name, cx, L.SMALL_LABEL_Y + 14, 12.5, paint, sans, z=z, spacing=1.25)
    text("ON", L.POWER["cx"], L.SMALL_LABEL_Y + 4, 11.5, paint, sans, z=z, spacing=1.2)
    text("3/4 AMP.", L.FUSE["cx"], L.SMALL_LABEL_Y + 4, 10.0, paint, sans, z=z, spacing=1.1)
    # logo: two script lines, the second with the model designation tucked in after it
    script = fonts["script"]
    text("Blender", L.LOGO_X, 132, 50, paint, script, align="LEFT", valign="BOTTOM_BASELINE",
         z=z, offset=0.6, name="logo1")
    text("Reverb", L.LOGO_X + 34, 178, 50, paint, script, align="LEFT", valign="BOTTOM_BASELINE", z=z, offset=0.6, name="logo2")
    text("UNIT  6G15", L.LOGO_X + 92, 210, 10.0, paint, sans, z=z, spacing=1.6, name="logo3")


def logo_swoosh(M, z):
    """tapering underline that sweeps back from the end of 'Reverb', like the 50s/60s script badges"""
    cu = bpy.data.curves.new("swoosh", "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("BEZIER")
    pts = [(L.LOGO_X + 133, 175), (L.LOGO_X + 112, 193), (L.LOGO_X + 50, 196), (L.LOGO_X + 10, 189)]
    sp.bezier_points.add(len(pts) - 1)
    for bp, (x, y) in zip(sp.bezier_points, pts):
        bp.co = P(x, y, z)
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    radii = [0.55, 1.0, 0.7, 0.12]
    for bp, r in zip(sp.bezier_points, radii):
        bp.radius = r
    cu.bevel_depth = 1.6 * U
    cu.bevel_resolution = 2
    ob = link(bpy.data.objects.new("swoosh", cu))
    ob.scale.z = 0.15
    cu.materials.append(M["paint"])
    return ob


def tank_parts(M, z_floor):
    x, y, w, h = L.TANK
    # brushed pan floor with two pressed ribs
    for ry in (y + 12, y + h - 12):
        rib = bpy.data.objects.new("rib", bpy.data.meshes.new("rib"))
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bm.to_mesh(rib.data)
        bm.free()
        link(rib)
        rib.scale = ((w - 40) * U, 3 * U, 0.01)
        rib.location = P(x + w / 2, ry, z_floor + 0.002)
        m = rib.modifiers.new("bev", "BEVEL")
        m.width, m.segments = 0.004, 3
        rib.data.materials.append(M["steel"])
    # transducer housings at both ends: black painted bracket, two copper-wound bobbins, rivets
    for tx in (x + 16, x + w - 60):
        br = bpy.data.objects.new("tbr", bpy.data.meshes.new("tbr"))
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bm.to_mesh(br.data)
        bm.free()
        link(br)
        br.scale = (44 * U, (h - 22) * U, 0.05)
        br.location = P(tx + 22, y + h / 2, z_floor + 0.025)
        m = br.modifiers.new("bev", "BEVEL")
        m.width, m.segments = 0.012, 4
        br.data.materials.append(M["blackpaint"])
        for cy in L.SPRING_Y:
            coil = bpy.data.objects.new("coil", bpy.data.meshes.new("coil"))
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bm.to_mesh(coil.data)
            bm.free()
            link(coil)
            coil.scale = (26 * U, 16 * U, 0.05)
            coil.location = P(tx + 22, cy, z_floor + 0.07)
            m = coil.modifiers.new("bev", "BEVEL")
            m.width, m.segments = 0.075, 8
            coil.data.materials.append(M["copper"])
            for p in coil.data.polygons:
                p.use_smooth = True
        for ry in (y + 16, y + h - 16):
            screw(tx + 22, ry, z_floor + 0.05, 3.0, M)
    for rx in (x + 90, x + w / 2, x + w - 90):
        for ry in (y + 8, y + h - 8):
            screw(rx, ry, z_floor + 0.001, 2.6, M)


def drawer_silkscreen(M, fonts, z):
    paint, sans = M["paint"], fonts["sans"]
    for name, cx, cy in L.MOD_KNOBS:
        text(name, cx, cy + L.MOD_KNOB_R + 17, 11.0, paint, sans, z=z, spacing=1.2)
        for i in range(11):
            a = math.radians(L.knob_angle_deg(i / 10.0))
            r0, r1 = L.MOD_KNOB_R + 5, L.MOD_KNOB_R + (10 if i in (0, 5, 10) else 8)
            tk = bpy.data.objects.new("tick", bpy.data.meshes.new("tick"))
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bm.to_mesh(tk.data)
            bm.free()
            link(tk)
            tk.scale = ((r1 - r0) * U, (1.6 if i in (0, 5, 10) else 1.1) * U, 0.0008)
            mx = cx + (r0 + r1) / 2 * math.cos(a)
            my = cy + (r0 + r1) / 2 * math.sin(a)
            tk.location = P(mx, my, z)
            tk.rotation_euler.z = -a
            tk.data.materials.append(paint)
    text("TANK LENGTH", 440, L.TANK_LABEL_Y, 11.0, paint, sans, z=z, spacing=1.4)
    text("DRIVER TUBE", L.TUBE_LABEL[0], L.TUBE_LABEL[1], 10.5, paint, sans, z=z, spacing=1.3)
    text("VOICING", L.VOICE_LABEL[0], L.VOICE_LABEL[1], 10.5, paint, sans, z=z, spacing=1.3)
    dv = bpy.data.objects.new("divider", bpy.data.meshes.new("divider"))
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bm.to_mesh(dv.data)
    bm.free()
    link(dv)
    dv.scale = ((L.DRAWER[2] - 60) * U, 1.0 * U, 0.0008)
    dv.location = P(L.DRAWER[0] + L.DRAWER[2] / 2, L.DIVIDER_Y, z)
    dv.data.materials.append(mat("divider", (0.30, 0.30, 0.29), 0.0, 0.6))


def build_studio(fonts):
    """everything under the amp: studio bar, drawer with mod controls, spring pan (theme independent)"""
    reset_scene()
    _mats.clear()
    M = materials("brown")
    M["plate"] = mat("studio_plate", (0.030, 0.029, 0.028), 1.0, 0.40, bump=bump_brushed(0.12))
    lights()
    W, H0, H1 = L.W, L.CAB_H, L.H_EXPANDED
    wells = [(*L.PRESET_WELL, 5), (*L.RIGHT_WELL, 5)]
    wells += [(m[0] - 5, m[1] - 5, m[2] + 10, m[3] + 10, 3) for m in (L.IN_METER, L.OUT_METER)]
    holes = wells + [(*L.DRAWER, 6), (*L.TANK, 7)]
    plate("plate", (-20, H0 + 1, W + 40, H1 - H0 + 40), holes, 0.0, 0.2, M["plate"], bevel=0.012, radius=3)
    for w in wells:
        plate("well", w[:4], [], -0.03, 0.02, M["well"], radius=w[4])
    plate("drawer", L.DRAWER, [], -0.04, 0.02, M["panel"], radius=2)
    z_floor = -0.14
    plate("pan", L.TANK, [], z_floor, 0.02, M["steel"], radius=3)
    tank_parts(M, z_floor)
    drawer_silkscreen(M, fonts, -0.04 + 0.0005)
    for sx in (10, W - 10):
        for sy in (H0 + 12, H0 + 84):
            screw(sx, sy, 0.0, 3.4, M)
    setup_render(W * L.SCALE, (H1 - H0) * L.SCALE, W * U, (W * U / 2, -(H0 + H1) / 2 * U), False)
    scene().render.filepath = os.path.join(OUT, "studio.png")
    bpy.ops.render.render(write_still=True)


def fuse_holder(x, y, z, M):
    base = ring_mesh("fusenut", [0.10] * 6, z, z + 0.03)
    base.location = P(x, y)
    m = base.modifiers.new("bev", "BEVEL")
    m.width, m.segments, m.limit_method = 0.006, 3, "ANGLE"
    base.data.materials.append(M["chrome"])
    radii = [0.078 if i % 2 == 0 else 0.072 for i in range(48)]
    cap = ring_mesh("fusecap", radii, z + 0.03, z + 0.12, 0.92)
    cap.location = P(x, y)
    m = cap.modifiers.new("bev", "BEVEL")
    m.width, m.segments, m.limit_method = 0.01, 4, "ANGLE"
    cap.data.materials.append(M["bakelite"])
    slot = bpy.data.objects.new("fslot", bpy.data.meshes.new("fslot"))
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bm.to_mesh(slot.data)
    bm.free()
    link(slot)
    slot.scale = (0.09, 0.016, 0.01)
    slot.location = P(x, y, z + 0.121)
    slot.data.materials.append(M["hole"])


# ------------------------------------------------------------------------------------------------
# sprites
# ------------------------------------------------------------------------------------------------
def render_sprite(name, logical, builder):
    reset_scene()
    _mats.clear()
    lights()
    shadow_catcher()
    builder()
    setup_render(logical * L.SCALE, logical * L.SCALE, logical * U, (0.0, 0.0), True)
    scene().render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)


def knob(color, rough):
    r = L.FLAT_KNOB_R * U
    kmat = mat("knob", color, 0.0, rough, coat=0.12, spec=0.25)
    teeth = 72
    radii = [r if i % 2 == 0 else r * 0.965 for i in range(teeth * 2)]
    skirt = ring_mesh("skirt", radii, 0.0, r * 0.62, 0.90)
    m = skirt.modifiers.new("bev", "BEVEL")
    m.width, m.segments, m.limit_method = r * 0.012, 2, "ANGLE"
    skirt.data.materials.append(kmat)
    top = cyl("top", r * 0.885, r * 0.60, r * 0.70, 128, kmat, bevel=r * 0.07)
    return skirt, top


def build_knob(theme):
    def f():
        if theme == "brown":
            knob((0.050, 0.024, 0.012), 0.38)
        else:
            knob((0.78, 0.72, 0.58), 0.38)
    return f


def build_jewel(on):
    def f():
        r = L.JEWEL["r"] * U
        chrome = mat("chrome", (0.92, 0.92, 0.94), 1.0, 0.26)
        nut = ring_mesh("jnut", [r * 1.30] * 6, 0.0, r * 0.16)
        nut.rotation_euler.z = math.radians(30)
        nut.data.materials.append(chrome)
        bpy.ops.mesh.primitive_torus_add(major_radius=r * 1.06, minor_radius=r * 0.20, location=(0, 0, r * 0.24),
                                         major_segments=64, minor_segments=16)
        bez = bpy.context.active_object
        bez.data.materials.append(chrome)
        for p in bez.data.polygons:
            p.use_smooth = True
        # faceted dome: low-segment uv sphere, flat shaded -> diamond facets like the real jewel
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=r * 0.98, location=(0, 0, r * 0.14))
        dome = bpy.context.active_object
        dome.scale.z = 0.7
        dome.rotation_euler.z = math.radians(15)
        bm = bmesh.new()
        bm.from_mesh(dome.data)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -0.01 * r], context="VERTS")
        bm.to_mesh(dome.data)
        bm.free()
        g = bpy.data.materials.new("ruby")
        g.use_nodes = True
        b = g.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (0.50, 0.006, 0.005, 1)
        b.inputs["Roughness"].default_value = 0.04
        b.inputs["Transmission Weight"].default_value = 0.8
        b.inputs["IOR"].default_value = 1.55
        if on:
            b.inputs["Emission Color"].default_value = (1.0, 0.04, 0.015, 1)
            b.inputs["Emission Strength"].default_value = 0.8
        dome.data.materials.append(g)
        back = cyl("back", r * 0.95, 0.0, r * 0.12, 64,
                   mat("lampback", (0.9, 0.2, 0.08) if on else (0.02, 0.0, 0.0), 0.0, 0.5,
                       emit=(1.0, 0.25, 0.08) if on else None, emit_strength=0.9 if on else 0.0))
    return f


def build_switch(on):
    def f():
        chrome = mat("chrome", (0.92, 0.92, 0.94), 1.0, 0.26)
        nut = ring_mesh("snut", [0.11] * 6, 0.0, 0.035)
        m = nut.modifiers.new("bev", "BEVEL")
        m.width, m.segments, m.limit_method = 0.008, 3, "ANGLE"
        nut.data.materials.append(chrome)
        bush = cyl("bush", 0.07, 0.035, 0.075, 48, chrome, bevel=0.01)
        # bat lever: tapered cylinder tilted towards ON (down, towards the label) or OFF (up)
        lev = cyl("lever", 0.024, 0.0, 0.20, 32, chrome, taper=1.45)
        tip = bpy.ops.mesh.primitive_uv_sphere_add(radius=0.036, location=(0, 0, 0.205))
        tipo = bpy.context.active_object
        tipo.data.materials.append(chrome)
        for p in tipo.data.polygons:
            p.use_smooth = True
        piv = link(bpy.data.objects.new("piv", None))
        piv.location = (0, 0, 0.06)
        lev.parent = piv
        tipo.parent = piv
        lev.location = (0, 0, -0.06)
        tipo.location = (0, 0, 0.205 - 0.06)
        # screen "down" is -y in blender; tilting about x by +angle moves the tip to -y
        piv.rotation_euler.x = math.radians(52 if on else -52)
    return f


def main():
    fonts = {"script": bpy.data.fonts.load(FONT_SCRIPT), "sans": bpy.data.fonts.load(FONT_SANS)}
    if JOB in ("studio", "all"):
        build_studio(fonts)
    if JOB in ("sprites", "all"):
        render_sprite("knob_brown", 84, build_knob("brown"))
        render_sprite("knob_cream", 84, build_knob("blonde"))
    print("done", JOB)


main()
