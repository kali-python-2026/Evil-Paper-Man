import re
P = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h'
lines = open(P, 'r', encoding='utf-8', newline='').read().split('\n')

def strip_code(l):
    # 粗略去掉字符串和 // 注释
    out = []
    i = 0
    instr = None
    while i < len(l):
        c = l[i]
        if instr:
            if c == '\\':
                i += 2; continue
            if c == instr:
                instr = None
            i += 1; continue
        if c in '"\'':
            instr = c; i += 1; continue
        if c == '/' and i + 1 < len(l) and l[i+1] == '/':
            break
        out.append(c); i += 1
    return ''.join(out)

depth = 0
for n, l in enumerate(lines, 1):
    code = strip_code(l)
    for c in code:
        if c == '{': depth += 1
        elif c == '}': depth -= 1
    if n in (200, 239, 340, 345, 346, 386, 440, 500, 600, 700):
        print(n, 'depth', depth)
print('final depth', depth)
