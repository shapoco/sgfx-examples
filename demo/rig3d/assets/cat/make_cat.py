# Generates the first version of the cat: cat.blend (mesh, UVs, rig, motions)
# and cat.png (texture). After that cat.blend and cat.png are the sources and
# are edited by hand in Blender / a paint program; this script is kept to show
# how they were made and refuses to overwrite them.
#
#   blender -b --factory-startup --python make_cat.py -- [--force] [--keep-texture]
#
#   --force         overwrite cat.blend (and cat.png)
#   --keep-texture  with --force: keep the cat.png that is there
#
# Conventions (Blender): 1 unit = 1 m, the cat stands on z = 0 at the origin and
# faces -Y (glTF: +Z), its left is +X. Every bone lies in a plane x = const with
# its local X axis along +X, so "rotation X" bends in the sagittal plane: a
# positive angle turns a forward-pointing bone nose down and the tail up.
# Rotation Z turns a bone's tip to the cat's right.
#
# The renderer does not split triangles that intersect, so the mesh is one
# welded surface: the legs, the ears and the tail grow out of the body's faces.

import math
import os
import sys
from math import cos, pi, radians, sin

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
FORCE = "--force" in ARGV
KEEP_TEXTURE = "--keep-texture" in ARGV
BLEND = os.path.join(HERE, "cat.blend")
PNG = os.path.join(HERE, "cat.png")

if not FORCE and (os.path.exists(BLEND) or os.path.exists(PNG)):
    sys.exit("cat.blend / cat.png exist and may have been edited by hand: "
             "pass --force to overwrite them")

FPS = 24

# ---------------------------------------------------------------------------
# Shape

# The trunk, neck and head: octagonal rings from the rump to the muzzle.
# Corner k of a ring: 0 top L, 1 upper L, 2 lower L, 3 bottom L, 4 bottom R,
# 5 lower R, 6 upper R, 7 top R (L = +X).
C = 0.45
SX = [C, 1, 1, C, -C, -1, -1, -C]
SZ = [1, C, -C, -1, -1, -C, C, 1]
#  y, center z, half width, half height, tilt (deg, top to the back), weights
RINGS = [
    (0.185, 0.215, 0.042, 0.044, 0, {"hips": 1}),                  # 0 rump
    (0.105, 0.205, 0.062, 0.060, 0, {"hips": 1}),                  # 1 hips
    (0.010, 0.207, 0.058, 0.058, 0, {"hips": .5, "spine": .5}),    # 2 waist
    (-0.085, 0.200, 0.066, 0.066, 0, {"spine": .5, "chest": .5}),  # 3 ribs
    (-0.165, 0.208, 0.056, 0.058, 10, {"chest": 1}),               # 4 chest
    (-0.210, 0.265, 0.040, 0.040, 35, {"chest": .5, "neck": .5}),  # 5 neck
    (-0.240, 0.305, 0.050, 0.048, 15, {"neck": .5, "head": .5}),   # 6 back of the head
    (-0.300, 0.305, 0.062, 0.052, 0, {"head": 1}),                 # 7 cheeks
    (-0.340, 0.292, 0.034, 0.028, 0, {"head": 1}),                 # 8 muzzle
]
NOSE = (-0.351, 0.296)
EAR_APEX = (0.050, -0.262, 0.405)

# Legs: a square tube from the face "lower - bottom" of a trunk segment down
# to the ground. Rings: x, y, z of the center, half sizes across and along,
# tilt (deg, rear edge up), weights. Joints: (y, z) at x = X.
LEGS = {
    "hind": dict(
        segment=0, x=0.050,
        rings=[(0.052, 0.095, 0.115, 0.024, 0.038, 12, {"thigh": .5, "shin": .5}),
               (0.050, 0.195, 0.066, 0.016, 0.023, 16, {"shin": .5, "foot": .5}),
               (0.050, 0.167, 0.000, 0.019, 0.031, 0, {"foot": 1})],
        bones=["thigh", "shin", "foot"],
        joints=[(0.150, 0.195), (0.095, 0.115), (0.195, 0.066), (0.160, 0.0)]),
    "front": dict(
        segment=3, x=0.048,
        rings=[(0.048, -0.098, 0.118, 0.020, 0.026, 4, {"upperarm": .5, "forearm": .5}),
               (0.048, -0.136, 0.046, 0.015, 0.017, -22, {"forearm": .5, "paw": .5}),
               (0.048, -0.148, 0.000, 0.018, 0.028, 0, {"paw": 1})],
        bones=["upperarm", "forearm", "paw"],
        joints=[(-0.146, 0.195), (-0.095, 0.120), (-0.136, 0.046), (-0.150, 0.0)]),
}

# Tail: a square tube from the rump, 40 degrees up in the rest pose
TAIL_BASE = (0.205, 0.240)
TAIL_ANGLE = radians(40)
TAIL_DIR = (cos(TAIL_ANGLE), sin(TAIL_ANGLE))
TAIL_UP = (-sin(TAIL_ANGLE), cos(TAIL_ANGLE))
TAIL_JOINT = 0.07   # length of a tail bone
#  distance along the tail, half size, weights
TAIL_RINGS = [(0.012, 0.016, {"hips": .5, "tail1": .5}),
              (0.070, 0.014, {"tail1": .5, "tail2": .5}),
              (0.140, 0.013, {"tail2": .5, "tail3": .5}),
              (0.210, 0.012, {"tail3": .5, "tail4": .5})]
TAIL_TIP = 0.285

# The spine's joints (y, z)
SPINE = [("hips", (0.140, 0.212)), ("spine", (0.025, 0.205)), ("chest", (-0.075, 0.205)),
         ("neck", (-0.172, 0.225)), ("head", (-0.238, 0.300))]
HEAD_END = (-0.345, 0.297)

# ---------------------------------------------------------------------------
# Texture layout (256 x 128): the side view of the cat on the left (both
# halves share it), the face seen from the front in the top right corner; the
# square under the face is free.
TEX_W, TEX_H = 256, 128
SIDE_K, SIDE_Y0, SIDE_Z1 = 240.0, -0.365, 0.435   # px per m; y of column 0; z of row 0
FACE_K, FACE_U0, FACE_V0, FACE_ZC = 400.0, 224.0, 36.0, 0.320


def uv_px(island, p):
    if island == "face":
        return (FACE_U0 + p[0] * FACE_K, FACE_V0 - (p[2] - FACE_ZC) * FACE_K)
    return ((p[1] - SIDE_Y0) * SIDE_K, (SIDE_Z1 - p[2]) * SIDE_K)


# ---------------------------------------------------------------------------
# Mesh

verts, weights, faces = [], [], []   # faces: (vertex indices, part, island)


def V(x, y, z, w):
    verts.append((x, y, z))
    weights.append(dict(w))
    return len(verts) - 1


def side_weights(w, suffix):
    return {k + suffix: v for k, v in w.items()}


ring = []
for (y, zc, w, h, tilt, wt) in RINGS:
    s, c = sin(radians(tilt)), cos(radians(tilt))
    ring.append([V(SX[k] * w, y + SZ[k] * h * s, zc + SZ[k] * h * c, wt) for k in range(8)])

LEG_FACES = {(LEGS["hind"]["segment"], 2), (LEGS["hind"]["segment"], 4),
             (LEGS["front"]["segment"], 2), (LEGS["front"]["segment"], 4)}
EAR_FACES = {(6, 0), (6, 6)}
for i in range(len(RINGS) - 1):
    for k in range(8):
        if (i, k) in LEG_FACES or (i, k) in EAR_FACES:
            continue
        k2 = (k + 1) % 8
        faces.append(((ring[i][k], ring[i][k2], ring[i + 1][k2], ring[i + 1][k]),
                      "head" if i >= 5 else "body", "face" if i == 7 else "side"))

nose = V(0, NOSE[0], NOSE[1], {"head": 1})
for k in range(8):
    faces.append(((ring[8][k], ring[8][(k + 1) % 8], nose), "head", "face"))

for sgn in (1, -1):
    kt, ku = (0, 1) if sgn > 0 else (7, 6)
    base = [ring[6][kt], ring[6][ku], ring[7][ku], ring[7][kt]]
    apex = V(sgn * EAR_APEX[0], EAR_APEX[1], EAR_APEX[2], {"head": 1})
    for j in range(4):
        # the face over the front edge of the base goes to the face island
        faces.append(((base[j], base[(j + 1) % 4], apex), "ear", "face" if j == 2 else "side"))

for name, leg in LEGS.items():
    s = leg["segment"]
    for sgn, suffix in ((1, ".L"), (-1, ".R")):
        ko, ki = (2, 3) if sgn > 0 else (5, 4)   # outer, inner corner
        prev = [ring[s][ko], ring[s][ki], ring[s + 1][ki], ring[s + 1][ko]]
        for (xc, yc, zc, rx, ry, tilt, wt) in leg["rings"]:
            dy, dz = ry * cos(radians(tilt)), ry * sin(radians(tilt))
            w = side_weights(wt, suffix)
            cur = [V(sgn * (xc + rx), yc + dy, zc + dz, w), V(sgn * (xc - rx), yc + dy, zc + dz, w),
                   V(sgn * (xc - rx), yc - dy, zc - dz, w), V(sgn * (xc + rx), yc - dy, zc - dz, w)]
            for j in range(4):
                j2 = (j + 1) % 4
                faces.append(((prev[j], prev[j2], cur[j2], cur[j]), "leg", "side"))
            prev = cur
        faces.append((tuple(prev), "leg", "side"))   # the sole


def tail_point(s, across, up):
    return (across, TAIL_BASE[0] + TAIL_DIR[0] * s + TAIL_UP[0] * up,
            TAIL_BASE[1] + TAIL_DIR[1] * s + TAIL_UP[1] * up)


tail = []
for (s, r, wt) in TAIL_RINGS:   # corners: top L, bottom L, bottom R, top R
    tail.append([V(*tail_point(s, r, r), wt), V(*tail_point(s, r, -r), wt),
                 V(*tail_point(s, -r, -r), wt), V(*tail_point(s, -r, r), wt)])
o, (tl, bl, br, tr) = ring[0], tail[0]
for f in [(o[7], o[0], tl, tr), (o[0], o[1], tl), (o[1], o[2], bl, tl), (o[2], o[3], bl),
          (o[3], o[4], br, bl), (o[4], o[5], br), (o[5], o[6], tr, br), (o[6], o[7], tr)]:
    faces.append((f, "body", "side"))
for a, b in zip(tail, tail[1:]):
    for j in range(4):
        j2 = (j + 1) % 4
        faces.append(((a[j], a[j2], b[j2], b[j]), "tail", "side"))
tip = V(*tail_point(TAIL_TIP, 0, 0), {"tail4": 1})
for j in range(4):
    faces.append(((tail[-1][j], tail[-1][(j + 1) % 4], tip), "tail", "side"))

print("cat: %d vertices, %d triangles" % (len(verts), sum(len(f[0]) - 2 for f in faces)))

# ---------------------------------------------------------------------------
# Texture: every texel takes its color from the place on the cat it shows


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def bands(x, centers, width):
    d = np.min(np.abs(x[:, None] - np.asarray(centers)[None, :]), axis=1)
    return 1.0 - smooth(width * 0.5, width, d)


FUR = np.array([0.80, 0.55, 0.29])
DARK = np.array([0.55, 0.33, 0.15])
CREAM = np.array([0.95, 0.88, 0.76])
PINK = np.array([0.88, 0.58, 0.55])
EYE = np.array([0.72, 0.74, 0.25])
BLACK = np.array([0.08, 0.06, 0.05])


def mix(a, b, t):
    return a * (1.0 - t[:, None]) + b * t[:, None]


def color_of(part, island, p):
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    col = np.tile(FUR, (len(p), 1))
    if island == "face":
        if part == "ear":   # the inside of the ear
            t = np.clip((z - 0.350) / 0.045, 0.0, 1.0)
            d = np.hypot(x - (0.045 + 0.004 * t), (z - (0.350 + 0.045 * t)) * 0.35)
            return mix(col, PINK, 1.0 - smooth(0.005, 0.009, d))
        col = mix(col, DARK, 0.7 * bands(x, [0.012, 0.030], 0.005) * smooth(0.340, 0.350, z))
        muzzle = 1.0 - smooth(0.8, 1.15, np.hypot(x / 0.040, (z - 0.287) / 0.033))
        col = mix(col, CREAM, np.maximum(muzzle, 1.0 - smooth(0.268, 0.280, z)))
        col = mix(col, PINK, (1.0 - smooth(0.6, 1.0, np.hypot(x / 0.009, (z - 0.301) / 0.0065))))
        # the eyes: slanted ellipses, the outer corners up
        ex, ez = x - 0.034, z - 0.327
        ca, sa = cos(radians(14)), sin(radians(14))
        u, v = ex * ca + ez * sa, -ex * sa + ez * ca
        e = np.hypot(u / 0.0115, v / 0.0078)
        col = mix(col, BLACK, 1.0 - smooth(1.0, 1.45, e))
        col = mix(col, EYE, 1.0 - smooth(0.75, 0.95, e))
        col = mix(col, BLACK, 1.0 - smooth(0.7, 1.0, np.hypot(u / 0.0038, v / 0.0072)))
        return col
    if part == "tail":
        s = (y - TAIL_BASE[0]) * TAIL_DIR[0] + (z - TAIL_BASE[1]) * TAIL_DIR[1]
        t = np.maximum(bands(s, [0.055, 0.105, 0.155, 0.205], 0.011), smooth(0.235, 0.250, s))
        return mix(col, DARK, 0.8 * t)
    if part == "leg":
        col = mix(col, DARK, 0.6 * bands(z, [0.085, 0.115], 0.008) * (1.0 - smooth(0.125, 0.145, z)))
        return mix(col, CREAM, 1.0 - smooth(0.030, 0.055, z))
    # trunk, neck, head and the backs of the ears: stripes over the back, a
    # darker line along it, and cream below a line that rises to the throat
    ys = y + 0.35 * (z - 0.21)
    stripes = bands(ys, [-0.285, -0.262, -0.150, -0.110, -0.070, -0.020, 0.030, 0.080, 0.120, 0.165], 0.011)
    upper = np.interp(y, [-0.40, -0.23, -0.165, 0.25], [0.335, 0.335, 0.205, 0.205])
    col = mix(col, DARK, 0.75 * stripes * smooth(upper - 0.02, upper + 0.02, z))
    back = np.interp(y, [-0.40, -0.24, -0.165, 0.25], [0.352, 0.350, 0.262, 0.258])
    col = mix(col, DARK, 0.5 * smooth(back - 0.012, back, z))
    line = np.interp(y, [-0.40, -0.245, -0.165, -0.115, 0.25], [0.278, 0.278, 0.232, 0.172, 0.172])
    col = mix(col, CREAM, 1.0 - smooth(line - 0.012, line + 0.012, z))
    if part == "ear":
        col = mix(col, DARK, np.full(len(p), 0.3))
    return col


def make_texture():
    tex = np.tile(FUR, (TEX_H, TEX_W, 1))
    covered = np.zeros((TEX_H, TEX_W), bool)
    order = {"body": 0, "head": 0, "ear": 1, "tail": 1, "leg": 2}
    for idx, part, island in sorted(faces, key=lambda f: order[f[1]]):
        for j in range(1, len(idx) - 1):
            tri = [idx[0], idx[j], idx[j + 1]]
            P = np.array([verts[i] for i in tri])
            uv = np.array([uv_px(island, verts[i]) for i in tri])
            x0, y0 = np.maximum(np.floor(uv.min(0)).astype(int), 0)
            x1 = min(int(math.ceil(uv[:, 0].max())), TEX_W - 1)
            y1 = min(int(math.ceil(uv[:, 1].max())), TEX_H - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            (ax, ay), (bx, by), (cx, cy) = uv
            area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
            if abs(area) < 1e-6:
                continue
            w1 = ((gx - ax) * (cy - ay) - (gy - ay) * (cx - ax)) / area
            w2 = ((bx - ax) * (gy - ay) - (by - ay) * (gx - ax)) / area
            w0 = 1.0 - w1 - w2
            inside = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
            if not inside.any():
                continue
            pts = (w0[inside][:, None] * P[0] + w1[inside][:, None] * P[1] + w2[inside][:, None] * P[2])
            ys, xs = np.nonzero(inside)
            tex[ys + y0, xs + x0] = color_of(part, island, pts)
            covered[ys + y0, xs + x0] = True
    # Spread the colors over the texels just outside the faces (what bilinear
    # sampling and faces seen edge on in the projection read)
    for _ in range(6):
        acc = np.zeros_like(tex)
        cnt = np.zeros(covered.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            sc = np.roll(covered, (dy, dx), (0, 1))
            acc += np.roll(tex, (dy, dx), (0, 1)) * sc[:, :, None]
            cnt += sc
        grow = ~covered & (cnt > 0)
        tex[grow] = acc[grow] / cnt[grow][:, None]
        covered |= grow
    rgba = np.concatenate([np.clip(tex, 0, 1), np.ones((TEX_H, TEX_W, 1))], axis=2)
    img = bpy.data.images.new("cat_tmp", TEX_W, TEX_H, alpha=False)
    img.pixels.foreach_set(rgba[::-1].astype(np.float32).ravel())   # bottom row first
    img.filepath_raw = PNG
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


# ---------------------------------------------------------------------------
# Scene

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = FPS
scene.frame_start = 0
scene.view_settings.view_transform = "Standard"
bpy.context.preferences.filepaths.save_version = 0   # no cat.blend1

if not (KEEP_TEXTURE and os.path.exists(PNG)):
    make_texture()

mesh = bpy.data.meshes.new("cat")
mesh.from_pydata(verts, [], [f[0] for f in faces])
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
bm.to_mesh(mesh)
bm.free()
uv_layer = mesh.uv_layers.new(name="UVMap")
for poly in mesh.polygons:
    poly.use_smooth = True
    island = faces[poly.index][2]
    for li in poly.loop_indices:
        u, v = uv_px(island, verts[mesh.loops[li].vertex_index])
        uv_layer.data[li].uv = (u / TEX_W, 1.0 - v / TEX_H)
mesh.update()

image = bpy.data.images.load(PNG)
mat = bpy.data.materials.new("cat")
mat.use_nodes = True
bsdf = mat.node_tree.nodes["Principled BSDF"]
bsdf.inputs["Roughness"].default_value = 1.0
tex_node = mat.node_tree.nodes.new("ShaderNodeTexImage")
tex_node.image = image
mat.node_tree.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])
mesh.materials.append(mat)

cat = bpy.data.objects.new("cat", mesh)
scene.collection.objects.link(cat)

# ---------------------------------------------------------------------------
# Armature

arm_data = bpy.data.armatures.new("cat_rig")
arm = bpy.data.objects.new("cat_rig", arm_data)
scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
eb = arm_data.edit_bones


def bone(name, head, tail, parent=None, connect=False, deform=True):
    b = eb.new(name)
    b.head, b.tail = Vector(head), Vector(tail)
    d = b.tail - b.head
    b.align_roll(Vector((0, -d.z, d.y)))   # local X = +X
    if parent:
        b.parent = eb[parent]
        b.use_connect = connect
    b.use_deform = deform
    return b


def yz(p, x=0.0):
    return (x, p[0], p[1])


bone("root", (0, 0, 0), (0, -0.1, 0), deform=False)
ends = [p for _, p in SPINE[1:]] + [HEAD_END]
prev = "root"
for (name, head), end in zip(SPINE, ends):
    bone(name, yz(head), yz(end), prev, connect=prev != "root")
    prev = name
prev = "hips"
for i in range(4):
    a = tail_point(TAIL_JOINT * i, 0, 0)
    b = tail_point(TAIL_JOINT * (i + 1), 0, 0)
    bone("tail%d" % (i + 1), a, b, prev, connect=i > 0)
    prev = "tail%d" % (i + 1)
IK = {}   # control bone -> (the bone the IK constraint goes on, the bone that copies its rotation)
for name, leg in LEGS.items():
    for sgn, suffix in ((1, ".L"), (-1, ".R")):
        x = sgn * leg["x"]
        prev = "hips" if name == "hind" else "chest"
        for i, b in enumerate(leg["bones"]):
            bone(b + suffix, yz(leg["joints"][i], x), yz(leg["joints"][i + 1], x), prev, connect=i > 0)
            prev = b + suffix
        ctl = "ik_" + name + suffix
        bone(ctl, yz(leg["joints"][2], x), yz(leg["joints"][3], x), "root", deform=False)
        IK[ctl] = (leg["bones"][1] + suffix, leg["bones"][2] + suffix)
bpy.ops.object.mode_set(mode="OBJECT")

for b in arm_data.bones:
    assert abs(b.x_axis.x - 1.0) < 1e-4, (b.name, b.x_axis)
for pb in arm.pose.bones:
    pb.rotation_mode = "XYZ"
for ctl, (mid, end) in IK.items():
    pb = arm.pose.bones
    c = pb[mid].constraints.new("IK")
    c.target, c.subtarget, c.chain_count = arm, ctl, 2
    for b in (pb[mid], pb[mid].parent):   # the leg bends in its plane only
        b.lock_ik_y = b.lock_ik_z = True
    c = pb[end].constraints.new("COPY_ROTATION")
    c.target, c.subtarget = arm, ctl
    c.target_space = c.owner_space = "WORLD"

for name in sorted({k for w in weights for k in w}):
    g = cat.vertex_groups.new(name=name)
    for i, w in enumerate(weights):
        if name in w:
            g.add([i], w[name], "REPLACE")
cat.parent = arm
mod = cat.modifiers.new("Armature", "ARMATURE")
mod.object = arm

# ---------------------------------------------------------------------------
# Motions. A pose is a dict of what differs from the rest pose:
#   hips: (dy, dz, rx, rz, ry)   the body: meters and degrees. It pitches (rx)
#         about its middle, PIVOT, which dy and dz move
#   spine, chest, neck, head, tail1..4: (rx, rz)   degrees
#   ik_*: (dy, dz, rx[, "body"])  the ankle and the paw's pitch (positive: the
#         toes trail); with "body" the offset is from where the ankle would be
#         if the leg were rigid with the hips, for poses in the air
# All motions are in place: the application moves the cat.

FK = ["spine", "chest", "neck", "head", "tail1", "tail2", "tail3", "tail4"]
HIPS_HEAD = Vector(SPINE[0][1])
PIVOT = Vector((0.0, 0.205))
REST = {b.name: b.matrix_local.to_3x3() for b in arm_data.bones}
ANKLE = {ctl: Vector(LEGS[ctl[3:-2]]["joints"][2]) for ctl in IK}
TAIL_STILL = [(-45, 0), (-5, 0), (10, 0), (20, 0)]


def stand(**kw):
    p = {"hips": (0, 0, 0, 0, 0)}
    for n in FK[:4]:
        p[n] = (0, 0)
    for i in range(4):
        p["tail%d" % (i + 1)] = TAIL_STILL[i]
    for ctl in IK:
        p[ctl] = (0, 0, 0)
    p.update(kw)
    return p


def feet(front=None, hind=None):
    d = {}
    for ctl in IK:
        v = front if "front" in ctl else hind
        if v is not None:
            d[ctl] = v
    return d


def tail_pose(pitch, sway=(0, 0, 0, 0), phase=0.0, lag=0.6):
    return {"tail%d" % (i + 1): (pitch[i], sway[i] * sin(phase - lag * i)) for i in range(4)}


def apply_pose(p):
    pb = arm.pose.bones
    dy, dz, rx, rz, ry = p["hips"]
    a = radians(rx)

    def turn(v):
        return Vector((v.x * cos(a) - v.y * sin(a), v.x * sin(a) + v.y * cos(a)))

    hips = PIVOT + Vector((dy, dz)) + turn(HIPS_HEAD - PIVOT)   # where the hips' joint goes
    pb["hips"].location = REST["hips"].transposed() @ Vector((0, hips.x - HIPS_HEAD.x, hips.y - HIPS_HEAD.y))
    pb["hips"].rotation_euler = Euler((radians(rx), radians(ry), radians(rz)), "XYZ")
    for n in FK:
        pb[n].rotation_euler = Euler((radians(p[n][0]), 0, radians(p[n][1])), "XYZ")
    for ctl in IK:
        fy, fz, frx = p[ctl][:3]
        if len(p[ctl]) > 3:   # rigid with the hips
            at = hips + turn(ANKLE[ctl] - HIPS_HEAD + Vector((fy, fz)))
            fy, fz, frx = at.x - ANKLE[ctl].x, at.y - ANKLE[ctl].y, frx + rx
        pb[ctl].location = REST[ctl].transposed() @ Vector((0, fy, fz))
        pb[ctl].rotation_euler = Euler((radians(frx), 0, 0), "XYZ")


def make_action(name, keys):
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm.animation_data.action = act
    pb = arm.pose.bones
    for frame, pose in keys:
        apply_pose(pose)
        for n in ["hips"] + list(IK):
            pb[n].keyframe_insert("location", frame=frame)
        for n in ["hips"] + FK + list(IK):
            pb[n].keyframe_insert("rotation_euler", frame=frame)
    return act


def cycle(fn, frames, step):
    return [(f, fn(f / frames)) for f in range(0, frames + 1, step)]


def step_of(ph, duty, travel, lift, bias, toe):
    # One leg of a gait in place: on the ground for `duty` of the cycle,
    # moving back by `travel`, then lifted and swung forward
    if ph < duty:
        return (bias - travel / 2 + travel * ph / duty, 0.0, 0.0)
    s = (ph - duty) / (1.0 - duty)
    return (bias + travel / 2 - travel * (0.5 - 0.5 * cos(pi * s)), lift * sin(pi * s),
            toe * sin(pi * s) * (1.0 - s))


def idle(t):
    w = 2 * pi * t
    p = stand(hips=(0, -0.003 * (0.5 - 0.5 * cos(2 * w)), 0, 0, 0),
              chest=(1.0 * sin(2 * w), 0), neck=(0, 4 * sin(w)), head=(2 * sin(2 * w + 1), 8 * sin(w)))
    p.update(tail_pose([t[0] for t in TAIL_STILL], (8, 12, 16, 20), w, 0.7))
    return p


def walk(t):
    w = 2 * pi * t
    p = stand(hips=(0, -0.004 + 0.003 * cos(2 * w), 0, -3 * cos(w), 0),
              spine=(0, 2 * cos(w)), chest=(0, 2 * cos(w)), neck=(0, -0.5 * cos(w)),
              head=(1.5 * sin(2 * w + 0.5), -0.5 * cos(w)))
    for ctl, o in (("ik_hind.L", 0.0), ("ik_front.L", 0.25), ("ik_hind.R", 0.5), ("ik_front.R", 0.75)):
        hind = "hind" in ctl
        p[ctl] = step_of((t - o) % 1.0, 0.65, 0.15, 0.03, -0.015 if hind else -0.01, 35 if hind else 25)
    p.update(tail_pose([t[0] for t in TAIL_STILL], (6, 8, 10, 12), w))
    return p


def run(t):
    # A gallop: the hind legs push, the body stretches, the front legs land,
    # the body gathers. f: +1 gathered (the back arched), -1 stretched
    w = 2 * pi * t
    f = cos(2 * pi * (t - 0.9))
    p = stand(hips=(0, -0.015 + 0.008 * sin(2 * pi * (t - 0.2)), -10 * f, 0, 0),
              spine=(10 * f, 0), chest=(10 * f, 0), neck=(-6 * f, 0), head=(-6 * f, 0))
    for ctl, o in (("ik_hind.L", 0.0), ("ik_hind.R", 0.08), ("ik_front.L", 0.50), ("ik_front.R", 0.58)):
        if "hind" in ctl:
            p[ctl] = step_of((t - o) % 1.0, 0.3, 0.20, 0.06, -0.035, 50)
        else:
            p[ctl] = step_of((t - o) % 1.0, 0.3, 0.17, 0.06, -0.02, 35)
    p.update(tail_pose((-30 + 8 * f, 0, 4, 6), (3, 4, 5, 6), w))
    return p


AIR_TAIL = tail_pose((-25, 0, 5, 5))
AIR_FEET = feet(front=(-0.06, 0.03, -25, "body"), hind=(0.10, 0.05, 50, "body"))


def air_pose(rx=-6.0, dy=0.0, **kw):
    p = stand(hips=(dy, 0.02, rx, 0, 0), spine=(-5, 0), chest=(-5, 0), neck=(8, 0), head=(8, 0))
    p.update(AIR_TAIL)
    p.update(AIR_FEET)
    p.update(kw)
    return p


def air(t):
    w = 2 * pi * t
    p = air_pose()
    p.update(feet(front=(-0.06 + 0.008 * sin(w), 0.03, -25, "body"),
                  hind=(0.10 - 0.008 * sin(w), 0.05, 50, "body")))
    p.update(tail_pose((-25, 0, 5, 5), (4, 6, 8, 10), w))
    return p


LOW_TAIL = tail_pose((-55, -5, 5, 10))
JUMP = [
    (0, stand()),
    (5, stand(hips=(0.025, -0.055, -6, 0, 0), spine=(6, 0), chest=(-4, 0), neck=(-8, 0), head=(-10, 0),
              **LOW_TAIL)),
    (8, stand(hips=(-0.05, 0.10, -38, 0, 0), spine=(-4, 0), chest=(-4, 0), neck=(10, 0), head=(14, 0),
              **feet(front=(0.01, 0.045, 35, "body"), hind=(-0.01, 0.03, 35)), **AIR_TAIL)),
    (11, stand(hips=(-0.05, 0.10, -30, 0, 0), spine=(-5, 0), chest=(-5, 0), neck=(10, 0), head=(12, 0),
               **feet(front=(-0.04, 0.04, -10, "body"), hind=(0.09, 0.03, 55, "body")), **AIR_TAIL)),
    (14, air_pose(rx=-22)),
]
LAND = [
    (0, air_pose(rx=18, **feet(front=(-0.05, -0.02, -15, "body")))),
    (3, stand(hips=(0, 0.012, 16, 0, 0), neck=(-10, 0), head=(-8, 0),
              **feet(front=(-0.03, 0, 0), hind=(0.07, 0.05, 40, "body")), **AIR_TAIL)),
    (6, stand(hips=(-0.01, -0.02, 6, 0, 0), spine=(8, 0), chest=(4, 0), neck=(-8, 0), head=(-4, 0),
              **feet(hind=(-0.03, 0, 0)), **LOW_TAIL)),
    (9, stand(hips=(0, -0.04, 0, 0, 0), spine=(4, 0), **LOW_TAIL)),
    (14, stand()),
]
DROP = [
    (0, stand()),
    (5, stand(hips=(-0.02, -0.02, 20, 0, 0), neck=(10, 0), head=(15, 0),
              **feet(front=(-0.09, -0.08, -20)))),
    (8, stand(hips=(-0.07, -0.035, 38, 0, 0), neck=(6, 0), head=(8, 0),
              **feet(front=(-0.05, -0.01, -20, "body"), hind=(0.0, 0.02, 30)), **AIR_TAIL)),
    (12, air_pose(rx=30, dy=-0.04)),
]

arm.animation_data_create()
actions = [
    make_action("idle", cycle(idle, 96, 8)),
    make_action("walk", cycle(walk, 24, 2)),
    make_action("run", cycle(run, 12, 1)),
    make_action("jump", JUMP),
    make_action("air", cycle(air, 24, 4)),
    make_action("land", LAND),
    make_action("drop", DROP),
]
# One NLA track per motion: what the glTF exporter turns into animations. The
# tracks are muted so that the action being edited is all that shows.
arm.animation_data.action = None
for act in actions:
    track = arm.animation_data.nla_tracks.new()
    track.name = act.name
    track.strips.new(act.name, 0, act)
    track.mute = True
arm.animation_data.action = actions[0]
scene.frame_end = 96
scene.frame_set(0)

bpy.ops.wm.save_as_mainfile(filepath=BLEND, compress=True)
image.filepath = "//cat.png"
bpy.ops.wm.save_mainfile(compress=True)
print("wrote", BLEND)
