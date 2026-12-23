# Draws the chrome lettering from its outlines and puts it over the 3D render.
#   python letters.py WORKDIR OUT.jpg [thumbnail.png]
import sys, os
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter, distance_transform_edt, zoom
from layout import C_X, C_Y, C_S, FRAME_W, FRAME_H

work, out = sys.argv[1], sys.argv[2]
rgba = np.asarray(Image.open(os.path.join(work, "scene.png")).convert("RGBA"), float) / 255
H, W = rgba.shape[:2]; SS = 2; K = W * SS / FRAME_W      # frame units -> supersampled pixels
rng = np.random.default_rng(5)

off = lambda dx, dy, p: [(x + dx, y + dy) for x, y in p]
cc = lambda p: [(x * C_S + C_X + 8, y * C_S + C_Y) for x, y in p]   # c units as traced, 1 px in from the frame
def smooth(p, n=24):                                     # Catmull-Rom through the points
    p = np.array([p[0]] + list(p) + [p[-1]], float); r = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, n, endpoint=False)[:, None]; a, b, c, d = p[i - 1:i + 3]
        r += list(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return [tuple(q) for q in r] + [tuple(p[-1])]

S = lambda bar: smooth([(330, 438), (392, 427), (425, 402), (447, 372)]) + [(487, 325), (528, 375), (547, 352), (735, 352), (590, 207), (540, 207), (552, 187), (570, 187), (505, 122), (692, 122), (688, 92), (747, 155), (585, 155), (613, 187), (bar, 187), (bar + 6, 207), (680, 207)] + smooth([(815, 345), (832, 372), (826, 402), (806, 425), (780, 438)])
arc = [(556, 193), (505, 200), (452, 228), (414, 270), (401, 315), (412, 352), (437, 377)]
HI = [  # filled outlines, holes
 ([(135, 122)] + smooth([(395, 122), (426, 132), (438, 158), (437, 192)]) + [(290, 335), (290, 437), (185, 437), (185, 405)] + smooth([(185, 405), (140, 396), (105, 375), (82, 340)]) + smooth([(82, 340), (112, 372), (148, 386), (185, 390)]) + [(185, 248), (204, 270), (300, 185), (288, 155), (186, 155), (190, 187)], []),
 (S(800), []),
 ([(757, 122), (892, 122), (837, 178), (905, 238), (1000, 150), (978, 122), (1112, 122), (1048, 187), (985, 248), (985, 446), (858, 312), (890, 318), (890, 258)], []),
 ([(1140, 122), (1305, 122), (1242, 187), (1380, 187), (1380, 207), (1222, 207), (1155, 270), (1310, 437), (1341, 398)] + smooth([(1341, 520), (1358, 556), (1406, 600), (1520, 657), (1669, 697), (1800, 686), (1925, 641), (2030, 562), (2138, 437)]) + smooth([(2146, 440), (2038, 572), (1933, 655), (1806, 709), (1669, 729), (1543, 709), (1406, 650), (1280, 545)]) + [(1022, 262), (1048, 262), (1108, 207), (1028, 207), (1048, 187), (1128, 187), (1165, 150)], []),
 ([(1380, 118), (1580, 187), (1580, 155), (1654, 110), (1654, 187), (1712, 187), (1712, 207), (1654, 207), (1654, 430), (1580, 392), (1580, 232), (1475, 195), (1475, 440), (1380, 524)], []),
 (off(1560, 0, smooth([(150, 262), (148, 205), (168, 160), (212, 122)]) + [(462, 122), (412, 176), (392, 150), (347, 150), (405, 205), (405, 320), (283, 444)] + smooth([(283, 444), (180, 342), (150, 262)])), off(1560, 0, [(283, 315)] + smooth([(228, 255), (212, 205), (224, 165), (258, 150)]) + [(305, 150), (370, 215)])),
 (off(1595, 0, S(855)), []),
 (off(1560, 0, [(905, 122), (998, 122), (998, 187), (1215, 187), (1160, 207), (998, 207), (998, 355), (915, 446), (915, 207), (880, 207), (880, 187), (970, 187)]), []),
 (off(2240, 0, S(775)), []),
]
Ss = smooth([(618, 243), (650, 232), (672, 214)]) + [(700, 188), (712, 203), (822, 203), (762, 140), (752, 132), (718, 92), (812, 92), (812, 78), (852, 116), (792, 116)] + smooth([(868, 185), (884, 208), (880, 230), (857, 243)])
sarc = [(762, 132), (722, 132), (684, 152), (662, 185), (668, 213)]
E1 = [([(450, 92), (560, 92), (566, 80), (620, 133), (488, 133)], []), ([(457, 150), (540, 150), (570, 183), (500, 183), (500, 201), (588, 201), (630, 243), (457, 243)], [])]
D = (720 - 0, 1776)
LO = [
 ([(88, 92), (245, 92), (245, 97), (160, 190), (160, 243), (97, 243)] + smooth([(97, 243), (76, 228), (62, 206)]) + [(108, 226), (108, 155), (125, 160), (168, 115), (105, 115), (106, 124)], []),
 ([(250, 92)] + smooth([(392, 92), (409, 102), (411, 135), (380, 160)]) + [(420, 205), (440, 190), (440, 294), (332, 185), (332, 243), (275, 243), (275, 122)], [(300, 112), (366, 112), (350, 141), (322, 141)]),
 *E1, (Ss, []), *[(off(440, 0, a), b) for a, b in E1],
 ([(1090, 90), (1110, 92), (1186, 135), (1236, 90), (1236, 264), (1190, 215), (1190, 155), (1145, 140), (1145, 236), (1090, 294)], []),
 ([(1250, 92), (1462, 92), (1410, 152), (1410, 118), (1385, 118), (1385, 190), (1330, 253), (1330, 118), (1302, 118), (1300, 146)], []),
 (off(763, 0, Ss), []),
]
hiArcs = [arc, off(1595, 0, arc), off(2240, 0, arc), [(800, 190), (804, 228), (822, 270), (852, 300), (890, 316)]]
loArcs = [off(*D, sarc), off(D[0] + 763, D[1], sarc)]
LO = [(off(*D, a), off(*D, b)) for a, b in LO]

h, w = H * SS, W * SS
pt = lambda p: [(x * K, y * K) for x, y in p]
yy = np.arange(h)[:, None] / K; xx = np.arange(w)[None, :] / K
warp = gaussian_filter(rng.standard_normal((h // 8 + 1, w // 8 + 1)), 14); warp = zoom(warp / warp.std(), 8, order=1)[:h, :w]
grain = gaussian_filter(rng.standard_normal((h, w)), (.7, 26)); grain /= grain.std()

def ramp(t, stops):
    p = [s[0] for s in stops]; return np.dstack([np.interp(t, p, [s[1][i] for s in stops]) for i in range(3)])
SKY = [(-.35, (.015, .02, .07)), (0, (.02, .04, .16)), (.22, (.07, .14, .40)), (.62, (.32, .47, .86)), (.86, (.72, .84, 1)), (.97, (1, 1, 1)),
       (1.0, (.95, .93, 1)), (1.025, (.05, .02, .09)), (1.18, (.13, .07, .21)), (1.6, (.44, .33, .56)), (1.95, (.80, .70, .90)), (2.12, (1, .97, 1)), (2.35, (.62, .56, .74)), (2.8, (.20, .15, .30)), (3.3, (.75, .72, .86)), (4.2, (.25, .22, .36))]
METAL = [(-1, (.05, .045, .09)), (-.55, (.16, .14, .24)), (-.15, (.50, .48, .62)), (.0, (.18, .17, .27)), (.25, (.62, .62, .74)), (.62, (1, 1, 1)), (1, (.86, .90, 1))]

def chrome(shapes, arcs, y0, y1, bevel, thin):
    """Coverage and colour of polished letters: y0..y1 is where the sky ends at the horizon."""
    FF = 3; big = (w * FF, h * FF); fine = lambda p: [(x * FF, y * FF) for x, y in pt(p)]
    small = lambda im: np.asarray(im.reduce(FF), np.float32) / 255      # antialiased coverage
    def distance(cov):                                     # to the true edge, not to the nearest whole pixel
        d, (iy, ix) = distance_transform_edt(cov > .5, return_indices=True)
        return np.where(cov > .5, np.maximum(gaussian_filter(d + cov[iy, ix] - .5, 1.6), 0), 0)
    m = Image.new("L", big)
    for p, hole in shapes:
        q = Image.new("L", big); dq = ImageDraw.Draw(q); dq.polygon(fine(p), fill=255)
        if hole: dq.polygon(fine(hole), fill=0)
        m.paste(255, mask=q)
    cov = small(m); inside = cov > .5; d2 = distance(cov)
    a = Image.new("L", big); da = ImageDraw.Draw(a)
    for p in arcs:
        for x, y in fine(smooth(p, 90)): r = thin * K * FF / 2; da.ellipse((x - r, y - r, x + r, y + r), fill=255)
    cw = small(a); wire = (cw > .5) & ~inside; dw = distance(cw)
    dist = np.where(inside, d2, dw); full = np.where(inside, bevel, thin / 2) * K
    e = np.clip(dist / full, 0, 1)
    height = np.sqrt(np.clip(1 - (1 - e) ** 2, 0, 1)) * full
    gy, gx = np.gradient(gaussian_filter(height, 1.6)); nz = 1 / np.sqrt(1 + gx ** 2 + gy ** 2); nx, ny = -gx * nz, -gy * nz
    lit = -.50 * nx - .80 * ny                             # the key light is up and to the left
    edge = ramp(lit + .035 * warp, METAL)
    # flat face: the reflected sky and ground, wavy as polished metal is
    face = ramp((yy - y0) / (y1 - y0) + .020 * warp + .00012 * (xx - 1600) * np.sin(xx / 310) * .3, SKY)
    face = face * (1 + .022 * grain)[..., None]
    streak = np.exp(-(((xx + yy * .75) % 1130 - 520) / 46) ** 2) * .20
    face = face + (1 - face) * streak[..., None]
    k = np.clip((e - .80) / .16, 0, 1)[..., None]
    groove = 1 - .55 * np.exp(-((dist / (bevel * K) - .98) / .13) ** 2)
    col = (edge * (1 - k) + face * k) * np.where(inside, groove, 1)[..., None]
    return np.maximum(cov, cw), col

def down(a): return a.reshape(H, SS, W, SS, -1).mean((1, 3))
canvas = rgba[..., :3] * rgba[..., 3:]
for args in ((HI, hiArcs, 122, 270, 8.5, 9), (LO, loArcs, 92, 158, 5.5, 7)):
    if args[0] is LO: args = (LO, loArcs, 92 + D[1], 158 + D[1], 5.5, 7)
    cov, col = chrome(*args)
    c = down(cov); p = down(col * cov[..., None])
    k = W / FRAME_W                                        # a soft shadow on whatever lies behind
    sh = np.roll(gaussian_filter(c[..., 0], 14 * k), (int(16 * k), int(14 * k)), (0, 1))
    canvas = canvas * (1 - .75 * sh[..., None]); canvas = canvas * (1 - c) + p

# star glints
k = W / FRAME_W; Y, X = np.mgrid[0:H, 0:W] / k; gl = np.zeros((H, W))
def star(x, y, s, diag=False, a=1.0):
    dx, dy = X - x, Y - y
    if diag: dx, dy = (dx + dy) * .7071, (dx - dy) * .7071
    r = np.hypot(dx, dy); f = lambda u, v, L: np.exp(-np.abs(v) / (1.5 + s * .012)) * np.clip(1 - np.abs(u) / L, 0, 1) ** 2.2
    gl[:] += a * (f(dx, dy, s) + f(dy, dx, s) + .9 * np.exp(-(r / (s * .10)) ** 2) + .18 * np.exp(-r / (s * .22)))
for x, y, s in ((507, 124, 78), (758, 124, 50), (1381, 122, 52), (2101, 124, 78), (2474, 124, 40), (2747, 124, 40), (2282, 98, 30), (2926, 98, 30), (137, 124, 30), (690, 98, 30),
                (808, 1868, 56), (970, 1868, 34), (1170, 1868, 50), (1611, 1868, 50), (1440, 1868, 34), (1810, 1868, 30), (1972, 1868, 30), (2203, 1868, 30)): star(x, y, s)
star(*cc([(1152, 253)])[0], 95, True); star(*cc([(444, 800)])[0], 70, True, .8)
canvas = canvas + gl[..., None] * np.array([.95, .96, 1])
bright = np.clip(canvas - .72, 0, None)
canvas = canvas + sum(np.dstack([gaussian_filter(bright[..., i], s * k) for i in range(3)]) * g for s, g in ((7, .35), (28, .22), (90, .14))) * np.array([.92, .92, 1.1])
canvas = np.clip(canvas, 0, None); canvas = np.where(canvas > .85, .85 + .15 * np.tanh((canvas - .85) / .15), canvas)
canvas += (rng.random((H, W, 1)) - .5) / 255              # dither: no bands in the dark parts
Image.fromarray((np.clip(canvas, 0, 1) * 255 + .5).astype(np.uint8)).save(out, quality=93, subsampling=0)
