import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as gf
from packer import *
C=catalog([f'e{i}' for i in range(1,17)]); C['lines']={int(t[0]):[int(x,16) for x in t[5:37]] for t in REFLINES}; C['fpal']=C['lines'][239][1:8]
raw=Raw(); b=raw.back(C); sky=(C['bg']==0)|(C['bg']==7); f=raw.fence(C)
sk=np.array([[(C['lines'][44+y][15]>>s&15)/15 for s in (8,4,0)] for y in range(200)])
B=np.where(sky[...,None],sk[:,None],b[...,:3]); F=B[175:].copy(); F=np.where(f[...,3:]>0,f[...,:3],F)
im=Image.open('ref.jpg').convert('RGB'); r=np.asarray(im.resize((356,200),Image.LANCZOS)).astype(float)/255
Image.fromarray((np.vstack([np.hstack([B,B[:,:36]]),r])*255).astype(np.uint8)).resize((1424,1600),0).save('../v1.png')
def ncc(T,Q):   # T h x w slides around the ring Q
    t=T-T.mean((0,1)); out=[]
    for k in range(320):
        q=Q[:,(np.arange(T.shape[1])+k)%320]; q=q-q.mean((0,1)); out.append((t*q).sum()/np.sqrt((t*t).sum()*(q*q).sum()+1e-9))
    return np.array(out)
s=lambda a:np.dstack([gf(a[...,i],1.) for i in range(3)])
rs,Bs,Fs=s(r),s(B),s(F)
for a,z in [(0,22),(22,63),(63,82),(82,91),(91,97),(97,170)]:
    print(a,z,end=': ')
    for x in range(0,356-50,50): c=ncc(rs[a:z,x:x+60],Bs[a:z]); k=c.argmax(); print(x,(k-x)%320,round(c[k],2),end=' | ')
    print()
print('fence',end=': ')
for x in range(0,300,50): c=ncc(rs[175:200,x:x+60],Fs); k=c.argmax(); print(x,(k-x)%320,round(c[k],2),end=' | ')
