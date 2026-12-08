#pragma once
// ========== 草丛（方块方舟 / PixARK 风格的一丛"厚叶片"草） ==========
// 和已有的高草丛（Model_TallGrass.h）刻意区分开：
//   高草丛 = 两张 alpha 抠图的十字面片，1.7~2.2 格高，靠贴图抠出细叶；
//   这个   = 3~5 片**有厚度的实体斜方块叶片**，0.26~0.45 格高，贴地长，几何本身就是草的形状。
// 方块方舟的草就是这样：叶片是一根根扁长方体，叶尖朝外倾倒、末端收窄，根部聚成一簇。
//
// 两套入口：
//   GenerateGrassTuft(v, i)                       → 原点处一丛（Mesh_Bin 缓存 + 静态实例用）
//   AppendGrassTuft(v, i, cx, cz, yaw, scale, seed) → 世界坐标处一丛（区块合批用，几万丛一次 draw call）
//
// 一丛 = 4 片外叶 + 1 片中心短叶，每片 8 顶点 / 5 面 / 10 三角形 → 50 三角形。

// 一丛草内部用的随机：同一颗 seed 永远长出同一丛（区块重拼、换出读回都不会变样）
inline float TuftRand(uint32_t seed, int k)
{
    uint32_t h = seed * 2654435761u + (uint32_t)k * 2246822519u + 1013904223u;
    h ^= h >> 15; h *= 1274126177u; h ^= h >> 13;
    return (float)(h & 0x00FFFFFFu) / 16777215.0f;   // [0,1]
}

// 单片叶子：一根"斜柱"。底面是个 width×thick 的小矩形，顶面收窄并朝外偏移 leanDist
inline void AppendGrassBlade(
    std::vector<Vertex>& outV, std::vector<uint32_t>& outI,
    float bx, float bz,            // 叶根中心（水平）
    float angle,                   // 叶片朝外的方向（弧度，绕 Y）
    float leanDist,                // 叶尖朝外倾出去的水平距离
    float height,                  // 叶高
    float width, float thick,      // 根部宽 / 厚
    float groundY)                 // 扎根的地面高度
{
    const float dx = std::cos(angle), dz = std::sin(angle);   // 朝外方向 d
    const float sx = -dz,             sz = dx;                // 厚度方向 s ⊥ d

    const float tx = bx + dx * leanDist;                      // 叶尖中心
    const float tz = bz + dz * leanDist;
    const float ty = groundY + height;

    const float hw = width * 0.5f,  ht = thick * 0.5f;        // 底面半宽 / 半厚
    const float hwT = width * 0.25f, htT = thick * 0.32f;     // 顶面收窄到 50% / 64%

    // 底面四角：0=+s+d 1=-s+d 2=-s-d 3=+s-d
    const float p0x = bx + sx * hw + dx * ht,  p0z = bz + sz * hw + dz * ht;
    const float p1x = bx - sx * hw + dx * ht,  p1z = bz - sz * hw + dz * ht;
    const float p2x = bx - sx * hw - dx * ht,  p2z = bz - sz * hw - dz * ht;
    const float p3x = bx + sx * hw - dx * ht,  p3z = bz + sz * hw - dz * ht;
    // 顶面四角
    const float q0x = tx + sx * hwT + dx * htT, q0z = tz + sz * hwT + dz * htT;
    const float q1x = tx - sx * hwT + dx * htT, q1z = tz - sz * hwT + dz * htT;
    const float q2x = tx - sx * hwT - dx * htT, q2z = tz - sz * hwT - dz * htT;
    const float q3x = tx + sx * hwT - dx * htT, q3z = tz + sz * hwT - dz * htT;

    // 一个四边形：a,b 是上缘两点、c,d2 是下缘两点（uv 里 v0 在上、v1 在下）
    auto Quad = [&](float ax, float ay, float az, float bx2, float by2, float bz2,
                    float cx2, float cy2, float cz2, float dx2, float dy2, float dz2,
                    float u0, float v0, float u1, float v1,
                    float nx, float ny, float nz, float tgx, float tgz)
    {
        const uint32_t base = (uint32_t)outV.size();
        auto V = [&](float px, float py, float pz, float u, float vv)
        {
            Vertex vtx{};
            vtx.pos[0] = px; vtx.pos[1] = py; vtx.pos[2] = pz;
            vtx.normal[0] = nx; vtx.normal[1] = ny; vtx.normal[2] = nz;
            vtx.tangent[0] = tgx; vtx.tangent[1] = 0.0f; vtx.tangent[2] = tgz;
            vtx.uv[0] = u; vtx.uv[1] = vv;
            outV.push_back(vtx);
        };
        V(ax, ay, az, u0, v0);
        V(bx2, by2, bz2, u1, v0);
        V(cx2, cy2, cz2, u1, v1);
        V(dx2, dy2, dz2, u0, v1);
        outI.insert(outI.end(), { base + 0, base + 1, base + 2, base + 0, base + 2, base + 3 });
    };

    // 四个侧面：u 横跨宽度、v 从顶部 0 到底部 1（贴图是"上亮下暗"，所以叶尖自然更亮）
    // 正面（朝外 +d）
    Quad(q0x, ty, q0z, q1x, ty, q1z, p1x, groundY, p1z, p0x, groundY, p0z,
         0.0f, 0.0f, 1.0f, 1.0f, dx, 0.0f, dz, dx, dz);
    // 背面（朝内 -d）
    Quad(q2x, ty, q2z, q3x, ty, q3z, p3x, groundY, p3z, p2x, groundY, p2z,
         0.0f, 0.0f, 1.0f, 1.0f, -dx, 0.0f, -dz, -dx, -dz);
    // 右面（+s）—— 草叶的"厚度"面，方块感就在这两片上
    Quad(q3x, ty, q3z, q0x, ty, q0z, p0x, groundY, p0z, p3x, groundY, p3z,
         0.0f, 0.0f, 1.0f, 1.0f, sx, 0.0f, sz, -dz, dx);
    // 左面（-s）
    Quad(q1x, ty, q1z, q2x, ty, q2z, p2x, groundY, p2z, p1x, groundY, p1z,
         0.0f, 0.0f, 1.0f, 1.0f, -sx, 0.0f, -sz, -dz, dx);
    // 顶面：叶尖的断面，整块贴图最亮的那一段
    Quad(q0x, ty, q0z, q1x, ty, q1z, q2x, ty, q2z, q3x, ty, q3z,
         0.30f, 0.0f, 0.70f, 0.35f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
}

// 一丛草：4 片外叶（十字分布 + 抖动）+ 1 片中心短叶（把中间的空洞堵上，不然从正上方看是个空心圈）
inline void AppendGrassTuft(
    std::vector<Vertex>& outV, std::vector<uint32_t>& outI,
    float cx, float cz,            // 丛的位置（世界坐标）
    float yaw,                     // 整丛的朝向（让同一套几何在世界里不显得复读）
    float scale,                   // 整丛缩放（0.9~1.15 之间抖动）
    uint32_t seed)                 // 每丛独立随机
{
    for (int k = 0; k < 4; ++k)
    {
        const float a  = yaw + (float)k * 1.5707963f + (TuftRand(seed, k * 7 + 1) - 0.5f) * 0.85f;
        const float r1 = TuftRand(seed, k * 7 + 2);
        const float r2 = TuftRand(seed, k * 7 + 3);
        const float r3 = TuftRand(seed, k * 7 + 4);

        // 叶根从中心朝自己那边偏出去一点，四片才是一"丛"，不是四根柱子同心插着
        const float off = (0.045f + 0.055f * r1) * scale;
        const float bx = cx + std::cos(a) * off;
        const float bz = cz + std::sin(a) * off;

        const float height = (0.30f + 0.17f * r2) * scale;   // 0.30 ~ 0.47 格高（远低于高草丛的 1.7~2.2）
        const float width  = (0.13f + 0.05f * r3) * scale;
        const float thick  = 0.052f * scale;
        const float lean   = (0.10f + 0.14f * r1) * scale;   // 叶尖朝外倾 0.10~0.24 格

        AppendGrassBlade(outV, outI, bx, bz, a, lean, height, width, thick, 0.0f);
    }

    // 中心那片：几乎直立、更短更粗，从任何角度看都有一根"芯"
    {
        const float r = TuftRand(seed, 91);
        AppendGrassBlade(outV, outI, cx, cz, yaw + 1.1f,
                         0.015f * scale,
                         (0.18f + 0.07f * r) * scale,
                         0.135f * scale, 0.058f * scale, 0.0f);
    }
}

// 缓存用的单位丛：原点、地面 y = 0、半径约 0.4 格
inline void GenerateGrassTuft(std::vector<Vertex>& outV, std::vector<uint32_t>& outI)
{
    outV.clear();
    outI.clear();
    AppendGrassTuft(outV, outI, 0.0f, 0.0f, 0.0f, 1.0f, 0x51F7u);
}
