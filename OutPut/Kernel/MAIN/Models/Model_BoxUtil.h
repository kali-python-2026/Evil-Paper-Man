#pragma once
// ========== 共用几何工具：往缓冲里追加一个轴对齐立方体 ==========
// 原本写在 Model_Enderman.h 里，末影人删掉后单独抽出来，供骇鸟、云层等仍在用方块的地方。
// 依赖 Common.h 提供的 Vertex / Vec3 / Cross。
#include "../Common.h"

namespace EnGine
{
    // 6 面 × 2 三角形 = 12 个三角形；mn / mx 是立方体的最小、最大角点（局部坐标）
    // 每个面单独 4 个顶点：法线取面法线、切线取面内第一主方向，UV 按面铺 0~1
    //
    // 三个容易看晕的地方：
    //   * dn / et / eb 都是「点积的展开式」：因为 n / t / bt 都是单位轴向量（各分量只会是 0 或 ±1），
    //     |n·half| 展开就是 |n.x|*hx + |n.y|*hy + |n.z|*hz —— 也就是"半尺寸在该轴上的投影长度"。
    //     面心 = 中心 + 法线 × 该面到中心的距离；面内两个半边长同理。
    //   * bt = n × t 是副切线，保证 (t, bt, n) 构成右手系，和着色器里 normal × tangent 的手性一致。
    //   * 绕序固定是 i00→i10→i11 / i00→i11→i01（按 (t, bt) 从正面看是逆时针）。工程的管线
    //     全部 cull NONE，所以绕序不影响可见性，但描边壳是按法线挤出的，绕序反了会让
    //     外扩方向看着是"朝内"，墨线跑到轮廓里侧去。
    inline void AppendBox
    (
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices,
        const Vec3& mn,
        const Vec3& mx)
    {
        const Vec3 center((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f, (mn.z + mx.z) * 0.5f);
        const Vec3 half((mx.x - mn.x) * 0.5f, (mx.y - mn.y) * 0.5f, (mx.z - mn.z) * 0.5f);

        struct Face { Vec3 n; Vec3 t; };
        const Face faces[6] =
        {
            { Vec3( 1.0f,  0.0f,  0.0f), Vec3(0.0f, 1.0f, 0.0f) }, // +X
            { Vec3(-1.0f,  0.0f,  0.0f), Vec3(0.0f, 1.0f, 0.0f) }, // -X
            { Vec3( 0.0f,  1.0f,  0.0f), Vec3(1.0f, 0.0f, 0.0f) }, // +Y
            { Vec3( 0.0f, -1.0f,  0.0f), Vec3(1.0f, 0.0f, 0.0f) }, // -Y
            { Vec3( 0.0f,  0.0f,  1.0f), Vec3(1.0f, 0.0f, 0.0f) }, // +Z
            { Vec3( 0.0f,  0.0f, -1.0f), Vec3(1.0f, 0.0f, 0.0f) }, // -Z
        };

        for (const Face& f : faces)
        {
            const Vec3 bt = Cross(f.n, f.t);   // 副切线：让 (t, bt, n) 成右手系

            // 三个"投影半长"：面心到中心、面内沿 t 的半宽、面内沿 bt 的半高
            const float dn = std::fabs(f.n.x) * half.x + std::fabs(f.n.y) * half.y + std::fabs(f.n.z) * half.z;
            const Vec3 fc(center.x + f.n.x * dn, center.y + f.n.y * dn, center.z + f.n.z * dn);

            const float et = std::fabs(f.t.x) * half.x + std::fabs(f.t.y) * half.y + std::fabs(f.t.z) * half.z;
            const float eb = std::fabs(bt.x) * half.x + std::fabs(bt.y) * half.y + std::fabs(bt.z) * half.z;

            // 四个角：面心 ± t*et ± bt*eb（00 / 10 / 11 / 01 就是 UV 的左下 / 右下 / 右上 / 左上）
            const Vec3 p00(fc.x - f.t.x * et - bt.x * eb, fc.y - f.t.y * et - bt.y * eb, fc.z - f.t.z * et - bt.z * eb);
            const Vec3 p10(fc.x + f.t.x * et - bt.x * eb, fc.y + f.t.y * et - bt.y * eb, fc.z + f.t.z * et - bt.z * eb);
            const Vec3 p11(fc.x + f.t.x * et + bt.x * eb, fc.y + f.t.y * et + bt.y * eb, fc.z + f.t.z * et + bt.z * eb);
            const Vec3 p01(fc.x - f.t.x * et + bt.x * eb, fc.y - f.t.y * et + bt.y * eb, fc.z - f.t.z * et + bt.z * eb);

            auto Push = [&](const Vec3& p, float u, float v) -> uint32_t
            {
                Vertex vert{};
                vert.pos[0] = p.x; vert.pos[1] = p.y; vert.pos[2] = p.z;
                vert.normal[0] = f.n.x; vert.normal[1] = f.n.y; vert.normal[2] = f.n.z;
                vert.tangent[0] = f.t.x; vert.tangent[1] = f.t.y; vert.tangent[2] = f.t.z;
                vert.uv[0] = u; vert.uv[1] = v;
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
}
