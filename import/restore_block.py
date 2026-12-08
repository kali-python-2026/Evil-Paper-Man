P = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h'
BK = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h.before_dirt_ground'
HD = r'D:\Evil Luce\import\restore_head.txt'

cur = open(P, 'r', encoding='utf-8', newline='').read()
bak = open(BK, 'r', encoding='utf-8', newline='').read()
head = open(HD, 'r', encoding='utf-8', newline='').read()

b_start = bak.index('    // ========== 顶点输入布局 ==========')
b_end = bak.index('        // target 用"位置 + 视线方向"表示')
tail_block = bak[b_start:b_end]

s = cur.index('    // ========== WASD 移动：驱动"模型"的世界位置与朝向 ==========')
e = cur.index('        // target 用"位置 + 视线方向"表示')
cur = cur[:s] + head + tail_block + cur[e:]

open(P, 'w', encoding='utf-8', newline='').write(cur)
print('spliced, lines:', cur.count('\n'))
