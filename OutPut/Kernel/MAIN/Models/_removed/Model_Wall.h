#pragma once
// ========== 几何模型：竖直墙面（后墙 XY / 侧墙 YZ） ==========
// 本文件由 Common.h 拆分而来，可单独 #include；
// 依赖 Common.h 提供的 Vertex / Vec3 / float2 / Cross / Dot / Normalize。
#include "../Common.h"

namespace EnGine
{
    // 墙：竖直平面。plane=0 后墙(XY 平面, 法线 -Z)，plane=1 侧墙(YZ 平面, 法线 +X)
    // width 水平宽，height 高（局部 y∈[0,height]，底部落在局部 y=0）
    inline void GenerateWall(
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float width,
        float height,
        int segU,
        int segV,
        int plane)
    {
        outVertices.clear();
        outIndices.clear();
        if (segU < 1) segU = 1;
        if (segV < 1) segV = 1;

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

        for (int i = 0; i <= segV; ++i)
        {
            float v = (float)i / (float)segV;
            float y = v * height;
            for (int j = 0; j <= segU; ++j)
            {
                float u = (float)j / (float)segU;
                float horiz = -width * 0.5f + u * width;
                if (plane == 0)
                {
                    // 后墙：X 水平，法线 -Z（朝房间内/相机），切线 +X
                    AddVertex(horiz, y, 0.0f,  0.0f, 0.0f, -1.0f,  1.0f, 0.0f, 0.0f,  u, v);
                }
                else
                {
                    // 侧墙：Z 水平，法线 +X（朝房间内），切线 +Z
                    AddVertex(0.0f, y, horiz,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,  u, v);
                }
            }
        }

        const int rowStride = segU + 1;
        for (int i = 0; i < segV; ++i)
        {
            for (int j = 0; j < segU; ++j)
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
