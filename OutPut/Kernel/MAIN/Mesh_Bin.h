#pragma once
// ========== 极简网格二进制缓存：mesh_bin.h ==========
// 目的：把 CPU 侧生成的网格（Vertex 数组 + uint32 索引）原样存盘，
//       下次启动直接读回来上传 GPU，省掉几何生成时间；也能当模型交换格式用。
//
// 文件布局（小端、紧凑、无对齐填充）：
//   [ MeshFileHeader：32 字节 ]
//   [ Vertex × vertexCount ]        每条 vertexStride 字节，即 sizeof(Vertex)
//   [ uint32 × indexCount ]         索引，sizeof(uint32_t)
//
// 说明：
//   * 扩展名没有语义：.mesh / .Model / .bin 随便起，文件格式完全靠 header 里的
//     魔数 + version + stride 校验来识别，与后缀无关。
//   * 只做"同机 / 同 ABI 的缓存"，不做端序或结构体兼容转换；
//     一旦改了 Vertex 布局（加字段、换类型），必须把 MESH_BIN_VERSION +1，
//     否则旧文件会被 stride 校验挡下来（当前是 Edition 1）。
//   * 本文件依赖 Common.h 里的 Vertex / SDL_GPU 上传函数，
//     必须在 Common.h 之后 include（Common.h 末尾已经引了本文件）。
#include <fstream>
#include <cstdint>
#include <filesystem>
#include <string>

namespace EnGine
{
    inline constexpr uint32_t MESH_BIN_MAGIC   = 0x4253484D; // 'M','H','S','B' → 魔数，读盘时校验（小端下内存里就是 MHSB）
    inline constexpr uint32_t MESH_BIN_VERSION = 1;           // 格式版本：改了 Vertex 布局必须 +1，老缓存才会被拒
    inline constexpr uint32_t MESH_MAX_VERTS   = 8'000'000;   // 读盘合法性上限：脏文件头写个 0xFFFFFFFF 也不至于把内存撑爆

    // ========== 路径约定 ==========
    // 缓存目录和后缀集中在这两个常量里：想换目录（assets/models/…）或换后缀（.mesh / .Model）
    // 只改这里，所有调用点跟着变。
    inline constexpr const char* MESH_BIN_DIR = "meshes/";   // 相对 exe 运行目录（x64\Release\meshes）
    inline constexpr const char* MESH_BIN_EXT = ".Model";    // 后缀只是给人看的，格式靠 header 认

    // MeshPath("pig_body") → "meshes/pig_body.Model"
    // 注意返回 std::string，调用时直接 .c_str() 用即可（临时对象的生命周期覆盖整个表达式）
    inline std::string MeshPath(const char* name)
    {
        // 三段直接拼：目录 + 名字 + 后缀，不做存在性检查（文件在不在由调用方 Load/MeshBinExists 判定）
        return std::string(MESH_BIN_DIR) + name + MESH_BIN_EXT;
    }

    // 文件头：8 个 uint32，正好 32 字节，方便将来加字段也保持 4 字节对齐
    struct MeshFileHeader
    {
        uint32_t magic;         // 固定 MESH_BIN_MAGIC，读盘第一道关（认错文件基本全挡在这）
        uint32_t version;       // 固定 MESH_BIN_VERSION，第二道关（Vertex 布局改过就 +1）
        uint32_t vertexCount;   // 顶点个数（读盘时要和文件实际长度对得上）
        uint32_t indexCount;    // 索引个数（三角形数 = indexCount / 3）
        uint32_t vertexStride;  // 每条顶点字节数，= sizeof(Vertex)，第三道关：跨版本改布局会在这里暴露
        uint32_t indexStride;   // 每条索引字节数，= sizeof(uint32_t)（目前恒 4，留字段是为了将来换 16 位索引）
        uint32_t vertexFormat;  // 预留：0 = pos/normal/tangent/uv（当前唯一布局）
        uint32_t reserved;      // 预留，写 0
    };

    // ========== 写盘：把一份网格存成 .mesh ==========
    // 返回 false 只表示"没写成"，不代表网格不可用（调用方照常上传 GPU 即可）
    inline bool SaveMeshBin(
        const char* path,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices)
    {
        // 空网格 / 空路径直接跳过：写一个 0 顶点的缓存，下次读回来还是空，没有意义
        if (!path || vertices.empty())
        {
            SDL_Log("[mesh_bin] 写入跳过：path 为空或顶点为空");
            return false;
        }

        // trunc：整份覆盖写（缓存不需要追加，旧文件必须被清干净）
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out)
        {
            SDL_Log("[mesh_bin] 打开写入失败: %s", path);
            return false;
        }

        // 头里的三个 stride/count 全部按"当前进程里的结构体"算，不写死常量 ——
        // 这样哪怕有人改了 Vertex 忘了改 VERSION，读盘那道 stride 校验也能立刻拦下来
        MeshFileHeader h{};
        h.magic        = MESH_BIN_MAGIC;
        h.version      = MESH_BIN_VERSION;
        h.vertexCount  = (uint32_t)vertices.size();
        h.indexCount   = (uint32_t)indices.size();
        h.vertexStride = (uint32_t)sizeof(Vertex);
        h.indexStride  = (uint32_t)sizeof(uint32_t);
        h.vertexFormat = 0;
        h.reserved     = 0;

        // 三段连续写：头 → 顶点块 → 索引块，中间不插任何填充（读盘顺序必须严格一致）
        out.write(reinterpret_cast<const char*>(&h), sizeof(h));
        out.write(reinterpret_cast<const char*>(vertices.data()),
                  (std::streamsize)(vertices.size() * sizeof(Vertex)));
        // 索引可以为空（纯顶点流 / 只用来算包围盒的中间产物），空就不写这一段
        if (!indices.empty())
        {
            out.write(reinterpret_cast<const char*>(indices.data()),
                      (std::streamsize)(indices.size() * sizeof(uint32_t)));
        }
        out.close();

        // close 之后再查一次状态：磁盘满 / 权限问题时 write 本身可能不报错，落盘才暴露
        if (!out)
        {
            SDL_Log("[mesh_bin] 写入失败: %s", path);
            return false;
        }

        SDL_Log("[mesh_bin] 已写盘 %s（%u 顶点 / %u 索引 / %u 三角形）",
                path, h.vertexCount, h.indexCount, h.indexCount / 3);
        return true;
    }

    // ========== 读盘：把 .mesh 读回 CPU 侧数组 ==========
    // 任何一项校验不过都返回 false 并清空输出 —— 调用方据此决定"重新生成"
    inline bool LoadMeshBin(
        const char* path,
        std::vector<Vertex>& outVertices,
        std::vector<uint32_t>& outIndices)
    {
        // 先清空：读失败时保证调用方拿到的一定是空数组，不会残留上一次的内容
        outVertices.clear();
        outIndices.clear();
        if (!path) return false;

        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            SDL_Log("[mesh_bin] 文件不存在: %s", path);
            return false;
        }

        // 第 1 关：魔数。不是 'MHSB' 就压根不是本格式（可能是别的二进制或写了一半的文件）
        MeshFileHeader h{};
        in.read(reinterpret_cast<char*>(&h), sizeof(h));
        if (!in || h.magic != MESH_BIN_MAGIC)
        {
            SDL_Log("[mesh_bin] 魔数不符，不是 mesh 文件: %s", path);
            return false;
        }
        // 第 2 关：版本号。Vertex 加过字段就靠这里把老缓存判死
        if (h.version != MESH_BIN_VERSION)
        {
            SDL_Log("[mesh_bin] 版本不符（文件 %u / 期望 %u）: %s",
                    h.version, MESH_BIN_VERSION, path);
            return false;
        }
        // 第 3 关：顶点/索引步长 + 布局编号。步长对不上就直接读不出正确数据，早点挡掉
        if (h.vertexStride != (uint32_t)sizeof(Vertex) ||
            h.indexStride  != (uint32_t)sizeof(uint32_t) ||
            h.vertexFormat != 0)
        {
            SDL_Log("[mesh_bin] 顶点布局不符（stride %u / %u）: %s",
                    h.vertexStride, (uint32_t)sizeof(Vertex), path);
            return false;
        }
        // 第 4 关：数量合法性。0 顶点没有意义；超过上限按脏文件处理（防止 resize 直接吃满内存）
        if (h.vertexCount == 0 || h.vertexCount > MESH_MAX_VERTS)
        {
            SDL_Log("[mesh_bin] 顶点数非法: %u", h.vertexCount);
            return false;
        }

        // 顶点块：一次 resize 再整块 read，比逐条读快得多
        outVertices.resize(h.vertexCount);
        in.read(reinterpret_cast<char*>(outVertices.data()),
                (std::streamsize)(h.vertexCount * sizeof(Vertex)));
        // 截断（文件被拷贝时中断 / 磁盘坏块）：流状态会置 fail，这里必须清空后返回
        if (!in)
        {
            SDL_Log("[mesh_bin] 顶点数据截断: %s", path);
            outVertices.clear();
            return false;
        }

        // 索引块：indexCount 为 0 表示这个缓存只有顶点（合法），跳过这一段
        if (h.indexCount > 0)
        {
            outIndices.resize(h.indexCount);
            in.read(reinterpret_cast<char*>(outIndices.data()),
                    (std::streamsize)(h.indexCount * sizeof(uint32_t)));
            if (!in)
            {
                SDL_Log("[mesh_bin] 索引数据截断: %s", path);
                outVertices.clear();    // 顶点也要清：只返回半份数据等于把错误传下去
                outIndices.clear();
                return false;
            }
        }

        SDL_Log("[mesh_bin] 已读入 %s（%u 顶点 / %u 索引）",
                path, (uint32_t)outVertices.size(), (uint32_t)outIndices.size());
        return true;
    }

    // 只判断文件在不在（用于决定是否需要重新生成）
    // 注意：不做格式校验 —— 文件存在但内容坏了，要等 LoadMeshBin 才会发现
    inline bool MeshBinExists(const char* path)
    {
        if (!path) return false;
        std::ifstream in(path, std::ios::binary);
        return (bool)in;
    }

    // ========== 缓存失效判断：.mesh 比"生成它的源码"旧 → 视为过期 ==========
    // 改动 Models\*.h / Common.h / Mesh_Bin.h 后不用再手删 .mesh，这里会自动重建。
    // 做法：从当前工作目录（= exe 目录）逐级往上找源码树
    //       MAIN\kernel_compiler\New_Rasterize_one\Models，取该目录下所有 .h、
    //       以及同级的 Common.h / Mesh_Bin.h 的最新修改时间，和 .mesh 的修改时间比。
    // 找不到源码树（只分发二进制 / 换了目录结构）时退化成旧行为：文件在就用。
    inline bool MeshBinIsStale(const char* path)
    {
        namespace fs = std::filesystem;

        if (!path) return true;                        // 没路径 → 当作"必须生成"
        std::error_code ec;
        const fs::path meshPath(path);
        if (!fs::exists(meshPath, ec)) return true;     // 缓存不存在 → 生成

        const fs::file_time_type meshTime = fs::last_write_time(meshPath, ec);
        if (ec) return true;                            // 取不到时间（权限/文件被占）→ 生成，宁可重算

        // 往上找源码树（最多 8 层：x64\Debug / Demo\x64\Debug 之类的布局都够）
        // 注意这里的目录名写死成 kernel_compiler\New_Rasterize_one，是工程早期的工作目录名；
        // 现在的实际源码树是 MAIN\Models —— 找不到就会直接 return false（不判失效），
        // 也就是"改了生成器但缓存不更新"的那类诡异现象的来源，见文件末尾的注释。
        fs::path dir = fs::current_path(ec);
        fs::path srcRoot;
        for (int depth = 0; depth < 8; ++depth)
        {
            const fs::path cand = dir / "MAIN" / "kernel_compiler" / "New_Rasterize_one";
            if (fs::exists(cand / "Models", ec))
            {
                srcRoot = cand;
                break;
            }
            if (!dir.has_parent_path()) break;          // 到盘根了，再往上没有意义
            dir = dir.parent_path();
        }
        if (srcRoot.empty()) return false;   // 没源码可依 → 不判失效（分发给别人时靠这条不误删缓存）

        // 取所有生成器头文件的最新时间：只要有一个比缓存新，就认为缓存过期
        fs::file_time_type newest = fs::file_time_type::min();
        auto touch = [&](const fs::path& p)
        {
            std::error_code e2;
            if (!fs::exists(p, e2)) return;
            const fs::file_time_type t = fs::last_write_time(p, e2);
            if (!e2 && t > newest) newest = t;
        };

        touch(srcRoot / "Common.h");        // 顶点结构体、方块拼装工具都在这里，改了会影响所有网格
        touch(srcRoot / "Mesh_Bin.h");      // 本文件自己的布局约定
        for (const fs::directory_entry& e : fs::directory_iterator(srcRoot / "Models", ec))
        {
            if (e.is_regular_file(ec) && e.path().extension() == ".h")
                touch(e.path());            // Models\*.h：每个模型各自的生成器
        }

        if (newest == fs::file_time_type::min()) return false;   // 一个源文件都没摸到 → 不判失效
        if (newest > meshTime)
        {
            SDL_Log("[mesh_bin] %s 缓存过期（源码比缓存新），重新生成", path);
            return true;
        }
        return false;                       // 缓存不旧 → 直接读盘，跳过生成
    }

    // ========== 上传 GPU：读盘 → 顶点/索引缓冲 ==========
    // 成功时 outVBuf / outIBuf 由调用方负责 SDL_ReleaseGPUBuffer
    inline bool LoadMeshBinToBuffers(
        SDL_GPUDevice* device,
        const char* path,
        SDL_GPUBuffer*& outVBuf,
        SDL_GPUBuffer*& outIBuf,
        uint32_t& outIndexCount)
    {
        // 三个输出先置空：失败时调用方看到的一定是"没有缓冲"，不会拿着野指针去画
        outVBuf = nullptr;
        outIBuf = nullptr;
        outIndexCount = 0;
        if (!device || !path) return false;

        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        if (!LoadMeshBin(path, vertices, indices)) return false;

        uint32_t vCount = 0;                                    // 顶点数这里用不上，只为凑 CreateAndUpload 的出参
        outVBuf = CreateAndUploadVertexBuffer(device, vertices, vCount);
        if (!outVBuf)
        {
            SDL_Log("[mesh_bin] 顶点缓冲创建失败: %s", path);
            return false;
        }
        if (!indices.empty())
        {
            outIBuf = CreateAndUploadIndexBuffer(device, indices, outIndexCount);
            if (!outIBuf)
            {
                SDL_Log("[mesh_bin] 索引缓冲创建失败: %s", path);
                SDL_ReleaseGPUBuffer(device, outVBuf);          // 半套缓冲没有意义，先把顶点缓冲还回去
                outVBuf = nullptr;
                return false;
            }
        }
        return true;
    }

    // ========== 缓存入口：有 .mesh 就读，没有就生成并落盘 ==========
    // build：可调用对象，签名 void(std::vector<Vertex>&, std::vector<uint32_t>&)
    //        通常是 GenerateEnderman / GenerateCylinder 这类生成器
    template <typename BuildFn>
    inline bool LoadOrBuildMeshBuffers(
        SDL_GPUDevice* device,
        const char* path,
        BuildFn&& build,
        SDL_GPUBuffer*& outVBuf,
        SDL_GPUBuffer*& outIBuf,
        uint32_t& outIndexCount,
        DirectX::XMFLOAT3* outLocalCenter = nullptr)   // 可选：局部空间包围盒中心（描边壳绕它缩放才均匀）
    {
        outVBuf = nullptr;
        outIBuf = nullptr;
        outIndexCount = 0;
        if (!device || !path) return false;

        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;

        // 局部包围盒中心：描边壳是"以中心为球心把顶点外推"，中心算错 → 描边一边粗一边细。
        // 这里统一按 AABB 中点算，空网格退化成原点。
        auto fillCenter = [&]()
        {
            if (!outLocalCenter) return;                        // 调用方没要，纯 CPU 负担，直接跳过
            if (vertices.empty()) { *outLocalCenter = { 0.0f, 0.0f, 0.0f }; return; }
            float mnx = vertices[0].pos[0], mny = vertices[0].pos[1], mnz = vertices[0].pos[2];
            float mxx = mnx, mxy = mny, mxz = mnz;
            for (const Vertex& v : vertices)
            {
                // 手写 min/max 而不是 std::min：这里在初始化阶段只跑一次，但省掉 include 和模板实例化
                mnx = (v.pos[0] < mnx) ? v.pos[0] : mnx;  mxx = (v.pos[0] > mxx) ? v.pos[0] : mxx;
                mny = (v.pos[1] < mny) ? v.pos[1] : mny;  mxy = (v.pos[1] > mxy) ? v.pos[1] : mxy;
                mnz = (v.pos[2] < mnz) ? v.pos[2] : mnz;  mxz = (v.pos[2] > mxz) ? v.pos[2] : mxz;
            }
            *outLocalCenter = { (mnx + mxx) * 0.5f, (mny + mxy) * 0.5f, (mnz + mxz) * 0.5f };
        };

        // 有缓存且没过期 → 直接读盘上传；过期（源码比缓存新）就落到下面重新生成
        if (!MeshBinIsStale(path))
        {
            if (LoadMeshBin(path, vertices, indices))
            {
                uint32_t vCount = 0;
                outVBuf = CreateAndUploadVertexBuffer(device, vertices, vCount);
                if (!outVBuf) return false;
                outIBuf = CreateAndUploadIndexBuffer(device, indices, outIndexCount);
                if (!outIBuf)
                {
                    SDL_ReleaseGPUBuffer(device, outVBuf);
                    outVBuf = nullptr;
                    return false;
                }
                // 命中缓存也要算中心：描边壳不关心数据来自磁盘还是现场生成
                fillCenter();
                return true;
            }
            // 读失败（版本/布局变化或文件损坏）→ 落到下面的重新生成
            // 注意这里不 SaveMeshBin 也不报致命错：一条日志就够，重建会自动覆盖坏缓存
            SDL_Log("[mesh_bin] %s 读取失败，改为重新生成", path);
        }

        // 真正生成：build 里自己负责居中 / 落地 / 缩放，缓存里存的是"最终局部坐标"
        build(vertices, indices);
        if (vertices.empty()) return false;      // 生成器没产出 → 不落盘（避免写出 0 顶点垃圾缓存）
        fillCenter();

        // 写盘失败不算错误：没缓存照样能跑，下次大不了再生成一次
        SaveMeshBin(path, vertices, indices);

        // 落盘之后仍用内存里这份直接上传，省掉一次"写完再读回来"的往返
        uint32_t vCount = 0;
        outVBuf = CreateAndUploadVertexBuffer(device, vertices, vCount);
        if (!outVBuf) return false;
        outIBuf = CreateAndUploadIndexBuffer(device, indices, outIndexCount);
        if (!outIBuf)
        {
            SDL_ReleaseGPUBuffer(device, outVBuf);
            outVBuf = nullptr;
            return false;
        }
        return true;
    }

    // 释放一对缓冲（空指针安全）：先索引后顶点，顺序随意，但两个都要置空，
    // 否则上层再调一次 ReleaseMeshBuffers 会二次释放同一个 handle
    inline void ReleaseMeshBuffers(SDL_GPUDevice* device, SDL_GPUBuffer*& vbuf, SDL_GPUBuffer*& ibuf)
    {
        if (!device) return;
        if (ibuf) { SDL_ReleaseGPUBuffer(device, ibuf); ibuf = nullptr; }
        if (vbuf) { SDL_ReleaseGPUBuffer(device, vbuf); vbuf = nullptr; }
    }
}
