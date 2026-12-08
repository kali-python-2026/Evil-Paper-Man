#pragma once
// ========== 几何模型：闭合三棱柱（前片 + 后片 + 三侧壁） ==========
// 本文件由 Common.h 拆分而来，可单独 #include；
// 依赖 Common.h 提供的 Vertex / Vec3 / float2 / Cross / Dot / Normalize。
#include "../Common.h"

namespace EnGine
{
    // ========== 几何：闭合三棱柱（前片 + 后片 + 三侧壁） ==========
    // thickness：整体厚度，示例传入 0.6f
    inline void GenerateThickTriangle(
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float thickness)
    {
        outVertices.clear();
        outIndices.clear();

        // 正面（法线朝 -z、朝向相机）在近侧 z = -halfThick；
        // 背面（法线朝 +z）在远侧 z = +halfThick
        const float halfThick = thickness * 0.5f;
        Vec3 p0(1.0f, 0.0f, -halfThick);
        Vec3 p1(-1.0f, 0.0f, -halfThick);
        Vec3 p2(0.0f, 1.0f, -halfThick);

        Vec3 p3(1.0f, 0.0f, +halfThick);
        Vec3 p4(-1.0f, 0.0f, +halfThick);
        Vec3 p5(0.0f, 1.0f, +halfThick);

        // 添加一个三角形的 3 个顶点，自动按两条边求面法线与面切线
        auto AddTri = [&](Vec3 a, Vec3 b, Vec3 c, float2 uv0, float2 uv1, float2 uv2)
            {
                Vec3 e1 = b - a;
                Vec3 e2 = c - a;
                Vec3 n = Normalize(Cross(e1, e2));

                // 切线：把 e1 投影到法线的垂直平面，作为该面的切线方向
                float proj1 = Dot(e1, n);
                Vec3 t(e1.x - n.x * proj1, e1.y - n.y * proj1, e1.z - n.z * proj1);
                if (std::sqrt(Dot(t, t)) < 1e-6f)
                {
                    float proj2 = Dot(e2, n);
                    t = Vec3(e2.x - n.x * proj2, e2.y - n.y * proj2, e2.z - n.z * proj2);
                }
                t = Normalize(t);

                Vertex v0{};
                v0.pos[0] = a.x; v0.pos[1] = a.y; v0.pos[2] = a.z;
                v0.normal[0] = n.x; v0.normal[1] = n.y; v0.normal[2] = n.z;
                v0.tangent[0] = t.x; v0.tangent[1] = t.y; v0.tangent[2] = t.z;
                v0.uv[0] = uv0.x; v0.uv[1] = uv0.y;
                outVertices.push_back(v0);

                Vertex v1{};
                v1.pos[0] = b.x; v1.pos[1] = b.y; v1.pos[2] = b.z;
                v1.normal[0] = n.x; v1.normal[1] = n.y; v1.normal[2] = n.z;
                v1.tangent[0] = t.x; v1.tangent[1] = t.y; v1.tangent[2] = t.z;
                v1.uv[0] = uv1.x; v1.uv[1] = uv1.y;
                outVertices.push_back(v1);

                Vertex v2{};
                v2.pos[0] = c.x; v2.pos[1] = c.y; v2.pos[2] = c.z;
                v2.normal[0] = n.x; v2.normal[1] = n.y; v2.normal[2] = n.z;
                v2.tangent[0] = t.x; v2.tangent[1] = t.y; v2.tangent[2] = t.z;
                v2.uv[0] = uv2.x; v2.uv[1] = uv2.y;
                outVertices.push_back(v2);

                uint32_t i0 = (uint32_t)outVertices.size() - 3;
                uint32_t i1 = (uint32_t)outVertices.size() - 2;
                uint32_t i2 = (uint32_t)outVertices.size() - 1;
                outIndices.insert(outIndices.end(), { i0, i1, i2 });
            };

        // ① 正面
        AddTri(p0, p1, p2, { 0,0 }, { 1,0 }, { 0.5f,1 });

        // ② 背面（z=-halfThick 平面，顶点反向，法线朝 +z，背离相机）
        AddTri(p3, p5, p4, { 0,0 }, { 0.5f,1 }, { 1,0 });

        // ③ 侧壁1：p0-p1-p4-p3
        AddTri(p0, p1, p4, { 0,0 }, { 1,0 }, { 1,1 });
        AddTri(p0, p4, p3, { 0,0 }, { 1,1 }, { 0,1 });

        // ④ 侧壁2：p1-p2-p5-p4
        AddTri(p1, p2, p5, { 0,0 }, { 1,0 }, { 1,1 });
        AddTri(p1, p5, p4, { 0,0 }, { 1,1 }, { 0,1 });

        // ⑤ 侧壁3：p2-p0-p3-p5
        AddTri(p2, p0, p3, { 0,0 }, { 1,0 }, { 1,1 });
        AddTri(p2, p3, p5, { 0,0 }, { 1,1 }, { 0,1 });
    }
}
