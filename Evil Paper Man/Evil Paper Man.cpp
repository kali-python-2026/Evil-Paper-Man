#ifndef FAILURE
#define FAILURE 1
#define SUCCESS 0
#endif
#include "../OutPut/Kernel/MAIN/MAIN Header/Window.hpp"
#include "../OutPut/Kernel/FrameWork/SDL3/SDL.h"

// ============================================================================
// Evil Paper Man.cpp —— 可执行入口，只做四件事，全部逻辑在 Window_debug 里：
//   1. SDL_Init(SDL_INIT_VIDEO)：取显示器 / 建窗口 / 建 GPU 设备全都依赖它
//   2. 查第一台显示器的当前分辨率，作为窗口初始尺寸（查不到退回 1920×1080）
//   3. 构造 Window_debug 并走 init_method() → init_Game_main_menu()
//   4. MAIN_RUN()：内部是两个 goto 标签拼的状态机（主菜单 / 游戏内），切场景靠 goto 重入
//
// 与 Evil Luce 的差别：这是全新工程（Evil Paper Man）的入口，只带了「能自己重做」的素材：
//   字体（得意黑，OFL 可商用）+ 代码 + 着色器；菜单帧、图标、八重神子模型纹理、音乐都没搬，
//   缺图时由引擎内置的占位/兜底路径顶上（见 Window.cpp 的 MakeMenuPlaceholder 与 button.cpp）。
// ============================================================================


int main()
{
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
