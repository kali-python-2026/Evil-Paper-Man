#pragma once
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <fstream>
#include <mutex>
#include <chrono>
#include <ctime>
#include <cstring>

// 日志级别（数值越大越严重）
enum LogLevel : int 
{
    LOG_TRACE = 0,
    LOG_DEBUG = 1,
    LOG_INFO  = 2,
    LOG_WARN  = 3,
    LOG_ERROR = 4,
    LOG_FATAL = 5,
};

class Logger
{
public:
    static Logger& instance() 
    {
        static Logger s;
        return s;
    }

    // 初始化：可同时输出到终端和文件；minLevel 以下的日志直接丢弃
    void init(const char* logFilePath = nullptr, LogLevel minLevel = LOG_TRACE,
              bool outputToConsole = true, bool flushEachLine = true) {
        std::lock_guard<std::mutex> lk(mtx_);
        minLevel_ = minLevel;
        console_  = outputToConsole;
        flushEachLine_ = flushEachLine;
        if (logFilePath) {
            ofs_.open(logFilePath, std::ios::app);
            fileReady_ = ofs_.is_open();
        }
    }

    // 运行期动态调级别（发布版可一行关掉所有调试日志）
    void setLevel(LogLevel lv) {
        std::lock_guard<std::mutex> lk(mtx_);
        minLevel_ = lv;
    }

    // printf 风格写入。file/line 由宏自动传入
    void write(LogLevel lv, const char* file, int line, const char* fmt, ...) {
        if (lv < getLevel()) return;          // 低于阈值，直接丢弃，零开销

        char msg[2048];
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(msg, sizeof(msg), fmt, ap);
        va_end(ap);

        std::string lineStr = buildLine(lv, basename(file), line, msg);

        std::lock_guard<std::mutex> lk(mtx_);
        emit(lineStr);
    }

    ~Logger() {
        if (ofs_.is_open()) ofs_.close();
    }

private:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    LogLevel getLevel() {
        std::lock_guard<std::mutex> lk(mtx_);
        return minLevel_;
    }

    static const char* levelName(LogLevel lv)
    {
        switch (lv) {
            case LOG_TRACE: return "TRACE";
            case LOG_DEBUG: return "DEBUG";
            case LOG_INFO : return "INFO ";
            case LOG_WARN : return "WARN ";
            case LOG_ERROR: return "ERROR";
            case LOG_FATAL: return "FATAL";
            default: return "?????";
        }
    }

    // 从完整路径里取出文件名（去掉目录）
    static const char* basename(const char* path) {
        const char* slash = std::strrchr(path, '/');
        const char* bslash = std::strrchr(path, '\\');
        const char* p = path;
        if (slash && slash + 1 > p) p = slash + 1;
        if (bslash && bslash + 1 > p) p = bslash + 1;
        return p;
    }

    // 拼装 "[2026-11-16 17:22:34.123] [INFO ] (Demo.cpp:31) 内容"
    std::string buildLine(LogLevel lv, const char* file, int line, const char* msg) {
        using namespace std::chrono;
        auto now  = system_clock::now();
        auto ms   = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
        std::time_t t = system_clock::to_time_t(now);

        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        char stamp[64];
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tmv);

        char head[160];
        std::snprintf(head, sizeof(head),
                      "[%s.%03d] [%s] (%s:%d) ",
                      stamp, (int)ms.count(), levelName(lv), file, line);
        return std::string(head) + msg;
    }

    // 输出后端：默认 printf + 文件。想接 SDL 就在这里改
    void emit(const std::string& s) {
        if (console_) {
            std::fputs(s.c_str(), stdout);
            std::fputc('\n', stdout);
        }
        if (fileReady_) {
            ofs_ << s << '\n';
            if (flushEachLine_) ofs_.flush();   // 崩溃时也不丢日志
        }
    }

    std::mutex    mtx_;
    std::ofstream ofs_;
    bool          fileReady_     = false;
    bool          console_       = true;
    bool          flushEachLine_ = true;
    LogLevel      minLevel_      = LOG_TRACE;
};

// ===== 宏：自动带上文件名和行号 =====
#define LOG_T(...) Logger::instance().write(LOG_TRACE, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_D(...) Logger::instance().write(LOG_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_I(...) Logger::instance().write(LOG_INFO , __FILE__, __LINE__, __VA_ARGS__)
#define LOG_W(...) Logger::instance().write(LOG_WARN , __FILE__, __LINE__, __VA_ARGS__)
#define LOG_E(...) Logger::instance().write(LOG_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_F(...) Logger::instance().write(LOG_FATAL, __FILE__, __LINE__, __VA_ARGS__)