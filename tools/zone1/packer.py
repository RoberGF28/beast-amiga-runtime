from catalog import *
from PIL import Image
def png(a):
    if a is None: return struct.pack('<I',0)
    b=io.BytesIO(); Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8),'RGBA').save(b,'PNG',compress_level=4); b=b.getvalue(); return struct.pack('<I',len(b))+b
def bases(O):
    B=collections.OrderedDict()
    for (a,st,P,p),n in sorted(O.items(),key=lambda q:q[0][0]):
        if len(set(p))==1: continue
        b=next((x for x in B if x[1:]==(st,P) and x[0]<=a<x[0]+P),None) or (a,st,P)
        B.setdefault(b,[]); 
        if p not in B[b]: B[b].append(p)
    return B
def cells(r,ids): return np.vstack([tile(r,t) for t in ids])
REFLINES=[l.split() for l in open('q1.txt')][:-1]
def write(path,N,C,art):
    r=C['ram']; o=[struct.pack('<IHQQ',0x32444842 if hasattr(art,'more') else 0x31444842,N,C['bghash'],C['fhash'])]
    lines={int(t[0]):[int(x,16) for x in t[5:37]] for t in REFLINES}; C['lines']=lines
    for y in range(200):
        c=lines[44+y][9:15]; o.append(struct.pack('<6H',*c))
    fp=lines[239][1:8]; o.append(struct.pack('<7H',*fp)); C['fpal']=fp
    o.append(png(art.back(C))); o.append(png(art.fence(C)))
    ims=art.columns(C); o.append(struct.pack('<I',len(C['T'])))
    for (ids,p),im in zip(C['T'],ims): o.append(bytes(ids)+struct.pack('<7H',*p)+png(im))
    B=[(b,p) for b,ps in bases(C['O']).items() for p in ps]; o.append(struct.pack('<I',len(B)))
    for (b,p),im in zip(B,art.objects(C,B)): o.append(struct.pack('<IIIQ',b[0],b[2],b[1],h16(r[b[0]:b[0]+3*b[2]]))+struct.pack('<7H',*p)+png(im))
    o.append(struct.pack('<I',len(C['spr'])))
    for q,im in zip(C['spr'],art.sprites(C)):
        h,w=q[4].shape[:2]; o.append(struct.pack('<BH',w//16,h)+b''.join(struct.pack('<Q',v) for k in q[0] for v in prefix(k,h))+struct.pack('<15H',*q[3])+png(im))
    if hasattr(art,'more'): o.append(art.more(C,lines))      # BHD2
    d=b''.join(o); open(path,'wb').write(d); print(path,len(d)/1e6,'MB',len(C['T']),len(B),len(C['spr']))
def paint(idx,pal): 
    P=np.vstack([[0,0,0],pal3(pal)]); return np.dstack([P[idx],(idx>0).astype(float)])
class Raw:
    def back(s,C):
        a=np.zeros((200,320,4))
        for y in range(200): a[y]=paint(C['bg'][y:y+1],C['lines'][44+y][9:16])[0]
        return a
    def fence(s,C): return paint(C['fence'],C['fpal'])
    def columns(s,C): return [paint(cells(C['ram'],t[7:14]),p) for t,p in C['T']]
    def objects(s,C,B): return [paint(dec(C['ram'],b[0],b[2],b[1],b[2]//b[1]),p) for b,p in B]
    def sprites(s,C): return [q[4]/255. for q in C['spr']]
if __name__=='__main__': write('raw.pack',1,catalog([f'e{i}' for i in range(1,17)]),Raw())
