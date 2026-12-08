#pragma once
// ========== 几何模型：闭合圆柱（侧面 N 段 + 上下圆盘盖） ==========
// 本文件由 Common.h 拆分而来，可单独 #include；
// 依赖 Common.h 提供的 Vertex / Vec3 / float2 / Cross / Dot / Normalize。
#include "../Common.h"

namespace EnGine
{
    // ========== 几何：闭合圆柱（侧面 N 段 + 上下圆盘盖） ==========
    // radius 半径，height 高度（沿 Y 轴），segments 圆周分段数
    inline void GenerateCylinder
    (
        std::vector<Vertex>& outVertices, // 外部顶点
        std::vector<uint32_t>& outIndices, // 输出索引
        float radius,
        float height,
        int segments) // 片段
    {
        outVertices.clear();
        outIndices.clear();
        if (segments < 3) segments = 3;

        const float halfH = height * 0.5f;
        const float twoPi = 6.28318530718f;

        auto AddVertex = [&](float px, float py, float pz,
                             float nx, float ny, float nz,
                             float tx, float ty, float tz,
                             float u, float v) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = px; vert.pos[1] = py; vert.pos[2] = pz;
            vert.normal[0] = nx; vert.normal[1] = ny; vert.normal[2] = nz;
            vert.tangent[0] = tx; vert.tangent[1] = ty; vert.tangent[2] = tz;
            vert.uv[0] = u; vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        // 侧面：上圈 top[i]、下圈 bot[i]，i=0..segments（末点重复以闭合 UV 接缝）
        // 径向法线 (cx,0,sz)，切向 T = (-sz,0,cx)，二者正交
        std::vector<uint32_t> top(segments + 1), bot(segments + 1);
        for (int i = 0; i <= segments; ++i)
        {
            float t = (float)i / (float)segments;
            float ang = t * twoPi;
            float cx = std::cos(ang);
            float sz = std::sin(ang);
            top[i] = AddVertex(radius * cx, +halfH, radius * sz, cx, 0.0f, sz, -sz, 0.0f, cx, t, 1.0f);
            bot[i] = AddVertex(radius * cx, -halfH, radius * sz, cx, 0.0f, sz, -sz, 0.0f, cx, t, 0.0f);
        }

        for (int i = 0; i < segments; ++i)
        {
            // 每个侧面四边形拆两个三角，法线为径向朝外
            outIndices.insert(outIndices.end(), { top[i], top[i + 1], bot[i] });
            outIndices.insert(outIndices.end(), { top[i + 1], bot[i + 1], bot[i] });
        }

        // 顶盖（法线 +Y）：圆心 + 圆周扇形三角，切线取平面内 +X
        uint32_t centerTop = AddVertex(0.0f, +halfH, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.5f);
        std::vector<uint32_t> ringTop(segments);
        for (int i = 0; i < segments; ++i)
        {
            float ang = (float)i / (float)segments * twoPi;
            float cx = std::cos(ang), sz = std::sin(ang);
            ringTop[i] = AddVertex(radius * cx, +halfH, radius * sz, 0.0f, 1.0f, 0.0f,
                                   1.0f, 0.0f, 0.0f,
                                   0.5f + 0.5f * cx, 0.5f + 0.5f * sz);
        }
        for (int i = 0; i < segments; ++i)
        {
            int j = (i + 1) % segments;
            outIndices.insert(outIndices.end(), { centerTop, ringTop[j], ringTop[i] });
        }

        // 底盖（法线 -Y）：圆心 + 圆周扇形三角，切线取平面内 +X
        uint32_t centerBot = AddVertex(0.0f, -halfH, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.5f);
        std::vector<uint32_t> ringBot(segments);
        for (int i = 0; i < segments; ++i)
        {
            float ang = (float)i / (float)segments * twoPi;
            float cx = std::cos(ang), sz = std::sin(ang);
            ringBot[i] = AddVertex(radius * cx, -halfH, radius * sz, 0.0f, -1.0f, 0.0f,
                                   1.0f, 0.0f, 0.0f,
                                   0.5f + 0.5f * cx, 0.5f + 0.5f * sz);
        }
        for (int i = 0; i < segments; ++i)
        {
            int j = (i + 1) % segments;
            outIndices.insert(outIndices.end(), { centerBot, ringBot[i], ringBot[j] });
        }
    }
}
