# The display's figures, the moon and the two titles
import numpy as np, hd
from hd import *
from PIL import ImageFont, ImageDraw
from scipy.ndimage import distance_transform_edt as edt
FONT='/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf'
DIG={}
def label_digits(C):             # the figures in the order the collection meets them
    seen=[]; names='1209467835'
    for q in C['spr']:
        if q[1]==45 and q[4].shape==(14,16,4) and not ((q[4][...,2].astype(int)-q[4][...,1]>0x50)&(q[4][...,3]>0)).any() and not (q[4][...,0]>0x99).__and__(q[4][...,1]<0x20).any(): seen.append(q[4].tobytes())
    assert len(seen)==10,len(seen); DIG.update(zip(seen,names))
def digit(ch):
    k=8; W,H=16*N*k//2,14*N*k//2; k//=2; im=Image.new('L',(W,H)); f=ImageFont.truetype(FONT,int(17.6*N*k)); d=ImageDraw.Draw(im); b=d.textbbox((0,0),ch,font=f); w,h=b[2]-b[0],b[3]-b[1]
    d.text((W/2-w/2-b[0],H/2-h/2-b[1]),ch,font=f,fill=255); m=np.asarray(im)>127; o=edt(~m)/k/N-edt(m)/k/N       # lores from the edge
    y=(np.arange(H)+.5)/H; t=(y-.07)/.86; sh=lambda ks,cs:np.stack([np.interp(t,ks,[c[i] for c in cs]) for i in range(3)],-1)/255
    g=sh([0,.12,.45,.499,.5,.62,.85,1],[(62,62,120),(82,82,160),(176,176,226),(214,214,246),(70,44,22),(122,88,56),(206,184,158),(240,228,212)])[:,None].repeat(W,1)
    s=lambda e,w=.07:np.clip((o-e)/w+.5,0,1)[...,None]; e0=-.42; c=g*(1-s(e0))+np.array([.93,.93,.96])*s(e0); c=c*(1-s(.03))+np.array([.17,.17,.20])*s(.03); a=1-s(.62,.12)
    q=np.dstack([c*a,a]).reshape(14*N,k,16*N,k,4).mean((1,3)); q[...,:3]/=np.maximum(q[...,3:],1e-3); return q
def orb(small,ref):
    h,w=small.shape[:2]; r=ref.copy(); y,x=np.mgrid[:r.shape[0],:r.shape[1]]
    inn=(x>=7)&(x<=28)&(y>=11)&(y<=43); good=r[:,24:30].mean(1); 
    for i in range(r.shape[0]):
        if 10<=i<=44: r[i,7:29]=good[i]+(r[i,6:7]-r[i,6:7])
    r[46:53,28:46]=r[46:53,12:16].mean(1)[:,None]; rgb=rsz(r,w*N,(h-1)*N); c=np.zeros((h*N,w*N,4)); c[N:,:,:3]=rgb; yy,xx=np.mgrid[:(h-1)*N,:w*N]; u=np.minimum(xx,w*N-1-xx)+np.minimum(yy,(h-1)*N-1-yy); c[N:,:,3]=np.clip((u-13)/2,0,1)*np.clip(np.minimum(xx,w*N-1-xx)/1.5-.8,0,1)
    m=small[...,3]>.5; knob=m.copy(); knob[1:]=False; k=cover(taut(np.pad(knob,((2,2),(2,2))),N,edge='edge')[2*N:-2*N,2*N:-2*N],N,2.); c[:2*N]=np.where((k[:2*N]>c[:2*N,:,3])[...,None],np.dstack([np.full((2*N,w*N),v) for v in (.45,.44,.05)]+[k[:2*N]]),c[:2*N])
    s=small[...,:3]; mag=(s[...,0]>.15)&(s[...,1]<.05)&(s[...,2]>.15)&m; red=(s[...,0]>.4)&(s[...,1]<.2)&(s[...,2]<.2)&m
    for ms,glow in ((mag,1.),(red,.5)):
        if not ms.any(): continue
        P=gf(np.kron(np.where(ms[...,None],s,0),np.ones((N,N,1))),(N*.3,N*.3,0)); A=gf(np.kron(ms.astype(float),np.ones((N,N))),N*.3); L=gf(A,N*.7); q=np.clip((A-.32)*4,0,1)[...,None]; col=P/np.maximum(A,.02)[...,None]
        c[...,:3]=np.clip(c[...,:3]+col*L[...,None]*.5*glow,0,1)*(1-q)+np.clip(col*1.1,0,1)*q
    return c
def moon2(sm,ref):               # what the clouds of the example cover comes from the original's shades
    import example as X
    f,al=ref; h,w=sm.shape[:2]; m=sm[...,3]>.5; cols=np.unique((sm[m][:,:3]*255).astype(int),axis=0); cols=cols[np.argsort(cols.sum(1))]
    ys,xs=np.nonzero(m); cx=xs.max()+1-25; D=np.zeros((53,50),int)
    lum=lambda c:np.abs(cols-(c[:3]*255)).sum(1).argmin()+1
    for y in range(min(53,h)):
        for x in range(50):
            X_=x+cx-25
            if 0<=X_<w and m[y,X_]: D[y,x]=lum(sm[y,X_])
    e=onto(f,al,53*N,50*N); W=X.blobs(D,N); g=GOOD; g=rsz(g[...,None].astype(float),50*N,53*N)[...,0]>.99
    # brightness of every shade, darkening towards the left as in the example
    r2=np.random.default_rng(8); yy,xx=np.mgrid[:53*N,:50*N]; u=xx/(50*N); tone=[(112,142,180),(126,154,188),(146,172,204),(164,190,218),(176,200,226)]
    # the covered part is sewn from pieces of the part that shows, and goes over into the sky
    P=66; W2=binary_erosion_(g,2); ok=[(y,x) for y in range(0,53*N-P,3) for x in range(0,50*N-P,3) if W2[y:y+P,x:x+P].mean()>.97]; src=e[...,:3]; low=lambda q:np.dstack([gf(q[...,i],16) for i in range(3)])
    flat=np.dstack([gf(src[...,i]*W2,16)/(gf(W2.astype(float),16)+1e-3) for i in range(3)]); tex=np.where(W2[...,None],src-flat,0); mean=src[W2].mean(0)
    out=np.zeros((53*N+P,50*N+P,3)); wt=np.zeros(out.shape[:2]); w1=np.clip(np.minimum(np.arange(P),np.arange(P)[::-1])/9.,0,1); win=np.minimum.outer(w1,w1)
    for y in range(0,53*N,P-14):
        for x in range(0,50*N,P-14):
            sy,sx=ok[r2.integers(len(ok))]; p=tex[sy:sy+P,sx:sx+P]; p=p[::r2.choice([-1,1]),::r2.choice([-1,1])]; t=np.where(wt[y:y+P,x:x+P]>0,win,1)[...,None]; out[y:y+P,x:x+P]=out[y:y+P,x:x+P]*(1-t)+p*t; wt[y:y+P,x:x+P]=1
    out=out[:53*N,:50*N]; shade=np.array([112,140,178])/255.*(1-np.clip(u*1.35,0,1)[...,None])+mean*np.clip(u*1.35,0,1)[...,None]
    out=shade+out*(.45+.6*u)[...,None]; k=gf(W2.astype(float),9)[...,None]; k=np.clip(k*2-1,0,1); al2=np.clip(.30+u*1.1,0,1)
    c=np.clip(e[...,:3]*k+out*(1-k),0,1); return np.dstack([c,e[...,3]*(k[...,0]+al2*(1-k[...,0]))])
from scipy.ndimage import binary_erosion
binary_erosion_=lambda m,i:binary_erosion(m,iterations=i)
GOOD=None
def good_moon():
    global GOOD
    import example as X; r=102; y0,x0=167,956; yy,xx=np.mgrid[:2*r+4,:2*r+4]-r-1.5; GOOD=(xx>-6)&(yy+y0>74)&(yy<44)&~((xx<62)&(yy>-14+0*xx)&(yy>(-40+(xx+12)*1.1)))&(np.hypot(xx,yy)<r); return GOOD
def titles():
    r=np.fromfile('rp1.ram',np.uint8); a=dec(r,0x5bac0,0x41a0,84,200)[:175]; sm=np.zeros((175,672,4)); 
    for l in open('rp1.txt').read().split('\n')[:-2]:
        t=l.split(); y=int(t[0])-44
        if y<175: P=np.array([[0,0,0]]+[[(c>>8)*17,(c>>4&15)*17,(c&15)*17] for c in (int(v,16) for v in t[6:13])])/255.; sm[y]=np.column_stack([P[a[y]],a[y]>0])
    out=np.zeros((175*N,672*N,4))
    for x0,x1 in ((8,312),(328,632)):
        s=sm[:,x0:x1]; im=do(('spr',s)).copy(); c=np.dstack([gf(np.kron(s[...,i]*s[...,3],np.ones((4,4))),(1.6,1.1)) for i in range(3)])/np.maximum(gf(np.kron(s[...,3],np.ones((4,4))),(1.6,1.1)),.05)[...,None]
        im[...,:3]=np.clip(im[...,:3]*.75+c*.25,0,1); im[...,:3]=grade(im[...,:3],1.08,1.12,(1,1,1),.0); q=fig(im,s,rim=0,edge='edge'); out[:,x0*N:x1*N]=q
    return out,r
if __name__=='__main__':
    import sys
    C=catalog([f'e{i}' for i in range(1,20)]); hd.RAM=C['ram']; label_digits(C); good_moon(); X=heavens(); Y=np.ones((900,1600,3))*[.35,.45,.65]
    def put(v,y,x,k=1): v=np.kron(v,np.ones((k,k,1))); v=v[:900-y,:1600-x]; h,w=v.shape[:2]; a=v[...,3:]; Y[y:y+h,x:x+w]=v[...,:3]*a+Y[y:y+h,x:x+w]*(1-a)
    for i in range(10): put(digit('0123456789'[i]),0,i*90)
    o=[q[4]/255. for q in C['spr'] if q[1]==44 and q[4].shape[0]==15]
    for i in range(4): put(orb(o[i*3],X['orb']),100,i*200,2)
    mm=[q[4]/255. for q in C['spr'] if q[4].shape[0]==53]; print([m.shape for m in mm]); put(moon2(mm[-1],X['moon']),0,950,2)
    if 'titles' in sys.argv: t,_=titles(); np.save('titles.npy',(t*255).astype(np.uint8))
    Image.fromarray((Y*255).clip(0,255).astype(np.uint8)).save('../v1.png')
