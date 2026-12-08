#pragma once
#include "../../../Kernel/FrameWork/SDL3/SDL.h"
#include <functional>
#include <string>

namespace SDL5
{

	// 手柄监听：只在事件层做事，不碰渲染
	// - Init()  打开 SDL 手柄子系统，并把已经插着的设备接进来
	// - HandleEvent()  主循环里每个事件丢进来：连接 / 断开 / 按下 / 松开
	// - 按下松开通过回调抛给窗口（设置页绑定、游戏内移动都靠它）
	// - 没有实体手柄时可用 CUTEKALI_PAD_SELFTEST=1 接一个虚拟手柄自测
	struct Gamepad
	{
		SDL_Gamepad* pad = nullptr;            // 当前打开的手柄（同一时间只跟 1 个）
		SDL_JoystickID padId = 0;              // 它的 instance id
		bool selftest = false;                 // 虚拟手柄自测模式
		SDL_JoystickID vpadId = 0;             // 自测用的虚拟手柄 id
		Uint64 lastTestMs = 0;                 // 自测节流
		bool testDown = false;                 // 自测按钮当前是否处于按下状态
		int testButton = SDL_GAMEPAD_BUTTON_DPAD_UP;   // 自测注入哪个按钮（CUTEKALI_PAD_SELFTEST_BTN 可改）

		std::function<void(int)> onButtonDown; // 参数是 SDL_GamepadButton
		std::function<void(int)> onButtonUp;
		std::function<void()>    onConnected;    // Open 成功后触发
		std::function<void()>    onDisconnected; // Close 后触发（拔线 / 主动关闭都会走）

		// 是否已接上一个手柄
		bool Connected() const { return pad != nullptr; }

		// 手柄型号名；没连接或 SDL 给空串时返回兜底文案
		const char* Name() const
		{
			if (!pad) return "未连接 / No pad";
			const char* n = SDL_GetGamepadName(pad);
			return (n && n[0]) ? n : "Gamepad";
		}

		// 按钮显示名：SDL 自带的字符串是 "a" / "dpup" 这种小写缩写，界面里换成好认的名字
		static const char* ButtonName(int b)
		{
			static const char* kNames[] =
			{
				"A", "B", "X", "Y",             // 0-3 面键（Xbox 位置命名）
				"Back", "Guide", "Start",       // 4-6
				"L-Stick", "R-Stick",           // 7-8 摇杆按下
				"LB", "RB",                     // 9-10 肩键
				"D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right",   // 11-14 十字键
				"Share",                        // 15
			};
			const int n = (int)(sizeof(kNames) / sizeof(kNames[0]));
			if (b >= 0 && b < n) return kNames[b];

			const char* s = SDL_GetGamepadStringForButton((SDL_GamepadButton)b);
			return (s && s[0]) ? s : "?";
		}

		// 按钮总数（SDL 定义的枚举上界），遍历按钮时用
		static int ButtonCount() { return SDL_GAMEPAD_BUTTON_COUNT; }

		// 打开手柄子系统 + 接管已插着的设备；
		// 设了 CUTEKALI_PAD_SELFTEST=1 时额外挂一个虚拟手柄用于自测
		bool Init()
		{
			if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
			{
				SDL_Log("[pad] 手柄子系统初始化失败: %s", SDL_GetError());
				return false;
			}

			// 启动时已经插着的设备：SDL 会在第一次 Update 时补发 ADDED，这里也主动扫一遍
			int count = 0;
			SDL_JoystickID* ids = SDL_GetGamepads(&count);
			if (ids && count > 0)
			{
				SDL_Log("[pad] 检测到 %d 个手柄", count);
				Open(ids[0]);
			}
			else
			{
				SDL_Log("[pad] 暂未检测到手柄（插上后会自动接）");
			}
			SDL_free(ids);

			const char* env = SDL_getenv("CUTEKALI_PAD_SELFTEST");
			if (env && env[0] == '1')
			{
				selftest = true;

				// 注入哪个按钮：默认十字键上（DPAD_UP），测撤销可以传 4（BACK）
				const char* btnEnv = SDL_getenv("CUTEKALI_PAD_SELFTEST_BTN");
				if (btnEnv && btnEnv[0])
				{
					const int b = SDL_atoi(btnEnv);
					if (b >= 0 && b < SDL_GAMEPAD_BUTTON_COUNT) testButton = b;
				}

				AttachVirtual();
			}
			return true;
		}

		// 收尾：关手柄 + 摘掉虚拟设备（退出前调，避免 SDL_Quit 后留悬垂句柄）
		void Shutdown()
		{
			if (pad) { SDL_CloseGamepad(pad); pad = nullptr; }
			if (vpadId) { SDL_DetachVirtualJoystick(vpadId); vpadId = 0; }
			padId = 0;
		}

		// 接管指定设备；同一时间只跟一个，所以会先把旧的关掉
		bool Open(SDL_JoystickID id)
		{
			if (pad) Close();

			pad = SDL_OpenGamepad(id);
			if (!pad)
			{
				SDL_Log("[pad] SDL_OpenGamepad 失败: %s", SDL_GetError());
				return false;
			}
			padId = id;
			SDL_Log("[pad] 已连接：%s（id=%d）", Name(), (int)id);
			if (onConnected) onConnected();
			return true;
		}

		// 关闭当前手柄并回调 onDisconnected（没连接时直接返回，不会重复回调）
		void Close()
		{
			if (!pad) return;
			SDL_CloseGamepad(pad);
			pad = nullptr;
			padId = 0;
			SDL_Log("[pad] 手柄断开");
			if (onDisconnected) onDisconnected();
		}

		// 主循环里每个事件都丢进来；返回 true 表示这个事件被手柄层消费了
		// ⚠ 返回 true 等于把这个事件"吃掉"，窗口层的 switch 不会再看到它。
		//   所以 ADDED / REMOVED 也返回 true 是有意的：手柄插拔不该被当成键盘/窗口事件再走一遍。
		bool HandleEvent(const SDL_Event& e)
		{
			switch (e.type)
			{
			case SDL_EVENT_GAMEPAD_ADDED:
				Open(e.gdevice.which);
				return true;

			case SDL_EVENT_GAMEPAD_REMOVED:
				if (pad && (SDL_JoystickID)e.gdevice.which == padId) Close();
				return true;

			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				if (onButtonDown) onButtonDown((int)e.gbutton.button);
				return true;

			case SDL_EVENT_GAMEPAD_BUTTON_UP:
				if (onButtonUp) onButtonUp((int)e.gbutton.button);
				return true;

			default:
				break;
			}
			return false;
		}

		// ---------- 虚拟手柄（只给自测用，正式运行不会走这里） ----------
		// 挂一个虚拟手柄：SDL 之后会像真设备一样发 ADDED 事件，
		// 于是整条「连接 → 按键 → 回调」链路都能在没有实体手柄时跑通
		bool AttachVirtual()
		{
			SDL_VirtualJoystickDesc desc{};
			SDL_INIT_INTERFACE(&desc);   // 填 version = 结构体大小（这个 SDL 版本没有版本宏）
			desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
			desc.vendor_id = 0x0F0F;
			desc.product_id = 0x0F0F;
			desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
			desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
			desc.button_mask = 0xFFFFFFFFu;
			desc.axis_mask = 0xFFFFFFFFu;
			desc.name = "CuteKali Virtual Pad";

			vpadId = SDL_AttachVirtualJoystick(&desc);
			if (!vpadId)
			{
				SDL_Log("[pad] 虚拟手柄创建失败: %s", SDL_GetError());
				return false;
			}
			SDL_Log("[pad] 自测：虚拟手柄已接入（id=%d，等 ADDED 事件）", (int)vpadId);
			return true;
		}

		// 给虚拟手柄注入一次按下 / 松开（只对自测设备有效）
		void VirtualPress(int button, bool down)
		{
			if (!vpadId) return;
			SDL_Joystick* js = SDL_GetJoystickFromID(vpadId);
			if (js) SDL_SetJoystickVirtualButton(js, button, down);
		}

		// 自测节拍：每 1.5 秒按一下 testButton（300ms），用来验证整条监听链路
		// ⚠ 这不是事件驱动的：必须由主循环每帧传 nowMs 调一次（SDL_GetTicks），否则永远不动。
		void SelfTestTick(Uint64 nowMs)
		{
			if (!selftest || !vpadId) return;
			if (!testDown)
			{
				if (nowMs - lastTestMs < 1500) return;
				VirtualPress(testButton, true);
				testDown = true;
				lastTestMs = nowMs;
				SDL_Log("[pad] 自测：虚拟按下 %s", ButtonName(testButton));
			}
			else if (nowMs - lastTestMs > 300)
			{
				VirtualPress(testButton, false);
				testDown = false;
				lastTestMs = nowMs;
				SDL_Log("[pad] 自测：虚拟松开 %s", ButtonName(testButton));
			}
		}
	};

}
