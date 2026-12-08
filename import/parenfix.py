P = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'
s = open(P, 'r', encoding='utf-8', newline='').read()
a = s.index('        float dAll = min(min(dHairB')
b = s.index('\n', s.index('min(dBow, dBowK)', a))
new = '''        float dAll = min(min(dHairB, dHairF), min(dCloth, min(dTrim, min(dSkin, dFace))));
        dAll = min(dAll, min(dShoe, dSkinF));
        dAll = min(dAll, min(dShoeF, min(dNose, min(dBow, dBowK))));'''
s = s[:a] + new + s[b:]
open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
