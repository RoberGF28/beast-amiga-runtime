import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, distance_transform_edt, zoom, map_coordinates
from art import sr, bleed, soften, RE, AN
def up(a,k=4):
    return np.asarray(Image.fromarray(a.astype(np.float32)).resize((a.shape[1]*k,a.shape[0]*k),Image.BICUBIC)).astype(float)
def noise(h,w,sig,seed):
    n=gaussian_filter(np.random.default_rng(seed).standard_normal((h,w)),sig,mode='wrap'); return n/n.std()
def fbm(h,w,s0,seed,oct=4):
    return sum(noise(h,w,s0/2**i,seed+i)*.55**i for i in range(oct))
def clouds(a,seed,soft,top):
    """a: small rgba, periodic across; shapes with billows instead of dots"""
    h,w=a.shape[:2]; m=a[...,3].astype(float); p=8
    P=lambda q:np.pad(np.pad(np.pad(q,((0,0),(p,p)),'wrap'),((p,0),(0,0)),'edge' if top else 'constant'),((0,p),(0,0)),'edge')
    M=P(m); L=P(a[...,:3].mean(2)); wt=gaussian_filter(M,soft)+1e-4; Ls=gaussian_filter(L*M,soft)/wt; Lw=gaussian_filter(L*M,3)/(gaussian_filter(M,3)+1e-4); Ls=np.where(wt>.03,Ls,Lw)
    cut=lambda q:q[p*4:-p*4,p*4:-p*4]
    D=cut(up(gaussian_filter(M,.62*soft+.25))); S_=cut(up(Ls)); H,W=D.shape
    n=fbm(H,W,9,seed); f=fbm(H,W,3.2,seed+9,3)
    al=np.clip((D-.42+.085*n*np.clip(1.4-abs(D-.45)*2,0,1)+.04*f)*3.6,0,1)
    # light from above: billows
    e=gaussian_filter(fbm(H,W,14,seed+20,4),1.5,mode='wrap'); gy=np.gradient(e,axis=0); gy/=gy.std()
    sh=S_+.028*gy+.012*f; e2=gaussian_filter(al,5); rim=np.clip(al-np.vstack([e2[:1] if top else e2[:1]*0]*5+[e2[:-5]]),0,1); sh=sh+.10*rim
    lo,hi=np.array([.47,.44,.51]),np.array([.95,.92,.93]); t=np.clip((sh-.44)/.40,0,1)[...,None]; t=t*t*(3-2*t)*.5+t*.5
    return np.dstack([lo*(1-t)+hi*t,al])
def moon(a):
    m=a[...,3]>.5; h,w=m.shape; p=10; M=np.pad(m.astype(float),p); D=up(gaussian_filter(M,1.5))[p*4:-p*4,p*4:-p*4]; 
    c=np.dstack([gaussian_filter(np.pad(a[...,i]*m,p),1.6)/(gaussian_filter(M,1.6)+1e-3) for i in range(3)]).mean(2); C=up(c)[p*4:-p*4,p*4:-p*4]
    H,W=D.shape; yy,xx=np.mgrid[:H,:W]; r=np.random.default_rng(5); tex=.05*fbm(H,W,14,3)+.035*fbm(H,W,4,8,3)
    for _ in range(46):
        cy,cx,R=r.uniform(0,H),r.uniform(0,W),r.uniform(3,15)**1.0; d=np.hypot(yy-cy,xx-cx)/R; lit=((xx-cx)*.6+(yy-cy)*-.5)/R
        tex+=np.where(d<1,-.055-.06*lit*d,0)+np.exp(-((d-1)/.16)**2)*(.05-.05*lit)
    # the outline of the disc, from the solid side
    sil=gaussian_filter(np.pad(m.astype(float),p),.9); edge=np.clip((up(sil)[p*4:-p*4,p*4:-p*4]-.18)*5,0,1)
    al=np.clip(D*1.25,0,1)*edge*.93; base=np.array([.60,.75,.89]); s=np.clip(.86+(C-.6)*1.2+tex,0,1.25)[...,None]
    return np.dstack([np.clip(base*s,0,1),al])
def airship(a,o,far=False):
    """a: small, o: the network's; ribs and plates over the hull"""
    m=a[...,3]>.5; al=o[...,3]; H,W=al.shape; ys,xs=np.nonzero(al>.5); cy,cx=(ys.min()+ys.max())/2,(xs.min()+xs.max())/2; ry,rx=(ys.max()-ys.min())/2+1,(xs.max()-xs.min())/2+1
    yy,xx=np.mgrid[:H,:W]; u=(xx-cx)/rx; v=(yy-cy)/ry; prof=np.sqrt(np.clip(1-u*u,.02,1)); q=np.clip(v/prof,-1,1); th=np.arcsin(q)
    line=lambda f,w:np.exp(-((f-np.round(f))/w)**2)
    ribs=line(th/np.pi*7,.05)*.20+line((u*.5+.5+(1-np.sqrt(np.clip(1-q*q,0,1)))*.0)*11,.035)*.16
    lit=.62-.42*q+.10*np.exp(-((q+.55)/.18)**2)*2
    if a[...,3].sum()<1: return o
    dark,light=(np.array([.40,.40,.58]),np.array([.62,.62,.76])) if far else (np.array([.06,.11,.18]),np.array([.31,.42,.54]))
    t=np.clip(lit,0,1)[...,None]; c=(dark*(1-t)+light*t)*(1-ribs[...,None]*(.6 if far else 1)); c=c+.02*fbm(H,W,3,4,2)[...,None]
    d=o[...,:3].mean(2); d=d-gaussian_filter(d,9); return np.dstack([np.clip(c+d[...,None]*1.2,0,1),al])
def grass(o,seed=1):
    """o: 120 x 1280 picture of the meadow; blades grow over it, larger towards the bottom"""
    H,W=o.shape[:2]; r=np.random.default_rng(seed); c=o[...,:3].copy(); base=np.dstack([gaussian_filter(c[...,i],4,mode=('nearest','wrap')) for i in range(3)])
    c=base*.92+c*.0+ (c-base)*.9; c*=(1+.07*fbm(H,W,10,40)[...,None])
    n=15000; Y=np.sort(r.uniform(-1,H+8,n)); X=r.uniform(0,W,n); lean=r.normal(0,.28,n); tone=r.random(n); patch=fbm(H,W,16,60)
    for y,x,l,t in zip(Y,X,lean,tone):
        ln=5+8*(max(y,0)/H)*r.uniform(.6,1.3); iy=int(np.clip(y,0,H-1)); k=base[iy,int(x)%W]; g=(.62+.85*t*t+.10*patch[iy,int(x)%W])
        col=np.clip(k*g+np.array([.02,.03,0])*t,0,1)
        for s in range(int(ln)):
            py=int(y)-s
            if 0<=py<H:
                f=s/ln; px=x+l*s+l*f*2; i=int(np.floor(px)); w=px-i; A=.8*(1-f*.55)
                for q,ww in ((i,1-w),(i+1,w)): c[py,q%W]=c[py,q%W]*(1-A*ww)+col*(1+.25*f)*A*ww
    return np.dstack([np.clip(c,0,1),np.ones((H,W))])
def outlined(o,r=2.2,k=.85):
    a=o[...,3]; s=np.clip(gaussian_filter(a,r)*2.4,0,1)*k; A=a+s*(1-a); return np.dstack([o[...,:3]*(a/np.maximum(A,1e-3))[...,None],A])
def relief(c,amt=1.):   # more modelling of the volumes
    l=c[...,:3].mean(2); d=(l-gaussian_filter(l,3))*1.0+(gaussian_filter(l,3)-gaussian_filter(l,14))*.9; return np.clip(c[...,:3]*(1+amt*np.clip(d/np.maximum(l,.12),-.5,.8))[...,None],0,1)
def volume(im,k=.75):  # spread the shades of a dark creature over a wider range
    m=im[...,3]>.6; l=im[...,:3]@np.array([.35,.45,.2])
    if m.sum()<50: return im
    lo,hi=np.percentile(l[m],4),np.percentile(l[m],97); sm=gaussian_filter(l*im[...,3],7)/np.maximum(gaussian_filter(im[...,3],7),.05); d=l-sm
    t=np.clip((l+d*.9-lo)/max(hi-lo,.02),0,1.15); want=.06+(.36+.16*min(1,4*float((im[m][:,:3].max(1)-im[m][:,:3].min(1)).mean())))*t**1.2; g=1+(np.clip(want/np.maximum(l,.02),.45,2.6)-1)*k; o=im.copy(); o[...,:3]=np.clip(im[...,:3]*g[...,None],0,1); return o
def shrink(big,small):  # the art of the large ball in place of a small one
    a=small[...,3]>.5; ys,xs=np.nonzero(a); y0,y1,x0,x1=ys.min(),ys.max()+1,xs.min(),xs.max()+1; b=big[...,3]>.5; Y,X=np.nonzero(b); c=big[Y.min():Y.max()+1,X.min():X.max()+1].copy(); c[...,:3]*=c[...,3:]
    t=np.dstack([np.asarray(Image.fromarray(c[...,i].astype(np.float32)).resize(((x1-x0)*4,(y1-y0)*4),Image.BOX)) for i in range(4)]); t[...,:3]/=np.maximum(t[...,3:],1e-3)
    o=np.zeros((small.shape[0]*4,small.shape[1]*4,4)); o[y0*4:y1*4,x0*4:x1*4]=np.clip(t,0,1); return o
