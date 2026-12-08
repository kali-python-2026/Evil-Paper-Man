#pragma once
// ========== 几何模型：控制点探针（1×1 方片，形状由片元里的控制点透视投影现画） ==========
// 和纸片人（material 10）同一条公告板路线，只换片元：material 11 拿 10 个控制点
// （脸方片 4 角 + 两只眼三角各 3 点）做真透视投影，所以这里同样不存任何形状。
//
// 局部坐标：x ∈ [-0.5, 0.5]、y ∈ [-0.5, 0.5]、z = 0 —— 是**正方形**，不是纸片人的 0.5:1 竖条。
// 这一点很关键：方片是 1:1，uv 均匀映射到 p ∈ [-0.5, 0.5]^2，画面里的距离场圆点才不会被压成椭圆。
// uv：u = x + 0.5，v = y + 0.5（v=0 在底边），片元里 p = uv - 0.5 直接就是平面坐标。
//
// 顶点着色器仍靠 xExtra.w = 1 把它转成"永远正对相机"的公告板（见 vertex.hlsl 的 vs_main）。
#include "../Common.h"

namespace EnGine
{
    inline void GenerateTriProbe
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices
    )
    {
        outVertices.clear();
        outIndices.clear();

        const float hw = 0.5f;   // 半宽 / 半高：1×1 的正方片，实例 scale 就是边长

        outVertices.reserve(4);
        outIndices.reserve(6);

        auto Push = [&](float x, float y, float u, float v) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = x; vert.pos[1] = y; vert.pos[2] = 0.0f;
            vert.normal[0] = 0.0f; vert.normal[1] = 0.0f; vert.normal[2] = -1.0f;
            vert.tangent[0] = 1.0f; vert.tangent[1] = 0.0f; vert.tangent[2] = 0.0f;
            vert.uv[0] = u;
            vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        const uint32_t a = Push(-hw, -hw, 0.0f, 0.0f);   // 左下
        const uint32_t b = Push( hw, -hw, 1.0f, 0.0f);   // 右下
        const uint32_t c = Push( hw,  hw, 1.0f, 1.0f);   // 右上
        const uint32_t d = Push(-hw,  hw, 0.0f, 1.0f);   // 左上

        outIndices.insert(outIndices.end(), { a, b, c });
        outIndices.insert(outIndices.end(), { a, c, d });
    }
}
