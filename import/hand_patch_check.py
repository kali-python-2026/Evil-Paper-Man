"""精确口径：用"未补版"里已经确认的洞，去检查"补画版"同一批像素现在是什么颜色。"""
import numpy as np
from PIL import Image

BOX = (690, 320, 890, 660)
x0, y0, x1, y1 = BOX


def load(pre):
    return np.asarray(Image.open(rf"D:\Evil Luce\import\{pre}_0_front.png").convert("RGB")).astype(np.int16)


b, a, d = load("LCB"), load("LCC"), load("LCD")


def grass(m):
    r, g, bl = m[..., 0], m[..., 1], m[..., 2]
    return (g - r > 25) & (g - bl > 35) & (g > 100)


def sky(m):
    r, g, bl = m[..., 0], m[..., 1], m[..., 2]
    return (bl - r > 35) & (bl > 170)


sb, sa, sd = b[y0:y1, x0:x1], a[y0:y1, x0:x1], d[y0:y1, x0:x1]
char = ~(grass(sb) | sky(sb))
hole = char & (grass(sa) | sky(sa))          # 未补版里露底的像素
print("确认的洞", int(hole.sum()), "px")

print("\n同一批像素现在长什么样：")
for name, m in [("未补版", sa), ("补画版", sd)]:
    c = m[hole]
    g = int((grass(m) | sky(m))[hole].sum())
    print(f"  {name}: 平均色 {c.mean(0).round(0)}  仍是草地/天空 {g} px ({100*g/hole.sum():.0f}%)")

# 补画区的颜色组成（这些是美术要照着填的目标）
print("\n补画区实际填了什么色（占比）：")
vals, cnt = np.unique(sd[hole], axis=0, return_counts=True)
for i in np.argsort(-cnt)[:6]:
    print(f"   {vals[i]}  {cnt[i]:4d} px  {100*cnt[i]/hole.sum():.0f}%")
