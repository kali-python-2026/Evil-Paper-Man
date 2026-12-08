#pragma once
// ========== 几何模型：高草丛（Minecraft tall grass，两块高的交叉面片） ==========
// MC 里所有植物都是 "cross" 模型：两片互相垂直的竖直面片，草叶形状完全靠贴图的 alpha 抠出来。
// 高草丛占两格，所以这里两片面片直接贯穿 2 个单位高（不是两个 1 格模型叠起来），
// 贴图 64×128 一整张铺满：底部密而粗、越往上越稀越细，看上去就是"一丛草"而不是"两层贴片"。
//
// 局部坐标：x / z ∈ [-width/2, width/2]，y ∈ [0, height]（根部在 y = 0），
// 实例位置 y = -0.7 时草根正好踩在草方块地面上（顶面 y = -0.7）。
//
// 法线统一给 (0,1,0)：交叉面片是"没有厚度"的薄片，用侧向法线会让背光那半边直接全黑，
// 给朝上的法线相当于让它和地面吃同一份光照，任何角度看都是均匀的草绿（MC 的植物也是这么处理的）。
#include "../Common.h"

namespace EnGine
{
    inline void GenerateTallGrass
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float height = 2.0f,   // 总高度：两格
        float width  = 0.9f    // 面片宽度（MC 原版 cross 模型是 14.4/16 ≈ 0.9，四周留 1px 缝）
    )
    {
        outVertices.clear();
        outIndices.clear();

        const float hw = width * 0.5f;

        outVertices.reserve(8);
        outIndices.reserve(12);

        auto Push = [&](float x, float y, float z, float u, float v, float tanx, float tanz) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = x; vert.pos[1] = y; vert.pos[2] = z;
            vert.normal[0] = 0.0f; vert.normal[1] = 1.0f; vert.normal[2] = 0.0f; // 朝上，双面都不发黑
            vert.tangent[0] = tanx; vert.tangent[1] = 0.0f; vert.tangent[2] = tanz;
            vert.uv[0] = u;
            vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        // ---- 面片 A：位于 z = 0，沿 X 展开（正反两面都可见：管线 cull_mode = NONE）----
        {
            const uint32_t a = Push(-hw, 0.0f,    0.0f, 0.0f, 1.0f, 1.0f, 0.0f);
            const uint32_t b = Push( hw, 0.0f,    0.0f, 1.0f, 1.0f, 1.0f, 0.0f);
            const uint32_t c = Push( hw, height,  0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
            const uint32_t d = Push(-hw, height,  0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
            outIndices.insert(outIndices.end(), { a, b, c });
            outIndices.insert(outIndices.end(), { a, c, d });
        }

        // ---- 面片 B：位于 x = 0，沿 Z 展开，与 A 成 90° 交叉 ----
        {
            const uint32_t a = Push(0.0f, 0.0f,   -hw, 0.0f, 1.0f, 0.0f, 1.0f);
            const uint32_t b = Push(0.0f, 0.0f,    hw, 1.0f, 1.0f, 0.0f, 1.0f);
            const uint32_t c = Push(0.0f, height,  hw, 1.0f, 0.0f, 0.0f, 1.0f);
            const uint32_t d = Push(0.0f, height, -hw, 0.0f, 0.0f, 0.0f, 1.0f);
            outIndices.insert(outIndices.end(), { a, b, c });
            outIndices.insert(outIndices.end(), { a, c, d });
        }
    }
}
