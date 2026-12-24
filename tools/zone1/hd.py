import sys,os,hashlib
from packer import *
from art import *
from leaf import foliage
from paint2 import *
import art
N=4
STRIPS=[(0,22),(22,63),(63,82),(82,91),(91,97),(97,170),(170,200)]
CACHE=S+'/z/hdc'; os.makedirs(CACHE,exist_ok=True)
VER=os.environ.get('VER','1')
def cached(kind,a,f):
    k=f'{CACHE}/{hashlib.md5(kind.encode()+VER.encode()+str(a.shape).encode()+(a*255).astype(np.uint8).tobytes()).hexdigest()}.npy'
    if os.path.exists(k): return np.load(k)/255.
    o=f(a); np.save(k+f'.{os.getpid()}.npy',(np.clip(o,0,1)*255+.5).astype(np.uint8)); os.rename(k+f'.{os.getpid()}.npy',k); return np.load(k)/255.
def spr_job(a): return sprite(a[...,:3],a[...,3]>.5) if (a[...,3]>.5).any() else np.zeros((a.shape[0]*4,a.shape[1]*4,4))
def grass_job(a): return np.dstack([scene(a[...,:3]),np.ones((a.shape[0]*4,a.shape[1]*4))])
def wrap(a,p=24): return np.hstack([a[:,-p:],a,a[:,:p]])
TREE=(0x462,0x351,0x240,0x130,0x553,0x442,0x331); WELL=(0x555,0x444,0x333,0x222,0x450,0x543,0x432)
def terrain(C):
    """pieces of the level that together hold every column once: (small picture, [(ids, place)])"""
    r=C['ram']; cols=[bytes(r[a:a+7]) for a in range(0x44E00-7,0x456C0,7)]; em=[not any(tile(r,t).any() for t in c) for c in cols]
    seen=set(); out=[]; i=1
    while i<len(cols)-1:
        k=cols[i-1]+cols[i]+cols[i+1]
        if em[i] or k in seen: i+=1; continue
        j=i; put=[]
        while j<len(cols)-1 and not em[j] and j-i<8:
            k=cols[j-1]+cols[j]+cols[j+1]
            if k not in seen: seen.add(k); put.append((k,j-i+1))
            j+=1
        p=WELL if 110<=i<113 else TREE; out.append((paint(np.hstack([cells(r,c) for c in cols[i-1:j+1]]),p),put,p,cols[i-1:j+1])); i=j
    return out
def family(S2):
    """a figure cut off below is the top of a whole one: draw each of them once"""
    im=[q[4] for q in S2]; o=[]
    for k,a in enumerate(im):
        best=k
        for l,b in enumerate(im):
            if b.shape[1]==a.shape[1] and b.shape[0]>im[best].shape[0] and np.array_equal(b[:a.shape[0]],a): best=l
        o.append(best)
    return o
def jobs(C):
    """every picture to draw, as (kind, small rgba)"""
    J=[]
    raw=Raw(); b=raw.back(C); sky=(C['bg']==0)|(C['bg']==7); b[...,3]=~sky
    for a,z in STRIPS: J.append(('grass' if a==170 else 'spr',wrap(b[a:z])))
    J.append(('spr',wrap(raw.fence(C))))
    J+=[('spr',t[0]) for t in terrain(C)]
    B=[(q,p) for q,ps in bases(C['O']).items() for p in ps]
    J+= [('spr',a) for a in raw.objects(C,B)]+[('spr',C['spr'][k][4]/255.) for k in sorted(set(family(C['spr'])))]
    return J
def do(j): return cached(j[0],j[1],spr_job if j[0]=='spr' else grass_job)
def fit(c,g,lo,hi,sat=1.):      # shadows and lights tinted apart, then contrast
    l=c@np.array([.3,.55,.15]); t=np.clip(l/g,0,1)[...,None]; m=np.array(lo)*(1-t)+np.array(hi)*t; o=c*m; q=(o@np.array([.3,.55,.15]))[...,None]; return np.clip(q+(o-q)*sat,0,1)
class HD:
    def back(s,C):
        J=jobs(C); o=np.zeros((800,1280,4)); 
        for (a,z),j in zip(STRIPS,J):
            src=j[1][:,24:-24]
            if a<97: im=clouds(src,100+a,1.0 if a<63 else .8,a==0)
            elif a==97: im=do(j)[:,96:-96].copy(); im[...,:3]=fit(relief(im,.5),.6,(1.0,.84,.82),(1.3,1.19,1.12),1.0)
            else: im=do(j)[:,96:-96].copy(); im[...,:3]=fit(im[...,:3],.4,(.95,1.0,1.1),(1.15,1.2,1.4),.95); im=cached('grass4',im,grass)
            o[a*4:z*4]=im
        return o
    def fence(s,C): im=do(jobs(C)[len(STRIPS)])[:,96:-96].copy(); im[...,:3]=grade(im[...,:3],1.2,1.3,(1.15,1.12,1.12),.25); return im
    def columns(s,C):
        C['T']=[]; out=[]
        for a,put,p,ids in terrain(C):
            im=do(('spr',a)).copy()
            if p==TREE: im=cached('leaf4',a,lambda q:foliage(np.hstack([cells(C['ram'],c) for c in ids]),ids,im,pal3(p)))
            im[...,:3]=grade(im[...,:3],1.15,1.2,(1.08,1.06,1.06),.3)
            for ids,x in put: C['T'].append((ids,p)); out.append(im[:,x*128:x*128+128])
        return out
    def objects(s,C,B):
        o=[]; R=Raw().objects(C,B); ball={p:im for (q,p),im in zip(B,R) if q[0]==0x42658}
        for (q,p),a in zip(B,R):
            if 0x42b68<=q[0]<=0x42df0 and p in ball: im=shrink(do(('spr',ball[p])),a)
            else: im=do(('spr',a)).copy()
            im[...,:3]=grade(relief(im,.9),1.12,1.2,(1.12,1.12,1.12),.3)
            if q[0]<0x41000: im=volume(im,.15); im[...,:3]*=np.array([.93,.86,.9])
            o.append(im)
        return o
    def sprites(s,C):
        o=[]
        for q,k in zip(C['spr'],family(C['spr'])):
            im=do(('spr',C['spr'][k][4]/255.))[:q[4].shape[0]*4].copy(); y=q[1]
            h,w=q[4].shape[:2]
            beast=w==32 and h>=26 and y>=100 and q[4][...,3].mean()>153*.0 and not (abs(q[4][q[4][...,3]>0][:,:3].astype(int)-[0x77,0x66,0x77]).sum(1)<9).any() and not (q[4][q[4][...,3]>0][:,0]>=0xee).mean()>.05
            if beast: im=volume(im); im[...,:3]=grade(im[...,:3],1.12,1.05,(1.05,1.05,1.05),.3)
            elif y>=113: im[...,:3]=grade(relief(im,.7),1.1,1.2,(1.14,1.18,1.2),.3)
            elif y>=59:
                sm=C['spr'][k][4]/255.
                if h==53: im=moon(sm)[:h*4]
                elif h==27: im=airship(sm,im)
                elif h==15 and w==32: im=airship(sm,im,True)
                else: im[...,:3]=grade(relief(im,.7),1.12,1.2,(1.12,1.12,1.12),.3)
            else: im[...,:3]=grade(im[...,:3],1.1,1.25,(1.2,1.2,1.2),.35); im=outlined(im)
            o.append(im)
        return o
if __name__=='__main__':
    C=catalog([f'e{i}' for i in range(1,17)]); C['lines']={int(t[0]):[int(x,16) for x in t[5:37]] for t in REFLINES}; C['fpal']=C['lines'][239][1:8]
    if sys.argv[1]=='pack': write(sys.argv[2],4,C,HD())
    else:
        k,n=int(sys.argv[1]),int(sys.argv[2]); J=jobs(C); J=sorted({(a.tobytes(),t):(t,a) for t,a in J}.values(),key=lambda q:-q[1].size); print(len(J),sum(q[1].size//4 for q in J),flush=True)
        for t,a in J[k::n]: do((t,a))
        print('done',k)
