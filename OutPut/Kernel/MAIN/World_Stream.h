#pragma once
// ========== 世界区块流式加载（简化的 Minecraft 区块机制） ==========
// 目标：相机走到哪里，区块就跟到哪里；离开视距的区块先落盘、再移出内存；走回去再读回来。
//
// 规则（按需求定的口径，参考我的世界的区块加载）：
//   - 世界按 20×20 格一个"区块"切块，块坐标 (cx, cz)，覆盖 [cx*20, cx*20+20) × [cz*20, cz*20+20)。
//   - 相机水平方向每走满 20 格触发一次流式更新：
//       1) 视距（KEEP_RADIUS）内缺的区块：先试 save/0.world（走回来时命中就直接搬回内存，地形不变），
//          找不到就随机生成（按噪声成片分布：约 25% 泥土 / 10% 黄金 / 其余草），整批写盘为 save/N.world（N 递增），并加入内存参与绘制。
//       2) 内存里离相机超过 KEEP_RADIUS 的区块 → 追加写入 save/0.world，并从内存移除（不再绘制）。
//   也就是说 0.world 是"换出仓库"，N.world 是"每次进度的快照"。
//
// 文件格式（二进制，小端，和 Mesh_Bin 一样的风格）：
//   头：char magic[4] = "WRLD"; uint32 version=1; uint32 chunkCount; uint32 blockCount
//   每个区块：int32 cx; int32 cz; int32 count; 紧跟 count 个 WorldBlock
//   WorldBlock：int16 x; int16 z; uint8 type; uint8 pad   （type 0=草方块 1=黄金 2=泥土 3=草+高草丛 4=草+花 5=草+矮草丛）
//
// 注意：type 只用到 0~5，MakeChunk 也只产出这六个值。
// 「6 = 草+树」是过时描述，别照着它去改生成器 —— 树不走方块层：
// 它和石头一样是"区块号的纯函数"，由 CollectTreeInstances 现算实例位置，
// 方块里只留草地，树干/叶团是叠在地面上的模型（见本文件下方的 CollectRockInstances / CollectTreeInstances）。
// 如果哪天要把树做成"方块级"（能砍、能挡路），才需要回来改三处：这里的注释、MakeChunk 的判定链、BuildMesh 的 append 分支。
#include "Common.h"   // 引擎主头（AppendBoxAtlasUV / Vertex / 相机状态都在这里）
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <unordered_set>

namespace EnGine
{
    inline constexpr int   CHUNK_BLOCKS    = 20;      // 一个区块 20×20 格
    inline constexpr float CHUNK_SIZE      = 20.0f;   // 对应的世界尺寸
    inline constexpr float KEEP_RADIUS     = 92.0f;   // 区块中心离相机超过这个距离就换出
                                                      // 比雾的尽头（FOG_END = 90）再远一点：这样地面边界永远在雾里，
                                                      // 看不到"世界的尽头"，和我的世界的视距一个道理

    // 地表材质分布：用一层平滑噪声决定每格是草 / 泥土 / 黄金，噪声高的地方连成片，
    // 所以是"一块块土坑 + 几块金矿区"，而不是逐格随机撒芝麻（原版地表就是这个观感）。
    // 阈值 0.5 是噪声均值：调高一点 = 更稀有。
    inline constexpr float GOLD_NOISE_T = 0.735f;     // 高于它 → 黄金（约 10%）
    inline constexpr float DIRT_NOISE_T = 0.580f;     // 高于它 → 泥土（约 25%），再高才是黄金
    // 注意：这两个阈值和 TerrainNoise 的四则运算在 vertex.hlsl 里有一份逐位复刻
    // （TerrainHashU32 / TerrainValueNoise / TerrainNoise，material 8 的"地面顶面"分支用），
    // 因为草/泥交界现在由片元逐像素求等值线。改这里必须同步改那份，否则 GPU 的土坑会和
    // CPU 的格类型（草块侧面贴图、草花撒点）错位。
    inline constexpr float TALL_GRASS_CHANCE = 0.05f;  // 长在草地格上的高草丛比例（原版平原差不多这个密度）
    inline constexpr float FLOWER_CHANCE     = 0.02f;  // 花的比例：比高草稀有得多，走一圈能碰到几朵
    inline constexpr float GRASS_TUFT_CHANCE = 0.13f;  // 矮草丛（贴地那层草）的比例：比高草丛常见，铺开才有"草原"观感
    inline constexpr const char* WORLD_SAVE_DIR = "save";

    // 方块记录：只存格坐标和类型 —— 世界上所有方块都在同一层（顶面 y = 0，块体向下 1 格）
    struct WorldBlock
    {
        int16_t x = 0;
        int16_t z = 0;
        uint8_t type = 0;   // 0 = 草方块，1 = 黄金方块，2 = 泥土方块，3 = 草方块 + 高草丛，4 = 草方块 + 花，5 = 草方块 + 矮草丛
        uint8_t pad = 0;
    };

    struct WorldChunk
    {
        int cx = 0;
        int cz = 0;
        std::vector<WorldBlock> blocks;
    };

    struct WorldFileHeader
    {
        char     magic[4];
        uint32_t version;
        uint32_t chunkCount;
        uint32_t blockCount;
    };

    struct WorldChunkHeader
    {
        int32_t cx, cz, count;
    };

    class WorldStream
    {
    public:
        std::vector<WorldChunk> loaded;      // 目前"在内存里"、会被画出来的区块

        // 上一次流式更新做了什么（给标题栏/日志看）
        // last*  = 仅"最近这一次 Update"的增量，每次 Update 开头会清零；
        // total* = 从进程启动到现在的累计值，不落盘、重启即归零。
        // lastReload 统计的是"从 0.world 搬回内存"的块数（走回头路时出现），不是磁盘读取总次数。
        int lastGen = 0, lastEvict = 0, lastReload = 0;
        int totalGen = 0, totalEvict = 0, totalReload = 0;

        // ---------- 初始化：建 save 目录 + 播撒开场区块 ----------
        void Init(float camX, float camZ)
        {
            std::error_code ec;
            std::filesystem::create_directories(WORLD_SAVE_DIR, ec);
            std::filesystem::path absPath = std::filesystem::absolute(WORLD_SAVE_DIR, ec);
            SDL_Log("[world] save 目录: %s", absPath.string().c_str());

            loaded.clear();
            // nextFileId 是"本次进程内"的自增计数器，不落盘：重开游戏又从 1.world 开始写，
            // 于是上一局的 1.world / 2.world … 会被逐个覆盖。因此 save 目录里堆的 N.world
            // 相当于"历史进度快照"，数量取决于这一局走了多远；真要清理只能手动删。
            nextFileId = 1;
            lastX = camX;
            lastZ = camZ;
            primed = true;

            // 开场：把所有中心在 KEEP_RADIUS 内的区块按同一套规则播撒（噪声决定草 / 泥土 / 黄金）
            // —— 和后面流式生成的区块用同一个 MakeChunk，走起来看不到"风格突变"
            const int c0 = (int)std::floor((camX - KEEP_RADIUS) / CHUNK_SIZE);
            const int c1 = (int)std::floor((camX + KEEP_RADIUS) / CHUNK_SIZE);
            const int d0 = (int)std::floor((camZ - KEEP_RADIUS) / CHUNK_SIZE);
            const int d1 = (int)std::floor((camZ + KEEP_RADIUS) / CHUNK_SIZE);
            for (int cz = d0; cz <= d1; ++cz)
            {
                for (int cx = c0; cx <= c1; ++cx)
                {
                    if (Dist2Chunk(cx, cz, camX, camZ) > KEEP_RADIUS * KEEP_RADIUS) continue;
                    loaded.push_back(MakeChunk(cx, cz, /*randomMix=*/true));
                }
            }
            SDL_Log("[world] 开场区块 %zu 个（草 %zu / 高草 %zu / 矮草 %zu / 花 %zu / 泥土 %zu / 黄金 %zu）",
                    loaded.size(),
                    CountBlocks() - CountGold() - CountDirt() - CountFlower() - CountTallGrass() - CountGrassTuft(),
                    CountTallGrass(), CountGrassTuft(), CountFlower(), CountDirt(), CountGold());
        }

        // ---------- 读档用：把存档里的区块整批装回内存 ----------
        // 同时把"上次更新位置"对齐到相机，免得刚读档就被流式规则当成走远了把区块换出
        void RestoreAll(const std::vector<WorldChunk>& chunks, float camX, float camZ)
        {
            if (chunks.empty()) return;
            loaded = chunks;
            lastX = camX;
            lastZ = camZ;
            primed = true;
            SDL_Log("[world] 已装回存档区块 %zu 个（%zu 格）", loaded.size(), CountBlocks());
        }

        // ---------- 每帧调用：走满 20 格就做一次流式更新 ----------
        // 返回 true 表示内存里的方块集合变了，调用方需要重建/重传网格
        bool Update(float camX, float camZ, float fwdX, float fwdZ)
        {
            if (!primed)
            {
                lastX = camX; lastZ = camZ; primed = true;
                return false;
            }

            const float dx = camX - lastX;
            const float dz = camZ - lastZ;
            if (dx * dx + dz * dz < CHUNK_SIZE * CHUNK_SIZE) return false;

            lastX = camX;
            lastZ = camZ;
            lastGen = lastEvict = lastReload = 0;

            // ---- 1) 视距内的区块：内存里没有就补上（先试 0.world，找不到再随机生成） ----
            // 一次走 20 格，新进入视距的是一圈弧，所以这里把"半径内缺的所有区块"一起补齐，
            // 否则只补前方那一块，走两步世界就变成一条有洞的走廊。本次新增的整批写进同一个 save/N.world
            {
                std::vector<WorldChunk> fresh;
                int fromDisk = 0;

                const int c0 = (int)std::floor((camX - KEEP_RADIUS) / CHUNK_SIZE);
                const int c1 = (int)std::floor((camX + KEEP_RADIUS) / CHUNK_SIZE);
                const int d0 = (int)std::floor((camZ - KEEP_RADIUS) / CHUNK_SIZE);
                const int d1 = (int)std::floor((camZ + KEEP_RADIUS) / CHUNK_SIZE);

                for (int cz = d0; cz <= d1; ++cz)
                {
                    for (int cx = c0; cx <= c1; ++cx)
                    {
                        if (Dist2Chunk(cx, cz, camX, camZ) > KEEP_RADIUS * KEEP_RADIUS) continue;
                        if (IsLoaded(cx, cz)) continue;

                        WorldChunk c;
                        // 往回走时这个区块可能躺在 0.world 里 → 直接搬回来，不重新随机（不然地形会变）
                        if (TakeEvicted(cx, cz, c))
                        {
                            ++fromDisk;
                        }
                        else
                        {
                            c = MakeChunk(cx, cz, /*randomMix=*/true);
                        }
                        fresh.push_back(std::move(c));
                    }
                }

                if (!fresh.empty())
                {
                    const std::string name = std::to_string(nextFileId++) + ".world";
                    WriteFile(name, fresh);          // 先落盘（此刻 fresh 还是这批新数据）
                    lastGen = (int)fresh.size() - fromDisk;
                    lastReload = fromDisk;
                    for (WorldChunk& c : fresh) loaded.push_back(std::move(c));
                    SDL_Log("[world] 区块更新：新增 %zu → save/%s（生成 %d / 从 0.world 读回 %d，内存 %zu 区块 / %zu 格）",
                            fresh.size(), name.c_str(), lastGen, fromDisk, loaded.size(), CountBlocks());
                }
            }

            // ---- 2) 换出：离相机太远的区块写进 0.world，并从内存移除 ----
            {
                std::vector<WorldChunk> keep;
                std::vector<WorldChunk> out;
                keep.reserve(loaded.size());
                for (WorldChunk& c : loaded)
                {
                    if (Dist2Chunk(c.cx, c.cz, camX, camZ) > KEEP_RADIUS * KEEP_RADIUS)
                        out.push_back(std::move(c));
                    else
                        keep.push_back(std::move(c));
                }
                loaded.swap(keep);
                if (!out.empty())
                {
                    // 0.world 是"已换出的仓库"：旧的追加新的，整份重写（文件不大，几十 KB）
                    std::vector<WorldChunk> evicted = ReadFile("0.world");
                    for (WorldChunk& c : out) evicted.push_back(std::move(c));
                    WriteFile("0.world", evicted);
                    lastEvict = (int)out.size();
                    SDL_Log("[world] 换出 %d 个区块 → save/0.world（内存剩 %zu 区块 / %zu 格）",
                            lastEvict, loaded.size(), CountBlocks());
                }
            }

            // 说明：往回走时"读回"发生在第 1 步里（TakeEvicted 直接把区块从 0.world 搬回内存），
            // 所以这里不需要再扫一遍 0.world。

            totalGen += lastGen;
            totalEvict += lastEvict;
            totalReload += lastReload;
            return (lastGen + lastEvict + lastReload) > 0;
        }

        // ---------- 把"在内存里"的区块拼成五套网格 ----------
        // 1) 草方块 / 泥土 / 高草丛脚下的草方块：同一张 g_grassTexture 图集 → 一个 draw call
        //    这套里**只剩"外面没有邻居"的外沿侧面**：闭邻的侧面和底面全都不生成（见下面 boxMask）
        // 2) 黄金方块：另一张整图，单独一套
        // 3) 高草丛的十字面片：alpha 裁剪材质 + 另一张贴图，单独一套（几千丛也只有一个 draw call）
        //
        // 顶面（groundV）**同时收草格 / 泥格 / 金格**，不再按类型分成三套：
        // 格类型只是 CPU 按格中心采一次场函数的结果，边界永远落在格子边上 → 画出来是直角折线。
        // 现在三种顶面放进同一套网格，边界改由片元按世界 XZ 逐像素算同一个场函数（等值线），
        // 曲线就是真的曲线。代价是这一套要在着色器里混三张贴图（草皮 + 土面 + 金面）。
        void BuildMesh(std::vector<Vertex>& grassV, std::vector<uint32_t>& grassI,
                       std::vector<Vertex>& goldV,  std::vector<uint32_t>& goldI,
                       std::vector<Vertex>& tallV,  std::vector<uint32_t>& tallI,
                       std::vector<Vertex>& flowerV, std::vector<uint32_t>& flowerI,
                       std::vector<Vertex>& tuftV,  std::vector<uint32_t>& tuftI,
                       std::vector<Vertex>& groundV, std::vector<uint32_t>& groundI) const
        {
            grassV.clear(); grassI.clear();
            goldV.clear();  goldI.clear();
            tallV.clear();  tallI.clear();
            flowerV.clear(); flowerI.clear();
            tuftV.clear();  tuftI.clear();
            groundV.clear(); groundI.clear();

            const size_t nb = CountBlocks();
            grassV.reserve(nb * 6);           // 顶面已挪到 groundV；侧面/底面全砍掉，只剩"外面没邻居"的外沿几面
            grassI.reserve(nb * 9);
            groundV.reserve(nb * 4);          // 草格 + 泥格 + 金格的顶面全在这（一套网格）
            groundI.reserve(nb * 6);

            // ---------- 邻居查表：整片地面是满格铺开的，格与格之间的侧面两面都看不见 ----------
            // 一格的 +X 侧面和东边那一格的 -X 侧面完全重合、法线相反，两个都必然被对方挡住；
            // 只要邻居格存在，这一面就永远画不到 → 直接不生成（背面剔除也救不了，管线是 CULLMODE_NONE）。
            // 只有"外面没有邻居"的那几面要留：区块集合的外沿、以及将来挖出来的洞。
            // 键 = (x << 32) | (uint32_t)z，两个 int16 拼成 int64，负坐标也不撞。
            std::unordered_set<int64_t> occupied;
            occupied.reserve(nb * 2);
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    occupied.insert(((int64_t)b.x << 32) | (uint32_t)(int32_t)b.z);

            auto solidAt = [&occupied](int x, int z) -> bool
                {
                    return occupied.find(((int64_t)x << 32) | (uint32_t)(int32_t)z) != occupied.end();
                };

            // 草方块图集四象限（和 Model_GrassBlock.h 同一套约定）
            const float topU0 = 0.0f, topV0 = 0.0f, topU1 = 0.5f, topV1 = 0.5f;
            const float sideU0 = 0.5f, sideV0 = 0.0f, sideU1 = 1.0f, sideV1 = 0.5f;
            const float botU0 = 0.5f, botV0 = 0.5f, botU1 = 1.0f, botV1 = 1.0f;

            // 泥土：取图集泥土象限里的**一格**（0.5~0.75），六面同贴图（和 Model_DirtBlock.h 一致）
            const float dirtU0 = 0.5f, dirtV0 = 0.5f, dirtU1 = 0.75f, dirtV1 = 0.75f;

            for (const WorldChunk& c : loaded)
            {
                for (const WorldBlock& b : c.blocks)
                {
                    const float x0 = (float)b.x;
                    const float z0 = (float)b.z;
                    const float x1 = x0 + 1.0f;
                    const float z1 = z0 + 1.0f;

                    // 侧面掩码：邻居在 → 那面不生成；顶面始终跳过（由 groundV 整片铺）；
                    // 底面也一律不生成 —— 世界只有一层、相机永远在 y = 0 以上，底面从来没被看到过。
                    // 代价：相机如果穿到地面以下，会直接看穿成天空（这是刻意的，不是 bug）。
                    uint8_t sideMask = 0;
                    if (!solidAt(b.x + 1, b.z)) sideMask |= kFacePX;
                    if (!solidAt(b.x - 1, b.z)) sideMask |= kFaceNX;
                    if (!solidAt(b.x, b.z + 1)) sideMask |= kFacePZ;
                    if (!solidAt(b.x, b.z - 1)) sideMask |= kFaceNZ;
                    const uint8_t boxMask = sideMask;

                    if (b.type == 0 || b.type == 3 || b.type == 4 || b.type == 5)
                    {
                        // 草皮顶面在草皮象限里按坐标错开 4 个小格子，避免整片地一个纹理
                        const int mod = ((b.x + 2 * b.z) % 2 + 2) % 2;
                        const float gpU = (float)mod * 0.25f;
                        const float gpV = (float)(((b.z + 2 * b.x) % 2 + 2) % 2) * 0.25f;
                        AppendBoxAtlasUV(grassV, grassI,
                                         Vec3(x0, -1.0f, z0), Vec3(x1, 0.0f, z1),
                                         topU0 + gpU, topV0 + gpV, topU0 + gpU + 0.25f, topV0 + gpV + 0.25f,
                                         sideU0, sideV0, sideU1, sideV1,
                                         botU0, botV0, botU1, botV1,
                                         true,     // 顶面交给下面整张无缝地面贴图
                                         boxMask); // 邻居挡住的侧面不生成

                        // 顶面：世界坐标 UV，每 8 格重复一次（整片草地一张连续纹理，没有格线）
                        {
                            const float kGroundUVScale = 0.125f;
                            AppendGroundQuad(groundV, groundI, x0, z0, x1, z1, 0.0f, kGroundUVScale);
                        }

                        // 植物都长在草皮顶面（这里 y=0，网格实例本身在 y=-0.7）
                        if (b.type == 3)
                        {
                            // 高草丛：每丛随机高度 / 格内偏移，不然整片像一排排标尺
                            const float gcx = x0 + 0.5f + (HashUnit(b.x, b.z, 2222u) - 0.5f) * 0.34f;
                            const float gcz = z0 + 0.5f + (HashUnit(b.x, b.z, 3333u) - 0.5f) * 0.34f;
                            const float gh  = 1.70f + 0.5f * HashUnit(b.x, b.z, 1111u);   // 1.7 ~ 2.2 格高
                            AppendCross(tallV, tallI, gcx, gcz, 0.45f, gh);
                        }
                        else if (b.type == 4)
                        {
                            // 花：一格高，格内也错开一点；高度 0.92~1.06，避免所有花一个模子
                            const float gcx = x0 + 0.5f + (HashUnit(b.x, b.z, 4444u) - 0.5f) * 0.26f;
                            const float gcz = z0 + 0.5f + (HashUnit(b.x, b.z, 5555u) - 0.5f) * 0.26f;
                            const float gh  = 0.92f + 0.14f * HashUnit(b.x, b.z, 6666u);
                            AppendCross(flowerV, flowerI, gcx, gcz, 0.45f, gh);
                        }
                        else if (b.type == 5)
                        {
                            // 矮草丛：贴地的一丛厚叶片草（0.26~0.45 格高），每丛有自己的朝向 / 缩放 / 随机
                            const float gcx = x0 + 0.5f + (HashUnit(b.x, b.z, 7777u) - 0.5f) * 0.40f;
                            const float gcz = z0 + 0.5f + (HashUnit(b.x, b.z, 8888u) - 0.5f) * 0.40f;
                            const float yaw   = HashUnit(b.x, b.z, 9999u) * 6.2831853f;
                            const float scl   = 0.90f + 0.25f * HashUnit(b.x, b.z, 12345u);
                            const uint32_t sd = HashU32(b.x, b.z, 0xC0FFEEu);
                            AppendGrassTuft(tuftV, tuftI, gcx, gcz, yaw, scl, sd);
                        }
                    }
                    else if (b.type == 2)
                    {
                        // 泥土方块：侧面/底面仍取图集泥土象限（带 2px 分缝），
                        // 顶面同样交给 groundV —— 和草共用一套网格后，草/泥边界由片元按等值线切，
                        // 不再被 1 格量化成直角。土面那张贴图在着色器里按 n 混进来（t7）。
                        AppendBoxAtlasUV(grassV, grassI,
                                         Vec3(x0, -1.0f, z0), Vec3(x1, 0.0f, z1),
                                         dirtU0, dirtV0, dirtU1, dirtV1,
                                         dirtU0, dirtV0, dirtU1, dirtV1,
                                         dirtU0, dirtV0, dirtU1, dirtV1,
                                         true,
                                         boxMask);

                        {
                            const float kDirtTopUVScale = 0.125f;   // 每 8 格重复一次，和草皮/金面同一尺度
                            AppendGroundQuad(groundV, groundI, x0, z0, x1, z1, 0.0f, kDirtTopUVScale);
                        }
                    }
                    else
                    {
                        // 黄金方块：侧面/底面仍取整张 64×64 金块贴图（带倒角，单个方块有体积感），
                        // 顶面同样交给 groundV —— 和草/泥共一套网格后，金矿边界也由片元按等值线切，
                        // 不再被 1 格量化成直角矩形。金面贴图在着色器里按 n 混进来（t8）。
                        AppendBoxAtlasUV(goldV, goldI,
                                         Vec3(x0, -1.0f, z0), Vec3(x1, 0.0f, z1),
                                         0.0f, 0.0f, 1.0f, 1.0f,
                                         0.0f, 0.0f, 1.0f, 1.0f,
                                         0.0f, 0.0f, 1.0f, 1.0f,
                                         true,
                                         boxMask);

                        {
                            const float kGoldTopUVScale = 0.125f;   // 和草皮地面同一尺度：每 8 格重复一次
                            AppendGroundQuad(groundV, groundI, x0, z0, x1, z1, 0.0f, kGoldTopUVScale);
                        }
                    }
                }
            }
        }

        // ---------- 一丛"十字面片"植物（高草 / 花共用） ----------
        // 根在 (cx, cz) 的地面 y=0 处，宽 2*hw、高 h；两片面片互相垂直，法线朝上（薄片不因背光发黑）
        static void AppendCross(std::vector<Vertex>& v, std::vector<uint32_t>& idx,
                                float cx, float cz, float hw, float h)
        {
            const uint32_t base = (uint32_t)v.size();
            auto Q = [&](float px, float py, float pz, float u, float vv, float tx, float tz)
            {
                Vertex vert{};
                vert.pos[0] = px; vert.pos[1] = py; vert.pos[2] = pz;
                vert.normal[0] = 0.0f; vert.normal[1] = 1.0f; vert.normal[2] = 0.0f;
                vert.tangent[0] = tx; vert.tangent[1] = 0.0f; vert.tangent[2] = tz;
                vert.uv[0] = u; vert.uv[1] = vv;
                v.push_back(vert);
            };
            // 面片 A：沿 X 展开
            Q(cx - hw, 0.0f, cz,      0.0f, 1.0f, 1.0f, 0.0f);
            Q(cx + hw, 0.0f, cz,      1.0f, 1.0f, 1.0f, 0.0f);
            Q(cx + hw, h,    cz,      1.0f, 0.0f, 1.0f, 0.0f);
            Q(cx - hw, h,    cz,      0.0f, 0.0f, 1.0f, 0.0f);
            // 面片 B：沿 Z 展开，和 A 成 90° 交叉
            Q(cx, 0.0f, cz - hw,      0.0f, 1.0f, 0.0f, 1.0f);
            Q(cx, 0.0f, cz + hw,      1.0f, 1.0f, 0.0f, 1.0f);
            Q(cx, h,    cz + hw,      1.0f, 0.0f, 0.0f, 1.0f);
            Q(cx, h,    cz - hw,      0.0f, 0.0f, 0.0f, 1.0f);

            idx.insert(idx.end(), { base + 0, base + 1, base + 2, base + 0, base + 2, base + 3,
                                    base + 4, base + 5, base + 6, base + 4, base + 6, base + 7 });
        }

        // ---------- 石头：和地形一样，完全由世界坐标算出来，不写进存档 ----------
        // 为什么不用单独存：石头的位置/形状/朝向全是 (格号, 区块号) 的纯函数 ——
        //   ① 位置：区块号 + 格内哈希，同一块地永远落在同一格；
        //   ② 形状：格号当 seed 选 4 种程序化石形之一（顶点由 BuildRockProcedural 现算）；
        //   ③ 存档写的是方块（WRLD v1），地形读回来 → 石头照着同一套规则原地长回来。
        // 所以 .world 文件一个字节都不用改，读档后石头的数量、位置、大小、朝向全一致。
        //
        // 密度口径（和草/花/高草一样用区域噪声，成片分布而不是均匀撒）：
        //   区域噪声 > 0.42 且 区块哈希 > 0.22 → 1 颗；再 > 0.62 且 > 0.66 → 第二颗。
        //   期望约 0.6 颗/区块，视距内（KEEP_RADIUS=92）大概 40 颗左右。
        void CollectRockInstances(std::vector<ModelInstance>& out) const
        {
            // 4 种石形分别落在 26 / 27 / 15 / 16 四个空闲几何槽（见 Window.cpp 的 5a 建模段）
            static const int kRockShapes[4] = { 26, 27, 15, 16 };
            // 冷灰 / 中性灰 / 暖灰 / 深褐灰 —— 只靠 tint 区分，材质 ID 仍然是 15（石头变体 0）
            // 比"道具家族"那颗 GLB 石头（0.46）整体压暗一档：草地本身很亮，石头太白会像纸片
            static const DirectX::XMFLOAT3 kRockTints[4] = {
                { 0.375f, 0.390f, 0.430f },
                { 0.420f, 0.415f, 0.405f },
                { 0.400f, 0.375f, 0.345f },
                { 0.300f, 0.290f, 0.285f }
            };

            for (const WorldChunk& c : loaded)
            {
                const int baseX = c.cx * CHUNK_BLOCKS;
                const int baseZ = c.cz * CHUNK_BLOCKS;

                const float region = ValueNoise((float)baseX * 0.20f, (float)baseZ * 0.20f, 0x51ED270Bu);
                const float dens = HashUnit(c.cx, c.cz, 0x2545F491u);

                int n = 0;
                if (region > 0.38f && dens > 0.15f) n = 1;
                if (region > 0.58f && dens > 0.55f) n = 2;

                for (int k = 0; k < n; ++k)
                {
                    // 格内坐标取 1..17（避开区块接缝，别和邻块的地面在缝上打架）
                    const int gx = baseX + 1 + (int)(HashUnit(c.cx * 7 + k * 3, c.cz * 11 + k * 5, 0x13579BDFu) * 17.0f);
                    const int gz = baseZ + 1 + (int)(HashUnit(c.cx * 13 + k * 7, c.cz * 17 + k * 3, 0x2468ACE0u) * 17.0f);

                    // 只长在草上（0/3/4/5）：泥土和黄金方块上不放石头
                    uint8_t type = 0;
                    bool found = false;
                    for (const WorldBlock& b : c.blocks)
                        if (b.x == gx && b.z == gz) { type = b.type; found = true; break; }
                    if (!found || type == 1 || type == 2) continue;

                    // 出生点 3 米内留空：别把石头摆在角色脚下
                    const float wx = (float)gx + 0.5f;
                    const float wz = (float)gz + 0.5f;
                    if (wx * wx + wz * wz < 9.0f) continue;

                    const float jx = (HashUnit(gx, gz, 0x9E3779B1u) - 0.5f) * 0.42f;   // ±0.21 格，别卡在格中线上
                    const float jz = (HashUnit(gx, gz, 0x9E3779B3u) - 0.5f) * 0.42f;
                    // 0.45 ~ 1.05 米高：高草丛有 1.7~2.2 米，石头太矮就整片被草吃掉（第一版 0.30~0.64 米，
                    // 33 颗全在草里看不见）
                    const float scl = 0.45f + 0.60f * HashUnit(gx, gz, 0x9E3779B5u);
                    const float yaw = HashUnit(gx, gz, 0x9E3779B7u) * 6.2831853f;
                    const uint32_t hv = HashU32(gx, gz, 0x9E3779B9u);                  // 形状 / 色号共用

                    ModelInstance mi{};
                    mi.position = { wx + jx, -0.70f, wz + jz };   // 顶面 y=-0.7，石头底面正好踩上去
                    mi.yaw = yaw;
                    mi.pitch = 0.0f;
                    mi.scale = scl;
                    mi.shape = kRockShapes[hv & 3u];
                    mi.material = 15;
                    mi.tint = kRockTints[(hv >> 2) & 3u];
                    mi.variant = 0;                                // material 15 家族里的"石头"
                    out.push_back(mi);
                }
            }
        }

        // ---------- 树：和石头同一套"纯函数"口径，但密度低一档、体量大一档 ----------
        // 为什么树不能跟石头一样密：一棵树是两次 draw（干 + 叶）各带一层外扩壳，
        // 视距内几十棵就是上百次 draw；而且树冠 1.5 米宽，摆得跟石头一样密会把草地全遮死。
        // 密度口径：
        //   噪声频率压到 0.09（石头是 0.20）→ 长出来的是"小树林"，不是均匀撒点；
        //   区域噪声 > 0.52 且 区块哈希 > 0.45 → 1 棵；再 > 0.70 且 > 0.80 → 2 棵。
        //   期望约 0.35 棵/区块，视距内（KEEP_RADIUS = 92）大概 20 棵上下。
        // 一棵树出两条实例，pos / yaw / scale 三个字段必须逐字相同 ——
        // 树干和叶团是两套网格，各自由同一个 seed 归一化到"整棵树 1 米高"，
        // 只要变换一致就严丝合缝；一旦错位，屏幕上立刻是"树干和叶团分家"。
        void CollectTreeInstances(std::vector<ModelInstance>& out) const
        {
            // 树干 2/3、叶团 4/5：两个 seed 各出一对（见 Window.cpp 的 kTreeMeshes）
            static const int kTrunkShapes[2] = { 2, 3 };
            static const int kLeafShapes[2] = { 4, 5 };
            // 树干色：暖褐 / 灰褐 / 黄褐。material 15 vr=1（木头）的乘子会再压一道，所以这里给得偏亮
            static const DirectX::XMFLOAT3 kTrunkTints[3] = {
                { 0.42f, 0.32f, 0.25f },
                { 0.38f, 0.30f, 0.27f },
                { 0.47f, 0.36f, 0.24f }
            };
            // 叶色：标准绿 / 偏青的深绿 / 偏黄的嫩绿。
            // vr=4 的暗面乘子 (0.34,0.46,0.58) 偏冷青、亮面乘子 (0.98,1.00,0.78) 偏黄绿，
            // 和 material 8 的草用同一套色阶 —— 同一片草地上的树和草才是一家人。
            static const DirectX::XMFLOAT3 kLeafTints[3] = {
                { 0.40f, 0.62f, 0.30f },
                { 0.33f, 0.53f, 0.33f },
                { 0.48f, 0.66f, 0.28f }
            };

            for (const WorldChunk& c : loaded)
            {
                const int baseX = c.cx * CHUNK_BLOCKS;
                const int baseZ = c.cz * CHUNK_BLOCKS;

                const float grove = ValueNoise((float)baseX * 0.09f, (float)baseZ * 0.09f, 0x7A1EE50Bu);
                const float dens = HashUnit(c.cx, c.cz, 0x3C6EF372u);

                int n = 0;
                if (grove > 0.52f && dens > 0.45f) n = 1;
                if (grove > 0.70f && dens > 0.80f) n = 2;

                for (int k = 0; k < n; ++k)
                {
                    // 格内坐标取 2..16：树的碰撞体积大，离区块接缝远一点，
                    // 免得两棵邻块的树在缝上重叠成一坨
                    const int gx = baseX + 2 + (int)(HashUnit(c.cx * 5 + k * 11, c.cz * 13 + k * 3, 0x0BADF00Du) * 15.0f);
                    const int gz = baseZ + 2 + (int)(HashUnit(c.cx * 19 + k * 5, c.cz * 23 + k * 7, 0x0DEFACEDu) * 15.0f);

                    // 和石头一样只长在草地上（泥土 / 黄金上不长树）
                    uint8_t type = 0;
                    bool found = false;
                    for (const WorldBlock& b : c.blocks)
                        if (b.x == gx && b.z == gz) { type = b.type; found = true; break; }
                    if (!found || type == 1 || type == 2) continue;

                    // 出生点 8 米内不长：树冠 1.5 米 + 树高 3 米，摆太近会直接怼进镜头
                    const float wx = (float)gx + 0.5f;
                    const float wz = (float)gz + 0.5f;
                    if (wx * wx + wz * wz < 64.0f) continue;

                    const float jx = (HashUnit(gx, gz, 0x51F15EEDu) - 0.5f) * 0.40f;   // ±0.20 格
                    const float jz = (HashUnit(gx, gz, 0x51F15EEFu) - 0.5f) * 0.40f;
                    // 3.2 ~ 4.6 米：高草丛有 1.7~2.2 米，树太矮的话草叶会直接捅进树冠
                    // （第一版给 2.2~3.4 米，实机看就是"草里插了个西兰花"）
                    const float scl = 3.20f + 1.40f * HashUnit(gx, gz, 0x51F15EF1u);
                    const float yaw = HashUnit(gx, gz, 0x51F15EF3u) * 6.2831853f;
                    const uint32_t hv = HashU32(gx, gz, 0x51F15EF5u);                  // 形状 / 色号共用

                    const int variantIdx = (int)(hv & 1u);

                    // 树干（vr=1 木头）
                    ModelInstance mt{};
                    mt.position = { wx + jx, -0.70f, wz + jz };   // 顶面 y=-0.7，树根踩在草皮上
                    mt.yaw = yaw;
                    mt.pitch = 0.0f;
                    mt.scale = scl;
                    mt.shape = kTrunkShapes[variantIdx];
                    mt.material = 15;
                    mt.tint = kTrunkTints[((hv >> 2) % 3u)];
                    mt.variant = 1;                                // material 15 家族里的"木头"
                    out.push_back(mt);

                    // 叶团（vr=4 树叶）：除 shape / tint / variant 外必须和树干完全一致
                    ModelInstance ml = mt;
                    ml.shape = kLeafShapes[variantIdx];
                    ml.tint = kLeafTints[(hv >> 4) % 3u];
                    ml.variant = 4;                                // material 15 家族里的"树叶"
                    out.push_back(ml);
                }
            }
        }

        // ---------- 枯树：还是"区块号的纯函数"，但比活树更稀、更矮 ----------
        // 一棵枯树只有一次 draw（主干 + 断枝是一套网格），所以密度可以比树高一档；
        // 但枯树是"死区"的信号物，撒太密会显得整片地都死了，这里压到约 0.15 棵/区块。
        // 精度口径：区域噪声频率 0.11（树是 0.09，频率越高"片"越小）+ > 0.60、哈希 > 0.55。
        // 三种枯态由哈希选：刚枯死（暖褐）/ 白骨化（灰白）/ 炭化（近黑），
        // 对应的 tint 在 vertex.hlsl 的 vr=5 分支里被压成两级台阶。
        void CollectDeadTreeInstances(std::vector<ModelInstance>& out) const
        {
            // 两套网格（见 Window.cpp 的 kDeadMeshes），靠哈希的低位轮换
            static const int kShapes[2] = { 6, 7 };

            // 枯态 tint：给的比出图亮一点，因为 vr=5 的暗面乘子 (0.42,0.38,0.44) 会再压一道
            static const DirectX::XMFLOAT3 kTints[3] = {
                { 0.50f, 0.42f, 0.33f },   // 刚枯死：暖灰褐，还带着残皮
                { 0.68f, 0.63f, 0.55f },   // 白骨化：多年风化的灰白，明度最高（当视觉锚点）；第二版从 0.72 压下来，0.72 出图偏"纸板"
                { 0.11f, 0.105f, 0.105f }  // 炭化：烧过的近黑，靠轮廓光在夜里还能读出一条边；第二版从 0.16 压到 0.11，0.16 出图像"枪金属"
            };

#if 1   // 出图检查用的三棵示范枯树（打开可让三种枯态并排出现在出生点前方）；
        // 正常玩法用不着，验证完就关掉，世界完全靠下面的纯函数撒点
            {
                ModelInstance m{};
                m.material = 15; m.variant = 5; m.pitch = 0.0f;
                m.position = { 2.0f, -0.70f, 4.6f }; m.yaw = 0.7f; m.scale = 3.4f;
                m.shape = 6; m.tint = { 0.68f, 0.63f, 0.55f };      // 白骨化
                out.push_back(m);
                m.position = { -3.0f, -0.70f, 4.0f }; m.yaw = 2.1f; m.scale = 2.9f;
                m.shape = 7; m.tint = { 0.50f, 0.42f, 0.33f };      // 刚枯死
                out.push_back(m);
                m.position = { 4.6f, -0.70f, 3.0f }; m.yaw = 4.0f; m.scale = 3.1f;
                m.shape = 7; m.tint = { 0.11f, 0.105f, 0.105f };    // 炭化
                out.push_back(m);
            }
#endif

            for (const WorldChunk& c : loaded)
            {
                const int baseX = c.cx * CHUNK_BLOCKS;
                const int baseZ = c.cz * CHUNK_BLOCKS;

                const float grove = ValueNoise((float)baseX * 0.11f, (float)baseZ * 0.11f, 0xDEAD7EE1u);                const float dens = HashUnit(c.cx, c.cz, 0x5EE1DEADu);
                if (!(grove > 0.60f && dens > 0.55f)) continue;

                const int gx = baseX + 2 + (int)(HashUnit(c.cx * 7 + 3, c.cz * 17 + 9, 0x0DEAD001u) * 15.0f);
                const int gz = baseZ + 2 + (int)(HashUnit(c.cx * 29 + 5, c.cz * 31 + 2, 0x0DEAD002u) * 15.0f);

                // 和树一样只长在草地上
                uint8_t type = 0;
                bool found = false;
                for (const WorldBlock& b : c.blocks)
                    if (b.x == gx && b.z == gz) { type = b.type; found = true; break; }
                if (!found || type == 1 || type == 2) continue;

                const float wx = (float)gx + 0.5f;
                const float wz = (float)gz + 0.5f;
                if (wx * wx + wz * wz < 30.0f) continue;   // 出生点 5.5 米内不长（枯树比 3~4.6 米的活树矮，可以比树近）

                const float jx = (HashUnit(gx, gz, 0x0DEAD003u) - 0.5f) * 0.50f;   // ±0.25 格
                const float jz = (HashUnit(gx, gz, 0x0DEAD004u) - 0.5f) * 0.50f;
                const float scl = 2.60f + 1.20f * HashUnit(gx, gz, 0x0DEAD005u);  // 2.6 ~ 3.8 米
                const float yaw = HashUnit(gx, gz, 0x0DEAD006u) * 6.2831853f;
                const uint32_t hv = HashU32(gx, gz, 0x0DEAD007u);

                ModelInstance m{};
                m.position = { wx + jx, -0.70f, wz + jz };   // 顶面 y=-0.7，树根踩在草皮上
                m.yaw = yaw;
                m.pitch = 0.0f;
                m.scale = scl;
                m.shape = kShapes[hv & 1u];
                m.material = 15;
                m.tint = kTints[(hv >> 3) % 3u];
                m.variant = 5;                                // material 15 家族里的"枯木"
                out.push_back(m);
            }
        }

        size_t CountBlocks() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded) n += c.blocks.size();
            return n;
        }

        size_t CountGold() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    if (b.type == 1) ++n;
            return n;
        }

        size_t CountDirt() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    if (b.type == 2) ++n;
            return n;
        }

        size_t CountTallGrass() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    if (b.type == 3) ++n;
            return n;
        }

        size_t CountFlower() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    if (b.type == 4) ++n;
            return n;
        }

        size_t CountGrassTuft() const
        {
            size_t n = 0;
            for (const WorldChunk& c : loaded)
                for (const WorldBlock& b : c.blocks)
                    if (b.type == 5) ++n;
            return n;
        }

    private:
        float lastX = 0.0f, lastZ = 0.0f;
        bool  primed = false;
        int   nextFileId = 1;

        static std::string Path(const std::string& name)
        {
            return std::string(WORLD_SAVE_DIR) + "/" + name;
        }

        static float CenterX(int cx) { return (float)cx * CHUNK_SIZE + CHUNK_SIZE * 0.5f; }
        static float CenterZ(int cz) { return (float)cz * CHUNK_SIZE + CHUNK_SIZE * 0.5f; }

        static float Dist2Chunk(int cx, int cz, float x, float z)
        {
            const float dx = CenterX(cx) - x;
            const float dz = CenterZ(cz) - z;
            return dx * dx + dz * dz;
        }

        bool IsLoaded(int cx, int cz) const
        {
            for (const WorldChunk& c : loaded)
                if (c.cx == cx && c.cz == cz) return true;
            return false;
        }

        // 生成一个区块：每格 1×1，randomMix 时按噪声决定"草 / 泥土 / 黄金"，成片分布
        // 噪声吃的是**世界绝对坐标**，所以跨区块边界也是连续的，不会在区块接缝上断开
        // （随机数按区块坐标播种，同一块地重开游戏也长一样；换出再读回时数据来自文件，不受影响）
        WorldChunk MakeChunk(int cx, int cz, bool randomMix) const
        {
            WorldChunk c;
            c.cx = cx;
            c.cz = cz;
            c.blocks.reserve((size_t)CHUNK_BLOCKS * CHUNK_BLOCKS);

            for (int j = 0; j < CHUNK_BLOCKS; ++j)
            {
                for (int i = 0; i < CHUNK_BLOCKS; ++i)
                {
                    WorldBlock b;
                    b.x = (int16_t)(cx * CHUNK_BLOCKS + i);
                    b.z = (int16_t)(cz * CHUNK_BLOCKS + j);

                    uint8_t type = 0;
                    if (randomMix)
                    {
                        const float n = TerrainNoise((float)b.x, (float)b.z);
                        if (n > GOLD_NOISE_T)      type = 1;   // 黄金
                        else if (n > DIRT_NOISE_T) type = 2;   // 泥土
                        // 花：比高草稀少得多，并且用一层 5~6 格波长的噪声聚成"花田"
                        else if (HashUnit(b.x, b.z, 0x85EBCA6Bu) < FLOWER_CHANCE &&
                                 ValueNoise(b.x * 0.18f, b.z * 0.18f, 2027u) > 0.50f)
                        {
                            type = 4;                          // 草方块 + 一朵花
                        }
                        // 高草丛只长在草地格上（不站在土坑里、也不长在金块上）：
                        // 逐格 hash 撒点 + 一层 4 格波长的小噪声做"成丛"，比纯随机更像原版平原
                        else if (HashUnit(b.x, b.z, 0x9E3779B9u) < TALL_GRASS_CHANCE &&
                                 ValueNoise(b.x * 0.25f, b.z * 0.25f, 4242u) > 0.48f)
                        {
                            type = 3;                          // 草方块 + 高草丛
                        }
                        // 矮草丛：贴地那层草，比高草常见（9%），用的是另一套 7 格波长的噪声，
                        // 所以它和高草丛形成的"草簇"不会严丝合缝地叠在同一个地方
                        else if (HashUnit(b.x, b.z, 0x27D4EB2Fu) < GRASS_TUFT_CHANCE &&
                                 ValueNoise(b.x * 0.14f, b.z * 0.14f, 8419u) > 0.40f)
                        {
                            type = 5;                          // 草方块 + 矮草丛
                        }
                    }
                    b.type = type;
                    c.blocks.push_back(b);
                }
            }
            return c;
        }

        // ---------- 地表噪声（自带 hash 的 value noise，两层叠加） ----------
        // 一层大尺度（9 格波长）定"哪一片是土/金"，一层小尺度（3.3 格）把边缘打碎，看着更自然
        static uint32_t HashU32(int x, int z, uint32_t seed)
        {
            uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + seed * 2246822519u;
            h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
            return h;
        }

        static float HashUnit(int x, int z, uint32_t seed)
        {
            return (float)(HashU32(x, z, seed) & 0x00FFFFFFu) / 16777215.0f;   // [0,1]
        }

        static float ValueNoise(float x, float z, uint32_t seed)
        {
            const float fx = std::floor(x), fz = std::floor(z);
            const int   xi = (int)fx, zi = (int)fz;
            const float tx = x - fx, tz = z - fz;
            const float sx = tx * tx * (3.0f - 2.0f * tx);   // 平滑插值，避免格子边缘出现折线
            const float sz = tz * tz * (3.0f - 2.0f * tz);

            const float a = HashUnit(xi,     zi,     seed);
            const float b = HashUnit(xi + 1, zi,     seed);
            const float c = HashUnit(xi,     zi + 1, seed);
            const float d = HashUnit(xi + 1, zi + 1, seed);

            const float top = a + (b - a) * sx;
            const float bot = c + (d - c) * sx;
            return top + (bot - top) * sz;                    // [0,1]
        }

        static float TerrainNoise(float x, float z)
        {
            return 0.68f * ValueNoise(x * 0.1111f, z * 0.1111f, 1337u)    // 9 格一个波峰
                 + 0.32f * ValueNoise(x * 0.3030f, z * 0.3030f, 7919u);   // 3.3 格碎边
        }

    public:
        // ---------- 文件读写 ----------（对外可用的整路径版 + 内部 save/N.world 版）
        bool WriteFile(const std::string& name, const std::vector<WorldChunk>& chunks)
        {
            return WriteFileAbs(Path(name), chunks);
        }

        // 按完整路径写：存档目录（Save World/World archive N/world.world）用这个
        // 一律整份重写（trunc），不做"追加一块"：区块集合是流式的、随时会变，
        // 增量维护反而容易和文件内容对不上。文件本身只有几十 KB，重写代价可以忽略。
        // 没有任何端序/结构体兼容处理 —— 换编译器或改 WorldBlock 布局必须把 version 改成 2，
        // 否则老存档会被当成"magic 对但数据错位"，读出来是乱方块（读端目前只校验 version==1）。
        bool WriteFileAbs(const std::string& file, const std::vector<WorldChunk>& chunks)
        {
            std::ofstream f(file, std::ios::binary | std::ios::trunc);
            if (!f) { SDL_Log("[world] 写盘失败: %s", file.c_str()); return false; }

            WorldFileHeader h{};
            std::memcpy(h.magic, "WRLD", 4);
            h.version = 1;
            h.chunkCount = (uint32_t)chunks.size();
            uint32_t total = 0;
            for (const WorldChunk& c : chunks) total += (uint32_t)c.blocks.size();
            h.blockCount = total;
            f.write((const char*)&h, sizeof(h));

            for (const WorldChunk& c : chunks)
            {
                WorldChunkHeader ch{};
                ch.cx = c.cx;
                ch.cz = c.cz;
                ch.count = (int32_t)c.blocks.size();
                f.write((const char*)&ch, sizeof(ch));
                if (!c.blocks.empty())
                    f.write((const char*)c.blocks.data(), (std::streamsize)c.blocks.size() * sizeof(WorldBlock));
            }
            return true;
        }

        std::vector<WorldChunk> ReadFile(const std::string& name)
        {
            return ReadFileAbs(Path(name));
        }

        // 按完整路径读：存档目录里的 world.world
        std::vector<WorldChunk> ReadFileAbs(const std::string& file)
        {
            std::vector<WorldChunk> out;
            std::ifstream f(file, std::ios::binary);
            if (!f) return out;

            WorldFileHeader h{};
            if (!f.read((char*)&h, sizeof(h))) return out;
            if (std::memcmp(h.magic, "WRLD", 4) != 0 || h.version != 1) return out;

            out.reserve(h.chunkCount);
            for (uint32_t k = 0; k < h.chunkCount; ++k)
            {
                WorldChunkHeader ch{};
                if (!f.read((char*)&ch, sizeof(ch))) break;
                WorldChunk c;
                c.cx = ch.cx;
                c.cz = ch.cz;
                if (ch.count > 0)
                {
                    c.blocks.resize((size_t)ch.count);
                    if (!f.read((char*)c.blocks.data(), (std::streamsize)ch.count * sizeof(WorldBlock))) break;
                }
                out.push_back(std::move(c));
            }
            return out;
        }

    private:
        // 从 0.world 里取走指定区块（真的"搬走"：取走后文件里就删掉这一块）
        bool TakeEvicted(int cx, int cz, WorldChunk& outChunk)
        {
            std::vector<WorldChunk> evicted = ReadFile("0.world");
            if (evicted.empty()) return false;

            bool found = false;
            std::vector<WorldChunk> remain;
            remain.reserve(evicted.size());
            for (WorldChunk& c : evicted)
            {
                if (!found && c.cx == cx && c.cz == cz)
                {
                    outChunk = std::move(c);
                    found = true;
                }
                else
                {
                    remain.push_back(std::move(c));
                }
            }
            if (found) WriteFile("0.world", remain);
            return found;
        }
    };
}
