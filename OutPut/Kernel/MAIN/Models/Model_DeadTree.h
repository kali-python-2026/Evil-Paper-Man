#pragma once
// ============================================================================
// Model_DeadTree.h —— 枯树：同一套"零贴图"口径下的枯木（material 15 的 vr=5）
//
// 为什么要单独一个文件、而不是给 Model_Tree 加分支：
//   活树是"干 + 叶团"两套网格（拆开是因为一个 ModelInstance 只有一个 tint），
//   枯树没有叶子，只有一根带折角的主干 + 几根断枝，拓扑完全不同 ——
//   塞进 BuildTreeProcedural 会让那份代码里到处是 if (枯)。
//
// 上色口径（和石头/树同一条路）：
//   颜色全部交给 per-instance tint（三种枯态：刚枯死 / 白骨化 / 炭化），
//   明暗交给 vr=5 的两级台阶（暖亮面 / 冷灰暗面，见 vertex.hlsl）。
//   贴图在这个家族里本来就不生效（法线被强制拉平），所以枯树的"细节"只能靠几何：
//   每一段主干折一次、每一根断枝都有自己的倾斜角、每个断茬都是锯齿状。
//
// 断口怎么上色（本文件的关键手法）：
//   一个实例只有一个 tint，断口要和侧壁不同色（新鲜断口漂白 / 炭化断口发黑），
//   所以我借了 uv：**断口三角形的 uv.x 写成 1.0**，其余一律 0。
//   material 15 家族本来完全不吃 uv（uv 只是让 TBN 不退化），这个通道正好空着；
//   片元里 `if (input.uv.x > 0.5)` 就把断口刷成"漂白茬"。
//
// 法线朝向怎么保证：
//   这个家族 CULLMODE_NONE（绕序不决定可见性），但光照只看法线，
//   所以每个三角形出顶点前用"朝外参考方向"翻正一次 ——
//   侧面参考取径向、断口参考取生长方向，法线永远不会出现"朝里吃不到光"的情况。
//
// 形状只由 seed 决定（全整数哈希，不用 std::random），
// 所以枯树和石头/树一样不进存档，读档后按同一套规则原地长回来。
//
// 用法（Window.cpp 的 5a 建模段）：
//   EnGine::LoadOrBuildMeshBuffers(dev, EnGine::MeshPath("dead0").c_str(),
//       [](std::vector<Vertex>& v, std::vector<uint32_t>& i)
//       { EnGine::BuildDeadTreeProcedural(0xDEAD0011u, v, i, 1.0f); },
//       geom[6].vbuf, geom[6].ibuf, geom[6].indexCount, &geomCenter[6]);
// ============================================================================

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace EnGine
{
    // 生成一棵枯树（单一网格，归一化到"整棵树高度 = height"、脚底 y = 0、根在原点）
    inline bool BuildDeadTreeProcedural(uint32_t seed,
                                        std::vector<Vertex>& outVertices,
                                        std::vector<uint32_t>& outIndices,
                                        float height = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        if (height <= 0.0f) height = 1.0f;

        struct P3 { float x, y, z; };
        struct Face { int a, b, c; P3 ref; bool cut; };   // ref = 这一面"朝外"的参考方向，cut = 断口

        std::vector<P3>   vs;
        std::vector<Face> fs;

        auto Sub   = [](P3 a, P3 b) { return P3{ a.x - b.x, a.y - b.y, a.z - b.z }; };
        auto Cross = [](P3 u, P3 v)
            {
                return P3{ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
            };
        auto Len  = [](P3 p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); };
        auto Norm = [&](P3& p) { const float l = Len(p); if (l > 1e-9f) { p.x /= l; p.y /= l; p.z /= l; } };

        // 三个顶点各自独立（硬边口径，和 Model_Rock / Model_Tree 一致）
        auto PushTri = [&](P3 a, P3 b, P3 c, P3 ref, bool cut)
            {
                const int i0 = (int)vs.size();
                vs.push_back(a); vs.push_back(b); vs.push_back(c);
                fs.push_back({ i0, i0 + 1, i0 + 2, ref, cut });
            };
        auto PushQuad = [&](P3 a, P3 b, P3 c, P3 d, P3 ref, bool cut)
            {
                PushTri(a, b, c, ref, cut);
                PushTri(a, c, d, ref, cut);
            };

        // ------------------------------------------------------------------
        // 造一根"会折、末端带锯齿断口"的棱柱
        //   base    起点（起端环心）
        //   dir     生长方向（内部归一化）
        //   len     长度
        //   r0/r1   起止半径
        //   sides   截面边数（主干 7 / 主枝 4~5 / 细枝 4 —— 越细越省）
        //   segs    段数（每段换一次方向，这就是"折"）
        //   kink    每段方向扰动强度（弧度级）
        //   capStart 起端是否封口（接在主干上的那端不用封，反正埋在里面）
        //   centers  回传各环心（挂主枝时要在主干的轴线上找接点）
        //   endOut/endDir 回传末端环心与末端方向（挂细枝用）
        // ------------------------------------------------------------------
        auto AddLimb = [&](P3 base, P3 dir, float len, float r0, float r1,
                           int sides, int segs, float kink, uint32_t sd,
                           bool capStart, std::vector<P3>* centers,
                           P3* endOut, P3* endDirOut)
            {
                Norm(dir);

                std::vector<P3> c((size_t)segs + 1);
                std::vector<P3> d((size_t)segs + 1);
                c[0] = base;
                d[0] = dir;

                const float segLen = len / (float)segs;
                for (int k = 0; k < segs; ++k)
                {
                    P3 nd = d[k];
                    nd.x += (RockRand01(k + 1, sides, 23, sd) - 0.5f) * kink;
                    nd.y += (RockRand01(k + 2, sides, 29, sd) - 0.5f) * kink * 0.4f;
                    nd.z += (RockRand01(k + 3, sides, 31, sd) - 0.5f) * kink;
                    Norm(nd);
                    d[k + 1] = nd;
                    c[k + 1] = { c[k].x + nd.x * segLen,
                                 c[k].y + nd.y * segLen,
                                 c[k].z + nd.z * segLen };
                }

                // 每一环的截面：基向量按该环自己的方向重算（弯折处截面才不会歪）
                std::vector<std::vector<P3>> ring((size_t)segs + 1);
                for (int k = 0; k <= segs; ++k)
                {
                    const P3 ax = d[k];
                    const P3 helper = (std::fabs(ax.y) < 0.85f) ? P3{ 0.0f, 1.0f, 0.0f } : P3{ 1.0f, 0.0f, 0.0f };
                    P3 u = Cross(helper, ax); Norm(u);
                    P3 w = Cross(ax, u);      Norm(w);

                    const float rr = r0 + (r1 - r0) * ((float)k / (float)segs);
                    ring[k].resize((size_t)sides);
                    for (int s = 0; s < sides; ++s)
                    {
                        const float ang = 6.2831853f * (float)s / (float)sides
                                        + 0.12f * (RockRand01(k, s, 37, sd) - 0.5f);
                        // 半径也抖一点：枯木的轮廓不能是光滑圆柱，要有"缩涨"
                        // （0.86~1.14 是实机调出来的：0.90~1.10 在 3~4 米高的实例上根本看不出起伏）
                        const float rj = rr * (0.86f + 0.28f * RockRand01(k, s, 41, sd));
                        const float ca = std::cos(ang), sa = std::sin(ang);
                        ring[k][s] = { c[k].x + (u.x * ca + w.x * sa) * rj,
                                       c[k].y + (u.y * ca + w.y * sa) * rj,
                                       c[k].z + (u.z * ca + w.z * sa) * rj };
                    }
                }

                // 侧面：参考方向取"这一格的水平径向"（去掉竖直分量，
                // 否则长斜枝的侧面会被翻成朝上/朝下，台阶就乱）
                for (int k = 0; k < segs; ++k)
                {
                    const float cx = (c[k].x + c[k + 1].x) * 0.5f;
                    const float cz = (c[k].z + c[k + 1].z) * 0.5f;
                    for (int s = 0; s < sides; ++s)
                    {
                        const int s2 = (s + 1) % sides;
                        const float mx = (ring[k][s].x + ring[k + 1][s2].x) * 0.5f;
                        const float mz = (ring[k][s].z + ring[k + 1][s2].z) * 0.5f;
                        P3 ref = { mx - cx, 0.0f, mz - cz };
                        if (Len(ref) < 1e-5f) ref = { 1.0f, 0.0f, 0.0f };   // 直线陡干的退化情况
                        Norm(ref);
                        PushQuad(ring[k][s], ring[k][s2], ring[k + 1][s2], ring[k + 1][s], ref, false);
                    }
                }

                // 起端封口（朝向来路）
                if (capStart)
                {
                    for (int s = 0; s < sides; ++s)
                    {
                        const int s2 = (s + 1) % sides;
                        PushTri(ring[0][s], ring[0][s2], c[0],
                                P3{ -d[0].x, -d[0].y, -d[0].z }, false);
                    }
                }

                // 末端断口：环上顶点沿生长方向各自错开 0~0.95r，中心再顶出去 0.55r，
                // 三角扇出来就是一张"被掰断的茬"，不是平整的切口
                // （第一版 0.55r/0.35r 在 3 米实例上只有 8 厘米，实机截图里看起来像平刀切的）
                {
                    std::vector<P3> jag((size_t)sides);
                    for (int s = 0; s < sides; ++s)
                    {
                        const float rj = r1 * 0.95f * RockRand01(s, segs, 43, sd);
                        jag[s] = { ring[segs][s].x + d[segs].x * rj,
                                   ring[segs][s].y + d[segs].y * rj,
                                   ring[segs][s].z + d[segs].z * rj };
                    }
                    const float aj = r1 * 0.55f;
                    const P3 apex = { c[segs].x + d[segs].x * aj,
                                      c[segs].y + d[segs].y * aj,
                                      c[segs].z + d[segs].z * aj };
                    for (int s = 0; s < sides; ++s)
                    {
                        const int s2 = (s + 1) % sides;
                        PushTri(jag[s], jag[s2], apex, d[segs], true);   // ref = 生长方向 = 茬口朝外
                    }
                }

                if (centers) { centers->assign(c.begin(), c.end()); }
                if (endOut)    *endOut = c[segs];
                if (endDirOut) *endDirOut = d[segs];
            };

        // ------------------------------------------------------------------
        // 1) 主干：7 棱 5 段，0 → 0.92（归一化前的单位空间），顶端直接是断茬
        //    为什么不是"完整树干 + 顶锥"：枯树的可读性全在"断"上，
        //    直上去收个尖就成了电线杆，断口一露才知道它是死了的
        // ------------------------------------------------------------------
        std::vector<P3> trunkC;
        P3 trunkEnd{}, trunkDir{};
        const uint32_t sdT = seed + 101u;
        // 主干整体朝哪边倾：每棵都由 seed 决定（固定成 (0.10,1,-0.06) 的话
        // 世界里的枯树全朝同一侧歪，并排看像复制粘贴）
        const P3 lean = { (RockRand01(0, 0, 111, seed) - 0.5f) * 0.30f, 1.0f,
                          (RockRand01(0, 0, 113, seed) - 0.5f) * 0.30f };
        AddLimb({ 0.0f, 0.0f, 0.0f }, lean,
                0.92f, 0.105f, 0.042f, 7, 5, 0.13f, sdT,
                /*capStart*/true, &trunkC, &trunkEnd, &trunkDir);

        // ------------------------------------------------------------------
        // 2) 主枝：4~5 根，从主干 0.26~0.80 处岔出，全部以断口收尾
        //    接点必须在主干的轴线上（用 AddLimb 回传的环心插值），
        //    再沿径向推到表面 —— 直接按高度取点会在主干弯的地方悬空
        // ------------------------------------------------------------------
        const int nBr = 5 + (int)(RockRand01(0, 0, 47, seed) * 2.0f);   // 5 或 6（第二版：4~5 根时剪影像"砍掉的手"）
        const int nSegT = (int)trunkC.size() - 1;

        for (int i = 0; i < nBr; ++i)
        {
            const float th = 0.26f + 0.54f * RockRand01(i, 3, 53, seed);      // 挂点高度（0..1 = 主干全长比例）
            const float az = 6.2831853f * ((float)i / (float)nBr)
                           + 0.75f * (RockRand01(i, 5, 59, seed) - 0.5f);      // 方位角
            // 最下面那根故意压成接近水平：第一版所有枝都 35~67° 朝上，
            // 两根不同 seed 的枯树实机并排看像同一对鹿角，剪影完全没有区分度
            const float tilt = (i == 0) ? (1.12f + 0.38f * RockRand01(i, 8, 64, seed))
                                        : (0.55f + 0.95f * RockRand01(i, 7, 61, seed));

            // 主轴线上按 th 插值出一个环心
            const float fSeg = ((float)nSegT - 1e-4f) * th;
            const int   k0 = std::min((int)fSeg, nSegT - 1);
            const float kf = fSeg - (float)k0;
            const P3 ax = { trunkC[k0].x + (trunkC[k0 + 1].x - trunkC[k0].x) * kf,
                           trunkC[k0].y + (trunkC[k0 + 1].y - trunkC[k0].y) * kf,
                           trunkC[k0].z + (trunkC[k0 + 1].z - trunkC[k0].z) * kf };

            const float rad = 0.105f - (0.105f - 0.042f) * th;                // 该高度上的主干半径
            const float cx = std::cos(az), cz = std::sin(az);
            const P3 base = { ax.x + cx * rad * 0.85f, ax.y, ax.z + cz * rad * 0.85f };

            const P3 dirB = { cx * std::sin(tilt), std::cos(tilt), cz * std::sin(tilt) };
            // 第二版：枝更细更长（0.021/0.007、0.28~0.46）。第一版 0.030 半径是主干 28%，
            // 配 0.20~0.35 的长度在实机上就是"锥形短棒"，像被砍掉的手指，不像枯枝。
            const float lenB = 0.28f + 0.18f * RockRand01(i, 9, 67, seed);
            const int sidesB = 4 + (int)(RockRand01(i, 11, 71, seed) * 2.0f); // 4 或 5

            P3 brEnd{}, brDir{};
            AddLimb(base, dirB, lenB,
                    0.021f, 0.007f, sidesB, 2, 0.42f, seed + 200u + (uint32_t)i,
                    /*capStart*/false, nullptr, &brEnd, &brDir);

            // ------------------------------------------------------------------
            // 3) 细枝：一半的主枝末端再岔一根，方向偏 25~45°，让剪影更"枯"
            //    细枝不封起端（埋在父枝断口里）
            // ------------------------------------------------------------------
            if ((i & 1) == 0)
            {
                P3 dirT = brDir;
                dirT.x += (RockRand01(i, 13, 73, seed) - 0.5f) * 1.10f;
                dirT.y += 0.35f * RockRand01(i, 15, 79, seed);   // 往上翘一点，枯枝末端不会全往下塌
                dirT.z += (RockRand01(i, 17, 83, seed) - 0.5f) * 1.10f;
                Norm(dirT);

                AddLimb(brEnd, dirT,
                        0.13f + 0.10f * RockRand01(i, 19, 89, seed),
                        0.008f, 0.003f, 4, 1, 0.34f, seed + 400u + (uint32_t)i,
                        /*capStart*/false, nullptr, nullptr, nullptr);
            }
        }

        // ------------------------------------------------------------------
        // 3b) 主干上再留两根短断桩：真实的枯树全身都是"断过的枝"，
        //     只有 Y 形大枝会显得像人为搭出来的架子
        // ------------------------------------------------------------------
        for (int i = 0; i < 2; ++i)
        {
            if (RockRand01(i, 21, 91, seed) < 0.22f) continue;   // 小概率这棵不长这一根

            const float th = 0.34f + 0.22f * (float)i + 0.10f * RockRand01(i, 23, 97, seed);
            const float fSeg = ((float)nSegT - 1e-4f) * th;
            const int   k0 = std::min((int)fSeg, nSegT - 1);
            const float kf = fSeg - (float)k0;
            const P3 ax = { trunkC[k0].x + (trunkC[k0 + 1].x - trunkC[k0].x) * kf,
                            trunkC[k0].y + (trunkC[k0 + 1].y - trunkC[k0].y) * kf,
                            trunkC[k0].z + (trunkC[k0 + 1].z - trunkC[k0].z) * kf };

            const float az = 6.2831853f * RockRand01(i, 25, 101, seed);
            const float rad = 0.105f - 0.063f * th;
            const float cx = std::cos(az), cz = std::sin(az);
            const P3 base = { ax.x + cx * rad * 0.80f, ax.y, ax.z + cz * rad * 0.80f };
            const P3 dirS = { cx, 0.30f + 0.50f * RockRand01(i, 27, 103, seed), cz };

            AddLimb(base, dirS, 0.08f + 0.08f * RockRand01(i, 29, 107, seed),
                    0.016f, 0.010f, 4, 1, 0.35f, seed + 600u + (uint32_t)i,
                    /*capStart*/false, nullptr, nullptr, nullptr);
        }

        if (vs.empty() || fs.empty()) return false;

        // ------------------------------------------------------------------
        // 4) 归一化：脚底 y=0、根（主干底环心）在原点、总高 = height
        //    和 Model_Tree 同一口径，实例的 scale 再叠在上面做大小变化
        // ------------------------------------------------------------------
        float minY = vs[0].y, maxY = vs[0].y;
        for (const P3& p : vs) { minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }

        const float srcH = maxY - minY;
        const float kScale = (srcH > 1e-5f) ? (height / srcH) : 1.0f;

        std::vector<P3> nv = vs;
        for (P3& p : nv)
        {
            p.x *= kScale;
            p.y = (p.y - minY) * kScale;
            p.z *= kScale;
        }

        // ------------------------------------------------------------------
        // 5) 逐三角形拆 3 个独立顶点 + 面法线（法线按 ref 翻正）
        //    uv：断口写 (1,0)，其余 (0,0) —— 这个通道在 material 15 里空着，正好当标记
        // ------------------------------------------------------------------
        outVertices.reserve(fs.size() * 3);
        outIndices.reserve(fs.size() * 3);

        for (const Face& f : fs)
        {
            const P3& a = nv[f.a];
            const P3& b = nv[f.b];
            const P3& c = nv[f.c];

            P3 n = Cross(Sub(b, a), Sub(c, a));
            const float len = Len(n);
            if (len < 1e-8f) continue;      // 退化三角形（锯齿断口的极端情况）直接丢
            n.x /= len; n.y /= len; n.z /= len;

            // 法线朝外校正：绕序在这个家族里不作数（CULLMODE_NONE），只能靠参考方向
            if (n.x * f.ref.x + n.y * f.ref.y + n.z * f.ref.z < 0.0f)
                n = { -n.x, -n.y, -n.z };

            const P3* tri[3] = { &a, &b, &c };
            for (int k = 0; k < 3; ++k)
            {
                Vertex v{};
                v.pos[0] = tri[k]->x; v.pos[1] = tri[k]->y; v.pos[2] = tri[k]->z;
                v.normal[0] = n.x; v.normal[1] = n.y; v.normal[2] = n.z;
                v.uv[0] = f.cut ? 1.0f : 0.0f;
                v.uv[1] = 0.0f;

                // 切线：世界 X 轴投影到切平面（与石头/树同一算法，TBN 不退化）
                float t3[3] = { 1.0f, 0.0f, 0.0f };
                const float dp = t3[0] * n.x + t3[1] * n.y + t3[2] * n.z;
                t3[0] -= n.x * dp; t3[1] -= n.y * dp; t3[2] -= n.z * dp;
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
