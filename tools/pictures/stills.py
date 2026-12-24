# Makes beast.jpg and swamp.jpg, 2560 x 1440, from the original 320 x 200 pixels of both screens.
import sys,numpy as np
from PIL import Image,ImageFilter
from scipy.ndimage import label
from art import sr,RE,AN
from refine import *
def rs(a,w,h): return np.dstack([np.asarray(Image.fromarray(a[...,i].astype(np.float32)).resize((w,h),Image.LANCZOS)) for i in range(a.shape[2])]).clip(0,1)
def save(a,f): Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8)).save(f,quality=93,subsampling=0)
def tone(a,sat,con,mid=.3): l=a.mean(2,keepdims=True); return np.clip((l+(a-l)*sat-mid)*con+mid,0,1)
which=sys.argv[1]
def two(x,mode,w,h,re=.6):
    p=np.pad(x,((8,8),(8,8),(0,0)),mode); t=sr(p,RE)*re+sr(p,AN)*(1-re); t=flow(t,4,steps=6,passes=1); t=rs(t,p.shape[1]*3,p.shape[0]*3); return rs(sr(t,RE)[96:-96,96:-96],w,h)
blur=lambda q,r:np.dstack([gaussian_filter(q[...,i],r) for i in range(3)])
a=np.asarray(Image.open(which+'.png'))/255.
if which=='well': a=a[20:137,48:272]
x=blur(a,.5); red=np.clip((a[...,0]-a[...,1]-.35)*4,0,1)[...,None]; x=x*(1-red)+a*red
W,H=(2560,1204) if which=='well' else (2560,1440)
u=two(x,'reflect',W,H); np.save(which+'.npy',(u*255).astype(np.uint8))
