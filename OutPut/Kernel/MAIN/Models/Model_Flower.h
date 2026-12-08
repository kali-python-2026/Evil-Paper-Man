#pragma once
// ========== 几何模型：花（Minecraft 红花 / poppy，十字交叉面片） ==========
// 和植物一样是 "cross" 模型：两片互相垂直的竖直面片，花叶形状全靠贴图的 alpha 抠出来。
// 和 Model_TallGrass.h 的唯一区别：只有一格高（1.0），所以野外花丛不会像高草那样挡住视线。
//
// 局部坐标：x / z ∈ [-width/2, width/2]，y ∈ [0, height]（根在 y = 0），
// 实例位置 y = -0.7 时花根正好踩在草皮顶面（和世界网格同一个口径）。
//
// 法线统一给 (0,1,0)：薄片没有厚度，用侧向法线会让背光那半边全黑；
// 朝上的法线等于让它和地面吃同一份光照，任何角度看都是均匀的花色。
#include "../Common.h"

namespace EnGine
{
    inline void GenerateFlower
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float height = 1.0f,   // 一格高
        float width  = 0.9f    // 面片宽度（和草一样留一点缝，避免和邻格贴边）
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
            vert.normal[0] = 0.0f; vert.normal[1] = 1.0f; vert.normal[2] = 0.0f;
            vert.tangent[0] = tanx; vert.tangent[1] = 0.0f; vert.tangent[2] = tanz;
            vert.uv[0] = u;
            vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        // 面片 A：沿 X 展开（正反两面都可见：管线 cull_mode = NONE）
        {
            const uint32_t a = Push(-hw, 0.0f,   0.0f, 0.0f, 1.0f, 1.0f, 0.0f);
            const uint32_t b = Push( hw, 0.0f,   0.0f, 1.0f, 1.0f, 1.0f, 0.0f);
            const uint32_t c = Push( hw, height, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
            const uint32_t d = Push(-hw, height, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
            outIndices.insert(outIndices.end(), { a, b, c });
            outIndices.insert(outIndices.end(), { a, c, d });
        }

        // 面片 B：沿 Z 展开，与 A 成 90° 交叉
        {
            const uint32_t a = Push(0.0f, 0.0f,  -hw, 0.0f, 1.0f, 0.0f, 1.0f);
            const uint32_t b = Push(0.0f, 0.0f,   hw, 1.0f, 1.0f, 0.0f, 1.0f);
            const uint32_t c = Push(0.0f, height, hw, 1.0f, 0.0f, 0.0f, 1.0f);
            const uint32_t d = Push(0.0f, height,-hw, 0.0f, 0.0f, 0.0f, 1.0f);
            outIndices.insert(outIndices.end(), { a, b, c });
            outIndices.insert(outIndices.end(), { a, c, d });
        }
    }
}
