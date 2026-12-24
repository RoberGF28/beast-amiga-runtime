# dense placement of the example over the game's own background, strip by strip, piece by piece
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as gf, map_coordinates
import importlib,sys,io,contextlib
with contextlib.redirect_stdout(io.StringIO()): import register as reg
from register import B,F,C,sky,f
im=np.asarray(Image.open('ref.jpg').convert('RGB')).astype(float)/255; H,W=im.shape[:2]; KY=H/200
s=lambda a,q:np.dstack([gf(a[...,i],q) for i in range(3)])
low=s(im,1.6)
def sample(xs,ys): return np.dstack([map_coordinates(low[...,i],[ys,xs],order=1,mode='nearest') for i in range(3)])
def fit(T,a,z,seedk,mask=None):
    """for lores columns 0..319 of T (rows a..z): x in the example, by windows; returns (centres, x, y shift, score)"""
    out=[]
    yy=np.arange(a,z)[:,None]
    for c in range(0,336,8):
        w=14; cols=np.arange(c-w,c+w+1); t=T[:,cols%320]; t=t-t.mean((0,1)); best=(-1,)
        for x0 in np.arange(-10,W+10,2.0):
            guess=(c-seedk)*1.083*W/356
            if min(abs(x0-guess-k*1.083*320*W/356) for k in (0,1))>30: continue
            for dy in (-1,0,1):
                q=sample(np.broadcast_to(x0+(cols-c)*1.083*W/356,(z-a,len(cols))),np.broadcast_to((yy+dy+.5)*KY-.5,(z-a,len(cols)))); q=q-q.mean((0,1)); v=(t*q).sum()/np.sqrt((t*t).sum()*(q*q).sum()+1e-9)
                if v>best[0]: best=(v,x0,dy)
        out.append((c,)+best)
    return out
if __name__=='__main__':
    Bs,Fs=s(B,.8),s(F,.8)
    for n,T,a,z,k in (('a',Bs[0:22],0,22,143),('b',Bs[22:63],22,63,69),('c',Bs[63:82],63,82,43),('d',Bs[82:91],82,91,28),('e',Bs[91:97],91,97,20),('m',Bs[97:170],97,170,70),('f',Fs,175,200,118)):
        o=fit(T,a,z,k); print(n,' '.join(f'{c}:{(x):.0f}/{v:.2f}/{d}' for q in o if len(q)>2 for c,v,x,d in [q]))
