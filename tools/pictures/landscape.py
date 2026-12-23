# Makes landscape.jpg: the red landscape, taken from a picture of the original screen and brought to
# 2560 x 1440 in two passes of the Real-ESRGAN network.
#   python landscape.py SCREENSHOT MODELDIR OUT.jpg     (pip install ncnn numpy pillow)
# MODELDIR holds realesrgan-x4plus.param and .bin, from the Real-ESRGAN releases on GitHub.
import sys
import numpy as np, ncnn
from PIL import Image, ImageFilter
shot, models, out = sys.argv[1:4]
net = ncnn.Net(); net.opt.num_threads = 4
net.load_param(models + "/realesrgan-x4plus.param"); net.load_model(models + "/realesrgan-x4plus.bin")

def run(a):
    b = a.transpose(2, 0, 1).copy()                  # ncnn does not copy it: keep it alive
    e = net.create_extractor(); e.input("data", ncnn.Mat(b))
    r = np.array(e.extract("output")[1]).transpose(1, 2, 0).copy()
    return r

def x4(img, tile=200, pad=16):
    a = np.asarray(img, np.float32) / 255; h, w = a.shape[:2]
    p = np.pad(a, ((pad, pad), (pad, pad), (0, 0)), "reflect"); r = np.zeros((h * 4, w * 4, 3), np.float32)
    for y in range(0, h, tile):
        for x in range(0, w, tile):
            hh, ww = min(tile, h - y), min(tile, w - x)
            o = run(p[y:y + hh + 2 * pad, x:x + ww + 2 * pad])
            r[y * 4:(y + hh) * 4, x * 4:(x + ww) * 4] = o[pad * 4:(pad + hh) * 4, pad * 4:(pad + ww) * 4]
    return Image.fromarray((np.clip(r, 0, 1) * 255 + .5).astype(np.uint8))

i = Image.open(shot).convert("RGB").crop((0, 7, 396, 255))
i = i.filter(ImageFilter.GaussianBlur(.9)).resize((320, 200), Image.LANCZOS)      # undo the dither
i = x4(i).resize((640, 400), Image.LANCZOS)
i = x4(i).resize((2560, 1440), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2, 60, 2))
i.save(out, quality=92, subsampling=0)
