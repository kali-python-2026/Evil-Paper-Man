#pragma once

// ============================================================================
// Mainboards.hpp —— 硬件快照的数据结构 + 查询接口（实现全在 mainboards.cpp）
// 四层结构：CpuSnapshot / MemorySnapshot / GpuAdapterSnapshot（单卡）/ GpuSnapshot（主卡）。
// GpuAdapterSnapshot 和 GpuSnapshot 字段名高度重合但不是同一份东西：前者是"枚举出来的每张卡"，
// 后者是 QueryGPU 按权重挑出的那张，只在主卡上多两个 hasXxx 标志和一个 error 字段。
// ============================================================================
// windows.h 之前先关掉 max/min 宏，避免污染 std::min / std::max
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <iostream>
#include <vector>
#include <string>
#include <cstdint>
#include <windows.h>
#include <functional>
#include <algorithm>
#include <cmath>
#include <sstream>    
#include <iomanip>       
#include "../../../Kernel/FrameWork/fmt/core.h"


namespace UI
{
    // ---------- CPU：型号 / 厂商 / 架构 / 核心数 ----------
    struct CpuSnapshot
    {
        std::string  name;              // 型号，如 "12th Gen Intel(R) Core(TM) i7-14650HX"
        std::string  vendor;            // "GenuineIntel" / "AuthenticAMD"
        std::string  architecture;      // "x64" / "x86" / "ARM64"
        uint32_t     physicalCores = 0; // 物理核（不含超线程）
        uint32_t     logicalCores  = 0; // 逻辑核 / 线程数
    };

    // ---------- 内存：整机物理内存 + 本进程占用 ----------
    struct MemorySnapshot
    {
        // 整机
        uint64_t totalBytes  = 0;
        uint64_t availBytes  = 0;
        uint64_t usedBytes   = 0;
        double   usedPercent = 0.0;     // 整机占用率 0 ~ 100

        // 本进程
        uint64_t processWorkingSetBytes = 0;  // 工作集：真正占着物理内存的部分
        uint64_t processPrivateBytes    = 0;  // 私有提交（含已换出到页面文件的部分）
        double   processPercent         = 0.0;// 本进程工作集 / 整机物理内存
    };

    // ---------- 单张显卡的显存快照（笔记本通常有核显 + 独显两张） ----------
    struct GpuAdapterSnapshot
    {
        std::string adapterName;            // 显卡名（已从 wchar_t 转成 UTF-8）
        uint32_t    vendorId        = 0;    // 0x10DE NVIDIA / 0x8086 Intel / 0x1002 AMD
        uint64_t    dedicatedBytes  = 0;    // 本卡物理显存总量
        uint64_t    processVramBytes = 0;   // 本进程在这张卡上占的显存（Local + NonLocal）
        uint64_t    systemUsedBytes = 0;    // 整机占用（PDH 计数器）
        uint64_t    budgetBytes     = 0;    // OS 给本进程的显存预算（DXGI）
        double      usedPercent     = 0.0;  // processVram / dedicatedBytes
        bool        hasProcessCounter = false;  // 是否拿到了按进程的计数器
    };

    // ---------- 显存（主显卡） ----------
    struct GpuSnapshot
    {
        bool        valid          = false;   // false = 没找到硬件显卡，其余字段不可信
        std::string adapterName;        // 主显卡名
        uint32_t    vendorId       = 0;
        uint64_t    dedicatedBytes = 0; // 本卡物理显存总量
        uint64_t    processVramBytes = 0;// 本进程显存占用
        uint64_t    systemUsedBytes = 0;// 整机显存占用（PDH，取不到时为 0）
        uint64_t    budgetBytes    = 0; // OS 给本进程的显存预算
        double      usedPercent    = 0.0; // processVram / dedicated
        bool        hasProcessCounter = false;  // true = 数据来自 PDH 按进程计数器（最准）
        bool        hasSystemCounter  = false;  // true = 整机占用也拿到了
        std::string error;              // 失败原因
    };

    // -------------------------------------------------------------------------
    // mainboards_class —— 硬件信息查询（CPU / 内存 / 显存）
    //
    //  全部走 Windows 原生接口，不依赖第三方库：
    //      CPU  ：注册表 ProcessorNameString，取不到再退回 CPUID 品牌串
    //      内存 ：GlobalMemoryStatusEx（整机）+ GetProcessMemoryInfo（本进程）
    //      显存 ：DXGI 枚举适配器 + PDH 性能计数器（按 LUID / PID 精确匹配）
    //
    //  Query* 系列返回结构体，给渲染层 / HUD 用；Get*Info 只是往 stdout 打印，
    //  两者读的是同一份数据，不存在两套口径。
    //
    //  注意：这些查询每次调用都会重新采集（PDH 要开 query、DXGI 要枚举），
    //  别放进每帧循环，按秒级节流调用。
    // -------------------------------------------------------------------------
    class mainboards_class
    {
    public:

        // 字节数转人类可读（1024 进制，保留两位小数），如 "1.50 GB"
        std::string format_bytes(uint64_t bytes);

        // 启动时的一次性预热：先把 CPU / 内存信息打到控制台
        void mainboards_init_method();

        // 打印 CPU 型号 / 厂商 / 架构 / 核心数到 stdout
        void GetCPUInfo();

        // 打印整机内存总量 / 已用 / 可用到 stdout
        void GetMemoryInfo();

        // ---------- 结构化查询（给渲染层 / HUD 用） ----------
        CpuSnapshot    QueryCPU();
        MemorySnapshot QueryMemory();          // 整机 + 本进程
        GpuSnapshot    QueryGPU();             // 主显卡
        std::vector<GpuAdapterSnapshot> QueryGPUAdapters();   // 全部硬件显卡

        // ---------- 文本输出 ----------
        // 三行：CPU / 显存（本程序）/ 内存（本程序）
        std::vector<std::string> QueryReportLines();
        // 单行短版，适合 SDL_SetWindowTitle
        std::string              QueryTitleLine();

    };

}
