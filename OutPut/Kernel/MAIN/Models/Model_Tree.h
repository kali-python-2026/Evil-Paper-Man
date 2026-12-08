#pragma once
// ============================================================================
// Model_Tree.h —— 树：三渲二口径下"零贴图"的程序化树（2026-12-07）
//
// 为什么树不挂 base color 贴图（这是本文件存在的全部理由）：
//   ① material 15 家族本来就把颜色压成 per-instance tint × 两级台阶乘子，
//      贴图的中低频信息会被 tint 覆盖、高频信息会被台阶硬切糊掉 —— 采样半天只剩带宽开销；
//   ② 台阶边界只有 1~2 像素过渡（smoothstep(lo, hi, N·L)），贴图噪声会在这条线上糊出脏边；
//      外扩壳墨线又贴着剪影走，叶缘一糊就和墨线打架；
//   ③ 树叶在材质号 > 2.5 时法线被强制拉平（vertex.hlsl 的 `if (cMaterial.x > 2.5f) Nx = N;`），
//      所以 normal map 在这个家族里从来就不生效 —— 立体感只能来自几何本身。
//   结论：树的"细节"和石头一样放在几何里（硬边 + 面法线），颜色交给 tint。
//
// 距离分档（本文件只做第 1 档，另外两档留给后面的活）：
//   近景 = 几何体（本文件：树干 + 6 团硬边叶团）  ← 现在这版
//   中景 = 2~3 层交叉卡片，只吃 alpha（RGB 不承载颜色，颜色全走 tint）
//   远景 = 烘焙 impostor，进雾就换
//
// 为什么树干和叶子拆成两套网格而不是一个网格：
//   ModelInstance 只有一个 tint —— 合成一套网格的话树干和叶子只能共用一个颜色，
//   要么树干发绿、要么叶子发褐。拆成两套网格 → 树干走 material 15 的 vr=1（木头，褐），
//   叶子走 vr=4（树叶，绿），各自一份 tint，绕开"单实例单色"的限制。
//   代价是每棵树两次 draw + 两层描边壳，对这个量级（视距内几十棵）可以忽略。
//
// 两套网格必须共用同一个归一化空间（树高 = height，脚底 y=0），
// 否则树干和叶团各缩各的，实例一放大就对不上 —— 所以 BuildTreeProcedural
// 每次都把整棵树（干 + 叶）算一遍再只输出请求的那一半，归一化常数天然一致。
// 形状只由 seed 决定（全整数哈希，不用 std::random），跨平台 / 跨 STL 版本一致，
// 所以树和石头一样不进存档：读档后按同一套规则原地长回来。
//
// 用法（Window.cpp 的 5a 建模段）：
//   EnGine::LoadOrBuildMeshBuffers(dev, EnGine::MeshPath("tree0_trunk").c_str(),
//       [](std::vector<Vertex>& v, std::vector<uint32_t>& i)
//       { EnGine::BuildTreeProcedural(0x7EE00011u, EnGine::TreePart_Trunk, v, i, 1.0f); },
//       geom[2].vbuf, geom[2].ibuf, geom[2].indexCount, &geomCenter[2]);
//   // 叶团同理，part 传 TreePart_Leaves，几何槽换成 4，缓存名 tree0_leaf
// ============================================================================

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace EnGine
{
    // 一棵树的两半：树干（含枝条）/ 叶团
    enum TreePart
    {
        TreePart_Trunk = 0,    // 树干（material 15，vr=1 木头）
        TreePart_Leaves = 1    // 6 团硬边叶团（material 15，vr=4 树叶）
    };

    // 生成树的一半。seed 相同 → 顶点逐个相同（跨平台一致，只用整数哈希）
    //   height : 整棵树的总高度（米）；实例的 scale 再叠在上面做大小变化
    //   part   : 要输出哪一半（两半共用同一套归一化，见文件头）
    inline bool BuildTreeProcedural(
        uint32_t seed,
        int part,
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float height = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        if (height <= 0.0f) height = 1.0f;

        struct P3 { float x, y, z; };
        struct Tri { int a, b, c; };

        std::vector<P3> trunkV, leafV;
        std::vector<Tri> trunkF, leafF;

        // 追加一个三角形：三个顶点各自独立（硬边口径，和 Model_Rock 一致）
        auto PushTri = [](std::vector<P3>& vs, std::vector<Tri>& fs,
                          const P3& a, const P3& b, const P3& c)
            {
                const int i0 = (int)vs.size();
                vs.push_back(a); vs.push_back(b); vs.push_back(c);
                fs.push_back({ i0, i0 + 1, i0 + 2 });
            };

        // 追加一个四边形（拆成两个三角形，按 a-b-c / a-c-d 的绕序，法线朝外）
        auto PushQuad = [&](std::vector<P3>& vs, std::vector<Tri>& fs,
                            const P3& a, const P3& b, const P3& c, const P3& d)
            {
                PushTri(vs, fs, a, b, c);
                PushTri(vs, fs, a, c, d);
            };

        // ------------------------------------------------------------------
        // 1) 树干：六棱台，4 段 + 顶锥；每段带一点横向偏移做成微弯
        //    六边形足够"低模"，再多边数在赛璐璐台阶上根本看不出来（面法线只影响台阶分布）
        // ------------------------------------------------------------------
        const int kSides = 6;
        const int kSegs = 4;
        float ringY[kSegs + 1] = { 0.00f, 0.20f, 0.42f, 0.60f, 0.72f };
        float ringR[kSegs + 1] = { 0.078f, 0.058f, 0.042f, 0.030f, 0.019f };

        // 每环的横向偏移：两个不同频率的正弦叠起来，像自然生长的弯曲
        float ringBX[kSegs + 1], ringBZ[kSegs + 1];
        for (int k = 0; k <= kSegs; ++k)
        {
            const float ph = RockRand01(k, 1, 7, seed) * 6.2831853f;
            ringBX[k] = 0.022f * std::sin(k * 0.85f + ph) + 0.008f * (RockRand01(k, 1, 9, seed) - 0.5f);
            ringBZ[k] = 0.022f * std::cos(k * 0.72f + ph * 1.7f) + 0.008f * (RockRand01(k, 1, 11, seed) - 0.5f);
        }

        // 每环的 6 个角点（角度整体带一点相位抖动，六棱不会六条棱完全等宽）
        auto RingPoint = [&](int k, int s) -> P3
            {
                const float ang = (6.2831853f / (float)kSides) * (float)s
                    + 0.10f * (RockRand01(k, s, 3, seed) - 0.5f);
                return { ringBX[k] + std::cos(ang) * ringR[k],
                         ringY[k],
                         ringBZ[k] + std::sin(ang) * ringR[k] };
            };

        for (int k = 0; k < kSegs; ++k)
        {
            for (int s = 0; s < kSides; ++s)
            {
                const int s2 = (s + 1) % kSides;
                PushQuad(trunkV, trunkF,
                         RingPoint(k, s), RingPoint(k, s2),
                         RingPoint(k + 1, s2), RingPoint(k + 1, s));
            }
        }

        // 顶锥：从最后一环收到一个尖（树干要插进叶团里，尖看不见，但闭合网格描边才干净）
        {
            const P3 apex = { ringBX[kSegs] + 0.010f, ringY[kSegs] + 0.075f, ringBZ[kSegs] - 0.008f };
            for (int s = 0; s < kSides; ++s)
                PushTri(trunkV, trunkF, RingPoint(kSegs, s), RingPoint(kSegs, (s + 1) % kSides), apex);
        }

        // 底面封口：脚底不能是开口的（否则贴地看进去是空的，外扩壳也会漏）
        for (int s = 0; s < kSides; ++s)
            PushTri(trunkV, trunkF, RingPoint(0, (s + 1) % kSides), RingPoint(0, s),
                    { ringBX[0], ringY[0], ringBZ[0] });

        // ------------------------------------------------------------------
        // 2) 叶团：6 团"被噪声推挤过的正二十面体"，每团细分 1 次 = 80 面
        //    为什么不细分 2 次：叶团在画面上只有几十像素，80 面已经能撑出一圈棱，
        //    多一级就是 4 倍顶点换一点点更圆的轮廓 —— 三渲二里轮廓圆不圆并不重要，
        //    重要的是每团叶子的剪影有起伏、面法线能把 N·L 切成几块。
        // ------------------------------------------------------------------
        auto AddLeafBlob = [&](float cx, float cy, float cz,
                               float rx, float ry, float rz, uint32_t blobSeed)
            {
                const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
                std::vector<P3> vs = {
                    { -1.0f,  t, 0.0f }, {  1.0f,  t, 0.0f },
                    { -1.0f, -t, 0.0f }, {  1.0f, -t, 0.0f },
                    {  0.0f, -1.0f,  t }, {  0.0f, 1.0f,  t },
                    {  0.0f, -1.0f, -t }, {  0.0f, 1.0f, -t },
                    {  t, 0.0f, -1.0f }, {  t, 0.0f,  1.0f },
                    { -t, 0.0f, -1.0f }, { -t, 0.0f,  1.0f }
                };
                std::vector<Tri> fs = {
                    { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
                    { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                    { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
                    { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 }
                };

                auto Norm = [](P3& p)
                    {
                        const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
                        if (l > 1e-9f) { p.x /= l; p.y /= l; p.z /= l; }
                    };
                for (P3& p : vs) Norm(p);

                // 细分 1 次：每条边的中点归一化后共用（用 key 去重，不然相邻面会裂开）
                // 一个叶团只有 30 条边，所以去重直接用一张局部 vector 线性找，不必开 map
                std::vector<Tri> sub;
                {
                    std::vector<std::pair<uint64_t, int>> mids;
                    for (const Tri& f : fs)
                    {
                        int m[3];
                        const int e[3][2] = { { f.a, f.b }, { f.b, f.c }, { f.c, f.a } };
                        for (int k = 0; k < 3; ++k)
                        {
                            const int i0 = std::min(e[k][0], e[k][1]);
                            const int i1 = std::max(e[k][0], e[k][1]);
                            const uint64_t key = (uint64_t)i0 * 100000u + (uint64_t)i1;
                            int idx = -1;
                            for (const auto& pr : mids)
                                if (pr.first == key) { idx = pr.second; break; }
                            if (idx < 0)
                            {
                                P3 p{ (vs[i0].x + vs[i1].x) * 0.5f,
                                      (vs[i0].y + vs[i1].y) * 0.5f,
                                      (vs[i0].z + vs[i1].z) * 0.5f };
                                Norm(p);
                                idx = (int)vs.size();
                                vs.push_back(p);
                                mids.push_back({ key, idx });
                            }
                            m[k] = idx;
                        }
                        sub.push_back({ f.a, m[0], m[2] });
                        sub.push_back({ f.b, m[1], m[0] });
                        sub.push_back({ f.c, m[2], m[1] });
                        sub.push_back({ m[0], m[1], m[2] });
                    }
                }

                // 推挤 + 各向异性缩放 + 平移到叶团中心（这一步之后才是最终位置）
                const int base = (int)leafV.size();
                for (P3 p : vs)
                {
                    const float d1 = RockNoise3(p.x * 2.30f, p.y * 2.30f, p.z * 2.30f, blobSeed);
                    const float d2 = RockNoise3(p.x * 4.90f, p.y * 4.90f, p.z * 4.90f, blobSeed + 61u);
                    const float k = 1.0f + 0.30f * d1 + 0.12f * d2;
                    p.x = cx + p.x * k * rx;
                    p.y = cy + p.y * k * ry;
                    p.z = cz + p.z * k * rz;
                    leafV.push_back(p);
                }
                for (const Tri& f : sub)
                    leafF.push_back({ base + f.a, base + f.b, base + f.c });
            };

        // 树冠布局（单位：树高 = 1 的比例）：
        //   1 团顶 + 4 团环绕 + 1 团低位副冠 —— 三渲二下"叶团数量"比"叶团精度"更影响辨识度。
        // 最低那团压在 0.66：再低就会和 1.7~2.2 米的高草丛穿插，草叶会直接捅进树冠里。
        // 环绕那 4 团要**压进顶团里面**（rad 0.12 而不是 0.19）：
        // 叶团之间只要有深缝，外扩壳就会把缝填成黑线（8 个方向的壳在凹缝里互相覆盖），
        // 压紧之后缝变浅，树冠读起来是一整块，而不是一串葡萄。
        AddLeafBlob(0.020f, 0.945f, -0.010f, 0.175f, 0.145f, 0.175f, seed + 0x1001u);
        for (int k = 0; k < 4; ++k)
        {
            const float ang = 1.5707963f * (float)k + (RockRand01(k, 7, 1, seed) - 0.5f) * 0.55f;
            const float rad = 0.120f + 0.035f * RockRand01(k, 7, 2, seed);
            AddLeafBlob(std::cos(ang) * rad,
                        0.770f + 0.040f * (RockRand01(k, 7, 3, seed) - 0.5f),
                        std::sin(ang) * rad,
                        0.155f, 0.125f, 0.155f,
                        seed + 0x2000u + (uint32_t)k * 97u);
        }
        AddLeafBlob(-0.035f, 0.665f, 0.025f, 0.130f, 0.105f, 0.130f, seed + 0x3001u);

        // ------------------------------------------------------------------
        // 3) 归一化：整棵树（干 + 叶一起算）→ 脚底 y=0、水平居中于树干底、总高 = height
        //    两半必须用同一套常数，所以这里始终对"全部顶点"求包围盒，再只输出请求的那半
        // ------------------------------------------------------------------
        if (trunkV.empty() || leafV.empty()) return false;

        float minY = trunkV[0].y, maxY = trunkV[0].y;
        for (const P3& p : trunkV) { minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }
        for (const P3& p : leafV) { minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }

        // 水平居中基准取树干底环的重心（叶团不必对称，树的"根"必须在实例原点上，
        // 否则实例带 yaw 旋转时整棵树会绕着叶团中心甩出去）
        float bx = 0.0f, bz = 0.0f;
        for (int s = 0; s < kSides; ++s)
        {
            const P3 p = RingPoint(0, s);
            bx += p.x; bz += p.z;
        }
        bx /= (float)kSides; bz /= (float)kSides;

        const float srcH = maxY - minY;
        const float kScale = (srcH > 1e-5f) ? (height / srcH) : 1.0f;

        auto Normalize = [&](P3& p)
            {
                p.x = (p.x - bx) * kScale;
                p.y = (p.y - minY) * kScale;
                p.z = (p.z - bz) * kScale;
            };

        const std::vector<P3>& srcV = (part == TreePart_Leaves) ? leafV : trunkV;
        const std::vector<Tri>& srcF = (part == TreePart_Leaves) ? leafF : trunkF;
        std::vector<P3> nv = srcV;
        for (P3& p : nv) Normalize(p);

        // ------------------------------------------------------------------
        // 4) 逐三角形拆 3 个独立顶点 + 面法线（和 BuildRockProcedural 同一口径）
        //    uv 固定 0：这个家族不吃贴图，uv 只用来让 TBN 构造不退化
        // ------------------------------------------------------------------
        outVertices.reserve(srcF.size() * 3);
        outIndices.reserve(srcF.size() * 3);

        for (const Tri& f : srcF)
        {
            const P3& a = nv[f.a];
            const P3& b = nv[f.b];
            const P3& c = nv[f.c];

            const float e1[3] = { b.x - a.x, b.y - a.y, b.z - a.z };
            const float e2[3] = { c.x - a.x, c.y - a.y, c.z - a.z };
            float n[3] = {
                e1[1] * e2[2] - e1[2] * e2[1],
                e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0]
            };
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (len < 1e-8f) continue;      // 退化三角形直接丢（顶锥收尖时可能出现）
            n[0] /= len; n[1] /= len; n[2] /= len;

            const P3* tri[3] = { &a, &b, &c };
            for (int k = 0; k < 3; ++k)
            {
                Vertex v{};
                v.pos[0] = tri[k]->x; v.pos[1] = tri[k]->y; v.pos[2] = tri[k]->z;
                v.normal[0] = n[0]; v.normal[1] = n[1]; v.normal[2] = n[2];
                v.uv[0] = 0.0f; v.uv[1] = 0.0f;

                // 切线：世界 X 轴投影到切平面（与石头那条路径同一算法，TBN 不退化）
                float t3[3] = { 1.0f, 0.0f, 0.0f };
                const float dp = t3[0] * n[0] + t3[1] * n[1] + t3[2] * n[2];
                t3[0] -= n[0] * dp; t3[1] -= n[1] * dp; t3[2] -= n[2] * dp;
                float tl = std::sqrt(t3[0] * t3[0] + t3[1] * t3[1] + t3[2] * t3[2]);
                if (tl < 1e-5f) { t3[0] = 0.0f; t3[1] = 1.0f; t3[2] = 0.0f; tl = 1.0f; }
                v.tangent[0] = t3[0] / tl;
                v.tangent[1] = t3[1] / tl;
                v.tangent[2] = t3[2] / tl;

                outIndices.push_back((uint32_t)outVertices.size());
                outVertices.push_back(v);
            }
        }

        return !outVertices.empty();
    }
}
