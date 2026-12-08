#include"Mainboards.hpp"

// ============================================================================
// mainboards.cpp —— 左上角那行「CPU | VRAM | RAM」HUD 的数据来源
//
// 三个数据源，各自都有坑：
//   * CPU 型号：优先读注册表 HARDWARE\DESCRIPTION\System\CentralProcessor\0，
//     读不到才用 CPUID 品牌串（0x80000002..4）兜底 —— CPUID 那串里塞满连续空格。
//   * 显存：DXGI 的 QueryVideoMemoryInfo 只给 LOCAL 段，核显 / 走共享内存时经常是 0，
//     所以真正的主口径是 PDH 性能计数器（GPU Process Memory / GPU Adapter Memory）。
//     ⚠ 两族的实例名 hex 大小写不一样：Adapter 是大写、Process 是小写，
//       所以统一用 %08X 生成 key 再 _strnicmp 忽略大小写比较。
//   * 内存：GlobalMemoryStatusEx（整机）+ GetProcessMemoryInfo（本进程工作集 / 私有提交）。
//
// HUD 每帧都会调用 QueryTitleLine / QueryReportLines —— 这些接口内部每次都重新采一遍，
// 没有做缓存。单次开销是可接受的（实测 FPS 250+ 不掉），但别在每帧里再叠加更多 PDH 查询。
// ============================================================================

#include <intrin.h>
#include <string.h>
#include <stdio.h>
#include <sstream>

#include <dxgi1_4.h>    // IDXGIAdapter3::QueryVideoMemoryInfo
#include <pdh.h>        // 系统级显存占用（性能计数器）
#include <pdhmsg.h>     // PDH_MORE_DATA / PDH_CSTATUS_VALID_DATA
#include <psapi.h>      // GetProcessMemoryInfo（本进程内存）

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")   // RegGetValueA

using namespace UI;

// ==================== 内部工具 ====================

// wchar_t -> UTF-8（SDL_SetWindowTitle 认 UTF-8）
static std::string WideToUtf8(const wchar_t* w)
{
    if (w == nullptr || *w == L'\0') return std::string();
    int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return std::string();
    std::string s((size_t)len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), len, nullptr, nullptr);
    return s;
}

// 去掉首尾空白（注册表里的 CPU 名常带前导空格 / 尾部换行）
static std::string TrimCopy(const std::string& in)
{
    const char* ws = " \t\r\n";
    const size_t b = in.find_first_not_of(ws);
    if (b == std::string::npos) return std::string();
    const size_t e = in.find_last_not_of(ws);
    return in.substr(b, e - b + 1);
}

// CPU 型号：优先注册表 HARDWARE\DESCRIPTION\System\CentralProcessor\0
static std::string ReadCpuNameFromRegistry()
{
    char buf[256] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueA(HKEY_LOCAL_MACHINE,
            "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
            "ProcessorNameString", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS
        && buf[0] != '\0')
    {
        return TrimCopy(std::string(buf));
    }
    return std::string();
}

// 兜底：CPUID 品牌串（0x80000002 ~ 0x80000004，共 48 字节）
static std::string ReadCpuBrandByCpuid()
{
    int regs[4] = {};
    __cpuid(regs, 0x80000000);
    if ((unsigned)regs[0] < 0x80000004u) return std::string();

    char brand[49] = {};
    __cpuid(regs, 0x80000002); memcpy(brand,      regs, 16);
    __cpuid(regs, 0x80000003); memcpy(brand + 16, regs, 16);
    __cpuid(regs, 0x80000004); memcpy(brand + 32, regs, 16);

    // CPUID 品牌串里会有一串连续空格，压成一个
    std::string s;
    bool lastSpace = true;
    for (int i = 0; i < 48 && brand[i] != '\0'; ++i)
    {
        const char c = brand[i];
        if (c == ' ' || c == '\t')
        {
            if (!lastSpace) { s.push_back(' '); lastSpace = true; }
        }
        else { s.push_back(c); lastSpace = false; }
    }
    return TrimCopy(s);
}

// CPU 厂商串：CPUID leaf 0 返回 12 字节，注意寄存器顺序是 EBX-EDX-ECX（不是 EBX-ECX-EDX），
// 拼出来就是 "GenuineIntel" / "AuthenticAMD"
static std::string ReadCpuVendor()
{
    int regs[4] = {};
    __cpuid(regs, 0);
    char v[13] = {};
    memcpy(v + 0, &regs[1], 4);   // EBX
    memcpy(v + 4, &regs[3], 4);   // EDX
    memcpy(v + 8, &regs[2], 4);   // ECX
    return std::string(v);
}

// 物理核：GetLogicalProcessorInformationEx(RelationProcessorCore) 的条目数
// 一个 SMT 对只算一个条目（条目内含两条逻辑处理器的掩码）
static uint32_t CountPhysicalCores()
{
    DWORD len = 0;
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len))
    {
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return 0;
    }
    if (len == 0) return 0;

    std::vector<BYTE> buf(len);
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len))
        return 0;

    uint32_t cores = 0;
    const BYTE* p = buf.data();
    const BYTE* end = p + len;
    // 注意：条目是变长结构（尾部带掩码数组），sizeof 的固定部分可能大于某条目的 Size，
    // 所以循环条件只能用 p < end，不能 p + sizeof(...) <= end（否则会漏掉最后一条）
    while (p < end)
    {
        const auto* e = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(p);
        if (e->Size == 0) break;
        if (e->Relationship == RelationProcessorCore) ++cores;
        p += e->Size;
    }
    return cores;
}

// 系统级显存占用：性能计数器 "\GPU Adapter Memory(*)\Dedicated Usage"
// 用英文计数器名（PdhAddEnglishCounter），避免中文系统本地化名称不一致
// 计数器实例名形如 luid_0x00000000_0x0000f96f_phys_0，用适配器 LUID 前缀匹配
static bool QuerySystemVramByLuid(const LUID& luid, uint64_t& outBytes)
{
    outBytes = 0;

    PDH_HQUERY query = nullptr;
    if (PdhOpenQueryA(nullptr, 0, &query) != ERROR_SUCCESS || query == nullptr)
        return false;

    PDH_HCOUNTER counter = nullptr;
    if (PdhAddEnglishCounterA(query, "\\GPU Adapter Memory(*)\\Dedicated Usage",
            0, &counter) != ERROR_SUCCESS)
    {
        PdhCloseQuery(query);
        return false;
    }

    PdhCollectQueryData(query);

    DWORD bufSize = 0;
    DWORD itemCount = 0;
    PDH_STATUS st = PdhGetFormattedCounterArrayA(
        counter, PDH_FMT_DOUBLE, &bufSize, &itemCount, nullptr);
    if (st != PDH_MORE_DATA || bufSize == 0)
    {
        PdhCloseQuery(query);
        return false;
    }

    std::vector<BYTE> buf(bufSize);
    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_A*>(buf.data());
    if (PdhGetFormattedCounterArrayA(counter, PDH_FMT_DOUBLE,
            &bufSize, &itemCount, items) != ERROR_SUCCESS)
    {
        PdhCloseQuery(query);
        return false;
    }

    char key[80] = {};
    // ⚠ PDH 的实例名里 hex 是大写（luid_0x00000000_0x0000F96F_phys_0），
    // 所以这里用 %08X 生成、并且比较时忽略大小写
    snprintf(key, sizeof(key), "luid_0x%08X_0x%08X_phys_",
        (unsigned)luid.HighPart, (unsigned)luid.LowPart);
    const size_t keyLen = strlen(key);

    // 一张卡可能对应多个 phys_N 实例（多个显存段），所以是累加而不是取第一个匹配项。
    // 只统计 CStatus 有效的条目：PDH 对刚创建 / 已消失的实例会给无效值，混进来会污染总量。
    uint64_t total = 0;
    for (DWORD i = 0; i < itemCount; ++i)
    {
        const char* n = items[i].szName;
        if (n == nullptr) continue;
        // 前缀匹配（忽略大小写）：key 只到 "phys_"，后面的段号不参与比较
        if (_strnicmp(n, key, keyLen) == 0
            && items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA)
        {
            total += (uint64_t)items[i].FmtValue.doubleValue;
        }
    }

    PdhCloseQuery(query);

    if (total == 0) return false;   // 该卡当前没有计数实例（比如独显空闲被挂起）
    outBytes = total;
    return true;
}

// 本进程在某张卡上的显存占用：
// 性能计数器 "\GPU Process Memory(*)\Local Usage" + "\GPU Process Memory(*)\Non Local Usage"
// 实例名形如 pid_2172_luid_0x00000000_0x0000f96f_phys_0（注意 luid 是小写 hex）
// 用 "pid_<本进程PID>_luid_0x.._0x.._phys_" 前缀匹配，两种口径相加 = 任务管理器里看到的进程显存
static bool QueryProcessVramByLuid(DWORD pid, const LUID& luid,
                                   uint64_t& localBytes, uint64_t& nonLocalBytes)
{
    localBytes = 0;
    nonLocalBytes = 0;

    PDH_HQUERY query = nullptr;
    if (PdhOpenQueryA(nullptr, 0, &query) != ERROR_SUCCESS || query == nullptr)
        return false;

    PDH_HCOUNTER cLocal = nullptr;
    PDH_HCOUNTER cNonLocal = nullptr;
    if (PdhAddEnglishCounterA(query, "\\GPU Process Memory(*)\\Local Usage",
            0, &cLocal) != ERROR_SUCCESS
        || PdhAddEnglishCounterA(query, "\\GPU Process Memory(*)\\Non Local Usage",
            0, &cNonLocal) != ERROR_SUCCESS)
    {
        PdhCloseQuery(query);
        return false;
    }

    PdhCollectQueryData(query);

    char key[96] = {};
    snprintf(key, sizeof(key), "pid_%u_luid_0x%08X_0x%08X_phys_",
        (unsigned)pid, (unsigned)luid.HighPart, (unsigned)luid.LowPart);
    const size_t keyLen = strlen(key);

    // 取一个计数器数组里所有匹配实例的值（同前缀可能有多条，比如 phys_0 / phys_1）
    auto collect = [&](PDH_HCOUNTER counter, uint64_t& out) -> bool
    {
        DWORD bufSize = 0;
        DWORD itemCount = 0;
        if (PdhGetFormattedCounterArrayA(counter, PDH_FMT_DOUBLE,
                &bufSize, &itemCount, nullptr) != PDH_MORE_DATA || bufSize == 0)
            return false;

        std::vector<BYTE> buf(bufSize);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_A*>(buf.data());
        if (PdhGetFormattedCounterArrayA(counter, PDH_FMT_DOUBLE,
                &bufSize, &itemCount, items) != ERROR_SUCCESS)
            return false;

        bool found = false;
        for (DWORD i = 0; i < itemCount; ++i)
        {
            const char* n = items[i].szName;
            if (n == nullptr) continue;
            if (_strnicmp(n, key, keyLen) == 0
                && items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA)
            {
                out += (uint64_t)items[i].FmtValue.doubleValue;
                found = true;
            }
        }
        return found;
    };

    const bool gotLocal    = collect(cLocal, localBytes);
    const bool gotNonLocal = collect(cNonLocal, nonLocalBytes);

    PdhCloseQuery(query);
    return gotLocal || gotNonLocal;
}

// ==================== 原有接口 ====================

// 字节数转人类可读：1024 进制，最多到 PB，保留两位小数（如 "1.50 GB"）
std::string mainboards_class::format_bytes(uint64_t bytes)
{
    if (bytes == 0) return "0 B";
    const char* units[] = { "B", "KB", "MB", "GB", "TB", "PB" };
    int unit_index = 0;
    double value = static_cast<double>(bytes);
    while (value >= 1024.0 && unit_index < 5)
    {
        value /= 1024.0;
        unit_index++;
    }
    char out[32] = {};
    snprintf(out, sizeof(out), "%.2f %s", value, units[unit_index]);
    return std::string(out);
}

void UI::mainboards_class::mainboards_init_method()
{
    // 预留：需要预热 PDH / DXGI 的场合在这里做一次性初始化
    GetCPUInfo();
    GetMemoryInfo();
}

// 把 CPU 信息打到 stdout（调试用；界面取数据请走 QueryCPU）
void UI::mainboards_class::GetCPUInfo()
{
    const CpuSnapshot cpu = QueryCPU();
    std::cout << "处理器: " << cpu.name << std::endl;
    std::cout << "厂商: " << cpu.vendor << "  架构: " << cpu.architecture << std::endl;
    std::cout << "物理核心: " << cpu.physicalCores
              << "  逻辑核心: " << cpu.logicalCores << std::endl;
}

// 把整机内存信息打到 stdout（调试用；界面取数据请走 QueryMemory）
void UI::mainboards_class::GetMemoryInfo()
{
    const MemorySnapshot mem = QueryMemory();
    std::cout << "总物理内存: " << format_bytes(mem.totalBytes) << std::endl;
    std::cout << "已用内存: "   << format_bytes(mem.usedBytes)
              << " (" << mem.usedPercent << "%)" << std::endl;
    std::cout << "可用物理内存: " << format_bytes(mem.availBytes) << std::endl;
}

// ==================== 新增：结构化查询 ====================

// 采集 CPU 快照：型号（注册表优先，CPUID 兜底）、厂商、架构、物理核 / 逻辑核。
// 核心数取不到时退回逻辑核数，保证字段不会留 0 让界面显示异常。
CpuSnapshot UI::mainboards_class::QueryCPU()
{
    CpuSnapshot snap;

    snap.name = ReadCpuNameFromRegistry();
    if (snap.name.empty()) snap.name = ReadCpuBrandByCpuid();

    snap.vendor = ReadCpuVendor();

    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);   // 避免 WOW64 下拿到错误信息
    switch (si.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_AMD64: snap.architecture = "x64";   break;
    case PROCESSOR_ARCHITECTURE_ARM64: snap.architecture = "ARM64"; break;
    case PROCESSOR_ARCHITECTURE_INTEL: snap.architecture = "x86";   break;
    case PROCESSOR_ARCHITECTURE_ARM:   snap.architecture = "ARM";   break;
    default:                           snap.architecture = "unknown"; break;
    }

    snap.logicalCores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (snap.logicalCores == 0) snap.logicalCores = si.dwNumberOfProcessors;

    snap.physicalCores = CountPhysicalCores();
    if (snap.physicalCores == 0) snap.physicalCores = snap.logicalCores;

    return snap;
}

// 采集内存快照：整机总量 / 可用 / 已用（GlobalMemoryStatusEx）
// + 本进程工作集与私有提交（GetProcessMemoryInfo）
MemorySnapshot UI::mainboards_class::QueryMemory()
{
    MemorySnapshot snap;

    MEMORYSTATUSEX mi = {};
    mi.dwLength = sizeof(MEMORYSTATUSEX);   // 必须预先设置大小
    if (GlobalMemoryStatusEx(&mi))
    {
        snap.totalBytes = mi.ullTotalPhys;
        snap.availBytes = mi.ullAvailPhys;
        snap.usedBytes  = mi.ullTotalPhys - mi.ullAvailPhys;
        snap.usedPercent = (double)mi.dwMemoryLoad;   // 系统已算好的百分比
    }

    // 本进程：WorkingSetSize 才是"真占着物理内存"的量；PrivateUsage 含已换出的提交量
    PROCESS_MEMORY_COUNTERS_EX pmc = {};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc)))
    {
        snap.processWorkingSetBytes = (uint64_t)pmc.WorkingSetSize;
        snap.processPrivateBytes    = (uint64_t)pmc.PrivateUsage;
        if (snap.totalBytes > 0)
            snap.processPercent = 100.0 * (double)pmc.WorkingSetSize / (double)snap.totalBytes;
    }

    return snap;
}

// 列举所有硬件显卡（跳过 WARP / 软件光栅器），每张卡都带上"本进程"与"整机"两套显存数据
std::vector<GpuAdapterSnapshot> UI::mainboards_class::QueryGPUAdapters()
{
    std::vector<GpuAdapterSnapshot> out;

    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1),
            reinterpret_cast<void**>(&factory)) ) || factory == nullptr)
        return out;

    for (UINT i = 0; ; ++i)
    {
        IDXGIAdapter1* ad = nullptr;
        if (factory->EnumAdapters1(i, &ad) == DXGI_ERROR_NOT_FOUND) break;
        if (ad == nullptr) break;

        DXGI_ADAPTER_DESC1 desc = {};
        if (FAILED(ad->GetDesc1(&desc))
            || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
        {
            ad->Release();
            continue;
        }

        GpuAdapterSnapshot s;
        s.adapterName    = WideToUtf8(desc.Description);
        s.vendorId       = desc.VendorId;
        s.dedicatedBytes = (uint64_t)desc.DedicatedVideoMemory;

        // 本进程占用：性能计数器 pid_xxx + luid 精确到"这个进程在这张卡上"
        // （DXGI 的 QueryVideoMemoryInfo 只给 LOCAL 段，iGPU / 走共享内存时常常是 0，所以以计数器为主）
        uint64_t procLocal = 0, procNonLocal = 0;
        if (QueryProcessVramByLuid(GetCurrentProcessId(), desc.AdapterLuid,
                procLocal, procNonLocal))
        {
            s.processVramBytes   = procLocal + procNonLocal;
            s.hasProcessCounter  = true;
        }

        // 预算（IDXGIAdapter3，Win10+）：计数器拿不到时用它兜底
        IDXGIAdapter3* a3 = nullptr;
        if (SUCCEEDED(ad->QueryInterface(__uuidof(IDXGIAdapter3),
                reinterpret_cast<void**>(&a3)) ) && a3 != nullptr)
        {
            DXGI_QUERY_VIDEO_MEMORY_INFO qi = {};
            if (SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &qi)))
            {
                if (!s.hasProcessCounter)
                    s.processVramBytes = (uint64_t)qi.CurrentUsage;
                s.budgetBytes = (uint64_t)qi.Budget;
            }
            a3->Release();
        }

        // 整机占用（只作参考，不影响"占用率"口径）
        s.systemUsedBytes = 0;
        QuerySystemVramByLuid(desc.AdapterLuid, s.systemUsedBytes);

        // 占用率统一按"本进程 / 本卡物理显存"
        if (s.dedicatedBytes > 0)
            s.usedPercent = 100.0 * (double)s.processVramBytes / (double)s.dedicatedBytes;
        else if (s.budgetBytes > 0)
            s.usedPercent = 100.0 * (double)s.processVramBytes / (double)s.budgetBytes;

        out.push_back(s);
        ad->Release();
    }

    factory->Release();
    return out;
}

// 取「主显卡」快照：先枚举全部硬件卡，再按权重打分挑一张。
// 一张都没找到时 valid=false 并带上 error，调用方据此显示占位文案。
GpuSnapshot UI::mainboards_class::QueryGPU()
{
    GpuSnapshot snap;

    const std::vector<GpuAdapterSnapshot> adapters = QueryGPUAdapters();
    if (adapters.empty())
    {
        snap.error = "没有找到硬件显卡";
        return snap;
    }

    // 选"主显卡"：本进程在这张卡上有占用 > 非 Intel（独显优先） > 显存更大。
    //
    // 用「量级隔离」的加权分实现严格优先级：100 / 50 / 显存GB。
    // 显存项以 GB 为单位（现实里最多几十），永远吃不掉 50 这一档，
    // 所以低优先级项只能在同档内部做微调，不会翻转高优先级的判断。
    size_t best = 0;
    double bestScore = -1.0;   // 初值 -1 保证第一张卡（哪怕 0 分）一定会被选中
    for (size_t i = 0; i < adapters.size(); ++i)
    {
        const GpuAdapterSnapshot& a = adapters[i];
        double score = 0.0;
        if (a.processVramBytes > 0) score += 100.0;              // 本进程真在用的那张卡
        if (a.vendorId != 0x8086) score += 50.0;                 // 独显优先于核显
        // 1ull<<30 = 1GiB，把字节换成 GB，使这一项落在 0~几十的量级
        score += (double)a.dedicatedBytes / (double)(1ull << 30); // 显存 GB 作次级权重
        if (score > bestScore) { bestScore = score; best = i; }   // 严格大于：同分保留靠前的卡
    }

    const GpuAdapterSnapshot& a = adapters[best];
    snap.valid               = true;
    snap.adapterName         = a.adapterName;
    snap.vendorId            = a.vendorId;
    snap.dedicatedBytes      = a.dedicatedBytes;
    snap.processVramBytes    = a.processVramBytes;
    snap.systemUsedBytes     = a.systemUsedBytes;
    snap.budgetBytes         = a.budgetBytes;
    snap.usedPercent         = a.usedPercent;
    snap.hasProcessCounter   = a.hasProcessCounter;
    snap.hasSystemCounter    = a.systemUsedBytes > 0;
    return snap;
}


// ==================== 新增：文本输出 ====================

// 百分比文案：大于 1% 取整，小于 1% 保留一位小数（否则 133MB/64GB 会显示成 0% 看着像没查）
static std::string FormatPercent(double p)
{
    if (p <= 0.0) return "0";
    if (p < 1.0)
    {
        char buf[32] = {};
        snprintf(buf, sizeof(buf), "%.1f", p);
        return buf;
    }
    return std::to_string((int)(p + 0.5));
}

// 生成 HUD 用的三行文本：CPU / 显存（本程序）/ 内存（本程序）。
// 显存行只列本进程真在用的卡；一张都没占时报第一张占位，保证行数稳定。
std::vector<std::string> UI::mainboards_class::QueryReportLines()
{
    const CpuSnapshot    cpu = QueryCPU();
    const MemorySnapshot mem = QueryMemory();
    const std::vector<GpuAdapterSnapshot> gpus = QueryGPUAdapters();

    std::vector<std::string> lines;

    {
        std::ostringstream os;
        os << "CPU  : " << cpu.name
           << "  [" << cpu.physicalCores << " 核 " << cpu.logicalCores << " 线程, "
           << cpu.architecture << "]";
        lines.push_back(os.str());
    }

    if (gpus.empty())
    {
        lines.push_back("显存 : 查询失败（没有找到硬件显卡）");
    }
    else
    {
        // 只列出本进程真的在用的卡；一张都没占（比如刚启动）就把第一张报出来占位
        bool printed = false;
        for (const GpuAdapterSnapshot& g : gpus)
        {
            if (g.processVramBytes == 0 && gpus.size() > 1) continue;

            std::ostringstream os;
            os << "显存 : " << g.adapterName
               << "  本程序 " << format_bytes(g.processVramBytes)
               << " / " << format_bytes(g.dedicatedBytes)
               << "  (" << FormatPercent(g.usedPercent) << "%)";
            if (g.systemUsedBytes > 0)
                os << "   [整机 " << format_bytes(g.systemUsedBytes) << "]";
            lines.push_back(os.str());
            printed = true;
        }
        if (!printed)
        {
            const GpuAdapterSnapshot& g = gpus.front();
            std::ostringstream os;
            os << "显存 : " << g.adapterName
               << "  本程序 " << format_bytes(g.processVramBytes)
               << " / " << format_bytes(g.dedicatedBytes)
               << "  (" << FormatPercent(g.usedPercent) << "%)";
            lines.push_back(os.str());
        }
    }

    {
        std::ostringstream os;
        os << "内存 : 本程序 " << format_bytes(mem.processWorkingSetBytes)
           << " / " << format_bytes(mem.totalBytes)
           << "  (" << FormatPercent(mem.processPercent) << "%)"
           << "   私有 " << format_bytes(mem.processPrivateBytes)
           << "   [整机 " << (int)(mem.usedPercent + 0.5) << "%]";
        lines.push_back(os.str());
    }

    return lines;
}

// 生成单行标题栏文本（CPU | VRAM | RAM），适合 SDL_SetWindowTitle。
// 显卡查询失败时 VRAM 百分比显示 -1，便于和「真的 0%」区分。
std::string UI::mainboards_class::QueryTitleLine()
{
    const CpuSnapshot    cpu = QueryCPU();
    const MemorySnapshot mem = QueryMemory();
    const GpuSnapshot    gpu = QueryGPU();

    std::ostringstream os;

    // CPU 型号在标题栏太长，压一压：去掉 (R)/(TM)/(C) 与多余空格
    std::string shortCpu = cpu.name;
    for (const char* tag : { "(R)", "(TM)", "(tm)", "(C)" })
    {
        size_t p;
        while ((p = shortCpu.find(tag)) != std::string::npos) shortCpu.erase(p, strlen(tag));
    }
    while (shortCpu.find("  ") != std::string::npos) shortCpu.replace(shortCpu.find("  "), 2, " ");
    shortCpu = TrimCopy(shortCpu);

    const uint64_t vramUsed = gpu.processVramBytes;

    os << "CPU: " << shortCpu
       << " | VRAM: " << (gpu.valid ? FormatPercent(gpu.usedPercent) : std::string("-1")) << "%"
       << " (" << format_bytes(vramUsed) << "/" << format_bytes(gpu.dedicatedBytes) << ")"
       << " | RAM: " << FormatPercent(mem.processPercent) << "%"
       << " (" << format_bytes(mem.processWorkingSetBytes) << "/" << format_bytes(mem.totalBytes) << ")";

    return os.str();
}
