# Renders the owl, ring and sphere of the "Psygnosis presents" picture with Blender's Cycles.
# Then letters.py adds the lettering.
#   python scene.py WORKDIR [width] [samples]      (pip install bpy numpy pillow scipy)
# Positions are in "c" units, measured on the original picture; see layout.py.
import bpy, sys, os, math, random
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import gaussian_filter, map_coordinates
from layout import C_X, C_Y, C_S, FRAME_W, FRAME_H

out = os.path.abspath(sys.argv[1]); os.makedirs(out, exist_ok=True)
WIDTH = int(sys.argv[2]) if len(sys.argv) > 2 else 960
SAMPLES = int(sys.argv[3]) if len(sys.argv) > 3 else 32
random.seed(7); rng = np.random.default_rng(7)

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
P = lambda x, y, d=0.0: Vector((x / 100, d, -y / 100))       # d < 0 is nearer the camera

# ---- textures ---------------------------------------------------------------
def save(name, a):
    p = os.path.join(out, name)
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(p)
    return p

def feather_tex(name, bars, soft, splits):
    H, W = 1536, 384
    t = np.linspace(0, 1, H)[:, None] * np.ones((1, W)); s = np.linspace(-1, 1, W)[None, :] * np.ones((H, 1))
    a = np.abs(s)
    barb = t - 0.13 * a                                     # barbs sweep towards the tip
    n1 = gaussian_filter(rng.standard_normal(6000), 2.2); n1 /= n1.std()
    n2 = gaussian_filter(rng.standard_normal(6000), 14); n2 /= n2.std()
    idx = np.clip(((barb + .2) * 4000).astype(int), 0, 2999) + (s > 0) * 3000
    fine, wide = n1[idx], n2[idx]
    prof = np.clip(np.minimum(1, (t / .16) ** .6) * np.clip((1 - t) / (.26 if not soft else .5), 0, 1) ** .5, 0, 1)
    edge = prof * (.93 + .035 * fine * (1 + 2 * soft) + .035 * wide)
    alpha = np.clip((edge - a) * (40 if not soft else 7), 0, 1)
    for _ in range(splits):                                 # a vane that came apart
        c, sd, w = rng.uniform(.35, .9), rng.choice([-1, 1]), rng.uniform(.002, .006)
        gap = np.abs(barb - c) < w * np.clip((a - .35) / .5, 0, 1) * 2
        alpha[gap & (s * sd > 0)] = 0
    wob = gaussian_filter(rng.standard_normal((H, W)), 22); wob /= wob.std()
    b = .5 + .5 * np.sin((t * bars + .25 * a + .05 * wob) * 2 * np.pi)
    b = np.clip((b - .42) * 2.2 + .5, 0, 1)
    v = .58 + .33 * b + .05 * fine + .03 * wob
    v *= .82 + .18 * (1 - a)
    v = np.where(a < .028 * (1.2 - t), .95, v)
    h = .5 + .13 * fine + np.exp(-(a / .04) ** 2) * .4
    return save(name + "_c.png", np.dstack([v, v, v, alpha])), save(name + "_h.png", h)

def image(path, data=False):
    i = bpy.data.images.load(path)
    if data: i.colorspace_settings.name = "Non-Color"
    return i

def material(name):
    m = bpy.data.materials.new(name); m.use_nodes = True
    return m, m.node_tree.nodes, m.node_tree.links, m.node_tree.nodes["Principled BSDF"]

def feather_mat(name, tex, dark, light, rough=.55):
    m, N, L, b = material(name)
    c = N.new("ShaderNodeTexImage"); c.image = image(tex[0], True)
    h = N.new("ShaderNodeTexImage"); h.image = image(tex[1], True)
    r = N.new("ShaderNodeValToRGB")
    r.color_ramp.elements[0].position = .5; r.color_ramp.elements[0].color = (*dark, 1)
    r.color_ramp.elements[1].position = .95; r.color_ramp.elements[1].color = (*light, 1)
    oi = N.new("ShaderNodeObjectInfo"); mr = N.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = .72; mr.inputs["To Max"].default_value = 1.12
    hs = N.new("ShaderNodeHueSaturation"); bu = N.new("ShaderNodeBump")
    bu.inputs["Strength"].default_value = .35; bu.inputs["Distance"].default_value = .02
    L.new(c.outputs["Color"], r.inputs[0]); L.new(r.outputs[0], hs.inputs["Color"])
    L.new(oi.outputs["Random"], mr.inputs[0]); L.new(mr.outputs[0], hs.inputs["Value"])
    L.new(hs.outputs[0], b.inputs["Base Color"]); L.new(c.outputs["Alpha"], b.inputs["Alpha"])
    L.new(h.outputs["Color"], bu.inputs["Height"]); L.new(bu.outputs[0], b.inputs["Normal"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["Sheen Weight"].default_value = .35; b.inputs["Sheen Tint"].default_value = (.75, .7, 1, 1)
    return m

def feather_mesh(name, mat, camber, bend):
    nl, nw = 14, 8; v, f, uv = [], [], []
    for i in range(nl + 1):
        for j in range(nw + 1):
            t, s = i / nl, j / nw * 2 - 1
            v.append((s * .5 + .06 * t * t, t, -camber * s * s + bend * t * t)); uv.append((j / nw, 1 - t))
    for i in range(nl):
        for j in range(nw):
            k = i * (nw + 1) + j; f.append((k, k + 1, k + nw + 2, k + nw + 1))
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    l = me.uv_layers.new()
    for lp in me.loops: l.data[lp.index].uv = uv[lp.vertex_index]
    for p in me.polygons: p.use_smooth = True
    me.materials.append(mat)
    return me

def add(me):
    o = bpy.data.objects.new(me.name, me); sc.collection.objects.link(o); return o

def feather(me, base, tip, width, normal=Vector((0, -1, 0)), twist=0.0):
    d = tip - base; ln = d.length
    if ln < 1e-4: return
    y = d / ln; z = (normal - y * normal.dot(y)).normalized(); x = y.cross(z)
    M = Matrix((x, y, z)).transposed().to_4x4()
    add(me).matrix_world = Matrix.Translation(base) @ M @ Matrix.Rotation(twist, 4, "Y") @ Matrix.Diagonal((width, ln, ln, 1))

def along(pts, t):
    pts = np.array(pts, float); seg = np.r_[0, np.cumsum(np.hypot(*np.diff(pts, axis=0).T))]
    return np.array([np.interp(t * seg[-1], seg, pts[:, i]) for i in (0, 1)])

flight, flight2, body = (feather_tex("flight", 8.5, False, 4), feather_tex("flight2", 9.5, False, 7), feather_tex("body", 1.6, True, 0))
LILAC, DEEP = (.52, .42, .66), (.055, .032, .095)
mWing = [feather_mat("wing%d" % i, t, DEEP, LILAC) for i, t in enumerate((flight, flight2))]
mFar = feather_mat("far", flight, (.05, .03, .085), (.20, .14, .29))
mCov = feather_mat("cov", body, (.16, .11, .24), (.50, .41, .64))
mDark = feather_mat("dark", body, (.07, .045, .115), (.27, .20, .38))
mBody = feather_mat("body", body, (.17, .11, .25), (.60, .50, .72))
mPale = feather_mat("pale", body, (.40, .32, .52), (.80, .72, .90))
mBlack = feather_mat("black", body, (.006, .004, .012), (.02, .014, .035))
WING = [feather_mesh("w%d" % i, m, .05, b) for i, m in enumerate(mWing) for b in (-.05, .04)]
mk = lambda n, m: [feather_mesh(n + str(i), m, .10, b) for i, b in enumerate((-.10, -.16))]
FAR, COV, DARK, BODY, PALE, BLACK = [feather_mesh("far", mFar, .05, -.03)], mk("cov", mCov), mk("dark", mDark), mk("body", mBody), mk("pale", mPale), mk("black", mBlack)
pick = random.choice; J = lambda a: random.uniform(-a, a)

# ---- wings ------------------------------------------------------------------
def wing(bones, tips, rows, far=False):
    for (count, frac, width, depth, meshes) in rows:
        for i in range(count):
            t = (i + .5) / count
            b, e = along(bones, t), along(tips, t)
            if frac < 1: e = b + (e - b) * (frac + J(.025))
            else: e = e + np.array([J(5), J(5)])
            d = depth - .22 * t + J(.004)
            n = Vector((-.28 + J(.05), -1, .18 + J(.05)))
            feather(pick(meshes), P(*b, d), P(*e, d - .03), width / 100, n, .16 + J(.05))

handTips = [(330, -62), (285, -50), (235, -22), (185, 22), (130, 52), (78, 82), (62, 142), (92, 210), (120, 256), (165, 302)]
armTips = [(195, 325), (232, 372), (250, 430), (278, 492), (322, 556), (385, 606), (440, 624), (500, 632)]
hand, arm = [(366, 80), (385, 200), (405, 300)], [(405, 300), (440, 430), (500, 530), (556, 596)]
wing(hand, handTips, [(11, 1, 62, 0, WING), (15, .66, 50, -.10, WING), (20, .47, 40, -.19, COV), (24, .31, 34, -.27, COV), (26, .18, 26, -.34, COV)])
wing(arm, armTips, [(15, 1, 66, -.24, WING), (19, .70, 52, -.34, WING), (23, .52, 42, -.43, COV), (28, .36, 36, -.51, COV), (32, .22, 28, -.58, COV)])
wing([(560, 500), (610, 470), (668, 480)], [(470, 262), (500, 228), (545, 200), (592, 184), (642, 170), (694, 172), (716, 240), (712, 320), (700, 395)],
     [(15, 1, 50, 1.6, FAR), (18, .66, 42, 1.5, FAR), (22, .42, 36, 1.4, DARK), (24, .24, 30, 1.3, DARK)], True)

def inside(p, poly):
    r = False; j = len(poly) - 1
    for i in range(len(poly)):
        (a, b), (c, d) = poly[i], poly[j]
        if (b > p[1]) != (d > p[1]) and p[0] < (c - a) * (p[1] - b) / (d - b) + a: r = not r
        j = i
    return r

# The dark lining between the arm and the shoulder, feathers lying from the shoulder up to the hand.
lining = [(356, 60), (376, 58), (430, 195), (500, 310), (585, 440), (640, 520), (640, 590), (560, 640), (505, 575), (440, 505), (432, 430), (408, 320), (378, 200)]
pts = []
while len(pts) < 420:
    p = (random.uniform(350, 640), random.uniform(55, 640))
    if inside(p, lining): pts.append(p)
pts.sort(key=lambda p: p[1])
for x, y in pts:
    k = (y - 60) / 580; ln = 44 + 26 * k
    a = math.radians(-112 - 20 * k + J(9))
    d = -.62 - .30 * k - .25 * math.sin(math.pi * min(1, max(0, (x - 350 - 200 * k) / 130)))
    n = Vector((.35, -1, .15))
    feather(pick(DARK if random.random() < .72 - .45 * k else COV), P(x, y, d), P(x + ln * math.cos(a), y + ln * math.sin(a), d + .05), (25 + 7 * k) / 100, n, J(.2))

# ---- body: feathers laid over ellipsoids ------------------------------------
def blob(c, r, rot=0.0, mat=None):
    me = bpy.data.meshes.new("blob")
    import bmesh
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=48, v_segments=24, radius=1); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    o = add(me); o.matrix_world = Matrix.Translation(P(*c)) @ Matrix.Rotation(rot, 4, "Y") @ Matrix.Diagonal((*[q / 100 for q in r], 1))
    if mat: me.materials.append(mat)
    return o

mSkin, _, _, b = material("skin"); b.inputs["Base Color"].default_value = (.10, .07, .16, 1); b.inputs["Roughness"].default_value = .9

def coat(o, count, length, width, meshes, flow=Vector((0, 0, -1)), lift=.16, keep=None, inset=.96):
    M = o.matrix_world; R = M.to_3x3().inverted().transposed(); g = math.pi * (3 - math.sqrt(5)); L = []
    for i in range(count * 2):
        z = 1 - 2 * (i + .5) / (count * 2); r = math.sqrt(1 - z * z); a = g * i
        p = Vector((r * math.cos(a), r * math.sin(a), z)); w = M @ (p * inset); n = (R @ p).normalized()
        if n.y > .35 or (keep and not keep(w)): continue
        f = flow(w) if callable(flow) else flow
        t = f - n * f.dot(n)
        if t.length < .05: continue
        t = (t.normalized() + Vector((J(.16), J(.16), J(.16)))).normalized()
        ln = length / 100 * random.uniform(.85, 1.15)
        feather(pick(meshes(w) if callable(meshes) else meshes), w, w + (t + n * lift).normalized() * ln, width / 100 * random.uniform(.9, 1.1), n + Vector((J(.1), 0, J(.1))), J(.12))

trunk = blob((622, 690, -.55), (82, 62, 128), math.radians(11), mSkin)
coat(trunk, 1100, 34, 19, BODY, Vector((-.18, 0, -1)))
neck = blob((640, 590, -.60), (82, 60, 62), 0, mSkin)
coat(neck, 500, 32, 19, lambda w: BODY if random.random() < .7 else COV, Vector((-.1, 0, -1)))
for c, r, a in [((545, 850, -.45), (50, 44, 115), 6), ((592, 868, -.62), (34, 34, 105), -10)]:
    th = blob(c, r, math.radians(a), mSkin); coat(th, 560, 36, 16, BODY, Vector((-.05, 0, -1)))

# tail
for i in range(7):
    t = i / 6; b0 = (532 - 6 * t, 700 + 22 * t); e = (372 + 118 * t, 905 + 6 * math.sin(3 * t))
    feather(pick(WING if i < 2 else FAR), P(*b0, .15 + .05 * i), P(*e, .2 + .05 * i), .44, Vector((-.3, -1, .1)), .15)
for i in range(3): feather(FAR[0], P(590 + 6 * i, 770, .1), P(600 + 9 * i, 900 - 8 * i, .12), .3)

# ---- feet -------------------------------------------------------------------
def tube(points, radii, mat, res=10):
    cu = bpy.data.curves.new("tube", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = 1; cu.bevel_resolution = 6; cu.use_fill_caps = True
    s = cu.splines.new("NURBS"); s.points.add(len(points) - 1); s.use_endpoint_u = True; s.order_u = 3; s.resolution_u = res
    for q, p, r in zip(s.points, points, radii): q.co = (*P(*p), 1); q.radius = r / 100
    cu.materials.append(mat); return add(cu)
mToe, N, L, b = material("toe"); b.inputs["Base Color"].default_value = (.36, .27, .46, 1); b.inputs["Roughness"].default_value = .6
nz = N.new("ShaderNodeTexVoronoi"); nz.inputs["Scale"].default_value = 26; bu = N.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = .5; bu.inputs["Distance"].default_value = .02
L.new(nz.outputs[0], bu.inputs["Height"]); L.new(bu.outputs[0], b.inputs["Normal"])
mClaw, _, _, b = material("claw"); b.inputs["Base Color"].default_value = (.03, .024, .045, 1); b.inputs["Roughness"].default_value = .16
def toe(pts, claw):
    tube(pts, [13, 13, 11, 9][:len(pts)], mToe); tube(claw, [8.5, 7, 4, .4], mClaw)
toe([(545, 935, -.7), (538, 960, -.9), (548, 975, -1.0)], [(546, 970, -1.0), (560, 984, -1.12), (566, 1004, -1.1), (558, 1026, -1.0)])
toe([(570, 940, -.8), (572, 958, -1.0), (590, 968, -1.12)], [(586, 966, -1.12), (606, 976, -1.24), (613, 1000, -1.2), (602, 1024, -1.1)])
toe([(606, 940, -.8), (622, 965, -1.0), (640, 985, -1.1)], [(636, 981, -1.1), (655, 996, -1.2), (655, 1018, -1.2), (638, 1036, -1.1)])
toe([(618, 935, -.7), (648, 962, -.85), (668, 988, -.95)], [(664, 984, -.95), (686, 1002, -1.05), (690, 1026, -1.0), (672, 1050, -.9)])

# ---- head -------------------------------------------------------------------
HX, HY = 692, 545
head = blob((HX - 4, HY + 2, -1.0), (90, 68, 62), 0, mSkin)
EY = [(664, 552), (733, 552)]
def disc(w):                                                # face feathers lie outwards from the eyes and the beak
    x, y = w.x * 100, -w.z * 100; c = EY[0] if x < 700 else EY[1]
    v = Vector((x - c[0], 0, -(y - c[1]))); return v.normalized() if v.length > 1 else Vector((0, 0, 1))
coat(head, 900, 22, 11, lambda w: PALE if w.z * -100 > 572 or w.z * -100 < 512 else (BODY if random.random() < .75 else DARK), disc, .10)
coat(head, 420, 24, 12, PALE, Vector((-.7, 0, .15)), .05, lambda w: w.z * -100 < 510)

def iris_tex():
    n = 1024; y, x = np.mgrid[-1:1:n * 1j, -1:1:n * 1j]; r = np.hypot(x, y); a = np.arctan2(y, x)
    k = gaussian_filter(rng.standard_normal((90, 1800)), (9, 1.6), mode="wrap"); k /= k.std()
    fib = k[np.clip((r * 60).astype(int), 0, 89), ((a + np.pi) / (2 * np.pi) * 1799).astype(int)]
    q = np.clip((r - .40) / .5, 0, 1)[..., None]
    col = (1 - q) * np.array([1.0, .50, .05]) + q * np.array([.80, .16, .01]); col = col * (1 + .20 * fib[..., None])
    col *= (1 - np.clip((r - .84) / .1, 0, 1))[..., None] * np.clip((r - .42) / .035, 0, 1)[..., None]
    return image(save("iris.png", col ** .8))
IRIS = iris_tex()
def eye(x, y, d, r, look=(0, 0), glow=.35):
    m, N, L, b = material("eye"); tc = N.new("ShaderNodeTexCoord"); mp = N.new("ShaderNodeMapping"); im = N.new("ShaderNodeTexImage"); im.image = IRIS; im.extension = "EXTEND"
    mp.inputs["Rotation"].default_value = (-math.pi / 2, 0, 0); mp.inputs["Scale"].default_value = (.54, .54, .54); mp.inputs["Location"].default_value = (.5 - look[0], .5 - look[1], 0)
    L.new(tc.outputs["Object"], mp.inputs[0]); L.new(mp.outputs[0], im.inputs[0]); L.new(im.outputs[0], b.inputs["Base Color"]); L.new(im.outputs[0], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = glow; b.inputs["Roughness"].default_value = .3; b.inputs["Coat Weight"].default_value = 1; b.inputs["Coat Roughness"].default_value = .02
    return blob((x, y, d), (r, r, r), 0, m)
for i, (x, y) in enumerate(EY):
    s = -1 if i == 0 else 1
    eye(x, y + 4, -1.56, 17, (0, 0), .5)
    for k in range(70):                                     # dark rim
        a = random.uniform(0, 2 * math.pi); r0 = 15; ln = random.uniform(9, 17)
        feather(pick(BLACK), P(x + r0 * math.cos(a), y + 4 + r0 * math.sin(a), -1.66), P(x + (r0 + ln) * math.cos(a), y + 4 + (r0 + ln) * math.sin(a), -1.58), .07)
    for k in range(46):                                     # brow, slanting down to the beak
        t = random.random(); bx, by = x - s * 24 + s * 56 * t, y + 1 - 24 * t + J(3)
        feather(pick(BLACK if k % 3 else DARK), P(bx, by, -1.80 + .08 * t), P(bx + s * 26, by - 13 + J(5), -1.72 + .1 * t), .085, Vector((0, -1, .5)))
    for k in range(34):
        t = random.random(); bx, by = x - s * 26 + s * 50 * t, y - 15 - 22 * t + J(4)
        feather(pick(PALE), P(bx, by, -1.78 + .1 * t), P(bx + s * 32, by - 9 + J(5), -1.66 + .12 * t), .10, Vector((0, -1, .7)))
    for k in range(20):                                     # crest
        ln = random.uniform(24, 46); bx, by = x + s * 34 + J(8), 512 + J(5)
        feather(pick(PALE if k % 2 else DARK), P(bx, by, -1.35 + J(.08)), P(bx + s * ln, by - ln * .28 + J(5), -1.25), .09)
tube([(699, 556, -1.66), (699, 570, -1.95), (700, 586, -1.95), (700, 600, -1.70)], [7, 11, 8, .5], mClaw)

# ---- ring -------------------------------------------------------------------
mRing, _, _, b = material("ring"); b.inputs["Base Color"].default_value = (.72, .60, .90, 1); b.inputs["Metallic"].default_value = .75; b.inputs["Roughness"].default_value = .30
bpy.ops.mesh.primitive_torus_add(major_radius=4.64, minor_radius=.085, major_segments=360, minor_segments=32, location=P(713, 632, .62), rotation=(math.pi / 2, 0, 0))
o = bpy.context.object; o.data.materials.append(mRing); bpy.ops.object.shade_smooth()
o.rotation_euler = (math.pi / 2 + .05, 0, 0)

# ---- sphere -----------------------------------------------------------------
SX, SY, SR = 1156, 1073, 231
def sphere_tex():
    n = 2048; q = lambda pts: [((x - SX) / SR * n / 2 + n / 2, (y - SY) / SR * n / 2 + n / 2) for x, y in pts]
    def mask(polys, lines=(), blur=1.5):
        im = Image.new("L", (n, n)); d = ImageDraw.Draw(im)
        for p in polys: d.polygon(q(p), fill=255)
        for p, w in lines: d.line(q(p), fill=255, width=int(w * n / 2 / SR), joint="curve")
        return np.asarray(im.filter(ImageFilter.GaussianBlur(blur)), float) / 255
    mir = lambda p: [(2 * SX - x, y) for x, y in p]
    black = [[(1118, 1036), (1132, 1050), (1138, 1078), (1156, 1100), (1174, 1078), (1184, 1050), (1198, 1036), (1192, 1072), (1198, 1100), (1178, 1106), (1158, 1160), (1136, 1106), (1114, 1096), (1124, 1072)],
             [(960, 1024), (1000, 1004), (1040, 1012), (1038, 1024)], [(1022, 1106), (1070, 1066), (1112, 1056), (1080, 1082)], [(985, 1080), (1032, 1052), (1022, 1068)],
             [(1024, 976), (1052, 972), (1078, 988), (1136, 1020), (1116, 1050), (1040, 1000)],
             [(1176, 1022), (1240, 984), (1262, 940), (1276, 956), (1322, 928), (1284, 966), (1300, 1022), (1268, 1000), (1200, 1040)]]
    # blue inlay: branching scratches round the rim and a tree below the beak
    lines = [([(1156, 930), (1156, 992)], 7), ([(1140, 934), (1172, 934)], 7), ([(1005, 905), (1045, 893), (1062, 884), (1090, 914)], 8), ([(1220, 905), (1236, 880), (1252, 904), (1308, 898)], 8),
             ([(965, 945), (1010, 962), (1040, 972)], 8), ([(1156, 1150), (1156, 1300)], 14), ([(1040, 1172), (1100, 1152), (1156, 1146), (1212, 1152), (1290, 1180)], 9),
             ([(1112, 1160), (1108, 1280)], 7), ([(1206, 1200), (1190, 1290)], 7), ([(1156, 1240), (1075, 1200), (1040, 1180)], 7), ([(1156, 1236), (1240, 1196), (1300, 1170)], 7), ([(1125, 1180), (1200, 1180)], 9)]
    r2 = random.Random(3)
    def branch(x, y, a, ln, w, dep):
        p = [(x, y)]
        for _ in range(6):
            a += r2.uniform(-.55, .55); x += math.cos(a) * ln / 6; y += math.sin(a) * ln / 6; p.append((x, y))
            if dep and r2.random() < .5: branch(x, y, a + r2.choice([-1, 1]) * r2.uniform(.6, 1.2), ln * .55, w * .7, dep - 1)
        lines.append((p, w))
    for k in range(24):
        a = math.radians(-28 + 236 * k / 23); R = SR * r2.uniform(.90, .97)
        branch(SX + R * math.cos(a), SY + R * math.sin(a), a + math.pi + r2.uniform(-.7, .7), r2.uniform(45, 85), r2.uniform(4, 7.5), 2)
    warp = lambda a, k: map_coordinates(a, [yy + k * wy, xx + k * wx], order=1, mode="nearest")
    yy, xx = np.mgrid[0:n, 0:n].astype(float); wx, wy = ((lambda z: z / z.std())(gaussian_filter(rng.standard_normal((n, n)), 26)) + .35 * (lambda z: z / z.std())(gaussian_filter(rng.standard_normal((n, n)), 7)) for _ in range(2))
    bk, bl = mask(black), mask([[(1146, 958), (1166, 958), (1172, 972), (1156, 992), (1140, 972)]], lines, 2)
    bk, bl = warp(bk, 3), warp(bl, 9)
    y, x = np.mgrid[-1:1:n * 1j, -1:1:n * 1j]
    g = sum(gaussian_filter(rng.standard_normal((n, n)), s) * s * w for s, w in ((60, 1), (24, .7), (8, .5), (2, .25))); g /= g.std()
    vein = np.exp(-(np.abs(gaussian_filter(rng.standard_normal((n, n)), 45) * 45 * 3.5) / .05) ** 1.0)
    base = np.array([.70, .60, .84]) * (1 + .09 * g)[..., None] * (1 - .28 * vein)[..., None]
    glow = np.exp(-((x ** 2 + ((y + .45) * 1.1) ** 2) / .16)); base = base + (np.array([.97, .93, 1.0]) - base) * glow[..., None] * .75
    col = base * (1 - bl[..., None]) + np.array([.12, .25, .66]) * (1 + .18 * g)[..., None] * bl[..., None]
    col = col * (1 - bk[..., None]) + np.array([.012, .008, .02]) * bk[..., None]
    col = col * (np.clip(1 - (x ** 2 + y ** 2), 0, 1) ** .42 * .95 + .05)[..., None]
    return image(save("ball_c.png", col)), image(save("ball_h.png", 1 - np.maximum(gaussian_filter(bl, 3) * .7, gaussian_filter(bk, 4))), True)
c, h = sphere_tex()
m, N, L, b = material("ball"); tc = N.new("ShaderNodeTexCoord"); mp = N.new("ShaderNodeMapping")
mp.inputs["Rotation"].default_value = (-math.pi / 2, 0, 0); mp.inputs["Scale"].default_value = (.5, .5, .5); mp.inputs["Location"].default_value = (.5, .5, 0)
ic, ih, bu = N.new("ShaderNodeTexImage"), N.new("ShaderNodeTexImage"), N.new("ShaderNodeBump"); ic.image, ih.image = c, h; ic.extension = ih.extension = "EXTEND"
L.new(tc.outputs["Object"], mp.inputs[0]); L.new(mp.outputs[0], ic.inputs[0]); L.new(mp.outputs[0], ih.inputs[0])
bu.inputs["Strength"].default_value = .6; bu.inputs["Distance"].default_value = .05
L.new(ih.outputs[0], bu.inputs["Height"]); L.new(bu.outputs[0], b.inputs["Normal"]); L.new(ic.outputs[0], b.inputs["Base Color"])
b.inputs["Roughness"].default_value = .32; b.inputs["Coat Weight"].default_value = 1; b.inputs["Coat Roughness"].default_value = .03
blob((SX, SY, -1.2), (SR, SR, SR), 0, m)
sz = lambda x, y: -1.2 - math.sqrt(max(0, SR ** 2 - (x - SX) ** 2 - (y - SY) ** 2)) / 100
for x, y in ((1077, 1024), (1238, 1022)): eye(x, y, sz(x, y) + .22, 41, (0, 0), .45)
# heavy lids of black stone cutting the eyes off at the top, as in the original
mLid, _, _, b = material("lid"); b.inputs["Base Color"].default_value = (.012, .009, .02, 1); b.inputs["Roughness"].default_value = .25
for pts in ([(1026, 984), (1052, 984), (1090, 1000), (1140, 1026)], [(1178, 1026), (1218, 1000), (1256, 976), (1290, 962)]):
    tube([(x, y, sz(x, y) - .17) for x, y in pts], [6, 15, 15, 3], mLid)

# ---- light, camera, render --------------------------------------------------
def area(loc, target, size, power, col, glossy=True):
    l = bpy.data.lights.new("a", "AREA"); l.size = size; l.energy = power; l.color = col
    o = bpy.data.objects.new("a", l); sc.collection.objects.link(o); o.location = loc
    o.visible_glossy = glossy
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
mid = P(700, 600)
area(P(150, -500, -9), mid, 2.6, 1950, (1, .95, .97))
area(P(1700, 100, -4), mid, 3, 520, (.45, .60, 1))
area(P(900, 1700, -7), mid, 5, 60, (.70, .45, 1), False)
area(P(500, -300, 7), mid, 5, 900, (.72, .66, 1))
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (.10, .085, .17, 1); w.node_tree.nodes["Background"].inputs[1].default_value = .22

cam = bpy.data.cameras.new("cam"); cam.type = "ORTHO"; o = bpy.data.objects.new("cam", cam); sc.collection.objects.link(o); sc.camera = o
cx, cy = (FRAME_W / 2 - C_X) / C_S, (FRAME_H / 2 - C_Y) / C_S       # the frame's centre in c units
o.location = P(cx, cy, -30); o.rotation_euler = (math.pi / 2, 0, 0); cam.ortho_scale = FRAME_W / C_S / 100; cam.clip_end = 100
r = sc.render; r.engine = "CYCLES"; r.resolution_x = WIDTH; r.resolution_y = round(WIDTH * FRAME_H / FRAME_W); r.film_transparent = True
sc.cycles.samples = SAMPLES; sc.cycles.use_denoising = True; sc.cycles.transparent_max_bounces = 48; sc.cycles.max_bounces = 6
sc.view_settings.view_transform = "Standard"
r.image_settings.file_format = "PNG"; r.image_settings.color_mode = "RGBA"; r.image_settings.color_depth = "16"; r.filepath = os.path.join(out, "scene.png")
bpy.ops.render.render(write_still=True)
