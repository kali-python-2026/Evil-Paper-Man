#pragma once
// ========== 几何模型：方块树（方块方舟 / PixARK 风格的方块化树） ==========
// 造型照方块方舟来：树干是 1×1 的一摞原木方块，树冠是**一堆 1×1 的树叶方块**拼成的方块团，
// 不做任何圆滑处理 —— 轮廓就是一格一格的，和草方块、金块同一个世界观。
//
// 贴图约定（配合 Common.h 里程序生成的 g_treeTexture，64×64 两张并排的图集）：
//   u ∈ [0.0, 0.5] , v ∈ [0.0, 1.0]  →  树皮（竖向纹理）
//   u ∈ [0.5, 1.0] , v ∈ [0.0, 1.0]  →  树叶（斑驳的方块绿）
//
// 两套入口（和矮草丛一样）：
//   GenerateTree(v, i)                                   → 原点一棵（Mesh_Bin 缓存 + 静态实例用）
//   AppendTree(v, i, cx, cz, groundY, seed, scale)        → 世界坐标处一棵（区块合批用）
//
// 一棵 = 树干 4~6 段 + 树冠 33 块 → 456 三角形。

// 一棵树内部用的随机：同一个 seed 永远长成同一棵（区块重拼、换出读回都不会变样）
inline float TreeRand(uint32_t seed, int k)
{
    uint32_t h = seed * 2654435761u + (uint32_t)k * 2246822519u + 0x9E3779B9u;
    h ^= h >> 15; h *= 1274126177u; h ^= h >> 13;
    return (float)(h & 0x00FFFFFFu) / 16777215.0f;   // [0,1]
}

// ---------- 一个立方体：六个面各取图集里同一块矩形 ----------
// 每个面用 (法线 n, 面内 u 方向) 定基，v 方向 = n × u，所以三角形的绕序天然朝外（不用关剔除）
// 侧面的 u 走水平、v 走竖直 —— 这样树皮的竖向纹理才是竖着的
inline void AppendTreeBox(
    std::vector<Vertex>& outV, std::vector<uint32_t>& outI,
    float cx, float cy, float cz,          // 中心
    float hx, float hy, float hz,          // 半尺寸
    float u0, float v0, float u1, float v1)
{
    struct FaceDef { float n[3]; float u[3]; float t[3]; };
    static const FaceDef faces[6] =
    {
        { {  1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f } },  // +X
        { { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f,  1.0f }, { 0.0f, 1.0f, 0.0f } },  // -X
        { {  0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f,  0.0f }, { 0.0f, 0.0f, 1.0f } },  // +Y
        { {  0.0f,-1.0f, 0.0f }, { 1.0f, 0.0f,  0.0f }, { 0.0f, 0.0f, 1.0f } },  // -Y
        { {  0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f,  0.0f }, { 0.0f, 1.0f, 0.0f } },  // +Z
        { {  0.0f, 0.0f,-1.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },  // -Z
    };

    for (const FaceDef& f : faces)
    {
        const float en = std::fabs(f.n[0]) * hx + std::fabs(f.n[1]) * hy + std::fabs(f.n[2]) * hz;
        const float eu = std::fabs(f.u[0]) * hx + std::fabs(f.u[1]) * hy + std::fabs(f.u[2]) * hz;
        const float ev = std::fabs(f.t[0]) * hx + std::fabs(f.t[1]) * hy + std::fabs(f.t[2]) * hz;

        const float fc[3] = { cx + f.n[0] * en, cy + f.n[1] * en, cz + f.n[2] * en };

        const uint32_t base = (uint32_t)outV.size();
        for (int sv = 0; sv < 2; ++sv)
        {
            for (int su = 0; su < 2; ++su)
            {
                const float sgnU = su ? 1.0f : -1.0f;
                const float sgnV = sv ? 1.0f : -1.0f;

                Vertex vert{};
                vert.pos[0] = fc[0] + f.u[0] * eu * sgnU + f.t[0] * ev * sgnV;
                vert.pos[1] = fc[1] + f.u[1] * eu * sgnU + f.t[1] * ev * sgnV;
                vert.pos[2] = fc[2] + f.u[2] * eu * sgnU + f.t[2] * ev * sgnV;
                vert.normal[0] = f.n[0]; vert.normal[1] = f.n[1]; vert.normal[2] = f.n[2];
                vert.tangent[0] = f.u[0]; vert.tangent[1] = f.u[1]; vert.tangent[2] = f.u[2];
                vert.uv[0] = su ? u1 : u0;
                vert.uv[1] = sv ? v1 : v0;
                outV.push_back(vert);
            }
        }

        // 顶点顺序：(-u,-v) (+u,-v) (+u,+v) (-u,+v)，两个三角形都朝外
        outI.insert(outI.end(), { base + 0, base + 1, base + 3, base + 1, base + 2, base + 3 });
    }
}

// ---------- 一棵树（局部坐标：树根中心在原点，地面 y = 0） ----------
inline void AppendTree(
    std::vector<Vertex>& outV, std::vector<uint32_t>& outI,
    float cx, float cz,          // 树根中心（水平）
    float groundY,               // 扎根的地面高度
    uint32_t seed,               // 决定这棵树多高、树冠怎么抖
    float scale = 1.0f)
{
    // 两层图集：左半 = 树皮，右半 = 树叶
    const float barkU0 = 0.0f, barkU1 = 0.5f, barkV0 = 0.0f, barkV1 = 1.0f;
    const float leafU0 = 0.5f, leafU1 = 1.0f, leafV0 = 0.0f, leafV1 = 1.0f;

    // 树干高度：4~6 格（吃 seed，同一格地永远同一棵树）
    const int trunkH = 4 + (int)(TreeRand(seed, 101) * 3.0f);

    // ---- 树干：一摞 1×1 的原木方块，微微粗一点（0.98），底面踩进地里 0.02 不留缝 ----
    for (int k = 0; k < trunkH; ++k)
    {
        const float hy = 0.51f * scale;
        AppendTreeBox(outV, outI,
                      cx, groundY + (k + 0.5f) * scale, cz,
                      0.49f * scale, hy, 0.49f * scale,
                      barkU0, barkV0, barkU1, barkV1);
    }

    // ---- 树冠：分 5 层往上收，全是 1×1 的树叶方块 ----
    // 层偏移（相对树干顶）：-2 底冠 3×3（中间被树干占着，跳过）/ -1 最宽 3×3 + 四条臂 / 0 顶冠 3×3 / +1 十字 / +2 顶端一块
    struct LeafLayer { int dy; int kind; };
    static const LeafLayer layers[5] =
    {
        { -2, 0 },   // 3×3 去掉中心（中心是树干）
        { -1, 1 },   // 3×3 去掉中心 + 四条臂（±2）
        {  0, 4 },   // 3×3 整块（树干到这里已经到顶了，中心不能空，否则头顶一个大洞）
        {  1, 2 },   // 十字（4 块）
        {  2, 3 },   // 顶端 1 块
    };

    int ck = 0;
    for (const LeafLayer& L : layers)
    {
        for (int dz = -2; dz <= 2; ++dz)
        {
            for (int dx = -2; dx <= 2; ++dx)
            {
                bool keep = false;
                if (L.kind == 1)      // 最宽的一层：3×3 + 四向伸出一格
                    keep = (std::abs(dx) <= 1 && std::abs(dz) <= 1) || (dx == 0 && std::abs(dz) == 2) || (dz == 0 && std::abs(dx) == 2);
                else if (L.kind == 0 || L.kind == 4)
                    keep = (std::abs(dx) <= 1 && std::abs(dz) <= 1);
                else if (L.kind == 2)
                    keep = (dx == 0 && std::abs(dz) == 1) || (dz == 0 && std::abs(dx) == 1);
                else
                    keep = (dx == 0 && dz == 0);

                if (!keep) continue;
                // 中心位置：树干还插在里面的那两层（kind 0 / 1）空着，上面三层要填上
                if (dx == 0 && dz == 0 && (L.kind == 0 || L.kind == 1)) continue;

                // 每块树叶抖一点尺寸和位置，整团才不像是"贴上去的方盒子"
                const float j1 = TreeRand(seed, 200 + ck);
                const float j2 = TreeRand(seed, 300 + ck);
                const float j3 = TreeRand(seed, 400 + ck);
                const float j4 = TreeRand(seed, 500 + ck);
                const float offX = (j1 - 0.5f) * 0.10f;
                const float offZ = (j3 - 0.5f) * 0.10f;
                const float half = (0.50f + (j2 - 0.5f) * 0.06f) * scale;
                const float yc   = groundY + (trunkH + L.dy + 0.5f) * scale + (j2 - 0.5f) * 0.06f * scale;
                ++ck;

                // 每块树叶在"树叶半边"里随机取一块 16×16 的小窗口（u 方向 4 档可挑，v 方向连续挑）：
                // 贴着同一张图集但每块取到的叶簇花纹不同，方块与方块之间的边界才看得出来
                const float winU = 0.25f;
                const float winV = 0.25f;
                const float uu = leafU0 + winU * (float)((int)(j1 * 3.999f));   // 0.50 / 0.75 / 1.00 之间取一档（最右一档往回退）
                const float uu0 = (uu + winU > leafU1) ? (leafU1 - winU) : uu;
                const float vv0 = leafV0 + (leafV1 - leafV0 - winV) * j4;

                AppendTreeBox(outV, outI,
                              cx + (dx + offX) * scale, yc, cz + (dz + offZ) * scale,
                              half, half * 0.96f, half,
                              uu0, vv0, uu0 + winU, vv0 + winV);
            }
        }
    }
}

// ---------- 原点一棵树（给静态实例 / Mesh_Bin 缓存用） ----------
inline void GenerateTree(std::vector<Vertex>& outV, std::vector<uint32_t>& outI)
{
    outV.clear();
    outI.clear();
    AppendTree(outV, outI, 0.0f, 0.0f, 0.0f, 0x00A11CE5u, 1.0f);
}
