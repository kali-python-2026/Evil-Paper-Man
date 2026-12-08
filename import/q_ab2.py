from PIL import Image
import numpy as np
def load(p): return np.asarray(Image.open(p).convert("RGB")).astype(int)
A=load(r"D:\Evil Luce\import\G_a.png"); B=load(r"D:\Evil Luce\import\G_b.png"); C=load(r"D:\Evil Luce\import\G_c.png")
box=(690,320,900,660); x0,y0,x1,y1=box
def stats(P,Q,tag):
    p=P[y0:y1,x0:x1]; q=Q[y0:y1,x0:x1]
    grass=((p[:,:,1]>p[:,:,0]+18)&(p[:,:,1]>p[:,:,2]+18))|((q[:,:,1]>q[:,:,0]+18)&(q[:,:,1]>q[:,:,2]+18))
    d=np.abs(p-q).max(2); d2=d[~grass]
    print("%-22s char px=%d  mean=%.3f  p99=%.1f  max=%d  >8:%d  >24:%d"%(tag,(~grass).sum(),d2.mean(),np.percentile(d2,99),d2.max(),(d2>8).sum(),(d2>24).sum()))
stats(B,C,"same build (noise)")
stats(A,B,"SampleLevel vs Sample")
stats(A,C,"SampleLevel vs Sample#2")
