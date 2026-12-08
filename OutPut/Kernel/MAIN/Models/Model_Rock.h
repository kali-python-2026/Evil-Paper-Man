#pragma once
// ============================================================================
// Model_Rock.h —— 石头：两种来源，同一个硬边口径
//   ① BuildRockFromGLB    ：Blender 导出的 assets/rock.glb → 硬边顶点数组 → meshes/rock.Model
//   ② BuildRockProcedural ：顶点全部由随机数现算，不读任何资产 → meshes/rock0..3.Model
//
// 现在世界里的石头走 ②（世界撒点几十颗，同一个形状重复出现太明显）；① 留着当"手搓造型"的通道，
// 想用 Blender 修一颗特型石头时还能直接塞回来。
//
// 石头和草地/角色最大的不同是"细节全在几何里"：形状全靠 flat 网格的面法线
// 把 N·L 切成几块色块，所以这两条路径都保证同一件事 —— 顶点绝对不共享法线。
//
// 为什么要自己重拆一遍顶点，而不是直接用 GLB 里的法线：
//   导出端只要忘勾"拆分边 / flat shading"，GLB 里就是平滑法线，进引擎石头会变成
//   一颗塑料蛋。重拆这步跟导出设置无关，读进来的一定是硬边。
//
// 用法（Window.cpp 的 init_method）：
//   EnGine::LoadOrBuildMeshBuffers(dev, EnGine::MeshPath("rock0").c_str(),
//       [](std::vector<Vertex>& v, std::vector<uint32_t>& i)
//       { EnGine::BuildRockProcedural(0x5EED0011u, v, i, 1.0f); },   // 归一化 1 米，大小交给实例 scale
//       geom[26].vbuf, geom[26].ibuf, geom[26].indexCount, &geomCenter[26]);
// ============================================================================

#include <vector>
#include <cstdint>
#include <cmath>
#include <map>
#include <algorithm>

namespace EnGine
{
    // 把一颗 GLB 读成"三角形各自独立 + 面法线"的硬边网格
    //   glbPath : 相对 exe 运行目录（x64\Release）的路径
    //   outVerts/outIdx : 输出（会被清空重填）
    //   rockHeight : 世界高度（米）；<=0 表示保持 GLB 原尺寸
    // 返回 false 时 outVerts 为空，调用方可以决定是记日志还是跳过
    inline bool BuildRockFromGLB(
        const char* glbPath,
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float rockHeight = 0.55f)
    {
        outVertices.clear();
        outIndices.clear();

        // 1) 复用现成的 GLB 解析（顺手做 X/Z 居中 + 脚底落地 + 等比缩放到 rockHeight）
        std::vector<Vertex> srcV;
        std::vector<uint32_t> srcI;
        if (!Gltf::ImportGLB(glbPath, srcV, srcI, /*atlasQuads*/0, rockHeight))
        {
            SDL_Log("[rock] GLB 读取失败: %s", glbPath ? glbPath : "(null)");
            return false;
        }
        if (srcI.size() < 3 || srcI.size() % 3 != 0)
        {
            SDL_Log("[rock] 索引数不是 3 的倍数: %u", (uint32_t)srcI.size());
            return false;
        }

        // 2) 逐三角形重拆：每个三角形 3 个独立顶点，法线全部取面法线
        //    顶点数 ×3 以内（一颗石头一百多个三角，代价可以忽略），换来的是与导出设置无关的硬边
        const uint32_t triCount = (uint32_t)(srcI.size() / 3);
        outVertices.reserve(triCount * 3);
        outIndices.reserve(triCount * 3);

        for (uint32_t t = 0; t < triCount; ++t)
        {
            const uint32_t i0 = srcI[t * 3 + 0];
            const uint32_t i1 = srcI[t * 3 + 1];
            const uint32_t i2 = srcI[t * 3 + 2];
            if (i0 >= srcV.size() || i1 >= srcV.size() || i2 >= srcV.size())
            {
                SDL_Log("[rock] 索引越界（三角形 %u）", t);
                outVertices.clear();
                outIndices.clear();
                return false;
            }

            const Vertex& a = srcV[i0];
            const Vertex& b = srcV[i1];
            const Vertex& c = srcV[i2];

            // 面法线 = (b-a) × (c-a)。凹面/退化三角形退回 a 的顶点法线，别给 (0,0,0)
            const float e1[3] = { b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2] };
            const float e2[3] = { c.pos[0] - a.pos[0], c.pos[1] - a.pos[1], c.pos[2] - a.pos[2] };
            float n[3] = {
                e1[1] * e2[2] - e1[2] * e2[1],
                e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0]
            };
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (len > 1e-9f)
            {
                n[0] /= len; n[1] /= len; n[2] /= len;
            }
            else
            {
                n[0] = a.normal[0]; n[1] = a.normal[1]; n[2] = a.normal[2];
            }

            const Vertex* tri[3] = { &a, &b, &c };
            for (int k = 0; k < 3; ++k)
            {
                Vertex v{};
                v.pos[0] = tri[k]->pos[0];
                v.pos[1] = tri[k]->pos[1];
                v.pos[2] = tri[k]->pos[2];
                v.normal[0] = n[0];
                v.normal[1] = n[1];
                v.normal[2] = n[2];
                v.uv[0] = tri[k]->uv[0];
                v.uv[1] = tri[k]->uv[1];

                // 切线：石头不吃法线贴图/视差，切线只是为了让 TBN 构造不退化。
                // 取一条与法线垂直的向量即可（先拿世界 X 轴投影到切平面）。
                float t3[3] = { 1.0f, 0.0f, 0.0f };
                const float d = t3[0] * n[0] + t3[1] * n[1] + t3[2] * n[2];
                t3[0] -= n[0] * d; t3[1] -= n[1] * d; t3[2] -= n[2] * d;
                float tl = std::sqrt(t3[0] * t3[0] + t3[1] * t3[1] + t3[2] * t3[2]);
                if (tl < 1e-5f) { t3[0] = 0.0f; t3[1] = 1.0f; t3[2] = 0.0f; tl = 1.0f; }
                v.tangent[0] = t3[0] / tl;
                v.tangent[1] = t3[1] / tl;
                v.tangent[2] = t3[2] / tl;

                outIndices.push_back((uint32_t)outVertices.size());
                outVertices.push_back(v);
            }
        }

        SDL_Log("[rock] 硬边重建 %s：%u 顶点 / %u 三角形（%.3f 米高）",
                glbPath ? glbPath : "(null)",
                (uint32_t)outVertices.size(), triCount, rockHeight);
        return true;
    }

    // ========================================================================
    // 程序化石头：顶点全部由随机数算出来，不读任何资产（2026-12-07）
    //
    // 为什么加这一段：GLB 那颗石头在全世界只有一种形状，世界里撒几十颗就一眼看出重复。
    // 这里同一个 seed 永远生成同一颗（全哈希随机，不用 std::random / std::mt19937，
    // 否则不同编译器/不同 STL 版本出来的形状可能不一样），所以可以直接拿"世界坐标"当 seed：
    // 同一块地重开游戏、读档回来，长出来的石头一模一样 —— 存档不需要多存一个字节。
    //
    // 生成步骤（和 Blender 里那颗手搓的流程对应，只是搬到 CPU 上跑）：
    //   1) 正二十面体 → 细分 subdiv 次（默认 2 次 = 320 三角形 / 960 顶点）
    //      每级每面切 4 份，中点归一化回球面；细分 1 次（80 面）试过：切出来的大平面
    //      在正面像"硬纸板"，且棱角太尖，最后定在 2 次。
    //   2) 沿法线做两级值噪声推挤（振幅 0.50 / 0.22，频率 1.50 / 3.60）→ 明显的鼓包与凹口
    //   3) 各向异性缩放 (1.12, 0.86, 1.00) → 横向偏宽、纵向稍扁（和 Blender 那颗同一口径）
    //   4) 5 次随机半空间切割（off = 0.88 − 0.075·k + 抖动 ±0.06，法线 Y 分量压在 ±0.35 内）：
    //      平面外的顶点直接投影到平面上 → 出现"被劈开"的整块大平面，鼓包被削成多面体
    //   4b) 再叠一层高频噪声（0.05，频率 6.0）：让切出来的大平面微微起伏，不然像硬纸板
    //   5) 底部压平 12%（压扁到 40%）→ 能稳当站在草皮上
    //   6) 归一化：X/Z 居中、底面 y=0、总高 = height
    //   7) 逐三角形拆 3 个独立顶点 + 面法线（跟 BuildRockFromGLB 同一口径，硬边不受影响）
    //
    // 上一版这里写的是"细分 1 次 / 42 顶点 80 面 / 振幅 0.34·0.18 / 4 次切割"，那是第一版的参数，
    // 代码后来整体加重过一轮，注释没跟着改 —— 现在以本段为准（与 273~300 行的实际取值一致）。
    // ========================================================================

    // 整数哈希（Wang hash 变体）：纯位运算，不用 std::hash —— 保证跨编译器 / 跨 STL 版本
    // 同一输入得到同一输出。这是"石头不进存档"能成立的前提：形状必须可复现。
    inline uint32_t RockHash(uint32_t x)
    {
        x ^= x >> 16; x *= 0x7FEB352Du;
        x ^= x >> 15; x *= 0x846CA68Bu;
        x ^= x >> 16;
        return x;
    }

    // 三维格点哈希：三个坐标各自的质数乘子异或后再混 seed。
    // 这三个常数（73856093 / 19349663 / 83492791）是经典的三维格点哈希乘子，作用是把
    // (x,y,z) 的整数网格摊开成互不相关的 uint32，避免相邻格点得到相近的值（那样噪声会有条纹）。
    inline uint32_t RockHashCell(int x, int y, int z, uint32_t seed)
    {
        const uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663) ^ (uint32_t)(z * 83492791);
        return RockHash(h + seed * 0x9E3779B9u);
    }

    // 格点上的 [0,1) 伪随机数：右移 8 位丢掉低位（低位混合最差），只留高 24 位当尾数，
    // 乘 1/2^24 精确映射到 [0,1)，不会有 float 舍入越界。
    inline float RockRand01(int x, int y, int z, uint32_t seed)
    {
        return (float)(RockHashCell(x, y, z, seed) >> 8) * (1.0f / 16777216.0f);   // [0,1)
    }

    // 三维值噪声（三线性插值 + smoothstep 权重），返回 [-1,1]
    inline float RockNoise3(float x, float y, float z, uint32_t seed)
    {
        const int xi = (int)std::floor(x), yi = (int)std::floor(y), zi = (int)std::floor(z);
        float fx = x - (float)xi, fy = y - (float)yi, fz = z - (float)zi;
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);
        fz = fz * fz * (3.0f - 2.0f * fz);

        auto V = [&](int dx, int dy, int dz) { return RockRand01(xi + dx, yi + dy, zi + dz, seed); };
        const float c000 = V(0, 0, 0), c100 = V(1, 0, 0), c010 = V(0, 1, 0), c110 = V(1, 1, 0);
        const float c001 = V(0, 0, 1), c101 = V(1, 0, 1), c011 = V(0, 1, 1), c111 = V(1, 1, 1);

        const float a = c000 + (c100 - c000) * fx;
        const float b = c010 + (c110 - c010) * fx;
        const float c = c001 + (c101 - c001) * fx;
        const float d = c011 + (c111 - c011) * fx;
        const float e = a + (b - a) * fy;
        const float f = c + (d - c) * fy;
        return (e + (f - e) * fz) * 2.0f - 1.0f;
    }

    // 生成一颗石头：seed 相同 → 顶点逐个相同（跨平台也一致，因为只用整数哈希）
    //   height : 生成后总高度（米）；实例的 scale 再叠在上面做大小变化
    inline bool BuildRockProcedural(
        uint32_t seed,
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float height = 1.0f,
        int subdiv = 2)
    {
        outVertices.clear();
        outIndices.clear();
        if (height <= 0.0f) height = 1.0f;

        struct P3 { float x, y, z; };
        struct Tri { int a, b, c; };

        // ---- 1) 正二十面体 → 细分 2 次（每级每面切 4 份，中点投影回球面） ----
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

        auto Normalize = [](P3& p)
            {
                const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
                if (l > 1e-9f) { p.x /= l; p.y /= l; p.z /= l; }
            };
        for (P3& p : vs) Normalize(p);

        for (int level = 0; level < subdiv; ++level)
        {
            std::map<uint64_t, int> mid;   // 边 → 中点顶点号，保证相邻面共用同一个中点（不裂缝）
            std::vector<Tri> nf;
            for (const Tri& f : fs)
            {
                int m[3];
                const int e[3][2] = { { f.a, f.b }, { f.b, f.c }, { f.c, f.a } };
                for (int k = 0; k < 3; ++k)
                {
                    const int i0 = std::min(e[k][0], e[k][1]);
                    const int i1 = std::max(e[k][0], e[k][1]);
                    const uint64_t key = (uint64_t)i0 * 100000u + (uint64_t)i1;
                    auto it = mid.find(key);
                    if (it == mid.end())
                    {
                        P3 p{ (vs[i0].x + vs[i1].x) * 0.5f,
                              (vs[i0].y + vs[i1].y) * 0.5f,
                              (vs[i0].z + vs[i1].z) * 0.5f };
                        Normalize(p);
                        vs.push_back(p);
                        m[k] = (int)vs.size() - 1;
                        mid[key] = m[k];
                    }
                    else m[k] = it->second;
                }
                nf.push_back({ f.a, m[0], m[2] });
                nf.push_back({ f.b, m[1], m[0] });
                nf.push_back({ f.c, m[2], m[1] });
                nf.push_back({ m[0], m[1], m[2] });
            }
            fs.swap(nf);
        }

        // ---- 2) 沿法线推挤：两级噪声，粗的定轮廓、细的破平面 ----
        //    振幅比"平滑球"大得多（0.34 / 0.18），低模下轮廓才有明显的鼓包与凹口
        for (P3& p : vs)
        {
            const float d1 = RockNoise3(p.x * 1.50f, p.y * 1.50f, p.z * 1.50f, seed + 11u);
            const float d2 = RockNoise3(p.x * 3.60f, p.y * 3.60f, p.z * 3.60f, seed + 97u);
            const float r = 1.0f + 0.50f * d1 + 0.22f * d2;
            p.x *= r; p.y *= r; p.z *= r;
        }

        // ---- 3) 各向异性缩放：横向宽一点、纵向扁一点（低模石头看着更"墩"） ----
        for (P3& p : vs) { p.x *= 1.12f; p.y *= 0.86f; p.z *= 1.00f; }

        // ---- 4) 5 次半空间切割：平面外的顶点投影到平面上，形成整块大平面（"劈开"的断面） ----
        //    推挤振幅大（0.50 / 0.22）→ 轮廓会鼓出大包；再用 5 刀把大包削成平面，才像石头
        for (int k = 0; k < 5; ++k)
        {
            const float ang = RockRand01(k, 3, 1, seed) * 6.2831853f;
            const float ny0 = (RockRand01(k, 3, 2, seed) * 2.0f - 1.0f) * 0.35f;   // 法线偏水平，切出来的是侧立面
            const float st = std::sqrt(std::max(0.0f, 1.0f - ny0 * ny0));
            const float nx = st * std::cos(ang), ny = ny0, nz = st * std::sin(ang);
            const float off = 0.88f - 0.075f * (float)k
                + (RockRand01(k, 3, 3, seed) - 0.5f) * 0.12f;

            for (P3& p : vs)
            {
                const float s = p.x * nx + p.y * ny + p.z * nz - off;
                if (s > 0.0f) { p.x -= nx * s; p.y -= ny * s; p.z -= nz * s; }
            }
        }

        // ---- 4b) 切割后再来一点高频噪声（0.05）：切出来的大平面会微微起伏，
        //     不至于在正面看像一块"硬纸板"（细分 1 次时这问题很明显，细分 2 次好很多） ----
        for (P3& p : vs)
        {
            const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            if (l < 1e-6f) continue;
            const float d3 = RockNoise3(p.x * 6.00f, p.y * 6.00f, p.z * 6.00f, seed + 313u);
            const float k3 = 0.05f * d3;
            p.x += p.x / l * k3; p.y += p.y / l * k3; p.z += p.z / l * k3;
        }

        // ---- 5) 底部压平：最下面 12% 压成近乎水平，避免"圆底石头浮在草上" ----
        float minY = vs[0].y, maxY = vs[0].y;
        for (const P3& p : vs) { minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }
        const float floorY = minY + 0.12f * (maxY - minY);
        for (P3& p : vs)
            if (p.y < floorY) p.y = floorY - (floorY - p.y) * 0.40f;

        // ---- 6) 归一化：X/Z 居中、脚底 y=0、总高 = height ----
        float bx0 = vs[0].x, bx1 = vs[0].x, bz0 = vs[0].z, bz1 = vs[0].z;
        minY = maxY = vs[0].y;
        for (const P3& p : vs)
        {
            bx0 = std::min(bx0, p.x); bx1 = std::max(bx1, p.x);
            bz0 = std::min(bz0, p.z); bz1 = std::max(bz1, p.z);
            minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
        }
        const float cx = (bx0 + bx1) * 0.5f, cz = (bz0 + bz1) * 0.5f;
        const float srcH = maxY - minY;
        const float kScale = (srcH > 1e-5f) ? (height / srcH) : 1.0f;
        for (P3& p : vs)
        {
            p.x = (p.x - cx) * kScale;
            p.y = (p.y - minY) * kScale;
            p.z = (p.z - cz) * kScale;
        }

        // ---- 7) 逐三角形拆 3 个独立顶点 + 面法线（硬边口径与 BuildRockFromGLB 一致） ----
        outVertices.reserve(fs.size() * 3);
        outIndices.reserve(fs.size() * 3);

        for (const Tri& f : fs)
        {
            const P3& a = vs[f.a];
            const P3& b = vs[f.b];
            const P3& c = vs[f.c];

            const float e1[3] = { b.x - a.x, b.y - a.y, b.z - a.z };
            const float e2[3] = { c.x - a.x, c.y - a.y, c.z - a.z };
            float n[3] = {
                e1[1] * e2[2] - e1[2] * e2[1],
                e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0]
            };
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (len < 1e-8f) continue;      // 切割压扁出来的退化三角形直接丢掉（本来就看不见）
            n[0] /= len; n[1] /= len; n[2] /= len;

            const P3* tri[3] = { &a, &b, &c };
            for (int k = 0; k < 3; ++k)
            {
                Vertex v{};
                v.pos[0] = tri[k]->x; v.pos[1] = tri[k]->y; v.pos[2] = tri[k]->z;
                v.normal[0] = n[0]; v.normal[1] = n[1]; v.normal[2] = n[2];

                // 平面 UV（石头不吃贴图，只为了让 UV 不是 NaN）
                v.uv[0] = tri[k]->x * 0.5f + 0.5f;
                v.uv[1] = tri[k]->z * 0.5f + 0.5f;

                // 切线：世界 X 轴投影到切平面（和 GLB 那条路径同一算法，TBN 不退化）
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
