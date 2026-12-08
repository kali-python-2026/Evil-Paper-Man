P = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'
s = open(P, 'r', encoding='utf-8', newline='').read()
pairs = [
 ('        float3 col = C_HAIR2;                       // 剪影默认按内层发色',
  '        float3 col = (mode == 2) ? C_HAIR : C_HAIR2;   // 背面整片是外发色，正面两侧才露内层深色'),
 ('        if (dHairB < 0.0f) col = C_HAIR2;',
  '        if (dHairB < 0.0f) col = (mode == 2) ? C_HAIR : C_HAIR2;'),
]
for old, new in pairs:
    if old not in s:
        raise SystemExit('MISS: ' + old[:60])
    s = s.replace(old, new, 1)
open(P, 'w', encoding='utf-8', newline='').write(s)
print('OK')
