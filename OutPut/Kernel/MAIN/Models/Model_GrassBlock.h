#pragma once
// ========== 几何模型：草方块地面（Minecraft 风格 grass block） ==========
// 本文件替换原来的 Model_Floor.h：把地板做成一块块 1×1×1 的草方块，
// 顶面是草皮、侧面是"泥土 + 顶部草皮垂边"、底面是纯泥土。
//
// 贴图约定（配合 Common.h 里程序生成的 g_grassTexture，64×64 四象限图集）：
//   u ∈ [0.0, 0.5] , v ∈ [0.0, 0.5]  →  草皮顶面（绿色斑驳）
//   u ∈ [0.5, 1.0] , v ∈ [0.0, 0.5]  →  侧面（泥土 + 顶部草皮垂边）
//   u ∈ [0.5, 1.0] , v ∈ [0.5, 1.0]  →  纯泥土（底面）
//
// 局部坐标：每块方块 y ∈ [-1, 0]，便于实例位置 y = -0.7 时顶面正好落在 -0.7
// （和原来的平面地板同高，末影人、其他物体的站位不用改）。
#include "../Common.h"

namespace EnGine
{
    // ========== 面掩码：给"邻居剔除"用 ==========
    // 每个 bit 对应立方体的一个面，AppendBoxAtlasUV 按掩码决定这一面要不要生成。
    // 世界地面是整片满格铺开的，任何一格的侧面都被左右前后那一格挡死 → 只保留"外面没有邻居"的那几面。
    inline constexpr uint8_t kFacePX = 1u << 0;   // +X
    inline constexpr uint8_t kFaceNX = 1u << 1;   // -X
    inline constexpr uint8_t kFacePY = 1u << 2;   // +Y（顶面）
    inline constexpr uint8_t kFaceNY = 1u << 3;   // -Y（底面）
    inline constexpr uint8_t kFacePZ = 1u << 4;   // +Z
    inline constexpr uint8_t kFaceNZ = 1u << 5;   // -Z
    inline constexpr uint8_t kFaceAll   = 0x3Fu;                       // 六面全要
    inline constexpr uint8_t kFaceSides = kFacePX | kFaceNX | kFacePZ | kFaceNZ;  // 四个侧面
    inline constexpr uint8_t kFaceNoTop = kFaceAll & ~kFacePY;         // 六面除顶面

    // ========== 带图集 UV 的立方体：6 个面各取图集里的一块子矩形 ==========
    // topRect / sideRect / bottomRect：每个矩形是 {u0, v0, u1, v1}
    inline void AppendBoxAtlasUV
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        const Vec3& mn,
        const Vec3& mx,
        float topU0, float topV0, float topU1, float topV1,
        float sideU0, float sideV0, float sideU1, float sideV1,
        float botU0, float botV0, float botU1, float botV1,
        bool skipTop = false,       // true：跳过 +Y 顶面（世界地面另外用一整张无缝贴图铺，避免两层 z 打架）
        uint8_t faceMask = kFaceAll // 只生成掩码里置位的面（邻居剔除用；默认六面全出）
    )
    {
        const Vec3 center((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f, (mn.z + mx.z) * 0.5f);
        const Vec3 half((mx.x - mn.x) * 0.5f, (mx.y - mn.y) * 0.5f, (mx.z - mn.z) * 0.5f);

        // face：n 面法线，t 面内主方向，uv 该面的图集矩形 {u0,v0,u1,v1}，bit 该面的掩码位
        struct Face { Vec3 n; Vec3 t; float u[4]; uint8_t bit; };
        const Face faces[6] =
        {
            { Vec3( 1.0f,  0.0f,  0.0f), Vec3(0.0f, 1.0f, 0.0f), { sideU0, sideV0, sideU1, sideV1 }, kFacePX }, // +X
            { Vec3(-1.0f,  0.0f,  0.0f), Vec3(0.0f, 1.0f, 0.0f), { sideU0, sideV0, sideU1, sideV1 }, kFaceNX }, // -X
            { Vec3( 0.0f,  1.0f,  0.0f), Vec3(1.0f, 0.0f, 0.0f), { topU0,  topV0,  topU1,  topV1  }, kFacePY }, // +Y（草皮）
            { Vec3( 0.0f, -1.0f,  0.0f), Vec3(1.0f, 0.0f, 0.0f), { botU0,  botV0,  botU1,  botV1  }, kFaceNY }, // -Y（泥土）
            { Vec3( 0.0f,  0.0f,  1.0f), Vec3(1.0f, 0.0f, 0.0f), { sideU0, sideV0, sideU1, sideV1 }, kFacePZ }, // +Z
            { Vec3( 0.0f,  0.0f, -1.0f), Vec3(1.0f, 0.0f, 0.0f), { sideU0, sideV0, sideU1, sideV1 }, kFaceNZ }, // -Z
        };

        for (const Face& f : faces)
        {
            if (skipTop && f.n.y > 0.5f) continue;
            if ((faceMask & f.bit) == 0u) continue;     // 邻居挡住了 / 调用方不要这一面

            const Vec3 bt = Cross(f.n, f.t);

            const float dn = std::fabs(f.n.x) * half.x + std::fabs(f.n.y) * half.y + std::fabs(f.n.z) * half.z;
            const Vec3 fc(center.x + f.n.x * dn, center.y + f.n.y * dn, center.z + f.n.z * dn);

            const float et = std::fabs(f.t.x) * half.x + std::fabs(f.t.y) * half.y + std::fabs(f.t.z) * half.z;
            const float eb = std::fabs(bt.x) * half.x + std::fabs(bt.y) * half.y + std::fabs(bt.z) * half.z;

            const Vec3 p00(fc.x - f.t.x * et - bt.x * eb, fc.y - f.t.y * et - bt.y * eb, fc.z - f.t.z * et - bt.z * eb);
            const Vec3 p10(fc.x + f.t.x * et - bt.x * eb, fc.y + f.t.y * et - bt.y * eb, fc.z + f.t.z * et - bt.z * eb);
            const Vec3 p11(fc.x + f.t.x * et + bt.x * eb, fc.y + f.t.y * et + bt.y * eb, fc.z + f.t.z * et + bt.z * eb);
            const Vec3 p01(fc.x - f.t.x * et + bt.x * eb, fc.y - f.t.y * et + bt.y * eb, fc.z - f.t.z * et + bt.z * eb);

            auto Push = [&](const Vec3& p, float su, float sv) -> uint32_t
            {
                Vertex vert{};
                vert.pos[0] = p.x; vert.pos[1] = p.y; vert.pos[2] = p.z;
                vert.normal[0] = f.n.x; vert.normal[1] = f.n.y; vert.normal[2] = f.n.z;
                vert.tangent[0] = f.t.x; vert.tangent[1] = f.t.y; vert.tangent[2] = f.t.z;
                vert.uv[0] = f.u[0] + (f.u[2] - f.u[0]) * su;
                vert.uv[1] = f.u[1] + (f.u[3] - f.u[1]) * sv;
                outVertices.push_back(vert);
                return (uint32_t)outVertices.size() - 1;
            };

            const uint32_t i00 = Push(p00, 0.0f, 0.0f);
            const uint32_t i10 = Push(p10, 1.0f, 0.0f);
            const uint32_t i11 = Push(p11, 1.0f, 1.0f);
            const uint32_t i01 = Push(p01, 0.0f, 1.0f);

            outIndices.insert(outIndices.end(), { i00, i10, i11 });
            outIndices.insert(outIndices.end(), { i00, i11, i01 });
        }
    }

    // ========== 地面顶面四边形：世界坐标 UV，配合整张无缝贴图平铺 ==========
    // 只铺 1 格（x0..x1, z0..z1, 高度 y），UV 直接取世界坐标除以 uvScale，
    // 采样器用 REPEAT，所以整片草地是一张连续纹理，不是每格复读一小块。
    inline void AppendGroundQuad
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float x0, float z0, float x1, float z1,
        float y, float uvScale)
    {
        const Vec3 n(0.0f, 1.0f, 0.0f);
        const Vec3 tang(1.0f, 0.0f, 0.0f);

        auto Push = [&](float px, float pz) -> uint32_t
        {
            Vertex vert{};
            vert.pos[0] = px; vert.pos[1] = y; vert.pos[2] = pz;
            vert.normal[0] = n.x; vert.normal[1] = n.y; vert.normal[2] = n.z;
            vert.tangent[0] = tang.x; vert.tangent[1] = tang.y; vert.tangent[2] = tang.z;
            vert.uv[0] = px * uvScale;
            vert.uv[1] = pz * uvScale;
            outVertices.push_back(vert);
            return (uint32_t)outVertices.size() - 1;
        };

        // 和立方体 +Y 面同一套绕序（法线朝上、正面朝 +Y）
        const uint32_t i00 = Push(x0, z1);
        const uint32_t i10 = Push(x1, z1);
        const uint32_t i11 = Push(x1, z0);
        const uint32_t i01 = Push(x0, z0);

        outIndices.insert(outIndices.end(), { i00, i10, i11 });
        outIndices.insert(outIndices.end(), { i00, i11, i01 });
    }

    // ========== 几何：草方块地面 ==========
    // blocksX / blocksZ：横向、纵向各多少块（默认 9×9 = 81 块，覆盖 9×9 单位）
    // blockSize：单块边长（1.0 = 一个标准方块）
    // 顶面在 y = 0，块体向下延伸 blockSize
    inline void GenerateGrassField
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        float blocksX = 9.0f,
        float blocksZ = 9.0f,
        float blockSize = 1.0f)
    {
        outVertices.clear();
        outIndices.clear();

        const int nx = (int)blocksX;
        const int nz = (int)blocksZ;
        const float halfX = nx * blockSize * 0.5f;
        const float halfZ = nz * blockSize * 0.5f;

        // 图集四象限（见文件头注释）
        const float topU0 = 0.0f, topV0 = 0.0f, topU1 = 0.5f, topV1 = 0.5f;
        const float sideU0 = 0.5f, sideV0 = 0.0f, sideU1 = 1.0f, sideV1 = 0.5f;
        const float botU0 = 0.5f, botV0 = 0.5f, botU1 = 1.0f, botV1 = 1.0f;

        outVertices.reserve((size_t)nx * nz * 24);
        outIndices.reserve((size_t)nx * nz * 36);

        for (int iz = 0; iz < nz; ++iz)
        {
            for (int ix = 0; ix < nx; ++ix)
            {
                const float x0 = -halfX + ix * blockSize;
                const float x1 = x0 + blockSize;
                const float z0 = -halfZ + iz * blockSize;
                const float z1 = z0 + blockSize;

                // 每块单独一个小立方体：顶面 y=0，底面 y=-blockSize
                // 草皮顶面：在草皮象限内取 4 个不同的 16×16 小格，让每块草方块的草纹不完全一样
                const float gpU = (float)((ix + 2 * iz) % 2) * 0.25f;
                const float gpV = (float)((iz + 2 * ix) % 2) * 0.25f;

                AppendBoxAtlasUV(outVertices, outIndices,
                                 Vec3(x0, -blockSize, z0),
                                 Vec3(x1, 0.0f, z1),
                                 topU0 + gpU, topV0 + gpV, topU0 + gpU + 0.25f, topV0 + gpV + 0.25f,
                                 sideU0, sideV0, sideU1, sideV1,
                                 botU0, botV0, botU1, botV1);
            }
        }
    }
}
