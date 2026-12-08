"""静态位移结果的度量 + 拼图：base / 整臂平移 / 只移手。
"露底"= 原来有角色像素、现在变成草地或天空（即真的看见世界，不是被别的东西挡住）。
用法: python hand_report.py
"""
import numpy as np
from PIL import Image

BOX = (690, 320, 890, 660)      # 露切所在框（含一点边距）
FR = "0_front"


def load(pre):
    return np.asarray(Image.open(rf"D:\Evil Luce\import\{pre}_{FR}.png").convert("RGB")).astype(np.int16)


b, a1, a2 = load("LCB"), load("LCA"), load("LCC")
x0, y0, x1, y1 = BOX
sb, s1, s2 = b[y0:y1, x0:x1], a1[y0:y1, x0:x1], a2[y0:y1, x0:x1]


def L(a):
    return 0.2126 * a[..., 0] + 0.7152 * a[..., 1] + 0.0722 * a[..., 2]


def grass(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (g > r + 12) & (g > bl + 20) & (g > 90)


def sky(a):
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]
    return (bl > r + 8) & (bl > 150) & (g > 140)


# 角色掩码：以 base 为基准，取"非草地非天空"且亮度>某阈值（露切是纸片，周围全是草/天）
bg = grass(sb) | sky(sb)
char_b = ~bg
# 只要她的躯干那块：取框里 x<150 的部分（右半是草和八重的边）
print("=== 露切框内 ===")
for name, s in [("整臂 +14,-18", s1), ("只移手 +20,-26", s2)]:
    now_bg = grass(s) | sky(s)
    lost = char_b & now_bg                     # 原来是她，现在看见世界 → 破洞
    print(f"{name}: 露底 {lost.sum()} px  (占她可见面积 {100*lost.sum()/char_b.sum():.1f}%)")
    ys, xs = np.where(lost)
    if lost.sum():
        print(f"   破洞 bbox x[{xs.min()},{xs.max()}] y[{ys.min()},{ys.max()}]  (框内坐标)")
    # 遮罩色检查：消失的区域是不是"她原本遮挡的草地"，颜色该和周围草一致
    if lost.sum():
        c = s[lost]
        print(f"   露底像素平均色 {c.mean(0).round(0)}  周围草 {sb[grass(sb)].mean(0).round(0)}")

# 拼图：base | 整臂 | 只移手，4× 放大
cols = []
for s in (sb, s1, s2):
    im = Image.fromarray(np.clip(s, 0, 255).astype(np.uint8))
    cols.append(im.resize((im.width * 3, im.height * 3), Image.NEAREST))
w = sum(c.width for c in cols)
out = Image.new("RGB", (w, cols[0].height))
x = 0
for c in cols:
    out.paste(c, (x, 0)); x += c.width
out.save(r"D:\Evil Luce\import\LC_hand_tri.jpg", quality=94)
print("拼图 -> LC_hand_tri.jpg", out.size)
