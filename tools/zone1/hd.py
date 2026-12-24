import sys,os,hashlib
from packer import *
from art import *
from leaf import foliage
from paint2 import *
import art
from refine import figure,big,taut,cover,gaussian_filter as gf
N=6;K=N/4
STRIPS=[(0,22),(22,63),(63,82),(82,91),(91,97),(97,170),(170,200)]
CACHE=S+'/z/hdc'; os.makedirs(CACHE,exist_ok=True)
VER=os.environ.get('VER','1')
def cached(kind,a,f):
    k=f'{CACHE}/{hashlib.md5(kind.encode()+VER.encode()+str(a.shape).encode()+(a*255).astype(np.uint8).tobytes()).hexdigest()}.npy'
    if os.path.exists(k): return np.load(k)/255.
    o=f(a); np.save(k+f'.{os.getpid()}.npy',(np.clip(o,0,1)*255+.5).astype(np.uint8)); os.rename(k+f'.{os.getpid()}.npy',k); return np.load(k)/255.
def spr_job(a): return sprite(a[...,:3],a[...,3]>.5) if (a[...,3]>.5).any() else np.zeros((a.shape[0]*4,a.shape[1]*4,4))
def grass_job(a): return np.dstack([scene(a[...,:3]),np.ones((a.shape[0]*4,a.shape[1]*4))])
def hold(kind,ims,f):            # like cached, for a job with several pictures, kept at 8 bits
    k=hashlib.md5(kind.encode())
    for i in ims: k.update(str(i.shape).encode()+(np.clip(i,0,1)*255).astype(np.uint8).tobytes())
    k=f'{CACHE}/{k.hexdigest()}.npy'
    if not os.path.exists(k): t=k+f'.{os.getpid()}.npy'; np.save(t,(np.clip(f(),0,1)*255+.5).astype(np.uint8)); os.rename(t,k)
    return np.load(k)/255.
WAIT=None                       # a list: only note the work, for several processes to share
def work(j):
    k,a,b,o=j
    if k=='fig': fig(a,b,**o)
    elif k=='cl': clean4(a,b)
    elif k=='an': like(a,b,o)
    else: leaf(a,b,o)
def later(k,a,b,o,kind,ims):
    if WAIT is None: return False
    h=hashlib.md5(kind.encode())
    for i in ims: h.update(str(i.shape).encode()+(np.clip(i,0,1)*255).astype(np.uint8).tobytes())
    if os.path.exists(f'{CACHE}/{h.hexdigest()}.npy'): return False
    WAIT.append((k,a,b,o)); return True
def fig(im,small,**o):
    m=small[...,3]>.5; z=np.zeros((small.shape[0]*N,small.shape[1]*N,4)); kind='fig5'+str(sorted(o.items()))
    if not m.any() or later('fig',im,small,o,kind,[im,small]): return z
    return hold(kind,[im,small],lambda:figure(im,m,N,**o))
def soft(im):                    # painted things have no steps: only larger
    p=im.copy(); p[...,:3]*=p[...,3:]; p=np.clip(big(p,K),0,1); p[...,:3]/=np.maximum(p[...,3:],1e-3); return np.clip(p,0,1)
def half(q): return q.reshape(q.shape[0]//2,2,q.shape[1]//2,2,4).mean((1,3))
def clean4(im,small):
    m=small[...,3]>.5
    if later('cl',im,small,{},'cl5',[im,small]): return None
    return hold('cl5',[im,small],lambda:half(figure(im,m,8,edge='edge')))
def leaf(c4,ids,p):
    if c4 is None or later('leaf',c4,ids,p,'leaf5',[c4]): return None
    return hold('leaf5',[c4],lambda:foliage(np.hstack([cells(RAM,c) for c in ids]),ids,c4,pal3(p)))
MODEL=None                      # the example's hero and monster, and what the plain drawing makes of them
def models(C):
    global MODEL
    import actors_lib as A
    X={}
    h=np.load('ex_hero.npy')/255.; k=int(open('ex_hero.txt').read()); sm=C['spr'][k][4]/255.; X['hero']=(sm,h,heroic(sm))
    m=np.load('ex_monster.npy')/255.; ms=paint(dec(C['ram'],0x40f3c,1224,18,68),MPAL); X['monster']=(ms,m,monstrous(ms)); MODEL=X
MPAL=(0x462,0x351,0x240,0x130,0x753,0x642,0x532)
def heroic(sm): im=do(('spr',sm)).copy(); im[...,:3]=grade(relief(im,.7),1.1,1.2,(1.14,1.18,1.2),.3); return fig(im,sm)
def monstrous(a): im=do(('spr',a)).copy(); im[...,:3]=grade(relief(im,.9),1.12,1.2,(1.12,1.12,1.12),.3); im=volume(im,.15); im[...,:3]*=np.array([.93,.86,.9]); return fig(im,a)
def like(sm,f,who):             # painted as the example paints it
    if not f.any() or later('an',sm,f,who,'an4'+who,[sm,f]): return f
    def make():
        import actors_lib as A
        E,P,Q=MODEL[who]
        if np.array_equal(sm,E): return P
        if np.array_equal(sm,E[:,::-1]): return P[:,::-1]
        l=lambda q:np.concatenate([q,q**2,q[...,:1]*q[...,1:2],np.ones(q.shape[:-1]+(1,))],-1); w=(Q[...,3]>.95)&(P[...,3]>.95); a_=l(Q[...,:3][w]); y=P[...,:3][w]; n_=len(a_)*2e-3
        M=np.linalg.lstsq(a_.T@a_+np.eye(8)*n_,a_.T@y+n_*np.vstack([np.eye(3),np.zeros((5,3))]),rcond=None)[0]; b=f.copy(); b[...,:3]=np.clip(l(f[...,:3])@M,0,1)
        return A.analogy(sm,[(E,P),(E[:,::-1],P[:,::-1])],b)[0]
    return hold('an4'+who,[sm,f],make)
def onto(c,a,h,w): return np.dstack([rsz(c,w,h),rsz(np.dstack([a]*3),w,h)[...,0]]).clip(0,1)
def rsz(c,w,h): return np.dstack([np.asarray(Image.fromarray(c[...,i].astype(np.float32)).resize((w,h),1)) for i in range(c.shape[2])])
def heavens():
    """moon, airship and the things of the display from the example"""
    import actors_lib as A; from refine import bleedout; im=A.im; X={}
    sub=im[75:192,108:389]; g=gf(sub.mean(2),.6); sk_=A.SKY[75:192,108:389]; dark=(sub.max(2)<.60)&(np.abs(sub-sk_).max(2)>.09); yy,xx=np.mgrid[:117,:281]
    white=(sub[...,0]>.50)&(sub.mean(2)>.50); from scipy.ndimage import binary_closing,binary_fill_holes,binary_dilation,binary_opening,label
    body=binary_fill_holes(binary_closing(np.pad(dark&~white,8),iterations=6))[8:-8,8:-8]; hull=((xx-140)/139.)**2+((yy-51)/50.)**2<1; hull&=xx>60; body=binary_opening(body|hull,iterations=1); lab,n=label(body); body=lab==np.bincount(lab.ravel())[1:].argmax()+1
    bad=binary_dilation(white|~body,iterations=3); c=bleedout(sub,~bad); prof=np.array([np.median(sub[y][~bad[y]&(xx[y]>90)],0) if (~bad[y]&(xx[y]>90)).sum()>8 else [np.nan]*3 for y in range(117)]); ok=~np.isnan(prof[:,0]); prof=np.dstack([np.interp(np.arange(117),np.nonzero(ok)[0],prof[ok,i]) for i in range(3)])[0]; prof=gf(prof,(1.5,0))
    f=.45*c+.55*prof[:,None]; f=f*(1+gf(np.random.default_rng(3).standard_normal(bad.shape),1.2)[...,None]*.05); t=gf(bad.astype(float),1.2)[...,None]; X['ship']=(sub*(1-t)+f*t,gf(body.astype(float),.8))
    y0,x0,r=167,956,102; sub=im[y0-r-2:y0+r+2,x0-r-2:x0+r+2]; yy,xx=np.mgrid[:2*r+4,:2*r+4]-r-1.5; cl=(sub[...,0]>sub[...,2]*.93)|((yy+y0)<64); cl=binary_dilation(cl,iterations=5); cl[(yy+y0>y0+60)&(sub[...,0]>.5)]=True
    f=sub.copy(); good=~cl; done=good.copy()
    for q in (np.s_[:,::-1],np.s_[::-1,:],np.s_[::-1,::-1]): m=~done&good[q]; f[m]=sub[q][m]; done|=m
    lo=lambda v:np.dstack([gf(v[...,i],14) for i in range(3)]); w=good.astype(float); base=np.dstack([gf(sub[...,i]*w,18)/(gf(w,18)+1e-3) for i in range(3)]); tex=f-lo(f); t=gf((~good).astype(float),2)[...,None]; f=np.where(done[...,None],f,base); f=sub*(1-t)+(base+tex)*t; X['moon']=(f,np.clip(r-.5-np.hypot(xx,yy),0,1))
    X['orb']=im[20:75,20:76]; X['digits']=[im[17:77,y:y+55] for y in (102,157)]; return X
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
def wide(im): q=soft(wrap(im,8)); return q[:,8*N//4:-(8*N//4)]
def stone(f): f=f.copy(); f[...,:3]=np.clip(f[...,:3]*1.42*np.array([.95,1.03,1.0]),0,1); return f
class HD:
    def back(s,C): return np.load('ex_back.npy')/255.
    def fence(s,C): return np.load('ex_wall.npy')/255.
    def back_old(s,C):
        J=jobs(C); o=np.zeros((200*N,320*N,4)); 
        for (a,z),j in zip(STRIPS,J):
            src=j[1][:,24:-24]
            if a<97: im=clouds(src,100+a,1.0 if a<63 else .8,a==0)
            elif a==97: im=do(j).copy(); im[...,:3]=fit(relief(im,.5),.6,(1.0,.84,.82),(1.3,1.19,1.12),1.0); im=fig(im,j[1],edge='edge',rim=.22)[:,24*N:-24*N]
            else: im=do(j)[:,96:-96].copy(); im[...,:3]=fit(im[...,:3],.4,(.95,1.0,1.1),(1.15,1.2,1.4),.95); im=cached('grass4',im,grass)
            o[a*N:z*N]=im if a==97 else wide(im)
        return o
    def fence_old(s,C): j=jobs(C)[len(STRIPS)]; im=do(j).copy(); im[...,:3]=grade(im[...,:3],1.2,1.3,(1.15,1.12,1.12),.25); return fig(im,j[1],edge='edge',rim=.35)[:,24*N:-24*N]
    def columns(s,C):
        C['T']=[]; out=[]
        for a,put,p,ids in terrain(C):
            im=do(('spr',a)).copy()
            g=lambda q:np.dstack([grade(q[...,:3],1.15,1.2,(1.08,1.06,1.06),.3),q[...,3]])
            if p==TREE:
                q=leaf(clean4(im,a),ids,p); im=np.zeros((a.shape[0]*N,a.shape[1]*N,4)) if q is None else soft(g(q))
            else: im=fig(g(im),a,edge='edge',rim=.3); im=im.copy(); u=im[...,:3].max(2)-im[...,:3].min(2); k_=np.clip((.09-u)/.05,0,1)[...,None]; im[...,:3]=np.clip(im[...,:3]*(1-k_)+im[...,:3]*1.42*np.array([.95,1.03,1.0])*k_,0,1)
            for ids,x in put: C['T'].append((ids,p)); out.append(im[:,x*32*N:x*32*N+32*N])
        return out
    def objects(s,C,B):
        o=[]; R=Raw().objects(C,B); ball={p:im for (q,p),im in zip(B,R) if q[0]==0x42658}
        for (q,p),a in zip(B,R):
            if 0x42b68<=q[0]<=0x42df0 and p in ball: im=shrink(do(('spr',ball[p])),a); tiny=True
            else: im=do(('spr',a)).copy(); tiny=False
            im[...,:3]=grade(relief(im,.9),1.12,1.2,(1.12,1.12,1.12),.3)
            if q[0]<0x41000: im=volume(im,.15); im[...,:3]*=np.array([.93,.86,.9])
            f=soft(im) if tiny else fig(im,a); f=stone(f) if p==(0x555,0x444,0x333,0x222,0x450,0x543,0x432) else f; o.append(like(a,f,'monster') if p==MPAL and a.shape[0]>40 else f)
        return o
    def sprites(s,C):
        o=[]; s.sky=getattr(s,'sky',None) or heavens()
        for q,k in zip(C['spr'],family(C['spr'])):
            sm=C['spr'][k][4]/255.; im=do(('spr',sm)).copy(); y=q[1]; how=fig
            h,w=q[4].shape[:2]
            beast=w==32 and h>=26 and y>=100 and q[4][...,3].mean()>153*.0 and not (abs(q[4][q[4][...,3]>0][:,:3].astype(int)-[0x77,0x66,0x77]).sum(1)<9).any() and not (q[4][q[4][...,3]>0][:,0]>=0xee).mean()>.05
            if w==128 and h>90: im[...,:3]=grade(relief(im,.7),1.12,1.25,(1.12,1.08,1.0),.35)
            elif beast and h==22: im[...,:3]=np.clip(im[...,:3]*np.array([1.5,1.5,1.7])+.015,0,.42)      # the spider: nearly black
            elif beast: im=volume(im); im[...,:3]=grade(im[...,:3],1.12,1.05,(1.05,1.05,1.05),.3)
            elif y>=113: im[...,:3]=grade(relief(im,.7),1.1,1.2,(1.14,1.18,1.2),.3); how=(lambda i,a:like(a,fig(i,a),'hero')) if h>12 else fig
            elif y>=59:
                if h==53:
                    ys,xs=np.nonzero(sm[...,3]>.5); cx=xs.max()+1-25; im=np.zeros((h*N,w*N,4)); e=__import__('extra').moon2(sm,s.sky['moon']); x0_=max(0,(cx-25)*N); e=e[:,x0_-(cx-25)*N:][:,:w*N-x0_]; im[:,x0_:x0_+e.shape[1]]=e; how=lambda i,a:i
                elif h==27: im=onto(*s.sky['ship'],27*N,64*N); im=im if w==64 else np.pad(im,((0,0),(0,max(0,w*N-64*N)),(0,0)))[:,:w*N]; how=lambda i,a:i
                elif w==128 and h>90: im[...,:3]=grade(relief(im,.7),1.12,1.25,(1.1,1.1,1.05),.35)
                elif h==15 and w==32: im=airship(sm,im,True)
                else: im[...,:3]=grade(relief(im,.7),1.12,1.2,(1.12,1.12,1.12),.3)
            elif q[4].tobytes() in __import__('extra').DIG: im=__import__('extra').digit(__import__('extra').DIG[q[4].tobytes()]); how=lambda i,a:i
            elif h==15 and y==44: im=__import__('extra').orb(sm,s.sky['orb']); how=lambda i,a:i
            else: im[...,:3]=grade(im[...,:3],1.1,1.25,(1.2,1.2,1.2),.35); how=lambda i,a:outlined(fig(i,a,rim=0),3.3)
            o.append(how(im,sm)[:h*N])
        return o
    def more(s,C,lines):
        import extra; b=lambda a:png(a.astype(float)/255.)
        o=[struct.pack('<200H',*[lines[44+y][15] for y in range(200)])]; k=np.load('ex_sky.npy'); k=rsz(k/255.,356*N,200*N); k=k+np.random.default_rng(5).uniform(-.5,.5,k.shape)/255; o.append(png(np.dstack([k,np.ones(k.shape[:2])])))
        t=np.load('titles.npy'); r=np.fromfile('rp1.ram',np.uint8); H=[]
        for base in (0x5bac0,0x67fa0): H.append(h16(b''.join(r[base+p*0x41a0:base+p*0x41a0+84*175].tobytes() for p in range(3))))
        o.append(struct.pack('<B',len(H))+struct.pack('<2Q',*H)); o.append(b(t))
        T=np.load('shaftT.npy'); w=np.load('shafthd.npy') if os.path.exists('shafthd.npy') else None; n=len(T); o.append(struct.pack('<7HBBH',0x666,0x555,0x444,0x333,0x222,0x543,0x232,10,16,n))
        for row in T: o.append(struct.pack('<Q',h16(b''.join(np.packbits(row>>p&1).tobytes() for p in range(3)))))
        o.append(png(None) if w is None else b(np.dstack([w,np.full(w.shape[:2],255,np.uint8)]))); return b''.join(o)
if __name__=='__main__':
    C=catalog([f'e{i}' for i in range(1,20)]); C['lines']={int(t[0]):[int(x,16) for x in t[5:37]] for t in REFLINES}; C['fpal']=C['lines'][239][1:8]
    RAM=C['ram']
    import potions; C['spr']+=potions.entries()
    models(C); import extra; extra.label_digits(C); extra.good_moon()
    if sys.argv[1]=='pack':
        from multiprocessing import get_context
        for _ in range(5):
            WAIT=[]; h=HD(); h.back(C); h.fence(C); h.columns(C); h.objects(C,[(b,p) for b,ps in bases(C['O']).items() for p in ps]); h.sprites(C); W,WAIT=WAIT,None
            if not W: break
            W.sort(key=lambda j:-j[1].size); print(len(W),'to do',flush=True)
            with get_context('fork').Pool(int(os.environ.get('NP','4'))) as P:
                for i,_ in enumerate(P.imap_unordered(work,W,chunksize=1)): (i%50==0) and print(i,flush=True)
        write(sys.argv[2],N,C,HD())
    else:
        k,n=int(sys.argv[1]),int(sys.argv[2]); J=jobs(C); J=sorted({(a.tobytes(),t):(t,a) for t,a in J}.values(),key=lambda q:-q[1].size); print(len(J),sum(q[1].size//4 for q in J),flush=True)
        for t,a in J[k::n]: do((t,a))
        print('done',k)
