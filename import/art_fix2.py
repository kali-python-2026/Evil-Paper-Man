P = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'
s = open(P, 'r', encoding='utf-8', newline='').read()
pairs = []

# 1. 纸片人是"平面彩绘"，不要再走一次线性→sRGB 的提亮（会把深色眼珠提成灰、粉发提成白）
pairs.append(('        col = LinearToSRGB(saturate(col));\n        float dCamP = length(cEyePos.xyz - input.wPos);',
              '        col = saturate(col);   // 调色板本来就是按 sRGB 手调的，别再线性提亮一遍\n'
              '        float dCamP = length(cEyePos.xyz - input.wPos);'))

# 2. 背面长发：方盒的直边太硬，换成圆头胶囊；并补一道圆柱感明暗
pairs.append(('            dHairB = min(dHairB, sdP_Box(p, float2(0.0f, 0.610f), float2(0.132f, 0.130f), 0.030f));',
              '            dHairB = min(dHairB, sdP_Capsule(p, float2(0.0f, 0.700f), float2(0.0f, 0.520f), 0.126f));'))

# 3. 头发的圆柱感：靠近两侧压暗，中间留亮（三套画法共用，画在墨线之前）
pairs.append(('        // ---- 墨线：dAll 落在 -0.012..-0.005 这一圈就是轮廓线 ----',
              '        // ---- 头发补一道圆柱感明暗：越靠近两侧越暗，卡面才不像一块平贴纸 ----\n'
              '        if (dHairB < 0.0f || dHairF < 0.0f)\n'
              '        {\n'
              '            const float kx = saturate(abs(p.x) / 0.150f);\n'
              '            col *= (1.0f - 0.16f * kx * kx);\n'
              '        }\n'
              '\n'
              '        // ---- 墨线：dAll 落在 -0.012..-0.005 这一圈就是轮廓线 ----'))

for old, new in pairs:
    if old not in s:
        raise SystemExit('MISS: ' + old.split('\n')[0][:70])
    s = s.replace(old, new, 1)

open(P, 'w', encoding='utf-8', newline='').write(s)
print('OK %d' % len(pairs))
