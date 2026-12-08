#pragma once
// ========== 几何模型：雷龙（Brontosaurus，方块方舟 PixARK 风格的方块化长颈龙） ==========
// 造型要点全用方块拼：
//   - 又长又粗的躯干，背上有一道隆起（脊背）
//   - 三段式长脖子往上斜着伸出去，末端是小脑袋 + 钝吻 + 头顶鼓包
//   - 四段式长尾巴，一路往地面收细
//   - 四条柱子腿，膝部略粗，脚尖贴地
// 朝向和猪 / 苦力怕 / 骇鸟一致：头朝 -Z，脚底 y = 0。
//
// ★ 为了做待机动画，模型被拆成 5 份，每份**围绕自己的枢轴**建坐标（枢轴 = 局部原点）：
//   GenerateBrontoBody   枢轴 = 脚底 (0, 0, 0)           —— 躯干（呼吸时整体轻微下沉）
//   GenerateBrontoNeck   枢轴 = 脖子根 (0, 2.45, -2.20)   —— 脖子 + 头 + 吻 + 下颌（低头吃草 / 抬头）
//   GenerateBrontoFace   枢轴同脖子根                     —— 眼睛 + 鼻孔（永远跟着脖子走）
//   GenerateBrontoTail   枢轴 = 尾根 (0, 2.30, 2.05)      —— 四段尾巴（左右甩）
//   GenerateBrontoLeg    枢轴 = 髋 (0, 0, 0)             —— 单条腿，往下到 y = -1.55
// 实例的世界位置 = 身体底座 + 枢轴 * scale，pitch/yaw 就是绕该枢轴转 —— 和骇鸟的腿、喙同一套做法。
//
// 整体尺寸（scale = 1）：高 4.6，从吻到尾巴尖约 9.7 —— 比猪大 10 倍。
#include "../Common.h"
#include "Model_Enderman.h"   // AppendBox

namespace EnGine
{
    // 躯干：只有主体 / 背脊 / 前胸 / 胸前垂肉 / 臀（脖子、头、尾巴都拆出去了）
    inline void GenerateBrontoBody
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        const float s = scale;
        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * s, y0 * s, z0 * s), Vec3(x1 * s, y1 * s, z1 * s));
        };

        Box(-0.95f, 1.55f, -1.50f,  0.95f, 2.95f,  1.60f);   // 主体
        Box(-0.80f, 2.95f, -1.20f,  0.80f, 3.35f,  1.35f);   // 背脊隆起
        Box(-0.85f, 1.50f, -2.20f,  0.85f, 2.70f, -1.50f);   // 前胸（接脖子）
        Box(-0.82f, 1.45f, -2.45f,  0.82f, 2.05f, -2.20f);   // 胸前下垂的肉
        Box(-0.80f, 1.60f,  1.60f,  0.80f, 2.60f,  2.05f);   // 臀（接尾巴）
    }

    // 脖子 + 头：枢轴 = 脖子根 (0, 2.45, -2.20)，下面所有坐标都已减去这个偏移
    inline void GenerateBrontoNeck
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        const float s = scale;
        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * s, y0 * s, z0 * s), Vec3(x1 * s, y1 * s, z1 * s));
        };

        // ---- 脖子三段往上斜，越往上越细 ----
        Box(-0.45f, 0.00f, -0.50f,  0.45f, 0.70f,  0.05f);
        Box(-0.38f, 0.50f, -1.00f,  0.38f, 1.25f, -0.45f);
        Box(-0.32f, 1.05f, -1.40f,  0.32f, 1.70f, -0.90f);
        // ---- 头 + 钝吻 + 吻上缘小包 + 头顶鼓包 + 下颌 ----
        Box(-0.36f, 1.50f, -2.15f,  0.36f, 2.00f, -1.35f);
        Box(-0.26f, 1.50f, -2.50f,  0.26f, 1.75f, -2.15f);
        Box(-0.22f, 1.75f, -2.42f,  0.22f, 1.89f, -2.16f);
        Box(-0.20f, 2.00f, -2.00f,  0.20f, 2.15f, -1.50f);
        Box(-0.28f, 1.38f, -2.10f,  0.28f, 1.51f, -1.40f);
    }

    // 眼睛 + 鼻孔：枢轴同脖子根 —— 跟着脖子一起低头/抬头，永远贴在脸上
    inline void GenerateBrontoFace
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        const float s = scale;
        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * s, y0 * s, z0 * s), Vec3(x1 * s, y1 * s, z1 * s));
        };

        // 眼睛：头侧面 x = ±0.36，往外凸 1.5cm 防 z-fighting
        Box(-0.375f, 1.71f, -1.82f, -0.360f, 1.85f, -1.66f);
        Box( 0.360f, 1.71f, -1.82f,  0.375f, 1.85f, -1.66f);
        // 鼻孔：吻部侧面靠前
        Box(-0.265f, 1.57f, -2.42f, -0.252f, 1.62f, -2.32f);
        Box( 0.252f, 1.57f, -2.42f,  0.265f, 1.62f, -2.32f);
    }

    // 尾巴：枢轴 = 尾根 (0, 2.30, 2.05)，四段一路收细、往下垂到地面附近
    inline void GenerateBrontoTail
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        const float s = scale;
        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * s, y0 * s, z0 * s), Vec3(x1 * s, y1 * s, z1 * s));
        };

        Box(-0.60f, -0.35f, 0.00f,  0.60f, 0.40f, 0.85f);
        Box(-0.45f, -0.50f, 0.85f,  0.45f, 0.15f, 1.70f);
        Box(-0.30f, -0.65f, 1.70f,  0.30f, -0.10f, 2.50f);
        Box(-0.16f, -0.80f, 2.50f,  0.16f, -0.30f, 3.15f);
    }

    // 单条腿：枢轴 = 髋（局部原点），往下延伸到 y = -1.55 的脚底
    // 四条腿共用这一份几何，实例位置 = 身体底座 + (±x, 1.55*scale, z)
    inline void GenerateBrontoLeg
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float scale = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();
        const float s = scale;
        auto Box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
        {
            AppendBox(outVertices, outIndices,
                      Vec3(x0 * s, y0 * s, z0 * s), Vec3(x1 * s, y1 * s, z1 * s));
        };

        Box(-0.34f, -0.75f, -0.50f,  0.34f,  0.02f,  0.42f);   // 大腿（根部粗）
        Box(-0.27f, -1.32f, -0.40f,  0.27f, -0.70f,  0.34f);   // 小腿
        Box(-0.33f, -1.55f, -0.55f,  0.33f, -1.28f,  0.45f);   // 脚掌
        Box(-0.30f, -1.55f, -0.78f,  0.30f, -1.38f, -0.50f);   // 前脚趾
    }
}
