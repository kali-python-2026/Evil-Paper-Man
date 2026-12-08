#pragma once
// ========== 几何模型：苦力怕（4 条腿的方块怪，脚底 y = 0） ==========
// 与末影人同一套单位（1.0 = 1 个方块），按 MC 比例缩：
//   腿   0.000 → 0.375  截面 0.25 × 0.25（4 条，对角步态）
//   躯干 0.375 → 1.125  宽 0.50 / 深 0.25
//   头   1.125 → 1.625  0.50 见方的方块（比躯干深，前后各凸出 0.125）
//   脸   贴在头 -Z 面：两条眼睛板 + 皱眉嘴板（三块）
//
// 拆分方式和末影人一致：腿的枢轴放在髋（y = 0.375），躯干+头共用模型原点，
// 这样实例自带的 pitch 就是绕髋摆动，走路动作直接复用 Demo 里的步态驱动。
#include "../Common.h"

namespace EnGine
{
    // ========== 躯干 + 头（枢轴 = 模型原点） ==========
    inline void GenerateCreeperBody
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

        Box(-0.25f, 0.375f, -0.125f, 0.25f, 1.125f, 0.125f);  // 躯干 0.50 × 0.75 × 0.25
        Box(-0.25f, 1.125f, -0.250f, 0.25f, 1.625f, 0.250f);  // 头   0.50 × 0.50 × 0.50
    }

    // ========== 单条腿（枢轴 = 髋，局部 y ∈ [-0.375, 0]） ==========
    // 四条腿尺寸完全一样，只是一份几何实例化 4 次，靠 position/pitch 摆出对角步
    inline void GenerateCreeperLeg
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

    // ========== 脸：两眼光板 + 皱眉嘴（三块），贴在头前 -Z 面外 0.001~0.008 ==========
    // 用独立几何 + 独立深灰贴图，避免和"一整张皮肤贴图"抢 UV
    inline void GenerateCreeperFace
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

        const float z0 = -0.258f, z1 = -0.249f;   // 头面在 z = -0.250，往外凸一点防 z-fighting

        // ========== MC 原版 8×8 脸像素图 ==========
        // 直接从 creeper.png（1.20.1 的 64×32 皮肤）的 (8,8)-(15,15) 脸区块逐像素读出来的，
        // '#' = 近黑（(r+g+b) < 200），'.' = 皮肤；这才是原版那张脸：
        //   两行空 → 2×2 双眼 → 2×2 鼻梁 → 4×2 嘴 → 嘴底只剩左右两根 1px 立柱
        static const char* kFaceMap[8] =
        {
            "........",
            "........",
            ".##..##.",
            ".##..##.",
            "...##...",
            "..####..",
            "..####..",
            "..#..#..",
        };

        // 8px 铺满 0.5 见方的头：1 px = 0.0625；行 0 在头顶 y = 1.625，列 0 在 x = -0.25
        const float PX = 0.0625f;
        const float X0 = -0.25f;
        const float YT = 1.625f;

        // 逐行扫描，把同一行里连续的黑像素合成一块板（8 块板 = 20 个黑像素，几何更省）
        for (int r = 0; r < 8; ++r)
        {
            int c = 0;
            while (c < 8)
            {
                if (kFaceMap[r][c] != '#') { ++c; continue; }

                int end = c;
                while (end + 1 < 8 && kFaceMap[r][end + 1] == '#') ++end;

                const float xL = X0 + (float)c * PX;
                const float xR = X0 + (float)(end + 1) * PX;
                const float yT = YT - (float)r * PX;
                const float yB = YT - (float)(r + 1) * PX;

                Box(xL, yB, z0, xR, yT, z1);

                c = end + 1;
            }
        }
    }
}
