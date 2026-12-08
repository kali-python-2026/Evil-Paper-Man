#pragma once
#ifdef _DEBUG
constexpr bool DEBUG = true;
#else
constexpr bool DEBUG = false;
#endif

#include <iostream>
#include <vector>
#include "../../../Kernel/FrameWork/SDL3/SDL.h"
#include "../Common.h"
#include "../../../Kernel/FrameWork/record/Logger.hpp"
#include "../../../Kernel/FrameWork/SDL3_ttf/SDL_ttf.h"
#include <filesystem>
#include "../MAIN UI/Mainboards.hpp"
#include "../MAIN UI/Button.hpp"
#include "../MAIN UI/Music.hpp"
#include "../MAIN UI/Slider.hpp"
#include "../MAIN UI/Gamepad.hpp"
#include "../MAIN UI/InputBox.hpp"
#include "../MAIN UI/LoadBox.hpp"

namespace SDL5
{

	struct Window_debug
	{
		SDL_Window* M_Window_Pointer;

		SDL_GPUDevice* M_GPUDevice_Pointer;

		SDL_GPUShader* M_vertex_shader_Pointer;

		SDL_GPUShader* M_Pixel_shader_Pointer;

		SDL_GPUTextureFormat M_swapchainFormat_enum;

		SDL_GPUGraphicsPipeline* M_Pipeline_Pointer;

		SDL_GPUShader* M_shadowVS_Pointer;

		SDL_GPUShader* M_shadowPS_Pointer;

		SDL_GPUGraphicsPipeline* M_shadowPipeline_Pointer;

		SDL_GPUShader* M_outlineVs_Pointer;

		SDL_GPUShader* M_outlinePs_Pointer;

		SDL_GPUShader* M_outlineBrightPs_Pointer;

		SDL_GPUGraphicsPipeline* M_outlinePipeline_Pointer = nullptr;

		SDL_GPUGraphicsPipeline* M_outlineBrightPipeline_Pointer = nullptr;

		// ---------- 3d. spa 高光叠加管线（八重神子头发高光，加法混合） ----------
		SDL_GPUGraphicsPipeline* M_spaPipeline_Pointer = nullptr;

		// ---------- 3e. 半透明管线（material 18 史莱姆：不写深度、只画前半壳、最后一批画） ----------
		SDL_GPUGraphicsPipeline* M_slimePipeline_Pointer = nullptr;

		GeometrySet geom[32];

		// 每个几何的局部包围盒中心（只给描边壳用：绕它缩放四周墨线才均匀）
		DirectX::XMFLOAT3 geomCenter[32] = {};

		// 世界区块管理：地面不再是一个固定的大网格，而是按 20×20 的区块"按需在内存里"
		EnGine::WorldStream world;

		// ---------- 5c. 天空云层：按"绝对格号"随机生成，整片合成一张网格（一个 draw call） ----------
		// 和地面区块流式加载同一个思路：格号是世界的绝对值，所以相机移动后重拼，已有云的位置不会漂。
		const float CLOUD_Y = 110.0f;   // 云层高度（地面 y = -0.7，抬头就能看到一片云）
		const float CLOUD_CELL = 28.0f;   // 一格 28 米
		const int   CLOUD_RANGE = 5;       // 以相机为中心 ±5 格 = 直径 280 米
		const float CLOUD_DENSITY = 0.40f;   // 有云的格子比例（其余格子空着，云与云之间留出天光）
		int cloudCellX = -1000000, cloudCellZ = -1000000;
		// ---------- 7. 主循环 ----------
		bool M_running = true;

		bool Back_to_main_menu = false;

		bool Start_a_new_Game = false;

		bool init_method();

		bool init_Game_main_menu();

		bool event_method();

		~Window_debug();

		bool MAIN_RUN();

		ImageData M_Image;

		// 主菜单 9 个图标按钮（声明在 MAIN UI\Button.hpp，实现在 MAIN UI\button.cpp）
		std::vector<MenuButton> M_menuButtons;

		// 背景音乐（MAIN.wav）：设置页的音量滑块直接调它的 gain
		SDL5::Music M_music;

		// 主菜单音量滑块（声明在 MAIN UI\Slider.hpp，纯头文件，CPU 混合绘制）
		SDL5::Slider M_volumeSlider;

		// 设置页开关：点齿轮图标打开，Esc / 再点一次关闭
		bool M_settingsOpen = false;

		// 设置页里的可点行：语言 / 子页 / 按键绑定（点右列的值就切换）
		int M_language = 0;                                  // 0 = 中文，1 = English
		int M_settingsPage = 0;                              // 0 = 根页，1 = 键盘页，2 = 手柄页
		int M_bindEditing = -1;                              // >= 0：正在等键盘按键的绑定行
		int M_settingsRev = 0;                               // 状态版本号：变了才重建文字画布
		std::string M_keyBindings[5] = { "Up", "Down", "Left", "Right", "Esc" };
		SDL_Scancode M_bindScancode[5] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
		                                  SDL_SCANCODE_RIGHT, SDL_SCANCODE_ESCAPE };

		// 手柄监听（MAIN Header\Gamepad.hpp）：连接 / 断开 / 按钮事件都在这里落地
		SDL5::Gamepad M_pad;
		int M_padBindings[5] = { SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		                         SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		                         SDL_GAMEPAD_BUTTON_BACK };
		int M_padEditing = -1;                               // >= 0：正在等手柄按钮的绑定行
		bool M_inGame = false;                               // 手柄移动只在这时候接进引擎
		bool M_padUndoRequested = false;                     // 手柄撤销键按过一下 → 游戏循环里回主菜单
		Uint64 M_tipUntil = 0;                               // 版本提示条显示到哪个 tick

		// 游戏内"撤销"屏幕按钮：两张预烘的纹理（正常 / 悬停），进游戏后才贴到屏幕上
		SDL_GPUTexture* M_undoTexNormal = nullptr;
		SDL_GPUTexture* M_undoTexHover = nullptr;
		bool M_undoReady = false;          // 纹理烘好了 → 允许跟着存档面板一起显示
		bool M_undoVisible = false;
		bool M_undoHovered = false;
		SDL_FRect M_undoRect{ 0.0f, 0.0f, 0.0f, 0.0f };

		// 右下角的"设置"按钮（SET.png，进游戏后出现）
		SDL_GPUTexture* M_setTexNormal = nullptr;
		SDL_GPUTexture* M_setTexHover = nullptr;
		bool M_setVisible = false;
		bool M_setHovered = false;
		SDL_FRect M_setRect{ 0.0f, 0.0f, 0.0f, 0.0f };

		// 点右下角齿轮弹出的"存档信息"面板（输入框在里面，MAIN UI\InputBox.hpp）
		SDL5::InputBox M_inputBox;
		SDL_GPUTexture* M_inputTex = nullptr;      // 整块面板烘成的一张纹理
		int M_inputW = 0;
		int M_inputH = 0;
		std::string M_inputTexKey;                // 上一张纹理对应哪份内容，没变就不重传
		double M_playTime = 0.0;                  // 本局游戏时长（秒），存档里"游戏时间"用
		Uint64 M_inputRefreshTick = 0;            // 面板里那几行信息每秒刷一次
		int M_currentArchiveIndex = 0;            // 面板当前显示的是哪一档（0 = 还没存档）

		// 点「读取存档」切出来的「加载存档」面板（MAIN UI/LoadBox.hpp）：输入编号 → 确认加载
		SDL5::LoadBox M_loadBox;
		SDL_GPUTexture* M_loadTex = nullptr;
		int M_loadW = 0;
		int M_loadH = 0;
		std::string M_loadTexKey;

		Window_debug(int W = 1920, int H = 1080);

		int Window_Width; int Window_Height;

	};


}