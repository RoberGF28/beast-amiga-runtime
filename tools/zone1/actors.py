# The monster, the hero, the airship and the moon of the example
import numpy as np, io, contextlib
from example import *
from hd import *
from scipy.ndimage import label
r=C['ram']; HSV=lambda c:(c.max(-1),c.max(-1)-c.min(-1))
def place(mask,seg,cx,cy,rad=16):
    """where the original's mask lies in the example: best overlap with the segmented picture"""
    h,w=mask.shape; best=(-1,); m=mask.astype(float); sg=gf(seg.astype(float),1.2)
    for y0 in np.arange(cy-rad,cy+rad+1,1.):
        for x0 in np.arange(cx-rad,cx+rad+1,1.):
            q=map_coordinates(sg,np.meshgrid((np.arange(h)+.5)*KY+y0,(np.arange(w)+.5)*PX+x0,indexing='ij'),order=1); v=(q*m).sum()/(q.sum()+m.sum()-(q*m).sum()+1e-6)
            if v>best[0]: best=(v,x0,y0)
    return best
def cut(mask,x0,y0,col,gate=1.8):
    h,w=mask.shape; Y=(np.arange(h*N)+.5)/N*KY+y0-.5; X=(np.arange(w*N)+.5)/N*PX+x0-.5; g=np.meshgrid(Y,X,indexing='ij')
    c=np.dstack([map_coordinates(im[...,i],g,order=3,mode='nearest') for i in range(3)]).clip(0,1); a=map_coordinates(gf(col.astype(float),.7),g,order=1); t=taut(mask,N)
    a=np.clip((a-.35)*3,0,1); a=np.where(t<-gate,0,a); back=s3(np.dstack([map_coordinates(SKY[...,i],g,order=1) for i in range(3)]),0) if False else None; skyish=np.clip((np.abs(c-np.dstack([map_coordinates(SKY[...,i],g,order=1,mode='nearest') for i in range(3)])).max(2)-.10)/.08,0,1); a=np.maximum(a,np.clip((t-.9)/.5,0,1)*skyish); lab,n=label(a>.4)
    if n>1: sz=np.bincount(lab.ravel()); a=a*np.isin(lab,[i for i in range(1,n+1) if sz[i]>60]+[0])
    s=a>.9; c=np.where(s[...,None],c,bleedout(c,s)); return np.dstack([c,a])
MO=dec(r,0x40f3c,1224,18,68); G=(im[...,1]>im[...,0]*1.06)&(im[...,1]>im[...,2]*1.2); BR=(im[...,0]>im[...,1]*1.35)&(im[...,0]>im[...,2]*1.5); DK=im.max(2)<.33
SEGM=(G|BR|DK)&box(815,1300,240,512)&(yy<512); SEGM&=~((yy>455)&~G&~DK)
hx,hy=box(600,712,455,664),0; VAL,SATU=HSV(im); warm=im[...,0]-im[...,2]
SEGH=box(606,708,462,662)&(yy<659)&((warm<.045)&(im[...,0]<.75)|(im[...,2]>im[...,0]*1.3)|((im[...,0]>im[...,1]*2.2))|((im.min(2)>.74)&box(650,690,575,640)))&~(G&(yy>636))
def feats(img,R=3):              # neighbourhoods of a small rgba picture
    a=img[...,3:]; q=np.dstack([img[...,:3]*a+(1-a)*np.array([.0,.9,.9])*0,a*1.1]); p=np.pad(q,((R,R),(R,R),(0,0))); h,w=a.shape[:2]; o=[]; g=[]
    for dy in range(-R,R+1):
        for dx in range(-R,R+1): o.append(p[R+dy:R+dy+h,R+dx:R+dx+w]); g+= [np.exp(-(dy*dy+dx*dx)/(2*1.5**2))]*4
    return np.concatenate(o,2)*np.sqrt(np.array(g))
def analogy(T,ex,back,rounds=3):
    """T: small rgba. ex: [(small rgba, its painting xN)]. back: painting to use where nothing alike is found (rgba xN)."""
    h,w=T.shape[:2]; F=feats(T); ys,xs=np.nonzero(T[...,3]>.5); f=F[ys,xs]; bank=[]; 
    for e,(E,P) in enumerate(ex): yy_,xx_=np.nonzero(E[...,3]>.5); bank.append((feats(E)[yy_,xx_],np.full(len(yy_),e),yy_,xx_))
    B_=np.concatenate([b[0] for b in bank]); be,by,bx=[np.concatenate([b[i] for b in bank]) for i in (1,2,3)]; look={(e,y,x):i for i,(e,y,x) in enumerate(zip(be,by,bx))}
    D=(f**2).sum(1)[:,None]+(B_**2).sum(1)[None]-2*f@B_.T; m=D.argmin(1); pos={(y,x):i for i,(y,x) in enumerate(zip(ys,xs))}; cost=D[np.arange(len(m)),m]
    for r in range(rounds):          # go on with the neighbour's source where it fits nearly as well
        for i in (range(len(m)) if r%2==0 else range(len(m)-1,-1,-1)):
            y,x=ys[i],xs[i]; c={}
            for dy,dx in ((0,1),(1,0),(0,-1),(-1,0),(1,1),(-1,-1),(1,-1),(-1,1)):
                j=pos.get((y+dy,x+dx))
                if j is None: continue
                k=look.get((be[m[j]],by[m[j]]-dy,bx[m[j]]-dx))
                if k is not None: c[k]=c.get(k,0)+1
            if c:
                k=min(c,key=lambda k:D[i,k]-.16*c[k]-.02); own=D[i,m[i]]-.16*c.get(m[i],0)
                if D[i,k]-.16*c[k]-.02<own: m[i]=k
    cost=D[np.arange(len(m)),m]; num=np.zeros((h*N+2*N,w*N+2*N,3)); den=np.zeros(num.shape[:2]+(1,)); q=np.zeros_like(den); u=(np.arange(3*N)-1.5*N+.5)/N; win=np.exp(-(u[:,None]**2+u[None]**2)/(2*.52**2))[...,None]
    pads=[np.pad(P,((N,N),(N,N),(0,0))) for E,P in ex]
    for i in range(len(m)):
        y,x=ys[i]*N,xs[i]*N; e,sy,sx=be[m[i]],by[m[i]]*N,bx[m[i]]*N; p=pads[e][sy:sy+3*N,sx:sx+3*N]; g=win*(p[...,3:]>.8)*np.exp(-cost[i]*1.2); num[y:y+3*N,x:x+3*N]+=p[...,:3]*g; den[y:y+3*N,x:x+3*N]+=g; q[y:y+3*N,x:x+3*N]+=win
    num,den,q=[v[N:-N,N:-N] for v in (num,den,q)]; t=np.clip((den/np.maximum(q,1e-6)-.12)/.25,0,1); t=gf(t[...,0],1.5)[...,None]; c=num/np.maximum(den,1e-6); c=np.where(den>1e-5,c,back[...,:3])
    c=c+.35*(c-s3(c,1.4)); return np.dstack([np.clip(c*t+back[...,:3]*(1-t),0,1),back[...,3]]),cost
if __name__=='__main__':
    p=place(MO>0,SEGM,822-0,247-0,40); print('monster',p); q=cut(MO>0,p[1],p[2],SEGM)
    cand=[]
    for i,k in enumerate(C['spr']):
        m=k[4][...,3]>0
        if 40<=m.shape[0]<=60 and k[1]>=140: 
            ys,xs=np.nonzero(m); v=place(m,SEGH,612-xs.min()*PX,466-ys.min()*KY,8); cand.append((round(float(v[0]),3),i,v[1],v[2]))
    cand.sort(reverse=True); print(cand[:4],len(cand)); b=cand[0]; hm=C['spr'][b[1]][4]; h=cut(hm[...,3]>0,b[2],b[3],SEGH,1.5)
    np.save('ex_monster.npy',(q*255).astype(np.uint8)); np.save('ex_hero.npy',(h*255).astype(np.uint8)); open('ex_hero.txt','w').write(str(b[1]))
    h=h.clip(0,1); q=q.clip(0,1); small=C['spr'][b[1]][4]/255.; HE=[(small,h),(small[:,::-1],h[:,::-1])]; from hd import fig,do,grade,relief
    def oldhero(k): sm=C['spr'][k][4]/255.; i_=do(('spr',sm)).copy(); i_[...,:3]=grade(relief(i_,.7),1.1,1.2,(1.14,1.18,1.2),.3); return sm,fig(i_,sm)
    s0,o0=oldhero(b[1]); wm=(o0[...,3]>.9)&(h[...,3]>.9)
    def coef(dst,src,w): return lambda z:match(np.vstack([dst,z]),np.vstack([src,z]),np.vstack([w,np.zeros(z.shape[:2],bool)]))[len(dst):] if dst.shape[1]==z.shape[1] else None
    test=[c_[1] for c_ in cand if C['spr'][c_[1]][4].shape[1]==32][2::9][:9]; T_=[]
    for k in test: sm,o_=oldhero(k); o_[...,:3]=match(np.vstack([np.pad(o0[...,:3],((0,0),(0,max(0,o_.shape[1]-o0.shape[1])),(0,0))),np.pad(o_[...,:3],((0,0),(0,max(0,o0.shape[1]-o_.shape[1])),(0,0)))]),np.vstack([np.pad(h[...,:3],((0,0),(0,max(0,o_.shape[1]-h.shape[1])),(0,0))),np.zeros((o_.shape[0],max(o_.shape[1],h.shape[1]),3))]),np.vstack([np.pad(wm,((0,0),(0,max(0,o_.shape[1]-h.shape[1])))),np.zeros((o_.shape[0],max(o_.shape[1],h.shape[1])),bool)]))[len(o0):,:o_.shape[1]]; r_,cs=analogy(sm,HE,o_); T_.append((sm,r_)); print(k,cs.mean())
    np.save('z.npy',0)
    Y=np.ones((900,1500,3))*[.75,.5,.6]; 
    def put(v,y,x,s=1): v=np.kron(v,np.ones((s,s,1))); hh,ww=v.shape[:2]; hh=min(hh,900-y); ww=min(ww,1500-x); v=v[:hh,:ww]; Y[y:y+hh,x:x+ww]=v[...,:3]*v[...,3:]+Y[y:y+hh,x:x+ww]*(1-v[...,3:])
    put(q[:360],0,0); put(h,0,880)
    for i,(sm,r_) in enumerate(T_): put(r_,390+(i//7)*330*0,i*200 if i<7 else 0) if i<7 else None; i<7 and put(sm,720,i*200,3)
    Image.fromarray((Y*255).astype(np.uint8)).save('../v1.png')
