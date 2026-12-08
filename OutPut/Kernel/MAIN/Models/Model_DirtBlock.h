#pragma once
// ========== 几何模型：泥土方块（Minecraft dirt block） ==========
// 1×1×1 立方体，六个面用同一小块贴图 —— 草方块图集里的"纯泥土"象限
// （u,v ∈ [0.5, 1.0]，也就是草方块底面用的那一格）。原版泥土方块六面都是同一张泥土纹，
// 所以这里不像草方块那样区分顶面/侧面/底面，六面直接取同一矩形。
//
// 局部坐标：x / z ∈ [-0.5, 0.5]，y ∈ [0, size]（底面在 y = 0），
// 这样实例位置 y = -0.7 时方块正好坐在草方块地面上（顶面 y = -0.7），和黄金方块同一套摆法。
#include "../Common.h"

namespace EnGine
{
    // 泥土方块：整块只用一个立方体，六面同贴图（泥土没有"顶面草皮"这回事）
    inline void GenerateDirtBlock
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float size = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        const float h = size * 0.5f;

        // 草方块图集的泥土象限（Common.h 里 g_grassTexture：256×256 四象限，右下 128×128 = 纯泥土，
        // 这块里又按 64px 分 2×2 小格、每格四周有 2px 暗边）。这里只取其中**一格**（128×128 的左上 64×64），
        // 才不会在面的中间露出一条十字接缝，暗边正好落在方块边上当描边 —— 和草皮顶面的取法一致。
        const float dirtU0 = 0.5f, dirtV0 = 0.5f, dirtU1 = 0.75f, dirtV1 = 0.75f;

        // 顶面 / 侧面 / 底面传同一块 UV
        AppendBoxAtlasUV(outVertices, outIndices,
                         Vec3(-h, 0.0f, -h), Vec3(h, size, h),
                         dirtU0, dirtV0, dirtU1, dirtV1,
                         dirtU0, dirtV0, dirtU1, dirtV1,
                         dirtU0, dirtV0, dirtU1, dirtV1);
    }
}
