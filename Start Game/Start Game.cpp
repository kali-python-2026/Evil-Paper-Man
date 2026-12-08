
#pragma comment(linker, "/ENTRY:mainCRTStartup")
// "Using #pragma comment(linker, "/ENTRY:mainCRTStartup") and setting the SubSystem to Windows (/SUBSYSTEM:WINDOWS) will close (hide) the command-line window."
#ifndef FAILURE
#define FAILURE 1
#define SUCCESS 0
#endif
#include "../OutPut/Kernel/MAIN/MAIN Header/Window.hpp"
#include "../OutPut/Kernel/FrameWork/SDL3/SDL.h"
#include <string>
#include <filesystem>


// ========== 发布版日志落盘 ==========
// 本文件与 Evil Paper Man\Evil Paper Man.cpp 的 main 主体完全一致（SDL_Init → 查分辨率 → 构造 Window_debug → MAIN_RUN），
// 唯一区别就在这个头：Luce.exe 是 Console 子系统，日志直接进终端；Start Game.exe 是
// /SUBSYSTEM:WINDOWS + /ENTRY:mainCRTStartup（隐藏控制台窗口），所有 console 输出失效，
// 所以必须自己接管日志出口。流程改动请两边同步，否则发布版和调试版行为会分叉。
// Start Game 是 Windows 子系统（/SUBSYSTEM:WINDOWS），根本没有控制台：
// stdout / stderr 是无效句柄，LOG_E、fmt::print、SDL_Log 之前全被丢进黑洞。
// 这里做两件事，把发布版的现场留住：
//   1) Logger 的文件后端打开到 <exe目录>/OutPut/logs/start_game.log（追加 + 每行 flush）；
//   2) 把 SDL_Log 的输出函数接管过来，导进同一个 Logger。
// console=false：没控制台，别再 fputs 到无效句柄；调试请看 Evil Paper Man.exe（Console 子系统）。
static std::string InitReleaseLog()
{
	char exePath[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);          // 拿 exe 自己的目录，不依赖工作目录
	std::filesystem::path base = std::filesystem::path(exePath).parent_path();
	if (base.empty()) { std::error_code ec; base = std::filesystem::current_path(ec); }

	std::filesystem::path dir = base / "OutPut" / "logs";
	std::error_code ec;
	std::filesystem::create_directories(dir, ec);            // 首次运行自己建目录

	std::filesystem::path logPath = dir / "start_game.log";
	// 追加模式，但别让它无限长：超过 8 MB 就把上一份留成 start_game.old.log
	std::error_code ec2;
	if (std::filesystem::is_regular_file(logPath, ec2) &&
		std::filesystem::file_size(logPath, ec2) > 8ull * 1024 * 1024)
	{
		std::filesystem::path old = dir / "start_game.old.log";
		std::filesystem::remove(old, ec2);
		std::filesystem::rename(logPath, old, ec2);
	}

	const std::string logStr = logPath.string();
	Logger::instance().init(logStr.c_str(), LOG_TRACE, false, true);
	return logStr;
}

// SDL_Log 的出口：把 SDL 的优先级映射到本工程的日志级别，
// 这样文件里 [ERROR] / [WARN ] 是能直接 grep 的，不是一坨 INFO。
static void SDLCALL LogToLogger(void* /*userdata*/, int category, SDL_LogPriority priority, const char* message)
{
	const char* msg = message ? message : "";
	switch (priority)
	{
	case SDL_LOG_PRIORITY_CRITICAL:
	case SDL_LOG_PRIORITY_ERROR:    LOG_E("[SDL cat=%d] %s", category, msg); break;
	case SDL_LOG_PRIORITY_WARN:     LOG_W("[SDL cat=%d] %s", category, msg); break;
	case SDL_LOG_PRIORITY_DEBUG:
	case SDL_LOG_PRIORITY_VERBOSE:  LOG_D("[SDL cat=%d] %s", category, msg); break;
	default:                        LOG_I("[SDL cat=%d] %s", category, msg); break;
	}
}


int main()
{
	const std::string logPath = InitReleaseLog();
	SDL_SetLogOutputFunction(LogToLogger, nullptr);          // 放在 SDL_Init 之前，初始化期的告警也能留下
	LOG_I("===== Start Game 启动 =====");
	LOG_I("日志文件: %s", logPath.c_str());

	// SDL_GetDisplays / SDL_CreateWindow / SDL_CreateGPUDevice 全都依赖视频子系统，
	// 没先 SDL_Init(SDL_INIT_VIDEO) 就取显示器会直接拿到空表（这里就是启动秒退的原因）
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		LOG_E("SDL_Init 失败: %s\n", SDL_GetError());
		return FAILURE;
	}

	// 获取所有显示器 ID
	int count = 0;
	SDL_DisplayID* displays = SDL_GetDisplays(&count);
	if (!displays || count == 0)
	{
		LOG_E("No displays found\n");
		SDL_Quit();
		return FAILURE;
	}
	// 查询第一个显示器的当前分辨率（取不到就退回 1920×1080，别解引用空指针）
	int winW = 1920, winH = 1080;
	const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(displays[0]);
	if (mode)
	{
		winW = mode->w;
		winH = mode->h;
		fmt::print("当前分辨率: {} x {}\n", mode->w, mode->h);
		fmt::print("刷新率: {} Hz\n", mode->refresh_rate);
		fmt::print("像素密度: {} \n", mode->pixel_density);
	}
	else
	{
		LOG_E("获取显示模式失败: %s\n", SDL_GetError());
	}



	SDL5::Window_debug Win(winW, winH);

	Win.init_method();

	Win.init_Game_main_menu();

	Win.MAIN_RUN();

	return SUCCESS;
}

/*

1. **创建设备**：`SDL_CreateGPUDevice` 参数顺序（format_flags /debug/name）；
2. **claim 窗口**：搜 `ClaimWindow` 确认真实函数名；
3. **交换链格式**：`SDL_GetGPUSwapchainTextureFormat` 是否存在；
4. **取交换链纹理**：`SDL_WaitAndAcquireGPUSwapchainTexture` 签名（宽高可传 `nullptr` 还是必须传指针）；
5. **BeginGPURenderPass** 参数顺序（color 数组 / 数量 /depth 指针）；
6. 释放函数名：`ReleaseGPUShader / ReleaseGPUSampler / ReleaseGPUBuffer`。

*/





