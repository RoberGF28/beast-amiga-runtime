# Clean contours: outlines without the original's steps, and edges inside a picture made even.
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, distance_transform_edt, map_coordinates
def big(a,k):
    a=np.asarray(a,np.float32)
    if a.ndim==2: return np.asarray(Image.fromarray(a).resize((int(round(a.shape[1]*k)),int(round(a.shape[0]*k))),Image.BICUBIC)).astype(np.float32)
    return np.dstack([big(a[...,i],k) for i in range(a.shape[2])])
def sdf(b):
    return np.where(b,distance_transform_edt(b)-.5,.5-distance_transform_edt(~b)).astype(np.float32)
def threads(m,k,diag=True):
    """Distance to the lines that join the middles of neighbouring pixels of m."""
    H,W=m.shape; o=np.zeros((H*k*2,W*k*2),bool); ys,xs=np.nonzero(m); c=k   # drawn at twice the size
    t=np.arange(2*k+1); o[ys*2*k+c,xs*2*k+c]=True
    P=np.pad(m,1); 
    for dy,dx in ((0,1),(1,0),(1,1),(1,-1)):
        n=P[ys+1+dy,xs+1+dx]
        if dy and dx: n=n&~P[ys+1+dy,xs+1]&~P[ys+1,xs+1+dx] if diag else n&False
        Y=(ys[n]*2*k+c)[:,None]+t*dy; X=(xs[n]*2*k+c)[:,None]+t*dx; g=(Y<o.shape[0])&(X<o.shape[1])&(X>=0); o[Y[g],X[g]]=True
    if not o.any(): return np.full((H*k,W*k),9.,np.float32)
    d=distance_transform_edt(~o)/(2*k); return ((d[::2,::2]+d[1::2,1::2]+d[::2,1::2]+d[1::2,::2])/4).astype(np.float32)
def thin(m):
    from scipy.ndimage import binary_opening
    o=np.zeros_like(m)
    q=m[:-1,:-1]&m[1:,:-1]&m[:-1,1:]&m[1:,1:]; o[:-1,:-1]|=q; o[1:,:-1]|=q; o[:-1,1:]|=q; o[1:,1:]|=q
    return m&~o
def taut(mask,k=6,din=.6,dout=.62,it=70,wrap=False,edge=None,rt=.36,full=False):
    """Signed distance (in small pixels) to the outline of `mask`, k times larger. The outline is
    pulled tight like a string, but every pixel's middle stays on its side of it, and what is only
    one pixel thin stays as a line through the middles."""
    p=6; m=np.pad(mask,p,'constant') if edge is None else np.pad(mask,p,edge)
    if wrap: m[:,:p]=m[:,-2*p:-p]; m[:,-p:]=m[:,p:2*p]
    f0=np.clip(sdf(np.kron(m,np.ones((k,k),bool)))/k,-3,3); lo,hi=f0-din,f0+dout
    lo=np.maximum(lo,.10-threads(m,k)); hi=np.minimum(hi,np.maximum(threads(~m,k,False)-.04,-.9)); t=thin(m)
    from scipy.ndimage import binary_dilation
    if t.any():
        tt=threads(t|(binary_dilation(t,np.ones((3,3)))&m),k); near=np.kron(binary_dilation(t),np.ones((k,k),bool)); lo=np.where(near,np.maximum(lo,rt-tt),lo)
    g=thin(~m)
    if g.any():
        tg=threads(g|(binary_dilation(g,np.ones((3,3)))&~m),k,False); near=np.kron(binary_dilation(g),np.ones((k,k),bool)); hi=np.where(near,np.minimum(hi,tg-.24),hi)
    hi=np.maximum(hi,lo+.02); f=np.clip(f0,lo,hi)
    for i in range(it): f=np.clip(gaussian_filter(f,k*(.62 if i<it*.7 else .4)),lo,hi)
    f=gaussian_filter(f,k*.14); return f[p*k:-p*k,p*k:-p*k]
def cover(f,k=6,soft=1.15): return np.clip(f*k/soft+.5,0,1)
def flow(c,k=6,steps=8,grad=.8,tens=1.7,passes=2,w=None):
    """Smooths along the edges and never across them."""
    c=c.astype(np.float32); H,W=c.shape[:2]; yy,xx=np.mgrid[:H,:W].astype(np.float32)
    for _ in range(passes):
        J=[0,0,0]
        for i in range(3):
            g=gaussian_filter(c[...,i],grad*k/4); gy,gx=np.gradient(g); J[0]=J[0]+gx*gx; J[1]=J[1]+gx*gy; J[2]=J[2]+gy*gy
        a,b,d=[gaussian_filter(q,tens*k/4) for q in J]; th=.5*np.arctan2(2*b,a-d)+np.pi/2; vx,vy=np.cos(th),np.sin(th)
        coh=np.sqrt((a-d)**2+4*b*b)/(a+d+1e-5); amt=np.clip((coh-.25)*2.2,0,1)
        out=c.copy(); n=1.
        for s in (1,-1):
            px,py=xx.copy(),yy.copy(); ox,oy=vx*s,vy*s
            for t in range(steps):
                px+=ox; py+=oy; q=[py,px]; iy=np.clip((py+.5).astype(np.int32),0,H-1); ix=np.clip((px+.5).astype(np.int32),0,W-1); ux=vx[iy,ix]; uy=vy[iy,ix]; sg=np.where(ux*ox+uy*oy<0,-1,1); ox,oy=ux*sg,uy*sg
                e=np.exp(-.5*((t+1)/(steps*.5))**2); out+=e*np.dstack([map_coordinates(c[...,i],q,order=1,mode='nearest') for i in range(3)])
                if s==1: n+=2*e
        out/=n; c=c+(out-c)*amt[...,None]
    return c
def crisp(c,k=6,amt=.9):
    b=np.dstack([gaussian_filter(c[...,i],k*.28) for i in range(3)]); lo=np.minimum(c,b); d=c-b
    from scipy.ndimage import minimum_filter,maximum_filter
    r=int(k*.6)|1; mn=np.dstack([minimum_filter(c[...,i],r) for i in range(3)]); mx=np.dstack([maximum_filter(c[...,i],r) for i in range(3)])
    return np.clip(c+d*amt*2,mn,mx)
def bleedout(c,ok):
    i=distance_transform_edt(~ok,return_distances=False,return_indices=True); return c[i[0],i[1]]
def slim(mask,k):
    from scipy.ndimage import binary_dilation
    return np.clip(gaussian_filter(np.kron(binary_dilation(thin(mask)),np.ones((k,k),np.float32)),k*.45)*1.6-.3,0,1)
def fine(r,o4,mask,k):
    """Thin parts (fingers, horns, claws) keep the network's own strokes."""
    w=slim(mask,k)
    if w.max()<=0: return r
    a=gaussian_filter(big(o4[...,3],k/4),k*.13); a=np.clip((a-.22)/.5,0,1); c=np.clip(big(o4[...,:3],k/4),0,1)
    ok=big(o4[...,3],k/4)>.55
    if ok.any(): c=bleedout(c,ok)
    w=w[...,None]; return np.dstack([r[...,:3]*(1-w)+c*w,(r[...,3:]*(1-w)+a[...,None]*w)])
def figure(o4,mask,k=6,rim=.55,inset=.30,edge=None,wrap=False,fl=True):
    """o4: rgba x4 of the network; mask: small. A figure x k with a clean, defined outline."""
    f=taut(mask,k,edge=edge,wrap=wrap); a=cover(f,k); c=big(o4[...,:3],k/4)
    from scipy.ndimage import maximum_filter
    inner=f>inset; ok=inner|((threads(mask&(thin(mask)|True),k)<.12)&(maximum_filter(f,2*k+1)<.75))
    if not ok.any(): return fine(np.dstack([np.clip(c,0,1),a]),o4,mask,k)
    c=bleedout(c,ok); s=np.dstack([gaussian_filter(c[...,i],k*.22) for i in range(3)]); t=np.clip((f-inset)/.35,0,1)[...,None]; c=c*t+s*(1-t)
    if fl: c=crisp(flow(c,k),k)
    T=gaussian_filter(maximum_filter(f,2*k+1),k*.5); rim=(rim*np.clip((T-.55)/.9,.12,1)) if rim else 0
    if edge is not False: c=c*(1-rim*np.clip(1-np.clip(f,0,None)/.6,0,1)**1.3)[...,None]
    return fine(np.dstack([np.clip(c,0,1),a]),o4,mask,k)
def blobs(idx,k=6,s=.52,soft=2.2,wrap=False,jitter=.0,seed=1):
    """Every shade of the original as a rounded patch, as in a cleaned-up pixel painting.
    -> weights h*k x w*k x number of indices (they add up to 1)"""
    n=int(idx.max())+1; p=4; m=np.pad(idx,((p,p),(p,p)),'edge')
    if wrap: m[:,:p]=m[:,-2*p:-p]; m[:,-p:]=m[:,p:2*p]
    w=[]
    for i in range(n):
        f=gaussian_filter(np.kron((m==i).astype(np.float32),np.ones((k,k),np.float32)),k*s); w.append(f[p*k:-p*k,p*k:-p*k])
    w=np.stack(w,-1); top=np.sort(w,-1)[...,-1:]; w=np.exp((w-top)*k*soft*2.2); return w/w.sum(-1,keepdims=True)
