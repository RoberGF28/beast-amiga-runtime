# Makes beast.jpg (the title) and swamp.jpg (the story), 2560 x 1440, from the original 320 x 200
# pixels of both screens, saved as title.png and swamp.png in the current folder. Without their text,
# which the runtime draws. Needs the modules of tools/zone1:
#   PYTHONPATH=../zone1 python titles.py beast ; PYTHONPATH=../zone1 python titles.py swamp
import sys,numpy as np
from PIL import Image,ImageFilter
from scipy.ndimage import label
from art import sr,RE,AN
from refine import *
def rs(a,w,h): return np.dstack([np.asarray(Image.fromarray(a[...,i].astype(np.float32)).resize((w,h),Image.LANCZOS)) for i in range(a.shape[2])]).clip(0,1)
def save(a,f): Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8)).save(f,quality=93,subsampling=0)
def tone(a,sat,con,mid=.3): l=a.mean(2,keepdims=True); return np.clip((l+(a-l)*sat-mid)*con+mid,0,1)
which=sys.argv[1]
if which=='beast':
    a=np.asarray(Image.open('title.png')).astype(int); top=a[:46,130:]; brown=(top[...,0]>top[...,2])
    art=(top.max(2)>0)&~brown; lab,n=label(art,np.ones((3,3))); keep=set(lab[-1][lab[-1]>0]); m=np.isin(lab,list(keep)); top[~m]=0
    Image.fromarray(a.astype(np.uint8)).save('beast_art.png'); x=a/255.
    p=np.pad(x,((8,8),(8,8),(0,0)),'edge')
    t=sr(p,AN)*.6+sr(p,RE)*.4; t=flow(t,4,steps=7,passes=1)                 # x4, edges run smooth
    t=rs(t,p.shape[1]*3,p.shape[0]*3); u=sr(t,RE)[96:-96,96:-96]                # x12
    u=rs(u,2560,1440); d=u-np.dstack([gaussian_filter(u[...,i],14) for i in range(3)])
    u=np.clip(u+d*.35,0,1); u=tone(u,1.2,1.12,.25); u*=np.clip((u.max(2)-.035)/.05,0,1)[...,None]; save(u,'beast.jpg')
else:
    a=np.asarray(Image.open('swamp.png'))[20:137,48:272]/255.
    import os
    if os.path.exists('swamp.npy'): sr=lambda t,n,**k:np.pad(np.load('swamp.npy')/255.,((96,96),(96,96),(0,0))) if t.shape[0]>200 else np.zeros((t.shape[0]*4,t.shape[1]*4,3))
    x=np.dstack([gaussian_filter(a[...,i],.55) for i in range(3)]); e=np.clip((a[...,0]-a[...,1]-.4)*4,0,1)[...,None]; x=x*(1-e)+a*e
    p=np.pad(x,((8,8),(8,8),(0,0)),'reflect'); t=sr(p,RE)*.6+sr(p,AN)*.4; t=flow(t,4,steps=6,passes=1)
    t=rs(t,p.shape[1]*3,p.shape[0]*3); u=sr(t,RE)[96:-96,96:-96]; np.save('swamp.npy',(u*255).astype(np.uint8))
    H=1204; u=rs(u,2560,H)
    yy,xx=np.mgrid[:H,:2560].astype(np.float32); hor=.555*H                      # the water begins here
    blur=lambda q,r:np.dstack([gaussian_filter(q[...,i],r) for i in range(3)])
    r=np.random.default_rng(3); fog=sum(rs(r.random((3*2**i,3*2**i,1)),2560,H)[...,0]*.55**i for i in range(5)); fog=(fog-fog.min())/np.ptp(fog)
    far=np.clip(1-abs(yy-hor*.72)/(hor*.75),0,1)*np.clip(((u.max(2)-.35)*3),0,1); soft=blur(u,5); k=(far*.65)[...,None]; u=u*(1-k)+soft*k   # what is far away is hazy
    glow=blur(np.clip(u-.45,0,1),60)*1.5; moon=np.exp(-((xx-1615)**2+(yy-620)**2)/(2*210**2))*.30+np.exp(-((xx-1615)**2+(yy-620)**2)/(2*60**2))*.25
    mist=np.exp(-((yy-hor)/150)**2)*fog*.55+far*fog*.25; creature=gaussian_filter(((xx>120)&(xx<980)&(yy>900)).astype(np.float32),50)
    col=np.array([.86,.62,.60]); m=np.clip(mist*(1-creature*.9),0,.6)[...,None]; u=u*(1-m)+col*m*.85+u*0; u=u+glow*.55+moon[...,None]*np.array([1,.78,.72])
    d=u-blur(u,24); u=np.clip(u+d*.35,0,1); v=1-.45*np.clip(((xx/2560-.5)**2*2.2+(yy/H-.45)**2*1.3),0,1); u=tone(u,1.08,1.3,.42)*v[...,None]
    u=np.clip(u+r.normal(0,.010,(H,2560,1)),0,1)
    o=np.zeros((1440,2560,3)); f=np.ones(H); f[-26:]=np.linspace(1,0,26); o[:H]=u*f[:,None,None]; save(o,'swamp.jpg')
