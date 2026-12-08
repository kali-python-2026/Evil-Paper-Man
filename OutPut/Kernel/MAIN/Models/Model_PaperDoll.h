#pragma once
// ========== 几何模型：纸片人（单位方片，像素着色器里用 SDF 现画） ==========
// 和别的模型最大的不同：这块方片**不存任何形状信息**，只有 4 个顶点，uv 是唯一的输入。
// 真正的"画"发生在 ps_main 的 material==10 分支里：用距离场拼出正面 / 侧面 / 背面三套纸片人，
// 所以没有贴图、没有骨骼、没有蒙皮，改一个半径数字就是换一套身材。
//
// 局部坐标：x ∈ [-0.5, 0.5]（宽高比 0.5），y ∈ [0, 1]（脚在 y=0，头顶在 y=1），z = 0。
// uv：u = x + 0.5，v = y（v=0 在脚底，和 SDF 的"身高单位"直接对应，不用再翻）。
//
// 顶点着色器里靠 xExtra.w = 1 把这块方片转成"永远正对相机"的公告板（见 vertex.hlsl 的 vs_main），
// 所以它不需要交叉面片，也不会从侧面看到一条线。
#include "../Common.h"

namespace EnGine
{
    inline void GeneratePaperDoll
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices
    )
    {
        outVertices.clear();
        outIndices.clear();

        // 高度 1、宽度 2/3 的一块方片：实例 scale 直接就是"身高的米数"
        // 宽高比必须等于图集格子宽高比（384:576 = 2:3），否则贴上去会被横向压扁 25%
        const float hw = 1.0f / 3.0f;

        outVertices.reserve(4);
        outIndices.reserve(6);

        auto Push = [&](float x, float y, float u, float v) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = x; vert.pos[1] = y; vert.pos[2] = 0.0f;
            // 法线朝 -Z（角色面向的方向）：公告板反正面对相机，光照在片元里自己算，这里只要别是零向量
            vert.normal[0] = 0.0f; vert.normal[1] = 0.0f; vert.normal[2] = -1.0f;
            vert.tangent[0] = 1.0f; vert.tangent[1] = 0.0f; vert.tangent[2] = 0.0f;
            vert.uv[0] = u;
            vert.uv[1] = v;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        const uint32_t a = Push(-hw, 0.0f, 0.0f, 0.0f);   // 左下
        const uint32_t b = Push( hw, 0.0f, 1.0f, 0.0f);   // 右下
        const uint32_t c = Push( hw, 1.0f, 1.0f, 1.0f);   // 右上
        const uint32_t d = Push(-hw, 1.0f, 0.0f, 1.0f);   // 左上

        outIndices.insert(outIndices.end(), { a, b, c });
        outIndices.insert(outIndices.end(), { a, c, d });
    }
}
