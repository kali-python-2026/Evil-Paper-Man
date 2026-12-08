#pragma once
// ========== 几何模型：猪（MC 经典 4 腿方块猪，脚底 y = 0） ==========
// 与末影人/苦力怕同一套单位（1.0 = 1 个方块），按 MC 的 10×16×8 px 身体比例缩：
//   腿   0.000 → 0.375  截面 0.25 × 0.25（4 条，对角步态，四条腿共用一份几何）
//   躯干 0.375 → 0.875  宽 0.50 / 长 1.00（沿 Z 拉长，前后 z ∈ [-0.55, 0.45]）
//   头   0.438 → 0.938  0.50 见方，接在躯干前方 z ∈ [-1.05, -0.55]
//   耳   0.938 → 1.000  头顶两侧各一块 0.125 × 0.0625 × 0.15
//   尾   0.750 → 0.875  背后一个小方块
//   鼻   0.500 → 0.688  0.25 × 0.1875 × 0.075，从脸前再凸出 0.075
//
// 拆件思路和苦力怕一样：腿的枢轴放在髋（y = 0.375），躯干+头共用模型原点；
// 猪鼻子/眼睛因为要换颜色，单独拆成两份几何（各用一张贴图）。
#include "../Common.h"

namespace EnGine
{
    // ========== 躯干 + 头 + 耳朵 + 尾巴（枢轴 = 模型原点） ==========
    inline void GeneratePigBody
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * scale, y0 * scale, z0 * scale),
                      Vec3(x1 * scale, y1 * scale, z1 * scale));
        };

        Box(-0.250f, 0.375f, -0.550f, 0.250f, 0.875f, 0.450f);  // 躯干：宽 0.50 / 高 0.50 / 长 1.00
        Box(-0.250f, 0.438f, -1.050f, 0.250f, 0.938f, -0.550f);  // 头：0.50 见方，前方外伸 0.50
        Box(-0.250f, 0.938f, -0.850f, -0.125f, 1.000f, -0.700f);  // 左耳
        Box( 0.125f, 0.938f, -0.850f,  0.250f, 1.000f, -0.700f);  // 右耳
        Box(-0.063f, 0.750f,  0.450f,  0.063f, 0.875f,  0.563f);  // 尾巴（卷尾先用一个小方块近似）
    }

    // ========== 单条腿（枢轴 = 髋，局部 y ∈ [-0.375, 0]） ==========
    // 四条腿尺寸相同，一份几何实例化 4 次，靠 position/pitch 摆对角步
    inline void GeneratePigLeg
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * scale, y0 * scale, z0 * scale),
                      Vec3(x1 * scale, y1 * scale, z1 * scale));
        };

        Box(-0.125f, -0.375f, -0.125f, 0.125f, 0.0f, 0.125f);  // 横截面 0.25 × 0.25
    }

    // ========== 猪鼻子（从脸前凸出的一个小方块，单独一份几何好换"深粉"贴图） ==========
    inline void GeneratePigSnout
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * scale, y0 * scale, z0 * scale),
                      Vec3(x1 * scale, y1 * scale, z1 * scale));
        };

        // 脸面在 z = -1.050，鼻孔方块再往前凸 0.075
        Box(-0.125f, 0.500f, -1.125f, 0.125f, 0.688f, -1.050f);
    }

    // ========== 脸：两只眼（贴脸面）+ 两个鼻孔（贴鼻面），用深色贴图 ==========
    inline void GeneratePigFace
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * scale, y0 * scale, z0 * scale),
                      Vec3(x1 * scale, y1 * scale, z1 * scale));
        };

        const float fz0 = -1.058f, fz1 = -1.046f;   // 脸面 z = -1.050，往外凸一点防 z-fighting
        const float nz0 = -1.133f, nz1 = -1.121f;   // 鼻面 z = -1.125

        Box(-0.188f, 0.762f, fz0, -0.063f, 0.825f, fz1);   // 左眼 0.125 × 0.0625
        Box( 0.063f, 0.762f, fz0,  0.188f, 0.825f, fz1);   // 右眼
        Box(-0.063f, 0.563f, nz0, -0.016f, 0.625f, nz1);   // 左鼻孔
        Box( 0.016f, 0.563f, nz0,  0.063f, 0.625f, nz1);   // 右鼻孔
    }
}
