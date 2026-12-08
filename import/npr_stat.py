from PIL import Image
import numpy as np
def A(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
off=A(r"D:\Evil Luce\import\npr_off.jpg"); on=A(r"D:\Evil Luce\import\npr_on.jpg"); nol=A(r"D:\Evil Luce\import\npr_noline.jpg")
box=(920,330,1075,690)
def st(a,name):
    r=a[box[1]:box[3],box[0]:box[2]].reshape(-1,3); L=r.mean(1)
    # 只统计"是角色"的像素：和背景绿差异大 / 亮度高的
    m=(L>90)
    rr=r[m]
    print(f"{name:8s} 角色像素 {m.mean()*100:4.1f}%  平均RGB {rr.mean(0)[0]:5.1f}/{rr.mean(0)[1]:5.1f}/{rr.mean(0)[2]:5.1f}  R/G {rr.mean(0)[0]/rr.mean(0)[1]:.3f} B/G {rr.mean(0)[2]/rr.mean(0)[1]:.3f}")
    Lu=L[m]
    print(f"         L 均值 {Lu.mean():5.1f}  P5 {np.percentile(Lu,5):5.1f}  P95 {np.percentile(Lu,95):5.1f}  值域宽 {np.percentile(Lu,95)-np.percentile(Lu,5):4.1f}  不同亮度级数 {len(np.unique(Lu.round()))}")
st(off,"硬赛璐璐"); st(on,"NPR"); st(nol,"NPR无描边")
d=np.abs(on-off)[box[1]:box[3],box[0]:box[2]]
print("\noff vs NPR 角色框内：最大差 %.1f  >8 的像素 %.1f%%" % (d.max(), (d.max(2)>8).mean()*100))
d2=np.abs(nol-on)[box[1]:box[3],box[0]:box[2]]
print("NPR vs 无描边：最大差 %.1f  >8 的像素 %.1f%%" % (d2.max(), (d2.max(2)>8).mean()*100))
# 背景参考（同一帧草地）
bg=off[640:800,560:940]; print("背景草地 L %.1f" % bg.mean())
