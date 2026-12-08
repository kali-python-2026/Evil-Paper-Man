#pragma once
// ========== 几何模型：地板网格（XZ 平面） ==========
// 本文件由 Common.h 拆分而来，可单独 #include；
// 依赖 Common.h 提供的 Vertex / Vec3 / float2 / Cross / Dot / Normalize。
#include "../Common.h"

namespace EnGine
{
    // width/depth 地板尺寸（XZ 平面，局部 y=0）；segX/segZ 两个方向的网格分段
    inline void GenerateFloor(
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float width,
        float depth,
        int segX,
        int segZ)
    {
        outVertices.clear();
        outIndices.clear();
        if (segX < 1) segX = 1;
        if (segZ < 1) segZ = 1;

        auto AddVertex = [&](float px, float pz, float u, float v) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = px; vert.pos[1] = 0.0f; vert.pos[2] = pz;
            vert.normal[0] = 0.0f; vert.normal[1] = 1.0f; vert.normal[2] = 0.0f; // 朝上 +Y
            vert.tangent[0] = 1.0f; vert.tangent[1] = 0.0f; vert.tangent[2] = 0.0f; // 沿 X
            vert.uv[0] = u; vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        for (int i = 0; i <= segZ; ++i)
        {
            float v = (float)i / (float)segZ;
            float z = -depth * 0.5f + v * depth;
            for (int j = 0; j <= segX; ++j)
            {
                float u = (float)j / (float)segX;
                float x = -width * 0.5f + u * width;
                AddVertex(x, z, u, v);
            }
        }

        const int rowStride = segX + 1;
        for (int i = 0; i < segZ; ++i)
        {
            for (int j = 0; j < segX; ++j)
            {
                uint32_t a = (uint32_t)(i * rowStride + j);
                uint32_t b = (uint32_t)(i * rowStride + j + 1);
                uint32_t c = (uint32_t)((i + 1) * rowStride + j);
                uint32_t d = (uint32_t)((i + 1) * rowStride + j + 1);
                outIndices.insert(outIndices.end(), { a, b, d });
                outIndices.insert(outIndices.end(), { a, d, c });
            }
        }
    }
}
