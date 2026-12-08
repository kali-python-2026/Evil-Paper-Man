#pragma once
// ============================================================================
// Model_GltfImport.h —— 外部模型导入（GLB / glTF 2.0 二进制容器）
//
// 只用一处：把下载来的 .glb（雷电将军那种 rip 出来的 MMD/游戏模型）读成
// 引擎自己的 Vertex + index 数组，之后由 Luce.cpp 交给 Mesh_Bin 落成 .Model 缓存。
//
// 设计取舍：
//   1) 不引第三方 glTF 库（tinygltf 之类要改 vcpkg / 改工程依赖，用户明确不让动
//      vcxproj 的 include/lib 指向），所以这里内嵌一个"只够用"的 JSON 解析器；
//   2) 不处理蒙皮（JOINTS_0 / WEIGHTS_0 直接忽略）—— 只取绑定姿势的静态几何；
//   3) 四个 primitive 全部合进一份顶点数组；每个 primitive 的 UV 平移到图集的
//      对应象限（atlasQuads=4 时按 2×2 摆放），这样一张贴图就能覆盖全部部件；
//   4) 导入完把包围盒归位：X/Z 居中、脚底落到 y=0、可选缩放到指定身高。
//
// 读这份代码的顺序建议：ImportGLB（唯一入口，第 296 行）→ ReadFloats / ReadIndices
// （accessor 解包）→ JSON 那一段（只在 doc 解析失败时才需要看）。
// ============================================================================

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>

namespace EnGine
{
    namespace Gltf
    {
        // ---------------------------------------------------------------- JSON
        // 极简 JSON：够解析 GLB 里的 chunk 0 就行（对象 / 数组 / 数字 / 字符串 / bool / null）
        // 故意不做：错误定位、注释、\u 转义转码、数字的 inf/nan —— glTF 的 JSON 不会用到这些。
        struct Value
        {
            // 六种类型对应 JSON 的全部语法；type 是"当前这个节点是什么"，用同一个结构体硬塞所有分支
            enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;

            double num = 0.0;       // type==Num 时的值（全部按 double 存，避免 int/float 两套）
            bool   b = false;       // type==Bool
            std::string str;        // type==Str（也用来看 "VEC3" / "SCALAR" 这类语义字符串）

            std::vector<Value> arr;                                   // type==Arr
            std::vector<std::pair<std::string, Value>> obj;           // type==Obj：用 vector 保序，Find 线性扫

            // 对象里按键名找值；找不到返回 nullptr（调用方一律要判空，glTF 里很多字段是可选的）
            const Value* Find(const char* key) const
            {
                for (const auto& kv : obj)
                    if (kv.first == key) return &kv.second;
                return nullptr;
            }

            // 数组里按下标取值；不是数组或越界返回 nullptr
            const Value* At(size_t i) const
            {
                if (type != Arr || i >= arr.size()) return nullptr;
                return &arr[i];
            }

            double D(double def = 0.0) const { return type == Num ? num : def; }   // 取数字，缺省给 def
            int    I(int def = 0) const { return type == Num ? (int)num : def; }   // 取整数（accessor 索引/bufferView 索引都走这里）
            bool   OK() const { return type != Null; }                            // 判断"这个键到底存不存在"
        };

        // 跳过空白：JSON 允许任意缩进/换行，解析器所有入口都先过一遍
        inline void SkipWs(const char*& p)
        {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        }

        // 解析一个字符串字面量（p 必须指向开头的引号），成功时 p 停在收尾引号之后
        inline bool ParseString(const char*& p, std::string& out)
        {
            if (*p != '"') return false;      // 不是字符串 → 语法错
            ++p;                              // 跳过开头引号
            out.clear();
            while (*p && *p != '"')
            {
                if (*p == '\\')               // 转义序列
                {
                    ++p;                      // 跳过反斜杠，看下一个字符
                    switch (*p)
                    {
                    case 'n': out.push_back('\n'); break;
                    case 't': out.push_back('\t'); break;
                    case 'r': out.push_back('\r'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'u':   // \uXXXX：只做跳过，路径/名字里出现中文的概率极低
                        p += 4;               // 四个十六进制位直接丢（不做码点合成）
                        break;
                    default:  out.push_back(*p); break;   // \" \\ \/ 之类：原样保留那个字符
                    }
                    ++p;
                }
                else
                {
                    out.push_back(*p++);      // 普通字符
                }
            }
            if (*p != '"') return false;      // 到结尾都没碰到收尾引号 → 未闭合字符串
            ++p;
            return true;
        }

        inline bool ParseValue(const char*& p, Value& out);   // 前置声明：对象/数组要互相递归

        // 解析数组：[v, v, ...]，空数组 "[]" 直接成功返回
        inline bool ParseArray(const char*& p, Value& out)
        {
            out.type = Value::Arr;
            ++p;                    // '['
            SkipWs(p);
            if (*p == ']') { ++p; return true; }      // 空数组
            while (true)
            {
                Value item;
                if (!ParseValue(p, item)) return false;
                out.arr.push_back(std::move(item));
                SkipWs(p);
                if (*p == ',') { ++p; SkipWs(p); continue; }   // 还有下一个元素
                if (*p == ']') { ++p; return true; }            // 正常收尾
                return false;                                   // 既不是 ',' 也不是 ']' → 语法错
            }
        }

        // 解析对象：{"k": v, ...}，键值对按出现顺序存进 vector（glTF 里顺序不影响语义，但 Find 要能命中）
        inline bool ParseObject(const char*& p, Value& out)
        {
            out.type = Value::Obj;
            ++p;                    // '{'
            SkipWs(p);
            if (*p == '}') { ++p; return true; }      // 空对象
            while (true)
            {
                std::string key;
                if (!ParseString(p, key)) return false;   // 键必须是字符串
                SkipWs(p);
                if (*p != ':') return false;              // 键后面必须紧跟冒号
                ++p;
                SkipWs(p);
                Value item;
                if (!ParseValue(p, item)) return false;   // 值可以是任意 JSON 类型
                out.obj.emplace_back(std::move(key), std::move(item));
                SkipWs(p);
                if (*p == ',') { ++p; SkipWs(p); continue; }
                if (*p == '}') { ++p; return true; }
                return false;
            }
        }

        // 分发：看当前字符决定走哪条分支。数字交给 strtod（它自带符号/小数/指数支持）
        inline bool ParseValue(const char*& p, Value& out)
        {
            SkipWs(p);
            switch (*p)
            {
            case '{': return ParseObject(p, out);
            case '[': return ParseArray(p, out);
            case '"': out.type = Value::Str; return ParseString(p, out.str);
            // true/false/null 三个字面量：用 strncmp 校验前缀，长度对不上就当语法错
            case 't': if (strncmp(p, "true", 4) == 0) { p += 4; out.type = Value::Bool; out.b = true; return true; } return false;
            case 'f': if (strncmp(p, "false", 5) == 0) { p += 5; out.type = Value::Bool; out.b = false; return true; } return false;
            case 'n': if (strncmp(p, "null", 4) == 0) { p += 4; out.type = Value::Null; return true; } return false;
            default: break;
            }
            // 数字：strtod 会吃掉开头的正负号、小数点、e 指数；
            // end == p 说明一个字符都没吃到 → 这里确实不是数字，返回失败
            char* end = nullptr;
            out.type = Value::Num;
            out.num = std::strtod(p, &end);
            if (end == p) return false;
            p = end;
            return true;
        }

        // ------------------------------------------------------------ accessor
        // glTF 的 type 字符串 → 分量个数（VEC3 = 位置/法线，VEC2 = UV，SCALAR = 索引）
        inline int ComponentCount(const std::string& type)
        {
            if (type == "SCALAR") return 1;
            if (type == "VEC2")   return 2;
            if (type == "VEC3")   return 3;
            if (type == "VEC4")   return 4;
            return 0;                                   // 未知类型 → 0，调用方据此判非法
        }

        // glTF 的 componentType 枚举值 → 每分量字节数（这几个数字是规范里写死的，不是魔数）
        inline size_t ComponentSize(int componentType)
        {
            switch (componentType)
            {
            case 5120: return 1;   // BYTE
            case 5121: return 1;   // UNSIGNED_BYTE
            case 5122: return 2;   // SHORT
            case 5123: return 2;   // UNSIGNED_SHORT
            case 5125: return 4;   // UNSIGNED_INT
            case 5126: return 4;   // FLOAT
            default: return 0;     // 未知（含 5124 INT）→ 不支持
            }
        }

        // 把一段原始字节按 componentType 解成一个 float。
        // normalized=true 时按规范把整数满量程映射到 0..1（有符号映射到 -1..1），
        // 否则直接数值转 float（索引、整数属性走这条）。
        inline float ReadComponent(const unsigned char* addr, int componentType, bool normalized)
        {
            switch (componentType)
            {
            case 5126: { float f; std::memcpy(&f, addr, 4); return f; }                                    // FLOAT：原样
            case 5125: { uint32_t u; std::memcpy(&u, addr, 4); return (float)u; }                          // UNSIGNED_INT
            case 5123: { uint16_t u; std::memcpy(&u, addr, 2); return normalized ? (float)u / 65535.0f : (float)u; }
            case 5122: { int16_t  s; std::memcpy(&s, addr, 2); return normalized ? (float)s / 32767.0f : (float)s; }
            case 5121: { uint8_t  u; std::memcpy(&u, addr, 1); return normalized ? (float)u / 255.0f : (float)u; }
            case 5120: { int8_t   s; std::memcpy(&s, addr, 1); return normalized ? (float)s / 127.0f : (float)s; }
            default: return 0.0f;                                                                         // 不支持的类型给 0
            }
        }

        // 读一个 accessor 的全部标量（comps 分量交错），失败返回空
        // 关键点：accessor 本身可能带 byteOffset，它指向的 bufferView 也可能带 byteOffset /
        // byteStride；三者叠加才是第 i 个元素的真实地址，任何一处算错都会读出乱数据。
        inline std::vector<float> ReadFloats(
            const Value& doc, const unsigned char* binBase, size_t binSize, int accessorIndex)
        {
            std::vector<float> out;
            const Value* accessors = doc.Find("accessors");
            const Value* views = doc.Find("bufferViews");
            const Value* acc = accessors ? accessors->At((size_t)accessorIndex) : nullptr;
            if (!acc || !views) return out;            // 没有 accessors/bufferViews → 谈不上读

            int viewIndex = acc->Find("bufferView") ? acc->Find("bufferView")->I(-1) : -1;
            if (viewIndex < 0) return out;                     // 稀疏/无 bufferView 的 accessor 不处理
            const Value* view = views->At((size_t)viewIndex);
            if (!view) return out;

            // 一次取齐 accessor 的四个描述字段：个数、分量类型、分量个数、是否归一化
            int count = acc->Find("count") ? acc->Find("count")->I(0) : 0;
            int compType = acc->Find("componentType") ? acc->Find("componentType")->I(0) : 0;
            const Value* typeV = acc->Find("type");
            int comps = typeV ? ComponentCount(typeV->str) : 0;
            bool normalized = acc->Find("normalized") ? acc->Find("normalized")->b : false;
            size_t compSize = ComponentSize(compType);
            if (count <= 0 || comps <= 0 || compSize == 0) return out;   // 任何一个字段非法 → 空结果

            // 三层偏移：bufferView 起点 + accessor 起点
            size_t viewOffset = view->Find("byteOffset") ? (size_t)view->Find("byteOffset")->D(0) : 0;
            size_t accOffset = acc->Find("byteOffset") ? (size_t)acc->Find("byteOffset")->D(0) : 0;
            size_t elemSize = compSize * (size_t)comps;                  // 一个元素的"紧凑"大小
            // byteStride：多个属性打包在同一个 bufferView 时用（交错布局），没有就按紧凑算
            size_t stride = view->Find("byteStride") ? (size_t)view->Find("byteStride")->D(0) : elemSize;
            if (stride == 0) stride = elemSize;

            // 越界检查：最后一个元素的最后一个分量必须还在 bin 块里，否则直接失败
            size_t need = viewOffset + accOffset + stride * (size_t)(count - 1) + elemSize;
            if (need > binSize) return out;

            const unsigned char* base = binBase + viewOffset + accOffset;
            out.resize((size_t)count * (size_t)comps);      // 输出是扁平数组：i*comps + c
            for (int i = 0; i < count; ++i)
            {
                const unsigned char* v = base + stride * (size_t)i;    // 第 i 个元素起点
                for (int c = 0; c < comps; ++c)
                    out[(size_t)i * comps + c] = ReadComponent(v + compSize * (size_t)c, compType, normalized);
            }
            return out;
        }

        // 读索引 accessor：只支持 UNSIGNED_BYTE / UNSIGNED_SHORT / UNSIGNED_INT 三种
        inline std::vector<uint32_t> ReadIndices(
            const Value& doc, const unsigned char* binBase, size_t binSize, int accessorIndex)
        {
            std::vector<uint32_t> out;
            const Value* accessors = doc.Find("accessors");
            const Value* views = doc.Find("bufferViews");
            const Value* acc = accessors ? accessors->At((size_t)accessorIndex) : nullptr;
            if (!acc || !views) return out;

            int viewIndex = acc->Find("bufferView") ? acc->Find("bufferView")->I(-1) : -1;
            if (viewIndex < 0) return out;
            const Value* view = views->At((size_t)viewIndex);
            if (!view) return out;

            int count = acc->Find("count") ? acc->Find("count")->I(0) : 0;
            int compType = acc->Find("componentType") ? acc->Find("componentType")->I(0) : 0;
            size_t compSize = ComponentSize(compType);
            // 索引只能 1/2/4 字节；compSize>4 说明拿到的是 FLOAT 之类，按非法处理
            if (count <= 0 || compSize == 0 || compSize > 4) return out;

            size_t viewOffset = view->Find("byteOffset") ? (size_t)view->Find("byteOffset")->D(0) : 0;
            size_t accOffset = acc->Find("byteOffset") ? (size_t)acc->Find("byteOffset")->D(0) : 0;
            // 索引通常不带 byteStride（元素天然 1/2/4 字节对齐），缺省按 compSize 走
            size_t stride = view->Find("byteStride") ? (size_t)view->Find("byteStride")->D(0) : compSize;
            if (stride == 0) stride = compSize;
            if (viewOffset + accOffset + stride * (size_t)(count - 1) + compSize > binSize) return out;

            const unsigned char* base = binBase + viewOffset + accOffset;
            out.resize((size_t)count);
            for (int i = 0; i < count; ++i)
            {
                const unsigned char* v = base + stride * (size_t)i;
                switch (compType)
                {
                case 5125: { uint32_t u; std::memcpy(&u, v, 4); out[(size_t)i] = u; break; }
                case 5123: { uint16_t u; std::memcpy(&u, v, 2); out[(size_t)i] = u; break; }
                case 5121: { uint8_t  u; std::memcpy(&u, v, 1); out[(size_t)i] = u; break; }
                default: out[(size_t)i] = 0u; break;      // 其它类型（如 FLOAT）按 0 处理，不会崩但要靠上层挡
                }
            }
            return out;
        }

        // ------------------------------------------------------------- 导入入口
        // glbPath       : 源 .glb（二进制 GLB，非 .gltf+.bin 分离格式）
        // outVertices   : 合并后的顶点
        // outIndices    : 合并后的索引
        // atlasQuads    : 贴图平铺格数（4 = 四个 primitive 按 2×2 塞进一张图集；0 = 不动 UV）
        // targetHeight  : >0 时把模型等比缩放到这个身高（单位米）；0 = 保持原尺寸
        //
        // 坐标处理：模型自带的 mesh 节点没有变换（顶点已是模型空间），所以只做
        // "X/Z 居中 + 脚底落到 y=0" 的平移；Armature 那 -90° 旋转只作用在骨骼上，几何不用管。
        //
        // 注意：这里不读 node 的 TRS（平移/旋转/缩放）—— 雷电将军这套模型正好是全单位变换，
        // 换个带动画节点的 glb 进来说不准会歪，那时才需要在 mesh 外面再乘一次节点矩阵。
        inline bool ImportGLB(
            const char* glbPath,
            std::vector<Vertex>& outVertices,
            std::vector<uint32_t>& outIndices,
            int atlasQuads,
            float targetHeight)
        {
            outVertices.clear();     // 失败时调用方拿到的必须是空数组，不能残留上次导入的东西
            outIndices.clear();

            std::ifstream in(glbPath, std::ios::binary);
            if (!in)
            {
                SDL_Log("[glb] 打开失败: %s", glbPath);
                return false;
            }
            std::vector<unsigned char> file;
            {
                // 先 seek 到末尾问长度，再 seek 回来整体读 —— 一次性读进内存，后面所有 accessor 都在里面切
                in.seekg(0, std::ios::end);
                std::streamoff bytes = in.tellg();
                in.seekg(0, std::ios::beg);
                if (bytes <= 0)
                {
                    SDL_Log("[glb] 文件为空: %s", glbPath);
                    return false;
                }
                file.resize((size_t)bytes);
                in.read(reinterpret_cast<char*>(file.data()), bytes);
                in.close();
            }

            // GLB 容器头：magic 'glTF' + version + 总长度，最短也要 12 字节；这里按 32 字节挡，等于顺带要求至少有一个 chunk
            if (file.size() < 32 || std::memcmp(file.data(), "glTF", 4) != 0)
            {
                SDL_Log("[glb] 不是 GLB 容器: %s", glbPath);
                return false;
            }

            // 布局：[0..3]magic [4..7]version [8..11]总长 [12..15]chunk0长度 [16..19]chunk0类型 "JSON" [20..]JSON 内容
            uint32_t jsonLen = 0;
            std::memcpy(&jsonLen, file.data() + 12, 4);
            size_t jsonOff = 20;                     // JSON 内容从第 20 字节开始（12 头部 + 4 长度 + 4 类型）
            if (jsonOff + jsonLen + 8 > file.size())   // +8：后面还得有 BIN chunk 的头
            {
                SDL_Log("[glb] JSON chunk 长度越界");
                return false;
            }

            // chunk 0 是 JSON，chunk 1 是 BIN（内嵌顶点数据）
            std::string json(file.data() + jsonOff, file.data() + jsonOff + jsonLen);
            size_t binChunkOff = jsonOff + jsonLen;             // BIN chunk 头的位置
            uint32_t binLen = 0;
            std::memcpy(&binLen, file.data() + binChunkOff, 4); // BIN chunk 的长度
            const unsigned char* binBase = file.data() + binChunkOff + 8;   // 跳过 4 长度 + 4 类型 "BIN\0"
            size_t binSize = binLen;
            // 文件尾可能被截断：长度按"实际还剩多少"夹一下，读 accessor 时越界检查会兜住
            if (binChunkOff + 8 + binSize > file.size()) binSize = file.size() - binChunkOff - 8;

            const char* p = json.c_str();
            Value doc;
            if (!ParseValue(p, doc) || doc.type != Value::Obj)   // glTF 顶层必须是对象
            {
                SDL_Log("[glb] JSON 解析失败");
                return false;
            }

            const Value* meshes = doc.Find("meshes");
            if (!meshes || meshes->type != Value::Arr)
            {
                SDL_Log("[glb] 没有 meshes");
                return false;
            }

            int primCounter = 0;    // 已经成功吃进来的 primitive 个数 —— 图集象限就按这个序号分配
            int skipped = 0;        // 没吃进来的（缺 POSITION / 顶点太少 / 索引全空），只用于日志
            for (size_t mi = 0; mi < meshes->arr.size(); ++mi)
            {
                const Value* mesh = meshes->At(mi);
                const Value* prims = mesh ? mesh->Find("primitives") : nullptr;
                if (!prims) continue;               // 没 primitives 的 mesh 直接跳过

                for (size_t pi = 0; pi < prims->arr.size(); ++pi)
                {
                    const Value* prim = prims->At(pi);
                    if (!prim) continue;
                    const Value* attrs = prim->Find("attributes");
                    // POSITION 是硬要求，没有就没法画；NORMAL / TEXCOORD_0 缺失各有兜底
                    const Value* posAcc = attrs ? attrs->Find("POSITION") : nullptr;
                    if (!posAcc)
                    {
                        ++skipped;
                        continue;
                    }

                    auto positions = ReadFloats(doc, binBase, binSize, posAcc->I());
                    if (positions.size() < 3) { ++skipped; continue; }   // 连一个顶点都凑不齐

                    size_t vcount = positions.size() / 3;    // 扁平 XYZ → 顶点个数

                    // 法线和 UV 都是可选的：缺了就走下面的默认值（法线朝上、UV 归零）
                    auto normals = attrs->Find("NORMAL")
                        ? ReadFloats(doc, binBase, binSize, attrs->Find("NORMAL")->I())
                        : std::vector<float>();
                    auto uvs = attrs->Find("TEXCOORD_0")
                        ? ReadFloats(doc, binBase, binSize, attrs->Find("TEXCOORD_0")->I())
                        : std::vector<float>();
                    auto indices = prim->Find("indices")
                        ? ReadIndices(doc, binBase, binSize, prim->Find("indices")->I())
                        : std::vector<uint32_t>();
                    if (indices.empty())     // 没有索引就当三角形列表（顶点本来就按三角形顺序排好）
                    {
                        for (uint32_t i = 0; i < (uint32_t)vcount; ++i) indices.push_back(i);
                    }
                    else
                    {
                        // 这套模型每个 primitive 的索引数不是 3 的倍数（尾部有 1~2 个对齐填充），
                        // 直接拼进大缓冲会让后面所有 primitive 的三角形错位，模型碎成一团细长片。
                        // 所以每个 primitive 只取整三角形的部分，保证拼完仍是 3 的整数倍。
                        size_t usable = indices.size() - indices.size() % 3;
                        indices.resize(usable);
                        if (indices.empty()) { ++skipped; continue; }
                    }

                    // UV 平移到图集象限（2×2 时：0=左上，1=右上，2=左下，3=右下）
                    // grid 是每边的格数：4 格 → 2×2；其它值（比如 1）退化成整张图不切
                    float uScale = 1.0f, vScale = 1.0f, uOff = 0.0f, vOff = 0.0f;
                    if (atlasQuads >= 4)
                    {
                        int grid = (atlasQuads == 4) ? 2 : 1;
                        int q = primCounter % atlasQuads;         // 按"第几个成功导入的 primitive"轮换象限
                        uScale = 1.0f / (float)grid;              // 一个象限占的 UV 宽度（2×2 时 = 0.5）
                        vScale = 1.0f / (float)grid;
                        uOff = (float)(q % grid) * uScale;         // 列
                        vOff = (float)(q / grid) * vScale;         // 行（v 向下为正，贴图图集的左下/右下顺序按此约定）
                    }

                    // 合并进大数组：索引要整体加上"本 primitive 起始顶点号"的偏移
                    uint32_t baseIndex = (uint32_t)outVertices.size();
                    outVertices.reserve(outVertices.size() + vcount);
                    for (size_t i = 0; i < vcount; ++i)
                    {
                        Vertex v{};                             // 全部清零，缺字段就保持默认
                        v.pos[0] = positions[i * 3 + 0];
                        v.pos[1] = positions[i * 3 + 1];
                        v.pos[2] = positions[i * 3 + 2];

                        // 法线：够长就用，不够（缺失或被截断）就统一给 (0,1,0)，至少不会算出 NaN
                        if (normals.size() >= (i + 1) * 3)
                        {
                            v.normal[0] = normals[i * 3 + 0];
                            v.normal[1] = normals[i * 3 + 1];
                            v.normal[2] = normals[i * 3 + 2];
                        }
                        else
                        {
                            v.normal[0] = 0.0f; v.normal[1] = 1.0f; v.normal[2] = 0.0f;
                        }

                        // 切线先给个占位，三角形建完再统一按 UV 反算（TBN 才不至于退化）
                        v.tangent[0] = 1.0f; v.tangent[1] = 0.0f; v.tangent[2] = 0.0f;

                        if (uvs.size() >= (i + 1) * 2)
                        {
                            float du = uvs[i * 2 + 0];
                            float dv = uvs[i * 2 + 1];
                            // 这套模型的 UV 不在 0..1 内（最低 -1、最高 1.6），原模型是靠 REPEAT 平铺采样。
                            // 直接 clamp 会把所有越界采样拉成边缘一条像素，全身变成竖条纹 —— 所以先取小数部分
                            // （等价于 REPEAT 的 fract），再压进图集象限。
                            du -= std::floor(du);               // fract：负数也能落到 0..1（floor 向下取整）
                            dv -= std::floor(dv);
                            v.uv[0] = du * uScale + uOff;       // 先缩到象限大小，再平移到该象限
                            v.uv[1] = dv * vScale + vOff;
                        }
                        else
                        {
                            v.uv[0] = 0.0f; v.uv[1] = 0.0f;     // 没 UV 就全采图集左上角一个像素
                        }

                        outVertices.push_back(v);
                    }

                    outIndices.reserve(outIndices.size() + indices.size());
                    for (uint32_t idx : indices) outIndices.push_back(baseIndex + idx);   // 重定基址

                    ++primCounter;      // 只有成功导入的才占一个图集象限
                }
            }

            if (outVertices.empty() || outIndices.empty())
            {
                SDL_Log("[glb] 没有可用的几何（跳过 %d 个 primitive）", skipped);
                return false;
            }

            // ---- 切线：按 UV 求 dP/du，再对法线做 Gram-Schmidt，退化则退回 (1,0,0)
            // 做法是标准的 Lengyel 切线累积法：逐三角形算一次切线累加到三个顶点上，最后归一化。
            // 不用逐三角形拆顶点，因为这套模型本来就有硬边 UV 断点，累加出错也只是轻微偏色。
            {
                std::vector<DirectX::XMFLOAT3> tanSum(outVertices.size(), { 0.0f, 0.0f, 0.0f });   // 每个顶点的切线累加和
                std::vector<float> tanW(outVertices.size(), 0.0f);                                  // 副切线手性权重累加
                for (size_t t = 0; t + 2 < outIndices.size(); t += 3)
                {
                    uint32_t i0 = outIndices[t], i1 = outIndices[t + 1], i2 = outIndices[t + 2];
                    const Vertex& a = outVertices[i0];
                    const Vertex& b = outVertices[i1];
                    const Vertex& c = outVertices[i2];

                    // 两条边 + 两套 UV 差值：切线就是"UV 空间 u 方向对应到物体空间的向量"
                    float e1[3] = { b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2] };
                    float e2[3] = { c.pos[0] - a.pos[0], c.pos[1] - a.pos[1], c.pos[2] - a.pos[2] };
                    float du1 = b.uv[0] - a.uv[0], dv1 = b.uv[1] - a.uv[1];
                    float du2 = c.uv[0] - a.uv[0], dv2 = c.uv[1] - a.uv[1];

                    // UV 三角形的有向面积：接近 0 说明这个三角形在 UV 上是退化的（一条线/一个点），
                    // 算出来的切线会是天文数字，必须跳过
                    float det = du1 * dv2 - du2 * dv1;
                    if (det > -1e-9f && det < 1e-9f) continue;    // UV 退化，这三角形不参与
                    float r = 1.0f / det;

                    float tan[3] = {
                        (e1[0] * dv2 - e2[0] * dv1) * r,
                        (e1[1] * dv2 - e2[1] * dv1) * r,
                        (e1[2] * dv2 - e2[2] * dv1) * r
                    };
                    // det 为负说明 UV 是镜像的（左手 UV），记 -1 供着色器翻转副切线用
                    float w = (det < 0.0f) ? -1.0f : 1.0f;

                    for (uint32_t idx : { i0, i1, i2 })    // 三个顶点都累加同一份切线
                    {
                        tanSum[idx].x += tan[0];
                        tanSum[idx].y += tan[1];
                        tanSum[idx].z += tan[2];
                        tanW[idx] += w;
                    }
                }

                // 归一化阶段：先归一化法线，再把切线里"沿法线方向的分量"减掉（Gram-Schmidt），
                // 最后再归一化。剩下的模长太小说明这个顶点所有相邻三角形都 UV 退化 → 退回 (1,0,0)。
                for (size_t i = 0; i < outVertices.size(); ++i)
                {
                    Vertex& v = outVertices[i];
                    float t[3] = { tanSum[i].x, tanSum[i].y, tanSum[i].z };
                    float n[3] = { v.normal[0], v.normal[1], v.normal[2] };

                    float nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    if (nl > 1e-6f) { n[0] /= nl; n[1] /= nl; n[2] /= nl; }   // 法线先归一化（导入的法线未必是单位长）

                    // T -= N * dot(N, T)
                    float d = n[0] * t[0] + n[1] * t[1] + n[2] * t[2];
                    t[0] -= n[0] * d; t[1] -= n[1] * d; t[2] -= n[2] * d;

                    float tl = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
                    if (tl < 1e-5f)
                    {
                        v.tangent[0] = 1.0f; v.tangent[1] = 0.0f; v.tangent[2] = 0.0f;   // 退化兜底：随便给个正交方向
                    }
                    else
                    {
                        v.tangent[0] = t[0] / tl;
                        v.tangent[1] = t[1] / tl;
                        v.tangent[2] = t[2] / tl;
                    }
                    // 注：tanW 累加的值这里没有写回顶点 —— 顶点结构里只有 tangent 三个分量，
                    // 手性靠着色器用 (normal × tangent) 现场算，所以 tanW 实际是"算了没用"的残留字段。
                }
            }

            // ---- 归一化摆放：X/Z 居中、脚底落到 y=0、可选等比缩放到指定身高
            // 先扫一遍 AABB
            float mn[3] = { outVertices[0].pos[0], outVertices[0].pos[1], outVertices[0].pos[2] };
            float mx[3] = { mn[0], mn[1], mn[2] };
            for (const Vertex& v : outVertices)
            {
                for (int i = 0; i < 3; ++i)
                {
                    if (v.pos[i] < mn[i]) mn[i] = v.pos[i];
                    if (v.pos[i] > mx[i]) mx[i] = v.pos[i];
                }
            }

            float height = mx[1] - mn[1];
            float scale = 1.0f;
            // targetHeight>0 才缩放；height 太小时（接近压扁的模型）不缩，否则会放大成几十米
            if (targetHeight > 0.0f && height > 1e-4f) scale = targetHeight / height;

            float cx = (mn[0] + mx[0]) * 0.5f;    // 水平中心
            float cz = (mn[2] + mx[2]) * 0.5f;
            for (Vertex& v : outVertices)
            {
                // 顺序有讲究：先减中心再乘 scale —— 这样脚底 (mn[1]) 缩完仍在 0，
                // 若先缩后减就会把 y 一起平移走，模型会浮空/陷地
                v.pos[0] = (v.pos[0] - cx) * scale;
                v.pos[1] = (v.pos[1] - mn[1]) * scale;
                v.pos[2] = (v.pos[2] - cz) * scale;
            }

            SDL_Log("[glb] 导入成功 %s：%u 顶点 / %u 三角形 / 原尺寸 %.3f×%.3f×%.3f / 缩放 %.3f",
                    glbPath,
                    (uint32_t)outVertices.size(),
                    (uint32_t)(outIndices.size() / 3),
                    mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2],
                    scale);
            return true;
        }
    }
}
