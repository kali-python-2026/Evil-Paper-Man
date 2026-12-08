#pragma once
// ========== 几何模型：球体（Icosphere 二十面体细分） ==========
// 本文件由 Common.h 拆分而来，可单独 #include；
// 依赖 Common.h 提供的 Vertex / Vec3 / float2 / Cross / Dot / Normalize。
#include "../Common.h"

namespace EnGine
{
    // ========== 几何：球体（经纬度网格，球面三角剖分） ==========
    // radius 半径；rings 纬度分段（南北极之间）；sectors 经度分段
    // Icosphere：正二十面体递归细分，新顶点投影到单位球面，三角形在球面上均匀分布
    // detail 为细分层级（0=20 面，每级 ×4）；避免经纬球极点顶点扎堆、三角挤压
    inline void GenerateSphere  // 生成球体
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float radius,
        int detail
    )
    {
        outVertices.clear();
        outIndices.clear();
        if (detail < 0) detail = 0;
        if (detail > 5) detail = 5;

        const float PI = 3.14159265358979f;
        const float phi = (1.0f + std::sqrt(5.0f)) / 2.0f;

        // 正二十面体 12 个顶点方向（黄金比例坐标），随后归一化到单位球
        std::vector<DirectX::XMFLOAT3> verts =
        {
            {-1.0f,  phi, 0.0f}, { 1.0f,  phi, 0.0f}, {-1.0f, -phi, 0.0f}, { 1.0f, -phi, 0.0f},
            { 0.0f, -1.0f,  phi}, { 0.0f,  1.0f,  phi}, { 0.0f, -1.0f, -phi}, { 0.0f,  1.0f, -phi},
            { phi, 0.0f, -1.0f}, { phi, 0.0f,  1.0f}, {-phi, 0.0f, -1.0f}, {-phi, 0.0f,  1.0f}
        };
        for (auto& d : verts)
        {
            float l = std::sqrt(d.x*d.x + d.y*d.y + d.z*d.z);
            d.x /= l; d.y /= l; d.z /= l;
        }

        // 二十面体 20 个三角面（朝外绕序）
        std::vector<uint32_t> tris =
        {
             0,11,5,  0,5,1,  0,1,7,  0,7,10, 0,10,11,
             1,5,9,   5,11,4, 11,10,2, 10,7,6,  7,1,8,
             3,9,4,   3,4,2,  3,2,6,  3,6,8,  3,8,9,
             4,9,5,   2,4,11, 6,2,10, 8,6,7,  9,8,1
        };

        // 递归细分：每条边中点归一化投影回球面；边缓存保证相邻三角共享中点
        for (int level = 0; level < detail; ++level)
        {
            std::map<std::pair<uint32_t, uint32_t>, uint32_t> midCache;
            auto midpoint = [&](uint32_t a, uint32_t b) -> uint32_t
            {
                uint32_t lo = std::min(a, b), hi = std::max(a, b);
                auto key = std::make_pair(lo, hi);
                auto it = midCache.find(key);
                if (it != midCache.end()) return it->second;

                DirectX::XMFLOAT3 m{
                    (verts[a].x + verts[b].x) * 0.5f,
                    (verts[a].y + verts[b].y) * 0.5f,
                    (verts[a].z + verts[b].z) * 0.5f };
                float l = std::sqrt(m.x*m.x + m.y*m.y + m.z*m.z);
                m.x /= l; m.y /= l; m.z /= l;
                verts.push_back(m);
                uint32_t mi = (uint32_t)verts.size() - 1;
                midCache[key] = mi;
                return mi;
            };

            std::vector<uint32_t> next;
            next.reserve(tris.size() * 4);
            for (size_t k = 0; k < tris.size(); k += 3)
            {
                uint32_t a = tris[k], b = tris[k+1], c = tris[k+2];
                uint32_t ab = midpoint(a, b);
                uint32_t bc = midpoint(b, c);
                uint32_t ca = midpoint(c, a);
                next.insert(next.end(), { a, ab, ca,  ab, b, bc,  ca, bc, c,  ab, bc, ca });
            }
            tris.swap(next);
        }

        // 转渲染顶点：法线=径向；切线沿经度(u)增大方向；UV 经纬度。
        // 接缝处理：按三角面输出独立顶点；跨 u=0/1 接缝的三角把偏小的 u +1 展开，
        // 使面内 UV 连续、不横穿整张贴图，消除经纬度接缝上的竖线。
        outVertices.clear();
        outIndices.clear();
        outVertices.reserve(tris.size());

        auto BuildVertex = [&](const DirectX::XMFLOAT3& d, float u, float v) -> Vertex
        {
            Vertex vx{};
            vx.pos[0] = radius * d.x;
            vx.pos[1] = radius * d.y;
            vx.pos[2] = radius * d.z;
            vx.normal[0] = d.x; vx.normal[1] = d.y; vx.normal[2] = d.z;

            DirectX::XMFLOAT3 up{ 0.0f, 1.0f, 0.0f };
            if (std::fabs(d.y) > 0.99f) up = { 1.0f, 0.0f, 0.0f };
            // 切线 = N × up，沿经度 u 增大方向（与 UV 的 u 向对齐，保证 TBN 手性一致）
            float tx = d.y*up.z - d.z*up.y;
            float ty = d.z*up.x - d.x*up.z;
            float tz = d.x*up.y - d.y*up.x;
            float tl = std::sqrt(tx*tx + ty*ty + tz*tz);
            if (tl > 1e-6f) { tx/=tl; ty/=tl; tz/=tl; }
            vx.tangent[0] = tx; vx.tangent[1] = ty; vx.tangent[2] = tz;

            vx.uv[0] = u; vx.uv[1] = v;
            return vx;
        };

        for (size_t k = 0; k < tris.size(); k += 3)
        {
            uint32_t ia = tris[k], ib = tris[k+1], ic = tris[k+2];

            auto uvFor = [&](uint32_t idx, float& u, float& v)
            {
                const DirectX::XMFLOAT3& d = verts[idx];
                u = std::atan2(d.z, d.x) / (2.0f*PI) + 0.5f;
                float ny = std::clamp(d.y, -1.0f, 1.0f);
                v = std::asin(ny) / PI + 0.5f;
            };
            float ua, va, ub, vb, uc, vc;
            uvFor(ia, ua, va); uvFor(ib, ub, vb); uvFor(ic, uc, vc);

            // 跨缝：三顶点 u 跨度 > 0.5 视为跨过 u=0/1，把小于 0.5 的 u +1 展开到连续区间
            float umax = std::max({ ua, ub, uc });
            float umin = std::min({ ua, ub, uc });
            if (umax - umin > 0.5f)
            {
                if (ua < 0.5f) ua += 1.0f;
                if (ub < 0.5f) ub += 1.0f;
                if (uc < 0.5f) uc += 1.0f;
            }

            uint32_t base = (uint32_t)outVertices.size();
            outVertices.push_back(BuildVertex(verts[ia], ua, va));
            outVertices.push_back(BuildVertex(verts[ib], ub, vb));
            outVertices.push_back(BuildVertex(verts[ic], uc, vc));
            outIndices.insert(outIndices.end(), { base, base+1, base+2 });
        }
    }
}
