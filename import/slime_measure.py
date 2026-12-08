"""量史莱姆的"顶边高度 / 面积"：按颜色贴近史莱姆本体色做掩膜，用逐行像素数过滤掉远景雾和石头

史莱姆本体色（青色 tint 叠在草地上）实测约 (109,158,165)；远景雾是偏白偏蓝的，石头是灰的，
都过不了 g > r+35 且 |b-g| < 25 这一关。

渲染：掩膜按行统计，只保留"够宽"的行（史莱姆身子宽，雾带细），得到顶边与底边。
缩放 ±4.5% 会让顶边上下摆十几像素，连拍就能看出呼吸节律。

用法：python slime_measure.py bf*.jpg
"""
import glob, sys
from PIL import Image

REF = (109, 158, 165)


def match(r, g, b):
    return (abs(r - REF[0]) < 16 and abs(g - REF[1]) < 16 and abs(b - REF[2]) < 16
            and g > r + 35 and abs(b - g) < 25)


def measure(path):
    im = Image.open(path).convert('RGB')
    px = im.load()
    w, h = im.size
    rows = {}
    n = 0
    for y in range(int(h * 0.30), int(h * 0.90), 2):
        c = 0
        xs = []
        for x in range(int(w * 0.35), w, 2):
            if match(*px[x, y]):
                c += 1
                xs.append(x)
        if c:
            rows[y] = (c, min(xs), max(xs))
            n += c
    if not rows:
        return None
    wide = [y for y, (c, _, _) in rows.items() if c >= 30]     # 只留"够宽"的行 = 史莱姆身子
    if not wide:
        wide = list(rows)
    top, bot = min(wide), max(wide)
    area = sum(c for y, (c, _, _) in rows.items() if y in wide) * 4
    xmin = min(rows[y][1] for y in wide if y in rows)
    xmax = max(rows[y][2] for y in wide if y in rows)
    return top, bot, bot - top, xmin, xmax, area


files = sys.argv[1:] or sorted(glob.glob('bf*.jpg'), key=lambda s: int(''.join(c for c in s if c.isdigit())))
res = []
for f in files:
    m = measure(f)
    if not m:
        print(f, '没量到')
        continue
    res.append(m)
    print(f'{f:>10}  顶边 y={m[0]:4d}  底边 y={m[1]:4d}  高={m[2]:4d}  宽={m[4]-m[3]:4d}  面积≈{m[5]:6d}')

if res:
    hs = [m[2] for m in res]
    ar = [m[5] for m in res]
    print(f'\n高度 {min(hs)}..{max(hs)} px（摆幅 {max(hs)-min(hs)} px / {max(hs)} = {100*(max(hs)-min(hs))/max(hs):.1f}%）')
    print(f'面积 {min(ar)}..{max(ar)}（摆幅 {100*(max(ar)-min(ar))/max(ar):.1f}%）')
    print(f'顶边 {min(m[0] for m in res)}..{max(m[0] for m in res)}')
