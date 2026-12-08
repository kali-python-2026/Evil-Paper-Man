P = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'
src = open(P, 'r', encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in src else '\n'
assert nl == '\n'

start_mark = '    // ===== 纸片人（material==10）：SDF 现画的三向纸片（正面 / 侧面 / 背面）====='
end_mark = '    // ===== 卡通材质（material==7）：赛璐璐着色 ====='
assert src.count(start_mark) == 1 and src.count(end_mark) == 1
s = src.index(start_mark)
e = src.index(end_mark)

block = '''    // ===== 纸片人（material==10）：SDF 现画的三向纸片（正面 / 侧面 / 背面）=====
    // 没有贴图、没有骨骼：剪影由几十个 2D 距离场现拼，墨线就是「距离场接近 0」的那一圈。
    // 方向扇区在 cPbr.z：0 正面 / 1 侧面 / 2 背面 / 3 侧面镜像（CPU 每帧按「角色朝向 vs 相机」算）。
    // 三套画法分开写：正面讲对称、侧面靠「鼻尖 + 后脑发团」偏一侧、背面整片直发 + 发带。
    if (cMaterial.x > 9.5f && cMaterial.x < 10.5f)
    {
        float2 p = float2((input.uv.x - 0.5f) * 0.5f, input.uv.y);   // 身高单位：y=0 脚底、y=1 头顶
        float  sec = cPbr.z;
        if (sec > 2.5f) p.x = -p.x;                        // 3 号扇区 = 1 号扇区的镜像，不另画一套
        const bool backV = (sec > 1.5f && sec < 2.5f);      // 2 = 背面
        const bool sideV = (sec > 0.5f && !backV);          // 1 / 3 = 侧面
        const int  mode  = backV ? 2 : (sideV ? 1 : 0);

        const float3 C_SKIN  = float3(0.99f, 0.81f, 0.72f);
        const float3 C_SKIN2 = float3(0.86f, 0.66f, 0.60f);   // 被挡住的另一条腿：压暗一档
        const float3 C_HAIR  = float3(0.90f, 0.57f, 0.72f);
        const float3 C_HAIR2 = float3(0.59f, 0.30f, 0.45f);   // 后发 / 内层
        const float3 C_CLOTH = float3(0.93f, 0.94f, 0.99f);
        const float3 C_TRIM  = float3(0.28f, 0.42f, 0.72f);
        const float3 C_SHOE  = float3(0.28f, 0.21f, 0.29f);
        const float3 C_SHOE2 = float3(0.17f, 0.13f, 0.19f);
        const float3 C_EYE   = float3(0.16f, 0.10f, 0.19f);
        const float3 C_SHINE = float3(0.98f, 0.98f, 1.00f);
        const float3 C_LINE  = float3(0.10f, 0.08f, 0.13f);

        float dHairB = 1e4f;   // 后发（深）
        float dHairF = 1e4f;   // 前发 / 刘海 / 鬓角（浅）
        float dCloth = 1e4f;
        float dTrim  = 1e4f;
        float dSkin  = 1e4f;
        float dSkinF = 1e4f;   // 侧身那条远腿
        float dShoe  = 1e4f;
        float dShoeF = 1e4f;
        float dFace  = 1e4f;
        float dNose  = 1e4f;
        float dEye   = 1e4f;
        float dMouth = 1e4f;
        float dBow   = 1e4f;
        float dBowK  = 1e4f;
        float dHi    = 1e4f;

        if (mode == 0)
        {
            // ---- 后发 + 双马尾（先铺底，身体再盖上去）----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(0.0f, 0.805f), float2(0.142f, 0.152f)));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.112f, 0.720f), float2(-0.150f, 0.470f), 0.050f));
            dHairB = min(dHairB, sdP_Capsule(p, float2( 0.112f, 0.720f), float2( 0.150f, 0.470f), 0.050f));

            // ---- 衣服：上身 + 束腰 + A 字裙 ----
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.540f), float2(0.079f, 0.098f), 0.038f));
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.418f), float2(0.086f, 0.030f), 0.012f));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.350f), float2(0.126f, 0.060f)));
            dTrim  = min(sdP_Box(p, float2(0.0f, 0.628f), float2(0.066f, 0.012f), 0.005f),
                         sdP_Box(p, float2(0.0f, 0.408f), float2(0.090f, 0.009f), 0.005f));

            // ---- 四肢与脖子 ----
            dSkin = min(dSkin, sdP_Capsule(p, float2(-0.098f, 0.588f), float2(-0.130f, 0.442f), 0.023f));
            dSkin = min(dSkin, sdP_Capsule(p, float2( 0.098f, 0.588f), float2( 0.130f, 0.442f), 0.023f));
            dSkin = min(dSkin, sdP_Capsule(p, float2(-0.046f, 0.300f), float2(-0.050f, 0.062f), 0.029f));
            dSkin = min(dSkin, sdP_Capsule(p, float2( 0.046f, 0.300f), float2( 0.050f, 0.062f), 0.029f));
            dSkin = min(dSkin, sdP_Capsule(p, float2(0.0f, 0.615f), float2(0.0f, 0.700f), 0.026f));
            dShoe = min(dShoe, sdP_Ellipse(p, float2(-0.050f, 0.038f), float2(0.044f, 0.031f)));
            dShoe = min(dShoe, sdP_Ellipse(p, float2( 0.050f, 0.038f), float2(0.044f, 0.031f)));

            // ---- 脸 + 前发（刘海压在脸上，只露下半张）----
            dFace  = sdP_Ellipse(p, float2(0.0f, 0.788f), float2(0.114f, 0.124f));
            dHairF = min(dHairF, sdP_Ellipse(p, float2(0.0f, 0.884f), float2(0.122f, 0.058f)));
            dHairF = min(dHairF, sdP_Capsule(p, float2(-0.096f, 0.856f), float2(-0.114f, 0.706f), 0.030f));
            dHairF = min(dHairF, sdP_Capsule(p, float2( 0.096f, 0.856f), float2( 0.114f, 0.706f), 0.030f));

            // ---- 五官 ----
            dEye   = min(sdP_Ellipse(p, float2(-0.050f, 0.772f), float2(0.022f, 0.030f)),
                         sdP_Ellipse(p, float2( 0.050f, 0.772f), float2(0.022f, 0.030f)));
            dHi    = min(sdP_Ellipse(p, float2(-0.057f, 0.783f), float2(0.008f, 0.010f)),
                         sdP_Ellipse(p, float2( 0.043f, 0.783f), float2(0.008f, 0.010f)));
            dMouth = sdP_Ellipse(p, float2(0.0f, 0.712f), float2(0.013f, 0.005f));
        }
        else if (mode == 1)
        {
            // ---- 后发：整团压向 -x（后脑），长发从肩后垂下去 ----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(-0.034f, 0.800f), float2(0.108f, 0.146f)));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.030f, 0.730f), float2(-0.086f, 0.430f), 0.052f));

            // ---- 衣服：侧身只有一条窄面 ----
            dCloth = min(dCloth, sdP_Box(p, float2(0.004f, 0.540f), float2(0.044f, 0.098f), 0.032f));
            dCloth = min(dCloth, sdP_Box(p, float2(0.004f, 0.418f), float2(0.048f, 0.030f), 0.010f));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.350f), float2(0.078f, 0.058f)));
            dTrim  = min(sdP_Box(p, float2(0.006f, 0.628f), float2(0.040f, 0.012f), 0.004f),
                         sdP_Box(p, float2(0.004f, 0.408f), float2(0.052f, 0.009f), 0.004f));

            // ---- 四肢：近腿亮、远腿压暗 ----
            dSkin  = min(dSkin,  sdP_Capsule(p, float2(0.022f, 0.588f), float2(0.036f, 0.442f), 0.022f));
            dSkin  = min(dSkin,  sdP_Capsule(p, float2(0.014f, 0.300f), float2(0.016f, 0.062f), 0.028f));
            dSkinF = sdP_Capsule(p, float2(-0.014f, 0.300f), float2(-0.016f, 0.062f), 0.027f);
            dSkin  = min(dSkin, sdP_Capsule(p, float2(0.008f, 0.640f), float2(0.014f, 0.700f), 0.024f));
            dShoe  = sdP_Ellipse(p, float2(0.022f, 0.038f), float2(0.048f, 0.029f));
            dShoeF = sdP_Ellipse(p, float2(-0.016f, 0.040f), float2(0.038f, 0.026f));

            // ---- 脸：鼻梁凸出来一点，侧影才认得出朝向 ----
            dFace  = sdP_Ellipse(p, float2(0.030f, 0.788f), float2(0.080f, 0.122f));
            dNose  = sdP_Capsule(p, float2(0.094f, 0.772f), float2(0.110f, 0.764f), 0.015f);
            dHairF = min(dHairF, sdP_Ellipse(p, float2(0.018f, 0.878f), float2(0.086f, 0.052f)));
            dHairF = min(dHairF, sdP_Capsule(p, float2(0.052f, 0.856f), float2(0.066f, 0.716f), 0.026f));

            dEye   = sdP_Ellipse(p, float2(0.060f, 0.776f), float2(0.019f, 0.028f));
            dHi    = sdP_Ellipse(p, float2(0.066f, 0.786f), float2(0.007f, 0.009f));
            dMouth = sdP_Ellipse(p, float2(0.084f, 0.722f), float2(0.010f, 0.005f));
        }
        else
        {
            // ---- 后发：整片直发从头顶铺到腰 ----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(0.0f, 0.800f), float2(0.146f, 0.156f)));
            dHairB = min(dHairB, sdP_Box(p, float2(0.0f, 0.610f), float2(0.132f, 0.130f), 0.030f));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.126f, 0.700f), float2(-0.140f, 0.420f), 0.046f));
            dHairB = min(dHairB, sdP_Capsule(p, float2( 0.126f, 0.700f), float2( 0.140f, 0.420f), 0.046f));

            // ---- 头发只盖到腰，裙摆与腿要露出来 ----
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.350f), float2(0.112f, 0.056f)));
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.414f), float2(0.070f, 0.020f), 0.008f));
            dSkin  = min(dSkin, sdP_Capsule(p, float2(-0.044f, 0.300f), float2(-0.048f, 0.062f), 0.028f));
            dSkin  = min(dSkin, sdP_Capsule(p, float2( 0.044f, 0.300f), float2( 0.048f, 0.062f), 0.028f));
            dShoe  = min(dShoe, sdP_Ellipse(p, float2(-0.048f, 0.038f), float2(0.042f, 0.030f)));
            dShoe  = min(dShoe, sdP_Ellipse(p, float2( 0.048f, 0.038f), float2(0.042f, 0.030f)));

            // ---- 后发上的发带：两片结耳 + 结芯，给背面一点信息 ----
            dBow   = min(sdP_Ellipse(p, float2(-0.054f, 0.700f), float2(0.040f, 0.024f)),
                         sdP_Ellipse(p, float2( 0.054f, 0.700f), float2(0.040f, 0.024f)));
            dBowK  = sdP_Box(p, float2(0.0f, 0.700f), float2(0.014f, 0.016f), 0.005f);
        }

        float dAll = min(min(dHairB, dHairF), min(min(dCloth, dTrim), min(dSkin, dFace)));
        dAll = min(dAll, min(min(dShoe, dSkinF), min(min(dShoeF, dNose), min(dBow, dBowK)));

        // ---- 上色：从底层往上盖 ----
        float3 col = C_HAIR2;                       // 剪影默认按内层发色
        if (dHairB < 0.0f) col = C_HAIR2;
        if (dHairF < 0.0f) col = C_HAIR;
        if (dCloth < 0.0f) col = C_CLOTH;
        if (dSkinF < 0.0f) col = C_SKIN2;
        if (dShoeF < 0.0f) col = C_SHOE2;
        if (dSkin  < 0.0f) col = C_SKIN;
        if (dShoe  < 0.0f) col = C_SHOE;
        if (dFace  < 0.0f) col = C_SKIN;
        if (dNose  < 0.0f) col = C_SKIN;
        if (dTrim  < 0.0f) col = C_TRIM;
        if (dHairF < 0.0f) col = C_HAIR;
        if (dBow   < 0.0f) col = C_TRIM;
        if (dBowK  < 0.0f) col = C_TRIM;
        if (dEye   < 0.0f) col = C_EYE;
        if (dHi    < 0.0f) col = C_SHINE;
        if (dMouth < 0.0f) col = float3(0.70f, 0.36f, 0.40f);

        // ---- 明暗：自上而下压一档（脚边最暗），边缘给一点冷色轮廓光 ----
        col *= saturate(1.02f - 0.14f * saturate(input.uv.y * 1.15f - 0.18f));
        float rimP = saturate(-dAll / 0.022f);
        col += float3(0.46f, 0.64f, 1.00f) * smoothstep(0.92f, 0.99f, rimP) * 0.16f;

        // ---- 墨线：dAll 落在 -0.012..-0.005 这一圈就是轮廓线 ----
        col = lerp(col, C_LINE, smoothstep(-0.012f, -0.005f, dAll));

        if (dAll > 0.0f) discard;                  // 剪影之外直接丢掉
        float a = saturate(-dAll / 0.0025f);       // 边缘 1~2 像素软过渡当抗锯齿

        col = LinearToSRGB(saturate(col));
        float dCamP = length(cEyePos.xyz - input.wPos);
        float fogP  = saturate((dCamP - FOG_START) / (FOG_END - FOG_START));
        col = lerp(col, LinearToSRGB(SKY_HORIZON), fogP);
        return float4(col, a);
    }

'''
block = block.replace('\n', '\n')
src = src[:s] + block + src[e:]
open(P, 'w', encoding='utf-8', newline='').write(src)
print('art OK, lines:', src.count('\n'))
