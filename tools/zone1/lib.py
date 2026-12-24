import numpy as np
from PIL import Image
import os
S=os.environ.get('ZONE_WORK','.')            # holds z/ (the states, collected data) and sr/m/models (the networks)
def ram(n): return open(f'{S}/z/{n}.state','rb').read()[8:8+0x80000]
def dec(r,base,step,bpr,h,n=3):
    o=0
    for p in range(n): o=o|np.unpackbits(np.frombuffer(r[base+p*step:base+p*step+bpr*h],np.uint8)).reshape(h,bpr*8).astype(int)<<p
    return o
L=lambda r,a:int.from_bytes(r[a:a+4],'big'); W=lambda r,a:int.from_bytes(r[a:a+2],'big')
def tile(r,t): return dec(r,0x46300+300*t,100,4,25)
P=np.array([[40,40,80],[68,102,34],[51,85,17],[34,68,0],[200,60,60],[170,170,170],[120,120,120],[70,70,70]],np.uint8)
