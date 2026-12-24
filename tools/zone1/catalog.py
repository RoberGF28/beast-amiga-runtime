from lib import *
import glob, struct, io, collections
M=(1<<64)-1
def h16(d,h=1469598103934665603):
    for i in range(0,len(d),2): h=((h^(d[i]<<8|d[i+1]))*1099511628211)&M
    return h
def h8(d,h=1469598103934665603):
    for b in d: h=((h^b)*1099511628211)&M
    return h
def h32(d,h=1469598103934665603):
    for i in range(0,len(d),4): h=((h^int.from_bytes(d[i:i+4],'big'))*1099511628211)&M
    return h
def prefix(col,h):
    n=len(col)//h; o=[]; v=1469598103934665603
    for y in range(h): v=h16(col[y*n:y*n+n],v); o.append(v)
    return o
def pal3(p): return np.array([[c>>8,c>>4&15,c&15] for c in p],float)*17/255
def catalog(dirs):
    r=ram(1); C={}
    C['bg']=dec(r,0x74480,0x3E80,80,200)[:,:320]; C['fence']=dec(r,0x5bac0,0x41a0,84,200)[175:,:320]
    C['bghash']=h32(r[0x74480:0x74480+0x3e80*3])
    h=1469598103934665603
    for p in range(3):
        for y in range(179,200): a=0x5bac0+p*0x41a0+84*y; h=h16(r[a:a+40],h)
    C['fhash']=h
    T=collections.OrderedDict(); O=collections.OrderedDict(); G=collections.OrderedDict()
    for d in dirs:
        data=np.fromfile(d+'/data.bin',np.uint8)
        for l in open(d+'/index.txt'):
            l=l.split()
            if l[0]=='T': T[(bytes(map(int,l[2:23])),tuple(int(x,16) for x in l[23:30]))]=1
            elif l[0]=='S':
                w,h,p=int(l[6]),int(l[7]),int(l[8]); ref=tuple(int(x,16) for x in l[9].split(',')); u=int(l.pop(10),16)>>1; k=tuple(bytes.fromhex(x) for x in l[10:]); im=data[p:p+w*h*4].reshape(h,w,4)
                G.setdefault(k,[]).append((int(l[2]),int(l[5]),tuple(c if u>>i&1 else 0xffff for i,c in enumerate(ref)),im,ref,u))
            elif l[0]=='B':
                a,st,P,w,li,sh,row=int(l[2],16),*map(int,l[3:9]); O[(a,st,P,tuple(int(x,16) for x in l[9:16]))]=O.get((a,st,P,tuple(int(x,16) for x in l[9:16])),0)+1
    def used(im,ref): return ref
    # sprites: keep the variant that is not a flash or a fade
    S2=[]
    for k,v in G.items():
        def flat(im): c=im[im[...,3]>0][:,:3]; return len(np.unique(c,axis=0))
        v=sorted(v,key=lambda q:(-(flat(q[3])),-sum(q[2]))); S2.append((k,)+v[0][:4])
    # a figure is dropped when a taller or wider one begins with it
    ks=[q[0] for q in S2]
    def inside(a,b): return a is not b and len(a[0])%8==len(b[0])%8 and (len(a)<len(b) or len(a[0])<len(b[0]) ) and any(all(x==y[:len(x)] for x,y in zip(a,b[i:])) for i in range(len(b)-len(a)+1))
    S2=[q for q in S2 if not any(inside(q[0],b) for b in ks)]
    out=[]
    for q in S2:
        k,y,at,ref,im=q
        if y>=113 and at:          # the usual colours of the figure, seen at any height
            pal=collections.Counter(); 
            for b,v in G.items():
                if len(b)==len(k) and all(x[:len(z)]==z for x,z in zip(k,b)):
                    for o in v:
                        if sum(c==0xfff for c in o[4])<8: pal[o[4]]+=1
            if pal:
                p=pal.most_common(1)[0][0]; h=im.shape[0]; z=np.zeros(im.shape[:2],int)
                for i,c in enumerate(k):
                    b=np.unpackbits(np.frombuffer(c,np.uint8)).reshape(h,4,16).astype(int); z[:,i*16:i*16+16]=b[:,0]|b[:,1]<<1|b[:,2]<<2|b[:,3]<<3
                P=np.vstack([[0,0,0,0]]+[[(c>>8)*17,(c>>4&15)*17,(c&15)*17,255] for c in p]).astype(np.uint8); im=P[z]; u=set(np.unique(z)); ref=tuple(c if i+1 in u else 0xffff for i,c in enumerate(p))
        out.append((k,y,at,ref,im))
    C['spr']=out; C['T']=list(T); C['O']=O; C['ram']=r
    return C
