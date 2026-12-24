# The scenery of the example picture (ref.jpg), taken apart into the game's own layers at N times the size.
import numpy as np, io, contextlib
from PIL import Image
from scipy.ndimage import gaussian_filter as gf, map_coordinates, binary_dilation, binary_erosion, distance_transform_edt, uniform_filter
with contextlib.redirect_stdout(io.StringIO()): from align import *
from refine import taut, cover, big, blobs, bleedout
N=6; PX=4.0815; PER=320*PX
s3=lambda a,q:np.dstack([gf(a[...,i],q) for i in range(a.shape[2])])
def line(T,a,z,k):
    o=[q for q in fit(T,a,z,k) if len(q)>2 and q[1]>.8]; c=np.array([q[0] for q in o]); x=np.array([q[2] for q in o]); r=(x-c*PX)
    m=np.angle(np.exp(2j*np.pi*r/PER).mean())/(2*np.pi)*PER; r=(r-m+PER/2)%PER-PER/2+m; d=np.median([q[3] for q in o]); return np.median(r)%PER, d, np.std(r)
def warp(src,x0,a,z,dy=0,order=3):
    X=((np.arange(320*N)+.5)/N*PX+x0-PX/2)%PER; Y=(np.arange((z-a)*N)+.5)/N*KY+(a+dy)*KY-.5
    # the first and the last bit of the picture show the same: prefer the inner one
    g=np.meshgrid(Y,X,indexing='ij'); return np.dstack([map_coordinates(src[...,i],g,order=order,mode='nearest') for i in range(src.shape[2])]) if src.ndim==3 else map_coordinates(src,g,order=order,mode='nearest')
Bs,Fs=s(B,.8),s(F,.8)
LINES={n:line(T,a,z,k) for n,T,a,z,k in (('a',Bs[0:22],0,22,143),('b',Bs[22:63],22,63,69),('c',Bs[63:82],63,82,43),('d',Bs[82:91],82,91,28),('e',Bs[91:97],91,97,20),('m',Bs[97:170],97,170,70),('f',Fs,175,200,118))}
# what stands in front, in the example's pixels
yy,xx=np.mgrid[:H,:W]
def box(x0,x1,y0,y1): return (xx>=x0)&(xx<x1)&(yy>=y0)&(yy<y1)
green=(im[...,1]>im[...,0]*1.12)&(im[...,1]>im[...,2]*1.3)&(yy<520); mon=binary_dilation(green&(xx>810),iterations=3)|(box(990,1290,240,505)&binary_dilation(green,iterations=14))
hero=box(606,706,462,662); hud=box(14,80,14,80)|box(98,214,14,80); cliff=box(0,136,244,520)|box(0,104,500,642)|box(1236,1344,440,642)|box(1312,1344,0,642)|box(0,5,0,642)
FRONT=mon|hero|hud|cliff
SHIP=box(104,390,70,195); 
xm,ym,rm=956,167,102; MOON=(xx-xm)**2+(yy-ym)**2<rm**2; SHIP2=box(1075,1215,215,252)
def skies():
    """the example's sky without anything before it"""
    obj=np.zeros((H,W),bool)
    for n,a,z in (('a',0,22),('b',22,63),('c',63,82),('d',82,91),('e',91,97),('m',97,170)):
        x0,d,_=LINES[n]; c=((xx-x0+PX/2)/PX).astype(int)%320; r=np.clip((yy/KY-d).astype(int),0,199); m=~sky; inz=(yy>=(a-1)*KY)&(yy<(z+1)*KY); obj|=inz&m[np.clip(r,a,z-1),c]
    obj=binary_dilation(obj,iterations=5)|binary_dilation(FRONT,iterations=6)|SHIP|SHIP2|MOON|(yy>638)|box(1200,W,440,640)
    k=~obj; med=np.full((H,3),np.nan)
    for y in range(H):
        if k[y].sum()>60: med[y]=np.median(im[y][k[y]],0)
    ok=~np.isnan(med[:,0]); ys=np.nonzero(ok)[0]; med=np.dstack([np.interp(np.arange(H),ys,med[ok,i]) for i in range(3)])[0]; med=gf(med,(10,0))
    dev=np.clip(im-med[:,None],-.045,.045)*k[...,None]; out=np.zeros_like(im); w=np.zeros((H,W))
    for q in (5,16,45):
        g=gf(k.astype(float),(q*.4,q)); v=np.dstack([gf(dev[...,i],(q*.4,q))/(g+1e-6) for i in range(3)]); t=np.clip(g*5,0,1)*(1-w); out+=v*t[...,None]; w+=t
    return np.clip(np.dstack([gf(out[...,i],2) for i in range(3)])+med[:,None],0,1),obj
SKY,OBJ=skies()
KEEP=~binary_dilation(FRONT,iterations=4)
OLD=None
def old():
    global OLD
    if OLD is None: import hd; hd.RAM=C['ram']; h=hd.HD(); h.old=True; OLD=(h.back_old(C),h.fence_old(C))
    return OLD
def match(dst,src,w):            # colours of dst brought to those of src where w: per channel and lightness
    l=lambda q:np.dstack([q,q**2,q[...,:1]*q[...,1:2],np.ones(q.shape[:2])]).reshape(-1,8)
    k=w.reshape(-1); A=l(dst)[k][::7]; Y=src.reshape(-1,3)[k][::7]; M=np.linalg.lstsq(A.T@A+np.eye(8)*len(A)*2e-3,A.T@Y+len(A)*2e-3*np.vstack([np.eye(3),np.zeros((5,3))]),rcond=None)[0]; return np.clip(l(dst)@M,0,1).reshape(dst.shape)
def patches(idx,ref,w,wrap=True):
    """the original's shades as patches, each in the colour the example gives it, bright and dark apart"""
    W_=blobs(idx,N,wrap=wrap); lum=np.kron(idx,np.ones((N,N),int)); out=np.zeros(W_.shape[:2]+(3,)); glob={}
    for i in range(W_.shape[2]):
        q=(W_[...,i]>.9)&w; glob[i]=np.median(ref[q],0) if q.sum()>150 else None
    known=[i for i in glob if glob[i] is not None]
    for i in range(W_.shape[2]):
        if glob[i] is None: glob[i]=glob[min(known,key=lambda j:abs(i-j))]
        out+=W_[...,i:i+1]*glob[i]
    return out
def layer(n,a,z,smooth):
    x0,d,_=LINES[n]; c=warp(im,x0,a,z,d); k=warp(KEEP.astype(float),x0,a,z,d,1)>.98; sk_=warp(SKY,x0,a,z,d,1); m=~sky[a:z]
    m3=np.hstack([m[:,-6:],m,m[:,:6]]); top='edge'
    t=taut(m3,N,edge='edge')[:,6*N:-6*N]; near=np.clip((t+1.1)/.5,0,1); inside=np.clip((t-.55)/.5,0,1)
    dist=np.abs(c-sk_).max(2); al=np.clip((dist-.055)/.10,0,1)*near; al=np.maximum(al,inside)
    # moon and airship behind the clouds: there only the original's outline helps
    beh=warp((MOON|SHIP|SHIP2).astype(float),x0,a,z,d,1)>.01; soft=cover(t,N,2.); al=np.where(beh,np.where(np.abs(c-sk_).max(2)<.05,al,np.maximum(soft*np.clip((c.mean(2)-.52)/.08,0,1) if n!='m' else soft,inside)),al)
    fg=np.where(al[...,None]>.05,(c-sk_*(1-al[...,None]))/np.maximum(al,.05)[...,None],c); fg=np.clip(fg,0,1)
    if n=='b': k&=~((warp(SHIP.astype(float),x0,a,z,d,1)>.5)&(c.mean(2)<.55))
    km=k&(al>.9); idx=C['bg'][a:z].astype(int); near_i=distance_transform_edt(~m,return_distances=False,return_indices=True); idx=np.where(m,idx,idx[near_i[0],near_i[1]])
    f2=patches(idx,fg,km); lo=s3(np.kron(B[a:z],np.ones((N,N,1))),9); f2=np.clip(f2*(1+(lo.mean(2)/s3(lo,40).mean(2)-1)[...,None]*.35)+gf(np.random.default_rng(a).standard_normal(k.shape),1.1)[...,None]*.02,0,1); w=gf(k.astype(float),5)[...,None]; w=np.clip(w*2-1,0,1)
    A=al*w[...,0]+cover(t,N,2.)*(1-w[...,0]); solid=(al>.85)&k
    fg=np.where((al>.85)[...,None],fg,bleedout(fg,solid)); col=fg*w+f2*(1-w); return np.dstack([col,A]),k
def meadow(seed=4):
    """30 lines of grass, 320 wide, sewn from what the wall leaves free"""
    a,z=170,200; h=(z-a)*N; Y=(np.arange(h)+.5)/N*KY+a*KY-.5; r=np.random.default_rng(seed); out=np.zeros((h,320*N,3)); sp=[(702,862),(925,1180)]
    X=np.arange(320*N); done=np.zeros((h,320*N))
    # top part: straight from the picture; low part: pieces of the free ground
    straight=warp(im,LINES['m'][0],a,z,0); kt=warp(KEEP.astype(float),LINES['m'][0],a,z,0,1)
    def piece(x0,n): g=np.meshgrid(Y,x0+np.arange(n)/N*PX,indexing='ij'); return np.dstack([map_coordinates(im[...,i],g,order=3,mode='nearest') for i in range(3)])
    x=0; nz=gf(r.standard_normal((h,320*N)),(2.5,2.5),mode='wrap'); nz/=nz.std(); L=0
    while x<320*N:
        b=sp[int(r.random()<.62)]; n=min(int((b[1]-b[0])/PX*N)-2,int(r.integers(190,330))); x0=r.uniform(b[0],b[1]-n/N*PX); p=piece(x0,n); xs=(x-40+np.arange(n))%(320*N)
        u=np.arange(n)/40.; e=np.clip(np.minimum(u,(n-np.arange(n))/40.),0,1)[None]; t=np.clip((e-.5)*3+nz[:,xs]*.35+.5,0,1)*(e>0); t=np.where(done[:,xs]>0,t,1); out[:,xs]=out[:,xs]*(1-t[...,None])+p*t[...,None]; done[:,xs]=1; x+=n-40
    row=(np.arange(h)/N+a); t=np.clip((178.2-row)/1.2,0,1)[:,None]*(kt>.99); t=gf(t,(0,3))[...,None]; return np.dstack([out*(1-t)+straight*t,np.ones((h,320*N))])
def wall():
    x0,d,_=LINES['f']; best=None; m=f[...,3]>.5; t=taut(np.hstack([m[:,-6:],m,m[:,:6]]),N,edge='edge')[:,6*N:-6*N]; c=warp(im,x0,175,200,0); A=cover(t+.12,N,2.)
    g=(c[...,1]>c[...,0]*1.06)&(c[...,1]>c[...,2]*1.5); k=(A>.8)&~g; ii=C['fence'].astype(int); ni=distance_transform_edt(~m,return_distances=False,return_indices=True); f2=patches(np.where(m,ii,ii[ni[0],ni[1]]),c,k); w=np.clip(1-gf(((g&(t<1.2))).astype(float),2.5)*1.6,0,1)[...,None]
    c=c*w+f2*(1-w); return np.dstack([c,A])
def make():
    out=np.zeros((200*N,320*N,4))
    for n,a,z in (('a',0,22),('b',22,63),('c',63,82),('d',82,91),('e',91,97),('m',97,170)): out[a*N:z*N],_=layer(n,a,z,0)
    out[170*N:]=meadow(); return np.clip(out,0,1),np.clip(wall(),0,1)
if __name__=='__main__':
    o,w=make(); np.save('ex_back.npy',(o*255+.5).astype(np.uint8)); np.save('ex_wall.npy',(w*255+.5).astype(np.uint8)); np.save('ex_sky.npy',(SKY*255+.5).astype(np.uint8))
    bg=np.dstack([np.asarray(Image.fromarray((SKY[...,i]*255).astype(np.uint8)).resize((1920,1200),2)) for i in range(3)])/255.; v=o[...,:3]*o[...,3:]+bg*(1-o[...,3:]); w2=v[175*N:]; v[175*N:]=w[...,:3]*w[...,3:]+w2*(1-w[...,3:])
    Image.fromarray((v*255).astype(np.uint8)).save('../v1.png'); Image.fromarray((v[560:1000,200:1100]*255).astype(np.uint8)).resize((1800,880),3).save('../v2.png')
