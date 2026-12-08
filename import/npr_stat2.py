from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
ref=A(r"D:\Evil Luce\import\vf_off_final.jpg"); off=A(r"D:\Evil Luce\import\npr_off.jpg")
print("关态回归：与上一版 off 整图最大差 %.0f，均值差 %.2f（应只差草摆）" % (np.abs(ref-off).max(), np.abs(ref-off).mean()))
box=(920,330,1075,690); face=(965,395,1010,440)
def st(a,name):
    r=a[box[1]:box[3],box[0]:box[2]].reshape(-1,3); m=r.mean(1)>90; rr=r[m]
    L=rr.mean(1)
    fr=a[face[1]:face[3],face[0]:face[2]].reshape(-1,3).mean(1)
    print(f"{name:10s} 角色L {L.mean():5.1f}  R/G {rr.mean(0)[0]/rr.mean(0)[1]:.3f} B/G {rr.mean(0)[2]/rr.mean(0)[1]:.3f}  "
          f"脸区L P5..P95 {np.percentile(fr,5):.0f}..{np.percentile(fr,95):.0f} 档数 {len(np.unique(fr.round()))}")
for k,n in [("off","硬赛璐璐"),("hard","NPR 硬(0.03)"),("on2","NPR 默认(0.07)"),("soft","NPR 软(0.20)")]:
    st(A(rf"D:\Evil Luce\import\npr_{k}.jpg"),n)
bg=ref[640:800,560:940].mean(); print("\n背景草地 L %.1f  →  角色/背景 = %.2f（参考作品是 0.57，角色比背景暗）" % (bg, 164.3/bg))
