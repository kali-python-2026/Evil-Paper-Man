# -*- coding: utf-8 -*-
"""纸片人（material 10）落地补丁：geometry 头 + HLSL + Common.h + Luce.cpp 一次性改完。"""
import io, sys

H = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h'
C = r'D:\Evil Luce\Luce\Luce.cpp'
S = r'D:\Evil Luce\OutPut\Kernel\HLSL File\vertex.hlsl'

def read(p):
    with io.open(p, 'r', encoding='utf-8') as f:
        return f.read().replace('\r\n', '\n')

def write(p, s):
    with io.open(p, 'w', encoding='utf-8', newline='') as f:
        f.write(s)

def lines_of(p):
    return read(p).split('\n')

def dump(p, ls):
    write(p, '\n'.join(ls))

def must(cond, msg):
    if not cond:
        raise SystemExit('ANCHOR MISS: ' + msg)

# =====================================================================
# 1. vertex.hlsl：SDF 工具 + 公告板顶点分支 + material==10 片元分支
# =====================================================================
t = read(S)

helpers = """static const float  FOG_END   = 90.0f;

// ========== 纸片人（material==10）的 2D 距离场工具 ==========
// 全部在「身高单位」里算：p.y = 0 脚底、p.y = 1 头顶，p.x 横向（方片宽高比 0.5 → ±0.25）。
float sdP_Seg(float2 p, float2 a, float2 b)
{
    float2 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-6f));
    return length(pa - ba * h);
}
float sdP_Capsule(float2 p, float2 a, float2 b, float r) { return sdP_Seg(p, a, b) - r; }
float sdP_Box(float2 p, float2 c, float2 h, float r)
{
    float2 d = abs(p - c) - h + r;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - r;
}
float sdP_Ellipse(float2 p, float2 c, float2 r)
{
    float2 d = (p - c) / r;
    return (length(d) - 1.0f) * min(r.x, r.y);
}
"""
a1 = "static const float  FOG_END   = 90.0f;\n"
must(a1 in t, 'FOG_END')
t = t.replace(a1, helpers, 1)

bill = """    float4 localPos = float4(input.pos, 1.0f);
    float4 worldPos = mul(localPos, model);

    // ===== 纸片人（material==10）：把方片转成「永远正对相机」的公告板 =====
    // xExtra.w = 1 是 CPU 给纸片实例打的标记（描边 pass 只用 x/y/z，w 一直空着，不会串参）。
    // view 矩阵的行就是相机基：第 0 行 = 右轴、第 1 行 = 上轴（世界空间，已正交化）。
    // 于是「方片中心 + 右轴*局部x*缩放 + 上轴*局部y*缩放」就得到一张永远贴着屏幕的竖片；
    // 正面 / 侧面 / 背面不需要另做几何 —— 换的是片元里那张画（见 ps_main 的 material==10 分支）。
    if (xExtra.w > 0.5f)
    {
        float3 camRight = normalize(float3(view[0][0], view[0][1], view[0][2]));
        float3 camUp    = normalize(float3(view[1][0], view[1][1], view[1][2]));
        float3 center   = mul(float4(0.0f, 0.0f, 0.0f, 1.0f), model).xyz;
        float  sx = length(mul(float4(1.0f, 0.0f, 0.0f, 0.0f), model).xyz);
        float  sy = length(mul(float4(0.0f, 1.0f, 0.0f, 0.0f), model).xyz);
        worldPos.xyz = center + camRight * (input.pos.x * sx) + camUp * (input.pos.y * sy);
    }
"""
a2 = """    float4 localPos = float4(input.pos, 1.0f);
    float4 worldPos = mul(localPos, model);
"""
must(a2 in t, 'vs_main worldPos')
t = t.replace(a2, bill, 1)

paper = """    // ===== 纸片人（material==10）：SDF 现画的三向纸片（正面 / 侧面 / 背面）=====
    // 没有贴图、没有骨骼：剪影由几十个 2D 距离场现拼，墨线就是「距离场接近 0」的那一圈。
    // 方向扇区在 cPbr.z：0 正面 / 1 侧面 / 2 背面 / 3 侧面镜像（CPU 每帧按「角色朝向 vs 相机」算）。
    if (cMaterial.x > 9.5f && cMaterial.x < 10.5f)
    {
        float2 p = float2((input.uv.x - 0.5f) * 0.5f, input.uv.y);   // 身高单位：y=0 脚底、y=1 头顶
        float  sec   = cPbr.z;
        bool   sideV = (sec > 0.5f);                  // 1 侧 / 2 背 / 3 侧镜像
        bool   backV = (sec > 1.5f && sec < 2.5f);
        if (sec > 2.5f) p.x = -p.x;                   // 3 号扇区只翻 x，不用再画一套侧面

        // 侧面看过去身体是窄的：横向压一下，正面 / 背面保持原宽
        float2 pb = sideV ? float2(p.x * (backV ? 1.12f : 1.45f), p.y) : p;

        const float3 C_SKIN  = float3(1.00f, 0.84f, 0.74f);
        const float3 C_HAIR  = float3(0.86f, 0.52f, 0.66f);
        const float3 C_HAIR2 = float3(0.66f, 0.33f, 0.50f);
        const float3 C_CLOTH = float3(0.93f, 0.94f, 0.99f);
        const float3 C_TRIM  = float3(0.34f, 0.50f, 0.86f);
        const float3 C_SHOE  = float3(0.26f, 0.20f, 0.28f);
        const float3 C_EYE   = float3(0.16f, 0.10f, 0.20f);
        const float3 C_LINE  = float3(0.10f, 0.08f, 0.13f);

        float dAll = 1e4f, dHair = 1e4f, dSkin = 1e4f, dCloth = 1e4f, dShoe = 1e4f;

        // ---- 后发 + 双马尾（最底层，先铺满，再让别的部件盖上去）----
        float2 headC = sideV ? float2(-0.01f, 0.79f) : float2(0.0f, 0.79f);
        dHair = min(dHair, sdP_Ellipse(pb, headC, float2(0.178f, 0.186f)));
        dHair = min(dHair, sdP_Capsule(pb, float2(-0.14f, 0.74f), float2(-0.185f, 0.42f), 0.052f));
        dHair = min(dHair, sdP_Capsule(pb, float2( 0.14f, 0.74f), float2( 0.185f, 0.42f), 0.052f));
        dAll  = min(dAll, dHair);

        // ---- 身体：上身 + A 字裙（两个图元拼出裙摆）----
        dCloth = min(dCloth, sdP_Box(pb, float2(0.0f, 0.545f), float2(0.075f, 0.105f), 0.038f));
        dCloth = min(dCloth, sdP_Capsule(pb, float2(-0.105f, 0.36f), float2(0.105f, 0.36f), 0.070f));
        dAll   = min(dAll, dCloth);
        // 领口 / 腰带：两条细长条，颜色最后单独盖
        float dTrim = min(sdP_Box(pb, float2(0.0f, 0.645f), float2(0.062f, 0.016f), 0.010f),
                          sdP_Box(pb, float2(0.0f, 0.452f), float2(0.088f, 0.012f), 0.008f));

        // ---- 四肢与脖子（皮肤）----
        dSkin = min(dSkin, sdP_Capsule(pb, float2(-0.112f, 0.60f), float2(-0.158f, 0.40f), 0.027f));
        dSkin = min(dSkin, sdP_Capsule(pb, float2( 0.112f, 0.60f), float2( 0.158f, 0.40f), 0.027f));
        dSkin = min(dSkin, sdP_Capsule(pb, float2(-0.056f, 0.36f), float2(-0.062f, 0.075f), 0.032f));
        dSkin = min(dSkin, sdP_Capsule(pb, float2( 0.056f, 0.36f), float2( 0.062f, 0.075f), 0.032f));
        dSkin = min(dSkin, sdP_Capsule(pb, float2(0.0f, 0.62f), float2(0.0f, 0.69f), 0.030f));   // 脖子
        if (!backV)   // 背面整颗头都被头发盖住，不画脸
        {
            float2 faceC = sideV ? float2(0.015f, 0.795f) : float2(0.0f, 0.795f);
            dSkin = min(dSkin, sdP_Ellipse(pb, faceC, float2(0.132f, 0.142f)));
        }
        dAll = min(dAll, dSkin);

        // ---- 鞋：脚底两块扁椭圆 ----
        dShoe = min(dShoe, sdP_Ellipse(pb, float2(-0.066f, 0.045f), float2(0.052f, 0.038f)));
        dShoe = min(dShoe, sdP_Ellipse(pb, float2( 0.066f, 0.045f), float2(0.052f, 0.038f)));
        dAll  = min(dAll, dShoe);

        // ---- 上色：从底层往上盖（发 → 裙 → 皮肤 → 领口）----
        float3 col = C_HAIR2;
        if (dHair  < 0.0f) col = C_HAIR;
        if (dCloth < 0.0f) col = C_CLOTH;
        if (dTrim  < 0.0f && dCloth < 0.0f) col = C_TRIM;
        if (dSkin  < 0.0f) col = C_SKIN;
        if (dShoe  < 0.0f) col = C_SHOE;

        // ---- 刘海：盖住额头上半截，脸只露下半部分（正面 / 侧面都要）----
        if (!backV)
        {
            float dFringe = sdP_Ellipse(pb, float2(0.0f, 0.884f), float2(0.140f, 0.062f));
            if (dFringe < 0.0f) col = C_HAIR;
        }

        // ---- 五官：只有正面和侧面画 ----
        if (!backV)
        {
            float dEyeL = sdP_Ellipse(pb, float2(-0.058f, 0.775f), float2(0.026f, 0.036f));
            float dEyeR = sdP_Ellipse(pb, float2( 0.058f, 0.775f), float2(0.026f, 0.036f));
            if (sideV)   // 侧面只看得见靠前那一只眼
                dEyeR = sdP_Ellipse(pb, float2(0.072f, 0.775f), float2(0.026f, 0.036f));
            if (dEyeL < 0.0f || dEyeR < 0.0f) col = C_EYE;
            // 高光小白点：二次元眼睛的那一点神
            float dHiL = sdP_Ellipse(pb, float2(-0.064f, 0.788f), float2(0.009f, 0.011f));
            float dHiR = sdP_Ellipse(pb, float2(sideV ? 0.066f : 0.052f, 0.788f), float2(0.009f, 0.011f));
            if (dEyeL < 0.0f && dHiL < 0.0f) col = float3(0.95f, 0.95f, 1.00f);
            if (dEyeR < 0.0f && dHiR < 0.0f) col = float3(0.95f, 0.95f, 1.00f);
            // 嘴：一丁点深色
            float dMouth = sdP_Ellipse(pb, float2(sideV ? 0.055f : 0.0f, 0.712f), float2(0.020f, 0.008f));
            if (dMouth < 0.0f) col = float3(0.66f, 0.30f, 0.34f);
            // 侧面的鼻尖：小小一颗凸起，侧影才看得出「脸朝这边」
            if (sideV)
            {
                float dNose = sdP_Capsule(pb, float2(0.105f, 0.780f), float2(0.132f, 0.772f), 0.020f);
                if (dNose < 0.0f) col = C_SKIN;
            }
        }
        else
        {
            // 背面：后发上点缀一个发带结，避免整块纯色
            float dBow = sdP_Box(pb, float2(0.0f, 0.640f), float2(0.030f, 0.014f), 0.008f);
            if (dBow < 0.0f) col = C_TRIM;
        }

        // ---- 明暗与墨线：自上而下压一档 + 内侧轮廓光 + 距离场描边 ----
        col *= saturate(0.94f - 0.10f * saturate(input.uv.y * 1.4f - 0.35f));
        float rimP = saturate(-dAll / 0.018f);
        col += float3(0.48f, 0.66f, 1.00f) * smoothstep(0.90f, 0.99f, rimP) * 0.28f;

        // 墨线：dAll 落在 -0.013..-0.006 这一圈就是轮廓线（比外扩壳更贴边、更细）
        col = lerp(col, C_LINE, smoothstep(-0.013f, -0.006f, dAll));

        if (dAll > 0.0f) discard;                      // 剪影之外直接丢掉，不参与混合

        float a = saturate(-dAll / 0.0035f);           // 边缘 1~2 像素的软过渡当抗锯齿
        col = LinearToSRGB(saturate(col));
        float dCamP = length(cEyePos.xyz - input.wPos);
        float fogP  = saturate((dCamP - FOG_START) / (FOG_END - FOG_START));
        col = lerp(col, LinearToSRGB(SKY_HORIZON), fogP);
        return float4(col, a);
    }

"""
a3 = "    // ===== 卡通材质（material==7）：赛璐璐着色 =====\n"
must(a3 in t, 'material 7 注释')
t = t.replace(a3, paper + a3, 1)
write(S, t)

# =====================================================================
# 2. Common.h
# =====================================================================
ls = lines_of(H)

# 2a. 末尾 include 纸片人几何（放在所有 Models 之后、World_Stream 之前）
idx = [i for i, l in enumerate(ls) if l.startswith('#include "Models/Model_TextQuad.h"')]
must(idx, 'Model_TextQuad include')
ls.insert(idx[0] + 1, '#include "Models/Model_PaperDoll.h" // 纸片人（单位方片，形状在片元里用 SDF 现画）')

# 2b. 全局扇区变量（跟风摆种子放一起）
idx = [i for i, l in enumerate(ls) if l.strip().startswith('inline float g_windSeed')]
must(idx, 'g_windSeed')
ls.insert(idx[0] + 1, '    inline float g_paperSector = 0.0f;               // 纸片人方向扇区：0 正 / 1 侧 / 2 背 / 3 侧镜像（每帧按实例算）')

# 2c. BuildFrameConstants 里给纸片实例打公告板标记
idx = [i for i, l in enumerate(ls) if 'cb.xExtra = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);' in l]
must(idx, 'cb.xExtra 初始化')
ls.insert(idx[0] + 1, '        // 纸片人：xExtra.w = 1 让 vs_main 把方片转成正对相机的公告板（w 其它 pass 不用）')
ls.insert(idx[0] + 2, '        if (inst.material == 10) cb.xExtra.w = 1.0f;')

# 2d. 片元常量里塞扇区
idx = [i for i, l in enumerate(ls) if 'psc.pbr = DirectX::XMFLOAT4(0.55f, 0.0f, 0.0f, 0.0f);' in l]
must(idx, 'psc.pbr')
ls[idx[0]] = '        // z = 纸片人方向扇区（0 正 / 1 侧 / 2 背 / 3 侧镜像），w = 是否纸片人；普通材质这两个分量没人读'
ls.insert(idx[0] + 1, '        psc.pbr = DirectX::XMFLOAT4(0.55f, 0.0f, g_paperSector, (inst.material == 10) ? 1.0f : 0.0f);')

# 2e. 阴影 pass 跳过纸片（薄片投影只会是一块矩形）
idx = [i for i, l in enumerate(ls) if 'if (inst.shape == 22) continue;' in l]
must(idx, 'shadow shape 22')
ls.insert(idx[0] + 1, '                if (inst.shape == 30) continue; // 纸片人是永远正对相机的薄方片，投影只会是一整块矩形')

# 2f. drawInstance 里按相机方位算扇区
idx = [i for i, l in enumerate(ls) if 'if (!g.vbuf || !g.ibuf || g.indexCount == 0) return;' in l]
must(idx, 'drawInstance 判空')
sec_code = """                // 纸片人方向扇区：角色朝向 vs 相机方位 → 0 正 / 1 侧 / 2 背 / 3 侧镜像。
                // 只换片元里那张画，不动几何（公告板永远正对相机，见 vs_main 的 xExtra.w 分支）。
                // 扇区必须在下发片元常量之前算好，PushFragmentConstants 会把它塞进 pbr.z。
                EnGine::g_paperSector = 0.0f;
                if (inst.material == 10)
                {
                    const float fx = -std::sin(inst.yaw), fz = -std::cos(inst.yaw);   // yaw = 0 时面朝 -Z
                    float vx = EnGine::g_camPos.x - inst.position.x;
                    float vz = EnGine::g_camPos.z - inst.position.z;
                    const float len = std::sqrt(vx * vx + vz * vz);
                    if (len > 1e-4f) { vx /= len; vz /= len; }
                    const float front = fx * vx + fz * vz;                           // 1 = 相机正对角色门面
                    const float sideD = fx * vz - fz * vx;                           // 叉积 y 分量：分左右
                    const float ang = std::atan2(sideD, front);
                    const int   q = (int)std::lround(ang / 1.5707963f);               // -2..2，每 90° 一档
                    int secP = 0;
                    if (q >= 2 || q <= -2) secP = 2;      // 背面
                    else if (q == 1)       secP = 1;      // 侧面
                    else if (q == -1)      secP = 3;      // 侧面镜像
                    EnGine::g_paperSector = (float)secP;
                }
"""
ls.insert(idx[0] + 1, sec_code.rstrip('\n'))
dump(H, ls)

# =====================================================================
# 3. Luce.cpp：shape 注释 + 几何构建 + 实例
# =====================================================================
lc = lines_of(C)

idx = [i for i, l in enumerate(lc) if l.strip().startswith('// 25 = 世界泥土顶面')]
must(idx, 'shape 注释放 25')
lc.insert(idx[0] + 1, '    // 30 = 纸片人（单位方片，公告板 + 片元里 SDF 现画的正面/侧面/背面三向纸片，material 10）')

idx = [i for i, l in enumerate(lc) if 'geom[21].vbuf, geom[21].ibuf, geom[21].indexCount);' in l]
must(idx, 'grass_tuft 构建')
doll = """
        // 纸片人：一块 4 顶点 / 6 索引的单位方片（宽 0.5、高 1，脚底在 y=0）。
        // 真正的形状在 ps_main 的 material==10 分支里用距离场现画，所以这里没有任何贴图或骨骼。
        EnGine::LoadOrBuildMeshBuffers(device, EnGine::MeshPath("paper_doll").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GeneratePaperDoll(v, i); },
            geom[30].vbuf, geom[30].ibuf, geom[30].indexCount);"""
lc.insert(idx[0] + 1, doll.rstrip('\n'))

idx = [i for i, l in enumerate(lc) if '// 41 八重神子（material 9' in l]
must(idx, '八重实例')
lc.insert(idx[0] + 1, "        { { -0.70f, -0.7f, 0.30f }, 0.0f, 0.0f, 1.70f, 30, 10 }, // 42 纸片人（material 10 = SDF 现画的三向纸片，鼠标绕行时切正/侧/背）")
dump(C, lc)

print('PATCH OK')
print('Common.h lines:', len(lines_of(H)))
print('Luce.cpp lines:', len(lines_of(C)))
print('hlsl sdP helpers:', read(S).count('sdP_Capsule'))
