import numpy as np
from PIL import Image
d=np.fromfile('shaft.bin',np.uint8).reshape(-1,200,143); R=d[...,17:]
b=np.unpackbits(R.reshape(-1,200,3,42),axis=3).astype(np.uint8); I=b[:,:,0]|b[:,:,1]<<1|b[:,:,2]<<2
on=d[:,:,0].astype(bool); w=np.nonzero(on.mean(0)>.9)[0]; T0,T1=w[0],w[-1]+1; print('lines on',T0,T1,len(w)); I=I[:,T0:T1]; on=on[:,T0:T1]; L=T1-T0
prev=None; off=0; tr=[]; seg=[]
for f in range(len(d)):
    if not on[f].all() or not I[f].any(): prev=None; tr.append((f,'off')); continue
    c=I[f]
    if prev is None: tr.append((f,'start')); off=0; seg.append([]); prev=c; seg[-1].append((f,0)); continue
    sc=[]
    for s in range(-80,81):
        a=c[max(0,-s):L-max(0,s)]; p=prev[max(0,s):L-max(0,-s)]; sc.append((a==p).mean())
    s=int(np.argmax(sc))-80
    if max(sc)<.9: tr.append((f,'jump %.2f'%max(sc))); seg.append([]); off=0
    else: off+=s
    seg[-1].append((f,off)); prev=c
print([t for t in tr if 'jump' in t[1] or t[1]=='start'],sum(t[1]=='off' for t in tr)); print([(len(s),s[0],s[-1],min(o for _,o in s),max(o for _,o in s)) for s in seg])
import pickle; pickle.dump(seg,open('seg.pkl','wb')); np.save('shaftI.npy',I)
fs=[s[0][0] for s in seg]+[s[-1][0] for s in seg]; P=np.array([[0,0,0],[102]*3,[85]*3,[68]*3,[51]*3,[34]*3,[85,68,51],[34,51,34]],np.uint8)
X=np.vstack([np.hstack([P[I[f]] for f in fs[i:i+3]]+[np.zeros((L,336*(3-len(fs[i:i+3])),3),np.uint8)]) for i in range(0,min(len(fs),12),3)]); Image.fromarray(X).resize((X.shape[1]*3//2,X.shape[0]*3//2),0).save('../v1.png')
