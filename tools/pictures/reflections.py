# Makes reflections.jpg, the "An Amiga game by Reflections" picture: a 3D scene plus stars and neon.
#   python reflections.py WORKDIR OUT.jpg [width] [samples]      (pip install bpy numpy pillow scipy)
# Positions are pixels of a 400 x 250 picture of the original; its perspective has the vanishing
# point VX, VY, with the eye 1 unit above the floor. The 16:9 frame shows a little more at the sides.
import bpy, sys, os, math, random
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter, distance_transform_edt, map_coordinates
work, out = os.path.abspath(sys.argv[1]), sys.argv[2]; os.makedirs(work, exist_ok=True)
W = int(sys.argv[3]) if len(sys.argv) > 3 else 1280; SAMPLES = int(sys.argv[4]) if len(sys.argv) > 4 else 32
H = W * 9 // 16
VX, VY, F = 440.0, 95.0, 400.0
TOP, HIGH = 5.0, 250.0; WIDE = HIGH * 16 / 9; LEFT = 205 - WIDE / 2; K = W / WIDE       # pixels -> output
rng = np.random.default_rng(4); random.seed(4)
at = lambda x, y, d: Vector(((x - VX) / F * d, d, -(y - VY) / F * d))                   # a pixel at depth d

bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
def material(name, col=(1, 1, 1), metal=0.0, rough=.4, coat=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Metallic"].default_value = metal; b.inputs["Roughness"].default_value = rough
    b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = .04
    return m, m.node_tree.nodes, m.node_tree.links, b
def add(data, mats=()):
    o = bpy.data.objects.new(data.name, data); sc.collection.objects.link(o)
    for m in mats: data.materials.append(m)
    return o
def box(a, b, mat, bevel=.02):
    c = [(a[i] + b[i]) / 2 for i in range(3)]; s = [abs(b[i] - a[i]) / 2 for i in range(3)]
    me = bpy.data.meshes.new("box")
    v = [(x * s[0], y * s[1], z * s[2]) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    me.from_pydata(v, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
    o = add(me, [mat]); o.location = c
    if bevel:
        q = o.modifiers.new("b", "BEVEL"); q.width = bevel; q.segments = 5
        for p in me.polygons: p.use_smooth = True
        o.modifiers.new("n", "WEIGHTED_NORMAL")
    return o

# ---- platform ---------------------------------------------------------------
X0, Y0, Y1, T = (206 - VX) / F * (F / 95), F / 95, F / 19, .72
mFloor, *_ = material("floor", (.004, .005, .010), 0, .045, 1)
mBlue, N, L, b = material("blue", (.026, .060, .215), .5, .34, .5)
nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 3; nz.inputs["Detail"].default_value = 9
rr = N.new("ShaderNodeMapRange"); rr.inputs["To Min"].default_value = .20; rr.inputs["To Max"].default_value = .52
L.new(nz.outputs[0], rr.inputs[0]); L.new(rr.outputs[0], b.inputs["Roughness"])
mTrim, *_ = material("trim", (.10, .20, .52), .85, .22, .6)
mDark, *_ = material("dark", (.01, .015, .05), .3, .5)
mTab, *_ = material("tab", (.13, .22, .52), .55, .26, .8)
mRod, *_ = material("rod", (.35, .45, .8), 1, .2)
FX = -40
box((FX, Y0 + .10, -1.04), (X0 - .10, Y1, -1.0), mFloor, 0)
box((FX, Y0 + .04, -1 - T + .02), (X0 - .04, Y1, -1.05), mDark, 0)
box((FX, Y0, -1.33), (X0, Y1 + .1, -1.012), mBlue, .025)                    # upper and lower panels, a seam between
box((FX, Y0, -1 - T), (X0, Y1 + .1, -1.352), mBlue, .025)
box((FX, Y0 - .008, -1.03), (X0 + .008, Y0 + .10, -.995), mTrim, .012)       # raised rim
box((X0 - .10, Y0 - .008, -1.03), (X0 + .008, Y1 + .1, -.995), mTrim, .012)
for i in range(1, 14): box((X0 - 1.25 * i - .006, Y0 - .004, -1.70), (X0 - 1.25 * i + .006, Y0 + .02, -1.03), mDark, 0)
for y in (4.72, 6.35, 8.25, 10.4, 12.75, 15.3, 18.0):                        # pads hanging over the side
    w = .27
    box((X0 - .16, y - w, -1.0), (X0 + .22, y + w, -.955), mTab, .022)
    box((X0 + .10, y - w, -1.60), (X0 + .235, y + w, -.956), mTab, .04)
    bpy.ops.mesh.primitive_cylinder_add(radius=.022, depth=1.6, location=(X0 + .17, y + .02, -2.3)); bpy.context.object.data.materials.append(mRod)

# ---- the name ---------------------------------------------------------------
UP = [(0, .73), (0, 1), (.90, 1), (1, .90), (1, .73)]; BAR = [(0, .73), (0, .91), (.1, 1), (1, 1), (1, .73)]
n_ = [(0, 0), (0, .62), (.90, .62), (1, .52), (1, 0), (.70, 0), (.70, .38), (.30, .38), (.30, 0)]
G = dict(R=[UP, n_], E=[BAR, [(.10, 0), (0, .10), (0, .62), (1, .62), (1, .42), (.30, .42), (.30, .20), (1, .20), (1, 0)]],
         F=[BAR, [(0, 0), (0, .62), (1, .62), (1, .42), (.30, .42), (.30, 0)]], L=[[(0, .73), (0, 1), (.30, 1), (.30, .73)], [(.10, 0), (0, .10), (0, .62), (.30, .62), (.30, .20), (1, .20), (1, 0)]],
         C=[BAR, [(.10, 0), (0, .10), (0, .62), (.30, .62), (.30, .20), (1, .20), (1, 0)]], T=[[(0, .73), (0, 1), (1, 1), (1, .73)], [(.35, 0), (.35, .62), (.65, .62), (.65, 0)]],
         I=[[(0, .73), (0, 1), (.32, 1), (.32, .73)], [(0, 0), (0, .62), (.32, .62), (.32, 0)]],
         O=[[(0, .73), (0, .91), (.1, 1), (.9, 1), (1, .91), (1, .73)], [(.10, 0), (0, .10), (0, .62), (.30, .62), (.30, .20), (.70, .20), (.70, .62), (1, .62), (1, .10), (.90, 0)]],
         N=[UP, n_], S=[BAR, [(0, 0), (0, .20), (.70, .20), (.70, .40), (0, .40), (0, .62), (.90, .62), (1, .52), (1, .10), (.90, 0)]])
def metal(name, stops, rough):
    m, N, L, b = material(name, (1, 1, 1), .92, rough, .3)
    g = N.new("ShaderNodeNewGeometry"); s = N.new("ShaderNodeSeparateXYZ"); r = N.new("ShaderNodeMapRange"); c = N.new("ShaderNodeValToRGB")
    r.inputs["From Min"].default_value = -1; r.inputs["From Max"].default_value = 0
    while len(c.color_ramp.elements) < len(stops): c.color_ramp.elements.new(.5)
    for e, (p, q) in zip(c.color_ramp.elements, stops): e.position = p; e.color = (*q, 1)
    L.new(g.outputs["Position"], s.inputs[0]); L.new(s.outputs["Z"], r.inputs[0]); L.new(r.outputs[0], c.inputs[0]); L.new(c.outputs[0], b.inputs["Base Color"])
    L.new(c.outputs[0], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = .10
    return m
mGold = metal("gold", [(0, (.05, .025, .012)), (.10, (.20, .11, .05)), (.30, (.66, .44, .24)), (.42, (.95, .78, .55)), (.50, (1, .95, .86)), (.60, (1, 1, 1))], .13)
mSteel = metal("steel", [(.72, (.09, .15, .42)), (.80, (.03, .055, .19)), (.92, (.10, .18, .48)), (1, (.55, .68, 1))], .12)
A, B = Vector((-5.57, 5.19, -1)), Vector((-4.73, 18.2, -1)); d = (B - A).normalized(); up = Vector((0, 0, 1)); nrm = d.cross(up)
word = "REFLECTIONS"; wid = [.32 if c == "I" else 1 for c in word]; gap = .27; unit = (B - A).length / (sum(wid) + gap * (len(word) - 1)); u = 0
for ch, wd in zip(word, wid):
    for part, mat in zip(G[ch], (mSteel, mGold)):
        cu = bpy.data.curves.new("g", "CURVE"); cu.dimensions = "2D"; cu.fill_mode = "BOTH"; cu.extrude = .035; cu.bevel_depth = .016; cu.bevel_resolution = 4; cu.offset = -.016
        s = cu.splines.new("POLY"); s.points.add(len(part) - 1); s.use_cyclic_u = True
        for q, (x, y) in zip(s.points, part): q.co = (x * unit, y * .985 + .008, 0, 1)
        o = add(cu, [mat]); M = Matrix((d, up, nrm)).transposed().to_4x4(); o.matrix_world = Matrix.Translation(A + d * u * unit) @ M
    u += wd + gap

# ---- planets ----------------------------------------------------------------
def noise3(p, octs, seed):                                       # smooth value noise on points in space
    g = np.random.default_rng(seed).random((64, 64, 64)); r = 0; amp = 1; tot = 0
    for f in octs:
        r = r + amp * map_coordinates(g, [(p[i] * f + 7 * i + f) % 64 for i in range(3)], order=1, mode="grid-wrap"); tot += amp; amp *= .56
    return r / tot
def globe_tex(name, fn, n=2048):
    la, lo = np.mgrid[np.pi / 2:-np.pi / 2:n // 2 * 1j, -np.pi:np.pi:n * 1j]
    p = np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)]); f = os.path.join(work, name)
    Image.fromarray((np.clip(fn(p, la), 0, 1) * 255).astype(np.uint8)).save(f); return bpy.data.images.load(f)
S = lambda x, a, b: np.clip((x - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((x - a) / (b - a), 0, 1))
def earth(p, la):
    w = np.stack([noise3(p + 3, (2.1, 4.3, 9), s) for s in (1, 2, 3)]) - .5
    land = noise3(p + w * .5, (1.7, 3.6, 7.5, 15, 31, 60), 5); m = S(land, .515, .535)[..., None]
    hgt = noise3(p, (12, 25, 50, 100), 6)[..., None]
    sea = np.array([.012, .05, .16]) + np.array([.01, .07, .12]) * S(land, .44, .515)[..., None]
    soil = np.array([.20, .13, .06]) * (.6 + hgt) * (1 - .55 * S(noise3(p, (3, 7, 14), 8), .45, .6))[..., None] + np.array([.03, .08, .02]) * S(noise3(p, (3, 7, 14), 8), .45, .6)[..., None]
    c = sea * (1 - m) + soil * m
    sw = np.stack([noise3(p + 9, (1.8, 3.4, 7), s) for s in (11, 12, 13)]) - .5
    cl = noise3((p + sw * .95) * np.array([1, 1, 1.7])[:, None, None], (2.6, 5.5, 11, 23, 47, 95), 14); k = S(cl, .47, .63)[..., None] ** .8
    c = c * (1 - k) + np.array([.90, .90, .92]) * (.78 + .4 * noise3(p, (20, 45, 90), 15))[..., None] * k
    return c ** (1 / 2.2)
def moon(p, la):
    a = noise3(p, (2, 4, 9, 20, 45), 21); c = (.35 + .75 * a)
    r = np.random.default_rng(9)
    for _ in range(170):                                         # craters
        q = r.normal(size=3); q /= np.linalg.norm(q); s = r.uniform(.015, .13) * r.random() ** .7
        t = np.arccos(np.clip((p * q[:, None, None]).sum(0), -1, 1)) / s; c = c + np.where(t < 1.4, -.16 * np.exp(-(t / .7) ** 4) + .15 * np.exp(-((t - 1) / .16) ** 2), 0)
    return (np.clip(c, .02, None)[..., None] * np.array([.62, .44, .25])) ** (1 / 2.0)
def globe(c, r, img, rot, bump, air=False):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=256, ring_count=128, radius=r, location=c, rotation=rot); o = bpy.context.object; bpy.ops.object.shade_smooth()
    m, N, L, b = material("globe", rough=.75); t = N.new("ShaderNodeTexImage"); t.image = img; L.new(t.outputs[0], b.inputs["Base Color"])
    bu = N.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = bump; bu.inputs["Distance"].default_value = r * .02; L.new(t.outputs[0], bu.inputs["Height"]); L.new(bu.outputs[0], b.inputs["Normal"])
    if air:                                                      # blue haze towards the limb
        lw = N.new("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .22; mx = N.new("ShaderNodeMix"); mx.data_type = "RGBA"; mx.inputs[7].default_value = (.30, .55, 1, 1)
        L.new(lw.outputs["Facing"], mx.inputs[0]); L.new(t.outputs[0], mx.inputs[6]); L.new(mx.outputs[2], b.inputs["Base Color"]); b.inputs["Specular IOR Level"].default_value = .15
    o.data.materials.append(m); return o
D = 60
globe(at(404, 266, D), 101 / F * D, globe_tex("earth.png", earth), (.5, .9, 1.2), .3, True)

# ---- light, camera ----------------------------------------------------------
def area(loc, target, size, power, col):
    l = bpy.data.lights.new("a", "AREA"); l.size = size; l.energy = power; l.color = col
    o = add(l); o.location = loc; o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); o.visible_camera = False
area((3, 2, 5), (-4, 8, -1), 3, 300, (1, .95, .88)); area((-3.4, -2, 1.5), (-4.5, 4.2, -1.4), 3, 150, (.75, .84, 1)); area((3.5, 9, 1.0), (-2.4, 10, -1.3), 4, 260, (.70, .80, 1)); area((-9, 12, 3), (-5, 11, -.5), 3, 160, (.5, .65, 1))
sun = bpy.data.lights.new("sun", "SUN"); sun.energy = 2.6; sun.angle = .01; o = add(sun); o.rotation_euler = Vector((-.62, .62, -.48)).to_track_quat("-Z", "Y").to_euler()
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; N, L = w.node_tree.nodes, w.node_tree.links; bg = N["Background"]
g = N.new("ShaderNodeTexCoord"); s = N.new("ShaderNodeSeparateXYZ"); c = N.new("ShaderNodeValToRGB"); mr = N.new("ShaderNodeMapRange")
mr.inputs["From Min"].default_value = -.5; mr.inputs["From Max"].default_value = .5
E_ = [(0, (.30, .20, .12)), (.40, (.75, .55, .34)), (.495, (1, .93, .80)), (.503, (.001, .001, .003)), (.80, (.004, .008, .03)), (1, (.10, .16, .40))]
while len(c.color_ramp.elements) < len(E_): c.color_ramp.elements.new(.5)
for e, (p, q) in zip(c.color_ramp.elements, E_): e.position = p; e.color = (*q, 1)
L.new(g.outputs["Generated"], s.inputs[0]); L.new(s.outputs["Z"], mr.inputs[0]); L.new(mr.outputs[0], c.inputs[0]); L.new(c.outputs[0], bg.inputs[0])
lp = N.new("ShaderNodeLightPath"); ml = N.new("ShaderNodeMath"); ml.operation = "MULTIPLY"; ml.inputs[1].default_value = .85; L.new(lp.outputs["Is Glossy Ray"], ml.inputs[0]); L.new(ml.outputs[0], bg.inputs[1])
cam = bpy.data.cameras.new("c"); o = add(cam); sc.camera = o; o.rotation_euler = (math.pi / 2, 0, 0); cam.sensor_width = 36; cam.lens = 36 * F / WIDE; cam.clip_end = 500
cam.shift_x = (LEFT + WIDE / 2 - VX) / WIDE; cam.shift_y = -(TOP + HIGH / 2 - VY) / WIDE
r = sc.render; r.engine = "CYCLES"; r.resolution_x, r.resolution_y = W, H; r.film_transparent = True
sc.cycles.samples = SAMPLES; sc.cycles.use_denoising = True; sc.cycles.max_bounces = 8; sc.view_settings.view_transform = "Standard"
r.image_settings.file_format = "PNG"; r.image_settings.color_mode = "RGBA"; r.image_settings.color_depth = "16"; r.filepath = os.path.join(work, "reflections.png")
bpy.ops.render.render(write_still=True)

# ---- stars and neon ---------------------------------------------------------
im = np.asarray(Image.open(r.filepath).convert("RGBA"), float) / 255; rgb = im[..., :3] * im[..., 3:]; alpha = im[..., 3:]
Y, X = np.mgrid[0:H, 0:W]; X, Y = X / K + LEFT, Y / K + TOP; sky = np.zeros((H, W, 3))
neb = gaussian_filter(rng.standard_normal((H // 8, W // 8)), 16 * W / 1280 / 2); neb = np.asarray(Image.fromarray(neb / neb.std()).resize((W, H), Image.BICUBIC))
sky += np.clip(neb, 0, 3)[..., None] * np.array([.008, .010, .026])
def star(x, y, s, a, col=(1, 1, 1), rays=0):
    R = max(2, int((s * 5 + rays) * K)); cx, cy = (x - LEFT) * K, (y - TOP) * K; x0, y0 = int(cx) - R, int(cy) - R
    ys, xs = slice(max(0, y0), max(0, min(H, y0 + 2 * R))), slice(max(0, x0), max(0, min(W, x0 + 2 * R)))
    dx, dy = X[ys, xs] - x, Y[ys, xs] - y
    if not dx.size: return
    v = np.exp(-(dx ** 2 + dy ** 2) / (s * s)) * a
    if rays: v = v + sum(np.exp(-np.abs(q) / (.22 + rays * .012)) * np.clip(1 - np.abs(p) / rays, 0, 1) ** 2.4 for p, q in ((dx, dy), (dy, dx))) + .25 * np.exp(-np.hypot(dx, dy) / (rays * .12))
    sky[ys, xs] += v[..., None] * np.array(col)
for _ in range(1500):
    t = random.random(); star(random.uniform(LEFT, LEFT + WIDE), random.uniform(TOP, 200), .22 + .30 * random.random() ** 5, .10 + .9 * random.random() ** 4, ((.75, .84, 1), (1, 1, 1), (1, .86, .70))[int(t * 3)])
for x, y, q in ((82.5, 79, 11), (307, 62.5, 16), (160.5, 97, 9), (222, 92, 6), (60, 24, 5), (395, 30, 7)): star(x, y, .5, 1, (.80, .88, 1), q)
t = np.clip(((X - 359) * 6 + (Y - 82) * -7) / 85, 0, 1); dd = np.hypot(X - 359 - 6 * t, Y - 82 + 7 * t); sky += (np.exp(-(dd / (.25 + .5 * (1 - t))) ** 2) * (1 - t) ** 1.2)[..., None] * np.array([1, .8, .55])
def ball(cx, cy, r, turn):                                       # the moons, lit from the right
    n = max(8, int(r * K * 2 * 2)); v, u = np.mgrid[-1:1:n * 1j, -1:1:n * 1j]; q = u * u + v * v; z = np.sqrt(np.clip(1 - q, 0, 1))
    c, s_ = math.cos(turn), math.sin(turn); p = np.stack([u * c + z * s_, v, z * c - u * s_]); t = moon(p, None) ** 2
    gy, gx = np.gradient(gaussian_filter(t[..., 0], n / 400)); lit = np.clip(u * .80 - v * .30 + z * .22 - gx * n * .010, 0, 1) ** .8
    a = np.clip((1 - np.sqrt(q)) * n / 2, 0, 1)[..., None]; col = np.concatenate([(t * lit[..., None] * 1.35 + .004 * a) ** (1 / 1.9) * a, a], 2)
    m = max(2, round(r * K * 2)); o = np.dstack([np.asarray(Image.fromarray(col[..., i].astype(np.float32)).resize((m, m), Image.LANCZOS)) for i in range(4)])
    x, y = round((cx - r - LEFT) * K), round((cy - r - TOP) * K); sky[y:y + m, x:x + m] = sky[y:y + m, x:x + m] * (1 - o[..., 3:]) + o[..., :3]
ball(38, 62, 16, .4); ball(14, 57, 3.4, 2)
img = sky * (1 - alpha) + rgb

SSN = 2; h, w_ = H * SSN, W * SSN; ks = K * SSN
def strokes(lst, thick):
    m = Image.new("L", (w_, h)); q = ImageDraw.Draw(m); rad = thick * ks / 2
    for pts in lst:
        P = [np.array(p, float) for p in pts]; o = [P[0]]                      # round the corners
        for a, b, c in zip(P, P[1:], P[2:]):
            l = min(3.2, np.linalg.norm(b - a) / 2, np.linalg.norm(c - b) / 2); s_, e_ = b + (a - b) / np.linalg.norm(a - b) * l, b + (c - b) / np.linalg.norm(c - b) * l
            o += [(1 - t) ** 2 * s_ + 2 * t * (1 - t) * b + t * t * e_ for t in np.linspace(0, 1, 14)]
        o.append(P[-1])
        for a, b in zip(o, o[1:]):
            n = max(2, int(np.linalg.norm(b - a) * ks / 1.5))
            for t in np.linspace(0, 1, n): x, y = ((a + (b - a) * t) - (LEFT, TOP)) * ks; q.ellipse((x - rad, y - rad, x + rad, y + rad), fill=255)
    return np.asarray(m) > 127
a_ = [[(0, 1), (0, .62), (.42, 0), (1, 0), (1, 1)], [(0, .64), (1, .64)]]
FONT = dict(A=a_, N=[[(0, 1), (0, 0), (1, 1), (1, 0)]], M=[[(0, 1), (0, .0), (1, 0), (1, 1)], [(.5, 0), (.5, 1)]], I=[[(0, 0), (1, 0)], [(.5, 0), (.5, 1)], [(0, 1), (1, 1)]],
            G=[[(1, 0), (.40, 0), (0, .5), (0, 1), (1, 1), (1, .52), (.55, .52)]], E=[[(1, 0), (.35, 0), (0, .4), (0, 1), (1, 1)], [(0, .5), (.85, .5)]],
            B=[[(0, 0), (.85, 0), (.85, .47), (0, .47)], [(0, 0), (0, 1), (1, 1), (1, .47), (.8, .47)]], Y=[[(0, 0), (.5, .5), (1, 0)], [(.5, .5), (.5, 1)]], T=[[(0, 0), (1, 0)], [(.5, 0), (.5, 1)]])
text = [(c, x0 + 2.4, x1 - 2.4, 13.6, 34.6) for c, x0, x1 in (("A", 29, 53), ("N", 57, 78), ("A", 98, 123), ("M", 128, 157), ("I", 164, 179), ("G", 183, 205), ("A", 208, 230), ("G", 250, 273), ("A", 277, 300), ("M", 304, 332), ("E", 338, 360))]
text += [("B", 177.5, 194, 56, 77), ("Y", 201, 219, 56, 77)]
big = [[(x0 + p * (x1 - x0), y0 + q * (y1 - y0)) for p, q in s_] for c, x0, x1, y0, y1 in text for s_ in FONT[c]]
tm = [[(x + p * 3.6, 11.6 + q * 4.4) for p, q in s_] for c, x in (("T", 234.5), ("M", 240)) for s_ in FONT[c]]
down = lambda a: a.reshape(H, SSN, W, SSN, -1).mean((1, 3))
glow = np.zeros((H, W, 1))
for lst, th in ((big, 3.7), (tm, .9)):
    m = strokes(lst, th); dd = distance_transform_edt(m) / ks / (th / 2); e = np.clip(dd, 0, 1); hh = np.sqrt(np.clip(1 - (1 - e) ** 2, 0, 1))
    gy, gx = np.gradient(gaussian_filter(hh, .35 * ks * th / 3.7))
    lamp = np.clip(-(gx * .5 + gy * .85) * ks * th * .55, 0, 1) ** 3           # the glass catches the light above
    core = np.exp(-((1 - e) / .42) ** 2)
    col = np.dstack([.55 + .55 * hh, .04 + .10 * hh + .78 * core, .05 + .10 * hh + .70 * core]) + lamp[..., None] * np.array([.5, .45, .5])
    c = down(m[..., None].astype(float)); img = img * (1 - c) + down(col * m[..., None]); glow = np.maximum(glow, c)
g1 = lambda s_: gaussian_filter(glow[..., 0], s_ * K)[..., None]
img += (g1(1.3) * .55 + g1(4) * .55 + g1(13) * .50) * np.array([1, .07, .06]) * (1 - .9 * glow)
bright = np.clip(img - .78, 0, None); img += sum(np.dstack([gaussian_filter(bright[..., i], s_ * K) for i in range(3)]) * q for s_, q in ((1, .35), (4.5, .25), (14, .12)))
img = np.where(img > .85, .85 + .15 * np.tanh((img - .85) / .15), img) + (rng.random((H, W, 1)) - .5) / 255
Image.fromarray((np.clip(img, 0, 1) * 255 + .5).astype(np.uint8)).save(out, quality=93, subsampling=0)
