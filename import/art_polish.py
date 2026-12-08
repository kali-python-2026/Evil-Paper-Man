P = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'
s = open(P, 'r', encoding='utf-8', newline='').read()

pairs = []

# ---- 1. 调色板：提饱和度、压亮部，避免"一片白" ----
pairs.append(('        const float3 C_SKIN  = float3(0.99f, 0.81f, 0.72f);',
              '        const float3 C_SKIN  = float3(0.97f, 0.77f, 0.68f);'))
pairs.append(('        const float3 C_HAIR  = float3(0.90f, 0.57f, 0.72f);',
              '        const float3 C_HAIR  = float3(0.93f, 0.55f, 0.70f);'))
pairs.append(('        const float3 C_HAIR2 = float3(0.59f, 0.30f, 0.45f);   // 后发 / 内层',
              '        const float3 C_HAIR2 = float3(0.52f, 0.24f, 0.39f);   // 后发 / 内层'))
pairs.append(('        const float3 C_CLOTH = float3(0.93f, 0.94f, 0.99f);',
              '        const float3 C_CLOTH = float3(0.90f, 0.92f, 0.99f);'))
pairs.append(('        const float3 C_LINE  = float3(0.10f, 0.08f, 0.13f);',
              '        const float3 C_LINE  = float3(0.07f, 0.05f, 0.10f);'))

# ---- 2. 正面：裙摆加宽 + 第二层下摆 + 短袖/袖口 ----
pairs.append(('            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.350f), float2(0.126f, 0.060f)));\n            dTrim  = min(sdP_Box(p, float2(0.0f, 0.628f), float2(0.066f, 0.012f), 0.005f),\n                         sdP_Box(p, float2(0.0f, 0.408f), float2(0.090f, 0.009f), 0.005f));',
              '            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.352f), float2(0.134f, 0.058f)));\n'
              '            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.318f), float2(0.144f, 0.042f)));   // 下摆再外扩一圈\n'
              '            dTrim  = min(sdP_Box(p, float2(0.0f, 0.628f), float2(0.066f, 0.012f), 0.005f),\n'
              '                         sdP_Box(p, float2(0.0f, 0.408f), float2(0.092f, 0.009f), 0.005f));\n'
              '            // 短灯笼袖（布）+ 袖口（配色条）：手臂才不会像两根光杆\n'
              '            dCloth = min(dCloth, sdP_Capsule(p, float2(-0.082f, 0.596f), float2(-0.112f, 0.520f), 0.037f));\n'
              '            dCloth = min(dCloth, sdP_Capsule(p, float2( 0.082f, 0.596f), float2( 0.112f, 0.520f), 0.037f));\n'
              '            dTrim  = min(dTrim, sdP_Capsule(p, float2(-0.110f, 0.508f), float2(-0.118f, 0.492f), 0.028f));\n'
              '            dTrim  = min(dTrim, sdP_Capsule(p, float2( 0.110f, 0.508f), float2( 0.118f, 0.492f), 0.028f));'))

# ---- 3. 正面眼睛放大、高光点放大 ----
pairs.append(('            dEye   = min(sdP_Ellipse(p, float2(-0.050f, 0.772f), float2(0.022f, 0.030f)),\n                         sdP_Ellipse(p, float2( 0.050f, 0.772f), float2(0.022f, 0.030f)));\n            dHi    = min(sdP_Ellipse(p, float2(-0.057f, 0.783f), float2(0.008f, 0.010f)),\n                         sdP_Ellipse(p, float2( 0.043f, 0.783f), float2(0.008f, 0.010f)));',
              '            dEye   = min(sdP_Ellipse(p, float2(-0.050f, 0.772f), float2(0.026f, 0.034f)),\n'
              '                         sdP_Ellipse(p, float2( 0.050f, 0.772f), float2(0.026f, 0.034f)));\n'
              '            dHi    = min(sdP_Ellipse(p, float2(-0.058f, 0.784f), float2(0.010f, 0.012f)),\n'
              '                         sdP_Ellipse(p, float2( 0.042f, 0.784f), float2(0.010f, 0.012f)));'))

# ---- 4. 侧面：也加短袖 + 袖口 ----
pairs.append(('            dTrim  = min(sdP_Box(p, float2(0.006f, 0.628f), float2(0.040f, 0.012f), 0.004f),\n                         sdP_Box(p, float2(0.004f, 0.408f), float2(0.052f, 0.009f), 0.004f));',
              '            dTrim  = min(sdP_Box(p, float2(0.006f, 0.628f), float2(0.040f, 0.012f), 0.004f),\n'
              '                         sdP_Box(p, float2(0.004f, 0.408f), float2(0.054f, 0.009f), 0.004f));\n'
              '            dCloth = min(dCloth, sdP_Capsule(p, float2(0.014f, 0.596f), float2(0.030f, 0.524f), 0.034f));   // 短袖\n'
              '            dTrim  = min(dTrim, sdP_Capsule(p, float2(0.030f, 0.514f), float2(0.034f, 0.500f), 0.026f));   // 袖口'))
pairs.append(('            dEye   = sdP_Ellipse(p, float2(0.060f, 0.776f), float2(0.019f, 0.028f));\n            dHi    = sdP_Ellipse(p, float2(0.066f, 0.786f), float2(0.007f, 0.009f));',
              '            dEye   = sdP_Ellipse(p, float2(0.060f, 0.776f), float2(0.022f, 0.032f));\n'
              '            dHi    = sdP_Ellipse(p, float2(0.067f, 0.788f), float2(0.009f, 0.011f));'))

# ---- 5. 侧面裙摆也外扩一下 ----
pairs.append(('            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.350f), float2(0.078f, 0.058f)));',
              '            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.352f), float2(0.084f, 0.056f)));\n'
              '            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.318f), float2(0.092f, 0.040f)));'))

# ---- 6. 轮廓光收一档、墨线稍细，别把边糊成灰 ----
pairs.append(('        float rimP = saturate(-dAll / 0.022f);\n        col += float3(0.46f, 0.64f, 1.00f) * smoothstep(0.92f, 0.99f, rimP) * 0.16f;',
              '        float rimP = saturate(-dAll / 0.020f);\n        col += float3(0.46f, 0.64f, 1.00f) * smoothstep(0.955f, 1.0f, rimP) * 0.10f;'))
pairs.append(('        col = lerp(col, C_LINE, smoothstep(-0.012f, -0.005f, dAll));',
              '        col = lerp(col, C_LINE, smoothstep(-0.009f, -0.004f, dAll));'))

for old, new in pairs:
    if old not in s:
        raise SystemExit('MISS: ' + old.split('\n')[0][:70])
    s = s.replace(old, new, 1)

open(P, 'w', encoding='utf-8', newline='').write(s)
print('polish OK, %d edits' % len(pairs))
