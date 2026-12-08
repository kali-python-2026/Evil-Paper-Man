from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
new=A(r"D:\Evil Luce\import\c_default.jpg"); thin=A(r"D:\Evil Luce\import\npr_thin.jpg")
offn=A(r"D:\Evil Luce\import\c_off.jpg"); offo=A(r"D:\Evil Luce\import\npr_off.jpg")
f=(slice(330,690),slice(920,1075))
for nm,a,b in [("默认 vs C档实拍",new,thin),("LUCE_NPR=0 vs 旧硬赛璐璐",offn,offo)]:
    d=np.abs(a-b).max(2)[f]; print(f"{nm:24s} 角色框内 平均|Δ| {d.mean():.2f}  >8 {100*(d>8).mean():.1f}%")
# 静地地面一致性
print("默认档 静态地面 L", round(new[640:800,560:940].mean(),1),
      "| NPR=0 地面 L", round(offn[640:800,560:940].mean(),1))
# 角色亮度
def L(a):
    r=a[330:690,920:1075].reshape(-1,3); m=r.mean(1)>90; return r[m].mean(1).mean()
print("默认(C档) 角色 L %.1f  |  NPR=0 角色 L %.1f"%(L(new),L(offn)))
