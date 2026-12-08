#pragma once
// ========== 几何模型：天空穹顶（巨大球壳，从内部看 → 渐变色天空） ==========
// 场景原来只 clear 成一个暗灰，拉到远处就看到一块浮在黑色虚空里的草地方板。
// 这里加一层"永远在最后面"的球：半径很大、中心在世界原点，相机（最远 45）永远在球内，
// 于是球内壁（朝里的一面）就成了天空。颜色不由光照算，而是按"视线方向"查一条竖直渐变：
// 天顶深蓝 → 地平线接近白色 → 地平线以下为暗灰（模拟远处地面/雾）。
//
// 为什么用球而不是方盒：方盒的面是平的，同一个面上"视线方向的仰角"几乎不变，
// 渐变会变成几块死板色块；球的法向连续，仰角随像素平滑变化，渐变才顺。
//
// 半径 / 近远裁剪：主 pass 的 far 平面已从 100 抬到 400，球半径 150，
// 相机最远 45 → 最远片元约 195，仍在 far 内，不会出现被裁掉的空洞。
#include "../Common.h"

namespace EnGine
{
    inline void GenerateSkyDome
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float radius = 150.0f,   // 球半径
        int   segments = 48,     // 经度分段
        int   rings = 24         // 纬度分段
    )
    {
        outVertices.clear();
        outIndices.clear();

        outVertices.reserve((size_t)(rings + 1) * (segments + 1));
        outIndices.reserve((size_t)rings * segments * 6);

        const float PI_F = 3.14159265358979f;

        for (int r = 0; r <= rings; ++r)
        {
            const float v   = (float)r / (float)rings;            // 0..1 从下到上
            const float lat = (v - 0.5f) * PI_F;                  // -90°..+90°
            const float cy  = std::sin(lat);
            const float cr  = std::cos(lat);

            for (int s = 0; s <= segments; ++s)
            {
                const float u   = (float)s / (float)segments;     // 0..1 绕一圈
                const float lon = u * 2.0f * PI_F;

                Vertex vert{};
                const float nx = cr * std::sin(lon);
                const float ny = cy;
                const float nz = cr * std::cos(lon);

                vert.pos[0] = nx * radius;
                vert.pos[1] = ny * radius;
                vert.pos[2] = nz * radius;

                // 法线朝内（球心方向）：从球内看这才是"正面"，光照不参与计算，只为结构完整
                vert.normal[0] = -nx;
                vert.normal[1] = -ny;
                vert.normal[2] = -nz;

                // 切线沿经线方向（水平），同样只为结构完整
                vert.tangent[0] = std::cos(lon);
                vert.tangent[1] = 0.0f;
                vert.tangent[2] = -std::sin(lon);

                vert.uv[0] = u;
                vert.uv[1] = 1.0f - v;
                outVertices.push_back(vert);
            }
        }

        // 两行之间拼四边形（管线 cull_mode = NONE，绕序不影响可见性）
        const int stride = segments + 1;
        for (int r = 0; r < rings; ++r)
        {
            for (int s = 0; s < segments; ++s)
            {
                const uint32_t a = (uint32_t)(r * stride + s);
                const uint32_t b = (uint32_t)(r * stride + s + 1);
                const uint32_t c = (uint32_t)((r + 1) * stride + s + 1);
                const uint32_t d = (uint32_t)((r + 1) * stride + s);

                outIndices.push_back(a); outIndices.push_back(d); outIndices.push_back(c);
                outIndices.push_back(a); outIndices.push_back(c); outIndices.push_back(b);
            }
        }
    }
}
