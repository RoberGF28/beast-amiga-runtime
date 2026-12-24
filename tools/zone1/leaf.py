import numpy as np, zlib
from scipy.ndimage import gaussian_filter, uniform_filter, label
from scipy.signal import oaconvolve
def leafkernel(ang,L=9.5,W=4.6,n=8):
    y,x=np.mgrid[-n:n+1,-n:n+1]; o=0
    for dy in(-.33,0,.33):
        for dx in(-.33,0,.33):
            u=(x+dx)*np.cos(ang)+(y+dy)*np.sin(ang); v=-(x+dx)*np.sin(ang)+(y+dy)*np.cos(ang); t=np.clip(u/L+.5,0,1); w=W*.5*np.sin(np.pi*t**.8)
            o=o+((np.abs(v)<w)&(np.abs(u)<L/2))
    return o/9.
def foliage(idx,ids,net,pal):
    """idx: colour numbers of the piece; ids: the seven squares of each column; net: its x4 picture"""
    H,W=idx.shape; trunk=(idx>=5); near=uniform_filter(trunk.astype(float),5); low=np.arange(H)[:,None]>=112; wide=uniform_filter(trunk.astype(float),13)
    leaf=(idx>=1)&(idx<=4)&(near<.34)&~(low&(idx>=3)&(wide>.1))
    lab,_=label(trunk,np.ones((3,3))); size=np.bincount(lab.ravel()); size[0]=0; twig=trunk&(size[lab]<60)&(uniform_filter(leaf.astype(float),9)>.45); idx=np.where(twig,3,idx); leaf|=twig; near=np.where(twig,0,near)
    rnd=np.zeros((H,W,4))
    for c,k in enumerate(ids): rnd[:,c*32:c*32+32]=np.random.default_rng(zlib.crc32(k)).random((H,32,4))
    big=(H*4,W*4); out=np.zeros(big+(3,)); al=np.zeros(big)
    def over(rgb,a): 
        nonlocal out,al
        out=rgb*a[...,None]+out*(1-a[...,None]); al=a+al*(1-a)
    # what is seen between the leaves: more of them in the shade
    dens=np.kron(gaussian_filter(leaf.astype(float),1.6),np.ones((4,4))); dens=gaussian_filter(dens,2.5)
    n=np.kron(rnd[...,3],np.ones((4,4))); n=gaussian_filter(n,2.2); n=(n-n.mean())/n.std()
    dark=np.kron(gaussian_filter(np.where(leaf,5-idx,0).astype(float),3)/np.maximum(gaussian_filter(leaf.astype(float),3),.05),np.ones((4,4)))
    base=np.array([.035,.07,.018])+gaussian_filter(dark,3)[...,None]*np.array([.016,.028,.006])
    over(base*(1+.12*n[...,None]),np.clip((dens-.62+.05*n)*7,0,1))
    lum={4:(.065,.135,.025),3:(.115,.215,.045),2:(.185,.305,.08),1:(.265,.38,.125)}
    for lev in (4,3,2,1):
        for half in (0,1):
            for o in range(6):
                m=leaf&(idx==lev)&((rnd[...,0]*6).astype(int)==o)&((rnd[...,1]>.5)==bool(half))
                ys,xs=np.nonzero(m)
                if not len(ys): continue
                j=rnd[ys,xs]; imp=np.zeros(big); py=np.clip((ys*4+1.5+(j[:,2]-.5)*4).round().astype(int),0,big[0]-1); px=np.clip((xs*4+1.5+(j[:,3]-.5)*4).round().astype(int),0,big[1]-1); imp[py,px]=1
                ang=o*np.pi/6+(.2 if half else -.1); k=leafkernel(ang,9.5+2*half,4.4+.8*half); a=np.clip(oaconvolve(imp,k,mode='same'),0,1)
                sh=np.roll(a,(2,1),(0,1))*.45; over(np.array(lum[lev])*.45,sh*np.clip(al*1.4,0,1))
                g=.88+.22*half+.05*(o%3); over(np.array(lum[lev])*g,a)
    tm=np.kron(gaussian_filter(((idx>=5)|((idx==4)|(idx==3))&~leaf).astype(float),.7),np.ones((4,4))); tm=gaussian_filter(tm,1.6); tm=np.clip((tm-.42)*4.5,0,1)*net[...,3]
    r=np.where(al[...,None]>1e-3,out/np.maximum(al,1e-3)[...,None],0)
    rgb=np.clip(net[...,:3]*np.array([1.12,1.08,1.1]),0,1); hole=np.clip((rgb[...,1]-rgb[...,0]*1.25)*14,0,1)[...,None]; rgb=rgb*(1-hole*np.array([.55,.68,.5])); A=tm+al*(1-tm); c=(rgb*tm[...,None]+r*(al*(1-tm))[...,None])/np.maximum(A,1e-3)[...,None]
    # leaves again over the trunk where the original has loose ones
    return np.dstack([np.clip(c,0,1),A])
