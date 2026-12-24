import numpy as np, ncnn, sys
from PIL import Image, ImageFilter
from scipy.ndimage import distance_transform_edt, gaussian_filter
from lib import *
_n={}
def net(m):
    if m not in _n:
        n=ncnn.Net(); n.opt.num_threads=int(__import__("os").environ.get("NT","4")); n.load_param(f'{S}/sr/m/models/{m}.param'); n.load_model(f'{S}/sr/m/models/{m}.bin'); _n[m]=n
    return _n[m]
def sr1(p,m):
    b=p.astype(np.float32).transpose(2,0,1).copy(); e=net(m).create_extractor(); e.input('data',ncnn.Mat(b)); return np.array(e.extract('output')[1]).transpose(1,2,0).copy()
def sr(a,m='realesrgan-x4plus',pad=12,mode='reflect',T=112):   # float rgb 0..1 -> x4, in tiles that overlap
    H,W=a.shape[:2]; p=np.pad(a,((pad,pad),(pad,pad),(0,0)),mode if min(H,W)>pad else 'edge'); o=np.zeros((H*4,W*4,3))
    for y in range(0,H,T):
        for x in range(0,W,T):
            h,w=min(T,H-y),min(T,W-x); q=sr1(p[y:y+h+2*pad,x:x+w+2*pad],m); o[y*4:(y+h)*4,x*4:(x+w)*4]=q[pad*4:(pad+h)*4,pad*4:(pad+w)*4]
    return np.clip(o,0,1)
def bleed(rgb,mask):                 # give transparent pixels the colour of the nearest opaque one
    if mask.all(): return rgb
    i=distance_transform_edt(~mask,return_distances=False,return_indices=True); return rgb[i[0],i[1]]
def soften(a,mask,s):                # blur that does not cross the outline
    if s<=0: return a
    w=gaussian_filter(mask.astype(float),s)+1e-6
    return np.where(mask[...,None],np.dstack([gaussian_filter(a[...,c]*mask,s)/w for c in range(3)]),a)
def alpha4(mask,k=4):
    m=np.pad(mask.astype(np.float32),4,'edge'); m=np.asarray(Image.fromarray(m).resize((m.shape[1]*k,m.shape[0]*k),Image.BICUBIC)); m=gaussian_filter(m,k*.42)
    return np.clip((m[4*k:-4*k,4*k:-4*k]-.5)*3.2+.5,0,1)
AN,RE='realesrgan-x4plus-anime','realesrgan-x4plus'
def matte(rgb,mask):                 # outline as the network draws it: seen on black and on white
    m=mask[...,None].astype(float); b=sr(rgb*m,AN,mode='edge'); w=sr(rgb*m+(1-m),AN,mode='edge')
    a=1-(w-b).mean(2); a=np.clip((a-.12)/.76,0,1); near=np.asarray(Image.fromarray(gaussian_filter(mask.astype(np.float32),.8)).resize((a.shape[1],a.shape[0]),Image.BICUBIC))
    return a*np.clip(near*8,0,1),b
def sprite(rgb,mask,mix=.45,s=.0):   # -> rgba x4
    a,b=matte(rgb,mask); t=sr(bleed(soften(rgb,mask,s),mask),RE)
    c=np.clip(b/np.maximum(a,.35)[...,None],0,1); solid=np.clip((a-.6)/.35,0,1)[...,None]
    c=c*solid+t*(1-solid); hi=t-np.dstack([gaussian_filter(t[...,i],5) for i in range(3)])
    c=np.clip(c*(1-mix*.5)+t*mix*.5+hi*mix*.9,0,1)
    k=a>.5; c=np.where(k[...,None],c,bleed(c,k)) if k.any() else c
    return np.dstack([c,a])
def scene(a,mix=.55):
    t=sr(soften(a,np.ones(a.shape[:2],bool),.45),RE); n=sr(soften(a,np.ones(a.shape[:2],bool),.55),AN); hi=t-np.dstack([gaussian_filter(t[...,i],4) for i in range(3)])
    return np.clip(n*(1-mix)+t*mix+hi*.35,0,1)
def grade(c,sat=1.15,con=1.12,gain=(1,1,1),mid=.42):
    c=c*np.array(gain); l=c.mean(-1,keepdims=True); return np.clip((l+(c-l)*sat-mid)*con+mid,0,1)
