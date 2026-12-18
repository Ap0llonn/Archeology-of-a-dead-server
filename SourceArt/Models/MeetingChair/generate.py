"""Meeting room chair: a swivel conference chair with a black mesh back, charcoal fabric seat,
polished aluminium loop arms and a five-star base on casters.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/MeetingChair/generate.py

Outputs (next to this script):
    SM_MeetingChair.fbx   mesh + UCX collision
    materials.json        palette, read by import_ue.py
    MeetingChair.blend, preview.png

Conventions: Blender metres (UE imports as cm), front faces -Y (UE +Y at yaw 0), pivot at the floor
under the gas lift. 64 x 64 x 98 cm; seat at 49 cm, armrests at 66 cm, so it tucks under the
meeting table (underside at 72 cm). Materials are named M_MeetingChair_*. Helpers match BreakRoom.
"""

import json
import math
import os

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))

#  name: (linear base colour, metallic, roughness)
MATS = {
    "Fabric":    ((0.030, 0.032, 0.036), 0.0, 0.92),
    "Mesh":      ((0.016, 0.017, 0.019), 0.0, 0.75),
    "Plastic":   ((0.014, 0.014, 0.016), 0.0, 0.45),
    "Aluminium": ((0.62, 0.63, 0.65), 1.0, 0.24),
    "Chrome":    ((0.85, 0.86, 0.87), 1.0, 0.08),
    "Rubber":    ((0.010, 0.010, 0.011), 0.0, 0.80),
}

SEAT_Z = 0.49          # top of the cushion
BACK_TILT = 12         # degrees the back leans away from the seat
M = {}


def build_materials():
    for name, ((r, g, b), metal, rough) in MATS.items():
        m = bpy.data.materials.new("M_MeetingChair_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        m.diffuse_color = (r, g, b, 1)
        M[name] = m
    with open(os.path.join(OUT, "materials.json"), "w") as f:
        json.dump({n: [list(c), me, ro] for n, (c, me, ro) in MATS.items()}, f, indent=1)


# --------------------------------------------------------------------------- helpers

def xform(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    return Matrix.LocRotScale(Vector(loc), Euler([math.radians(a) for a in rot]), Vector(scale))


def link(name, bm, mat, mtx=None):
    if mtx is not None:
        bmesh.ops.transform(bm, matrix=mtx, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(M[mat])
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def box(mat, c, s, mtx=None, bevel=0.0, segments=2):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2]))
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=segments, affect="EDGES", profile=0.5)
    return link("box", bm, mat, mtx)


def cyl(mat, r, depth, seg=16, mtx=None, r2=None):
    """Cylinder (or cone with r2) along +Z, base at z=0."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg,
                          radius1=r, radius2=r if r2 is None else r2, depth=depth)
    bmesh.ops.translate(bm, vec=(0, 0, depth / 2), verts=bm.verts)
    return link("cyl", bm, mat, mtx)


def tube(mat, pts, r, seg=10, ry=None):
    """Tube through a list of points, round or (with ry) elliptical: r across, ry in the bend plane."""
    bm = bmesh.new()
    pts = [Vector(p) for p in pts]
    up, rings = Vector((0.31, 0.52, 0.79)), []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        u = d.cross(up).normalized()
        v = d.cross(u).normalized()
        rings.append([bm.verts.new(p + u * r * math.cos(2 * math.pi * k / seg)
                                   + v * (ry or r) * math.sin(2 * math.pi * k / seg)) for k in range(seg)])
    for a, b in zip(rings, rings[1:]):
        for k in range(seg):
            bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1])
    return link("tube", bm, mat)


def bend(a, corner, b, r, n=6):
    """Points of a rounded corner from the a-corner line into the corner-b line."""
    a, c, b = Vector(a), Vector(corner), Vector(b)
    p0, p1 = c + (a - c).normalized() * r, c + (b - c).normalized() * r
    return [tuple((1 - t) ** 2 * p0 + 2 * (1 - t) * t * c + t * t * p1) for t in (i / n for i in range(n + 1))]


def finish(name, parts, hulls):
    """Join, box UVs, smoothing, UCX boxes. hulls = [(x0, x1, y0, y1, z0, z1)]."""
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts:
        ob.select_set(True)
        if ob.data.uv_layers:
            continue
        uv = ob.data.uv_layers.new(name="UVMap")
        me = ob.data
        for poly in me.polygons:
            n = poly.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for li in poly.loop_indices:
                c = me.vertices[me.loops[li].vertex_index].co
                uv.data[li].uv = ((c.y, c.z) if ax == 0 else (c.x, c.z) if ax == 1 else (c.x, c.y))
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    cols = []
    for i, h in enumerate(hulls):
        c = box("Plastic", ((h[0] + h[1]) / 2, (h[2] + h[3]) / 2, (h[4] + h[5]) / 2),
                (h[1] - h[0], h[3] - h[2], h[5] - h[4]))
        c.data.materials.clear()
        c.name = c.data.name = f"UCX_{name}_{i:02d}"
        c.display_type = "WIRE"
        c.hide_render = True
        cols.append(c)
    return ob, cols


# --------------------------------------------------------------------------- chair

def base():
    """Five-star aluminium base on twin-wheel casters, gas lift and tilt mechanism."""
    p = [cyl("Aluminium", .045, .07, 20, xform((0, 0, .075))),          # hub
         cyl("Aluminium", .030, .01, 20, xform((0, 0, .145)), r2=.026)]
    for k in range(5):
        a = math.radians(90 + 72 * k + 36)          # no spoke straight ahead, two under the knees
        d = Vector((math.cos(a), math.sin(a), 0))
        # spoke: a flat aluminium blade, thick at the hub, thin and slightly lowered at the tip
        pts = [d * .03 + Vector((0, 0, .115)), d * .17 + Vector((0, 0, .105)), d * .30 + Vector((0, 0, .088))]
        p.append(tube("Aluminium", pts, .022, 12, ry=.014))
        tip = d * .30
        p.append(cyl("Aluminium", .018, .02, 12, xform((tip.x, tip.y, .07))))      # caster socket
        # caster: a fork hanging from the tip, two wheels either side, wheel axle across d
        side = Vector((-d.y, d.x, 0))
        yaw = math.degrees(math.atan2(d.y, d.x))
        c = tip + d * .018
        p.append(box("Plastic", (0, 0, 0), (.05, .03, .032), xform((c.x, c.y, .050), (0, 0, yaw)), bevel=.009))
        for s in (-1, 1):
            w = c + side * s * .019
            p.append(cyl("Rubber", .025, .012, 16, xform((w.x, w.y, .025), (90, 0, yaw + 90)) @ xform((0, 0, -.006))))
    p += [cyl("Plastic", .028, .17, 20, xform((0, 0, .15))),           # gas lift cover
          cyl("Chrome", .016, .09, 16, xform((0, 0, .31))),           # lift piston
          cyl("Plastic", .045, .02, 20, xform((0, 0, .395)))]          # bearing cap
    # tilt mechanism under the seat, with the height lever on the right
    p.append(box("Plastic", (0, .01, .425), (.24, .26, .045), bevel=.01))
    p.append(tube("Plastic", [(.11, -.02, .43), (.21, -.06, .43), (.245, -.10, .425)], .007, 8))
    p.append(box("Plastic", (0, 0, 0), (.035, .05, .012), xform((.255, -.115, .425), (0, 0, 25)), bevel=.004))
    return p


def seat():
    """Upholstered cushion on a plastic pan, front edge rolled down (waterfall)."""
    W, D, z0 = .50, .48, SEAT_Z - .065
    p = [box("Plastic", (0, .01, z0 + .008), (W - .02, D - .03, .02), bevel=.008),
         box("Fabric", (0, .01, SEAT_Z - .032), (W, D - .04, .056), bevel=.022, segments=3)]
    # waterfall: a rounded roll along the front edge
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=.034, radius2=.034, depth=W - .04)
    bmesh.ops.bevel(bm, geom=[e for e in bm.edges if not e.is_boundary and len(e.link_faces) == 2
                              and abs(e.verts[0].co.z - e.verts[1].co.z) < 1e-6], offset=.012, segments=2,
                    affect="EDGES", profile=.5)
    p.append(link("roll", bm, "Fabric", xform((0, -D / 2 + .035, SEAT_Z - .036), (0, 90, 0))))
    return p


def backrest():
    """Mesh back stretched over a curved plastic frame, on two aluminium spines."""
    p = []
    W, z0, z1 = .46, .56, .98           # width, bottom and top of the frame (before tilt)
    y_back = .235                       # where the back meets the rear of the seat
    tilt = math.radians(BACK_TILT)
    R = .55                             # plan curve: the back wraps a little around the sitter

    def at(x, z, off=0.0):
        """A point on the back surface: x across, z height, off toward the sitter."""
        h = z - z0
        sag = R - math.sqrt(max(R * R - x * x, 0))                  # wrap
        lumbar = .02 * math.exp(-((h - .12) / .08) ** 2)            # lumbar bulge
        y = y_back + h * math.tan(tilt) - sag - lumbar - off
        return Vector((x, y, z0 + h * math.cos(tilt) + .0))

    def hw(z):
        """Half width at height z: wider at the shoulders, narrower at the waist and the top."""
        t = (z - z0) / (z1 - z0)
        return W / 2 * (.86 + .14 * math.sin(math.pi * min(1, t * 1.3)) - .05 * max(0, t - .8) / .2)

    # mesh panel: a grid with a slight thickness
    nx, nz = 14, 16
    bm = bmesh.new()
    front, back = [], []
    for i in range(nz + 1):
        z = z0 + .02 + (z1 - z0 - .04) * i / nz
        rf, rb = [], []
        for j in range(nx + 1):
            x = (2 * j / nx - 1) * (hw(z) - .012)
            rf.append(bm.verts.new(at(x, z, .004)))
            rb.append(bm.verts.new(at(x, z, -.002)))
        front.append(rf)
        back.append(rb)
    for i in range(nz):
        for j in range(nx):
            bm.faces.new((front[i][j], front[i + 1][j], front[i + 1][j + 1], front[i][j + 1]))
            bm.faces.new((back[i][j], back[i][j + 1], back[i + 1][j + 1], back[i + 1][j]))
    for i in range(nz):
        for j in (0, nx):
            bm.faces.new((front[i][j], back[i][j], back[i + 1][j], front[i + 1][j]))
    for j in range(nx):
        for i in (0, nz):
            bm.faces.new((front[i][j], front[i][j + 1], back[i][j + 1], back[i][j]))
    p.append(link("mesh", bm, "Mesh"))

    # frame: a closed tube round the panel's edge
    ring = []
    n = 20
    for i in range(n + 1):                                  # right side, bottom to top
        z = z0 + (z1 - z0) * i / n
        ring.append(at(hw(z), z, .001))
    for j in range(1, 16):                                  # top, right to left
        x = hw(z1) * (1 - 2 * j / 16)
        ring.append(at(x, z1 + .006 * math.cos(math.pi * x / W), .001))
    for i in range(n, -1, -1):                              # left side, top to bottom
        z = z0 + (z1 - z0) * i / n
        ring.append(at(-hw(z), z, .001))
    for j in range(1, 16):                                  # bottom, left to right
        x = -hw(z0) * (1 - 2 * j / 16)
        ring.append(at(x, z0, .001))
    ring.append(ring[0])
    p.append(tube("Plastic", ring, .014, 10, ry=.010))
    # lumbar band across the back of the mesh
    lx = hw(.66) - .03
    p.append(tube("Plastic", [at(lx * (1 - 2 * k / 10), .66, -.014) for k in range(11)], .010, 8, ry=.022))
    # spines: from the back of the mechanism up behind the frame
    for s in (-1, 1):
        x = s * .085
        b0 = Vector((x, .10, .425))
        b1 = Vector((x, .25, .45))
        top = at(x * 1.25, z0 + .20, -.022)
        p.append(tube("Aluminium", [b0, b1] + [b1.lerp(top, t) + Vector((0, .025 * math.sin(math.pi * t), 0))
                                               for t in (.25, .5, .75)] + [top], .016, 12, ry=.010))
    return p


def arms():
    """Polished aluminium loop arms with soft black pads."""
    p = []
    z_pad = .655
    for s in (-1, 1):
        x0, x1 = s * .215, s * .265        # where the arm leaves the seat, and the arm's outer line
        a = (x0, -.12, SEAT_Z - .055)
        b = (x1, -.135, SEAT_Z - .055)
        c = (x1, -.10, z_pad - .02)
        d = (x1, .16, z_pad - .02)
        e = (x1, .19, SEAT_Z - .055)
        f = (x0, .17, SEAT_Z - .055)
        pts = [a] + bend(a, b, c, .03)[1:] + bend(b, c, d, .07)[1:] + bend(c, d, e, .07)[1:] + bend(d, e, f, .03)[1:] + [f]
        p.append(tube("Aluminium", pts, .012, 12, ry=.018))
        p.append(box("Plastic", (x1, .03, z_pad - .004), (.065, .25, .022), bevel=.01, segments=3))
    return p


def chair():
    p = base() + seat() + backrest() + arms()
    hulls = [(-.32, .32, -.32, .32, 0, .40),                        # base and lift
             (-.29, .29, -.27, .27, .40, SEAT_Z),                   # seat
             (-.29, .29, -.17, .22, SEAT_Z, .675),                  # arms
             (-.25, .25, .22, .34, SEAT_Z, .99)]                    # back
    return p, hulls


# --------------------------------------------------------------------------- output

def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)


def preview(chair_ob, cols):
    scn = bpy.context.scene
    engine = os.environ.get("PREVIEW_ENGINE")
    for eng in ([engine] if engine else []) + ["BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"]:
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    if scn.render.engine == "CYCLES":
        scn.cycles.samples, scn.cycles.device = 32, "CPU"
    scn.render.resolution_x, scn.render.resolution_y = 1600, 900
    scn.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (.5, .52, .55, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = .6
    scn.world = world
    f = bpy.data.meshes.new("Floor")
    f.from_pydata([(-6, -6, 0), (6, -6, 0), (6, 6, 0), (-6, 6, 0)], [], [(0, 1, 2, 3)])
    scn.collection.objects.link(bpy.data.objects.new("Floor", f))
    # two views side by side: three-quarter front and three-quarter back
    twin = chair_ob.copy()
    scn.collection.objects.link(twin)
    chair_ob.location, twin.location, twin.rotation_euler = (-.42, 0, 0), (.42, 0, 0), (0, 0, math.radians(200))
    for o in cols:
        o.location = chair_ob.location
    for loc, e in (((2, -3, 3), 300), ((-3, -2, 2.5), 150), ((0, 3, 3), 120)):
        ld = bpy.data.lights.new("L", "AREA")
        ld.energy, ld.size = e, 2
        o = bpy.data.objects.new("L", ld)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, .5)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = 45
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.location = (1.0, -2.4, 1.35)
    cam.rotation_euler = (Vector((0, 0, .48)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = os.path.join(OUT, "preview.png")
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build_materials()
    parts, hulls = chair()
    ob, cols = finish("SM_MeetingChair", parts, hulls)
    export_fbx(os.path.join(OUT, "SM_MeetingChair.fbx"), [ob] + cols)
    tris = sum(len(q.vertices) - 2 for q in ob.data.polygons)
    d = ob.dimensions
    print(f"[SM_MeetingChair] tris {tris} dims cm {d.x*100:.0f} x {d.y*100:.0f} x {d.z*100:.0f} "
          f"slots {[m.name for m in ob.data.materials]}")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "MeetingChair.blend"))
    preview(ob, cols)


main()
