import sys; sys.argv=['x','none']
import numpy as np, pickle
exec(open('intro3.py').read().split("a=np.asarray(Image.open(which")[0])
I=np.load('shaftI.npy'); seg=pickle.load(open('seg.pkl','rb'))[0]; H=max(o for _,o in seg)+I.shape[1]; T=np.zeros((H,128),np.uint8); V=np.zeros((H,128,8),int)
for f,o in seg:
    q=I[f][:,80:208]
    for v in range(8): V[o:o+len(q),:,v]+=q==v
T=V.argmax(2).astype(np.uint8); amb=((V>0).sum(2)>1).mean(); r=np.nonzero(T.any(1))[0]; T=T[:r[-1]+1]; print(T.shape,r[0],'ambiguous',amb,'unique',len(np.unique(T,axis=0)))
np.save('shaftT.npy',T); P=np.array([[0,0,0],[102]*3,[85]*3,[68]*3,[51]*3,[34]*3,[85,68,51],[34,51,34]])/255.; np.save('shaftrgb.npy',P[T])
if __name__=='__main__':
    a=blur(P[T]*1.9,.42).clip(0,1); u=np.vstack([two(a[max(0,y-8):y+225+8],'reflect',128*6,(min(len(a),y+225+8)-max(0,y-8))*6)[(y-max(0,y-8))*6:][:min(225,len(a)-y)*6] for y in range(0,len(a),225)]); np.save('shafthd.npy',(u.clip(0,1)*255).astype(np.uint8)); print(u.shape)
