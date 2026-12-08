from PIL import Image
import numpy as np
def L(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
off, off2, on, th = L(r"D:\Evil Luce\import\vf_off.jpg"), L(r"D:\Evil Luce\import\vf_off2.jpg"), L(r"D:\Evil Luce\import\vf_05.jpg"), L(r"D:\Evil Luce\import\vf_thick.jpg")
# 噪声基线（两次同参数运行，只有草的风摆/心跳 UI 在动）
n = np.abs(off-off2).mean(2)
print("噪声基线(off vs off2): 全图均值 %.2f  >8 像素 %.1f%%" % (n.mean(), 100*(n>8).mean()))
# 只看静态地面：底部中央的大片绿坡（无草叶卡片、无 UI）
box=(560,640,940,800)
def reg(a,tag):
    r=a[box[1]:box[3],box[0]:box[2]]
    print(f"  {tag:10s} 平坦地面 L {r.mean():6.1f}")
    return r.mean()
base=reg(off,"off")
reg(off2,"off2")
reg(on,"dens0.05")
reg(th,"dens0.15")
print()
# 距离分带：越低(越远)的草顶被雾吃掉的比例
for y0,y1 in [(300,340),(340,380),(380,420),(420,470),(470,520)]:
    a=off[y0:y1].mean(); b=on[y0:y1].mean(); c=th[y0:y1].mean()
    print(f"  y {y0}-{y1}: off {a:5.1f} | dens0.05 {b:5.1f} (+{b-a:4.1f}) | dens0.15 {c:5.1f} (+{c-a:5.1f})")
