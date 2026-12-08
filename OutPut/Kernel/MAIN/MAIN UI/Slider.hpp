#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

#include "../../../Kernel/FrameWork/SDL3/SDL.h"

namespace SDL5
{
	// -------------------------------------------------------------------------
	// Slider —— 水平滑块（值域 0..1）
	//
	//  视觉和主菜单按钮同一套：细白边框空槽 + 白色胶囊填充（就是设置页里那种
	//  "没有圆头、只有填充条"的样式）；悬停 / 拖动时整体提亮成暖白。
	//
	//  只做 CPU 侧混合，和 BlendMenuButton 一样直接画进 RGBA32 帧缓冲，
	//  所以能叠在 82 帧动画上，不需要额外 GPU 纹理。
	//
	//  用法：
	//      SDL5::Slider volume;
	//      volume.SetRect(SDL_FRect{ 700, 120, 260, 22 });
	//      volume.Value(0.6f);                                  // 松开时同步初值
	//      volume.onValueChanged = [this](float v) { M_music.SetGain(v); };
	//      volume.Blend(frame.pixels.data(), frame.width, frame.height, frame.width * 4);
	//
	//  每帧事件里：
	//      if (volume.HandleEvent(e, mouseX, mouseY)) { ... }    // 返回 true 表示这鼠标被滑块吃掉了
	// -------------------------------------------------------------------------
	struct Slider
	{
	public:
		SDL_FRect rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };   // 轨道矩形（像素）
		float value = 0.5f;                                     // 0..1
		bool hovered = false;                                   // 鼠标悬停或正在拖动 → 整体提亮成暖白
		bool dragging = false;                                  // 左键按住不放；此时鼠标移出轨道也继续跟随
		bool showThumb = false;                                 // 是否在填充末端加一个圆头
		float cornerRadius = 0.0f;                              // 倒角半径；0 = 按轨道高的 28% 自动算
		float hitPadding = 12.0f;                               // 命中检测向外扩的像素（好点中）

		// 值变化回调（拖动过程中每次值真的变了才触发一次，可直接接到 Music::SetGain）
		std::function<void(float)> onValueChanged;

		// ---------- 布局 ----------
		void SetRect(const SDL_FRect& r)
		{
			rect = r;
		}

		// 按屏幕比例摆放：xRatio / yRatio 是轨道左上角在窗口里的比例，wRatio 是占屏宽的比例
		void Layout(int W, int H, float xRatio, float yRatio, float wRatio, float hPx)
		{
			if (W <= 0 || H <= 0) return;
			rect = SDL_FRect{ xRatio * (float)W, yRatio * (float)H, wRatio * (float)W, hPx };
		}

		// ---------- 值 ----------
		// 当前值（0..1）
		float Value() const
		{
			return value;
		}

		// 设值：自动夹到 0..1；notify=false 用于「从外部同步初值」，避免回调转一圈又写回来
		void SetValue(float v, bool notify = true)
		{
			const float clamped = Clamp01(v);
			if (clamped == value) return;     // 值没变就不回调，省得每帧刷日志
			value = clamped;
			if (notify && onValueChanged) onValueChanged(value);
		}

		// 键盘 / 手柄微调（比如十字键左右各 ±0.05）
		void Nudge(float delta, bool notify = true)
		{
			SetValue(value + delta, notify);
		}

		// 填充条矩形（宽度随 value 变化）
		SDL_FRect FillRect() const
		{
			return SDL_FRect{ rect.x, rect.y, rect.w * value, rect.h };
		}

		// 命中区域内（轨道外扩 hitPadding）
		bool HitTest(float mx, float my) const
		{
			if (rect.w <= 0.0f || rect.h <= 0.0f) return false;
			return mx >= rect.x - hitPadding && mx <= rect.x + rect.w + hitPadding
				&& my >= rect.y - hitPadding && my <= rect.y + rect.h + hitPadding;
		}

		// ---------- 交互 ----------
		// 按下：命中就开始拖，并且立刻跳到点击位置（点哪走到哪）
		bool OnMouseDown(float mx, float my)
		{
			if (!HitTest(mx, my)) return false;
			dragging = true;
			hovered = true;
			ValueFromMouse(mx);
			return true;
		}

		// 移动：拖动中持续跟随；没拖动时只更新悬停状态
		void OnMouseMove(float mx, float my)
		{
			hovered = dragging || HitTest(mx, my);
			if (dragging) ValueFromMouse(mx);
		}

		// 抬起：结束拖动（鼠标在外面松开也算）
		void OnMouseUp(float mx, float my)
		{
			if (!dragging) return;
			dragging = false;
			hovered = HitTest(mx, my);
		}

		// SDL 事件入口。mx / my 是客户区坐标（已经去掉窗口边框，别直接传 e.motion.x）
		bool HandleEvent(const SDL_Event& e, float mx, float my)
		{
			switch (e.type)
			{
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
				if (e.button.button == SDL_BUTTON_LEFT && HitTest(mx, my))
					return OnMouseDown(mx, my);
				break;

			case SDL_EVENT_MOUSE_MOTION:
				OnMouseMove(mx, my);
				return dragging;          // 拖动中才算被吃掉，避免挡住别的控件

			case SDL_EVENT_MOUSE_BUTTON_UP:
				if (dragging)
				{
					OnMouseUp(mx, my);
					return true;
				}
				break;

			default:
				break;
			}
			return false;
		}

		// ---------- 绘制（CPU 混合，dst 为紧凑 RGBA32） ----------
		bool Blend(uint8_t* dst, int dstW, int dstH, int pitchBytes) const
		{
			if (!dst || dstW <= 0 || dstH <= 0 || pitchBytes < dstW * 4) return false;
			if (rect.w <= 0.0f || rect.h <= 0.0f) return false;

			// 倒角只占轨道高的 28%（20px 高 → 5.6px），不再做成两端全圆的胶囊；
			// 想更方就调小，想回到胶囊就设成 rect.h * 0.5f
			const float rad = (cornerRadius > 0.0f) ? cornerRadius
				: std::min(rect.h * 0.28f, rect.w * 0.5f);
			const float fillW = rect.w * Clamp01(value);   // 填充条宽度 = 轨道宽 × 值

			// 扫描范围向外扩 2px：边框和抗锯齿会画到几何边界之外，
			// 只扫 [x, x+w] 会把边缘那一圈半透明像素切掉。
			const int x0 = (int)std::floor(rect.x) - 2;
			const int x1 = (int)std::ceil(rect.x + rect.w) + 2;
			const int y0 = (int)std::floor(rect.y) - 2;
			const int y1 = (int)std::ceil(rect.y + rect.h) + 2;

			for (int y = y0; y <= y1; ++y)
			{
				if (y < 0 || y >= dstH) continue;
				uint8_t* row = dst + (size_t)y * (size_t)pitchBytes;

				for (int x = x0; x <= x1; ++x)
				{
					if (x < 0 || x >= dstW) continue;

					// 采样点取像素中心 (x+0.5, y+0.5)，而不是整数角点，
					// 否则整个图形会偏半个像素
					const float px = (float)x + 0.5f;
					const float py = (float)y + 0.5f;
					uint8_t* p = row + (size_t)x * 4u;

					const float dTrack = RoundRectSdf(px, py, rect, rad);

					// ① 空槽：只在轨道内部，压一层很淡的深色，保证在亮画面上也能看出槽
					if (dTrack < 1.0f)
					{
						// 抗锯齿核心公式 cover = clamp(0.5 - d)：
						// d <= -0.5（深入内部半个像素以上）→ 1，完全覆盖；
						// d >= +0.5（在外部半个像素以上）  → 0，完全不画；
						// 中间线性过渡，等价于用 1 像素宽的斜坡近似像素面积覆盖率。
						const float cover = Clamp01(0.5f - dTrack);
						BlendPx(p, 10.0f, 12.0f, 20.0f, cover * (hovered ? 0.30f : 0.16f));
					}

					// ② 填充条：胶囊形，宽度只到 fillW
					if (fillW > 1.0f)
					{
						const SDL_FRect fillRect{ rect.x, rect.y, fillW, rect.h };
						const float dFill = RoundRectSdf(px, py, fillRect, std::min(rad, fillW * 0.5f));
						if (dFill < 1.0f)
						{
							const float cover = Clamp01(0.5f - dFill);
							const float a = cover * (hovered ? 0.96f : 0.90f);
							if (hovered) BlendPx(p, 255.0f, 236.0f, 168.0f, a);   // 悬停：暖白
							else         BlendPx(p, 240.0f, 246.0f, 255.0f, a);   // 平时：冷白
						}
					}

					// ③ 圆头（可选）：填充末端一个小圆点
					if (showThumb && fillW > 1.0f)
					{
						const float cx = rect.x + fillW;
						const float cy = rect.y + rect.h * 0.5f;
						const float rr = rect.h * 0.85f;   // 圆头半径比轨道半高略大，凸出一点
						// 圆的 SDF：到圆心距离减半径，同样满足「内负外正」
						const float dist = std::sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy)) - rr;
						if (dist < 1.0f)
						{
							const float cover = Clamp01(0.5f - dist);
							BlendPx(p, 250.0f, 252.0f, 255.0f, cover * 0.95f);
						}
					}

					// ④ 边框：约 1.2px 的白线（画在最后，盖住填充边缘）
					if (dTrack < 1.35f)
					{
						// 描边取 |d|：把「到边界的距离」变成无符号，内外两侧对称。
						// 阈值 1.35 ≈ 线宽半值 0.85 + 抗锯齿斜坡 0.5，
						// 所以实际白线约 1.7px 宽、两侧各带半像素羽化。
						const float edge = std::fabs(dTrack);
						const float cover = Clamp01(1.35f - edge);
						BlendPx(p, 240.0f, 246.0f, 255.0f, cover * (hovered ? 1.0f : 0.72f));
					}
				}
			}
			return true;
		}

	private:
		// 把鼠标 x 换算成 0..1 的值（SetValue 内部会夹边界，所以拖出轨道也没事）
		void ValueFromMouse(float mx)
		{
			if (rect.w <= 1.0f) return;
			SetValue((mx - rect.x) / rect.w);
		}

		// 夹到 [0,1]
		static float Clamp01(float v)
		{
			return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
		}

		// 圆角矩形的有符号距离场（SDF）：内部为负、边界为 0、外部为正，
		// 返回值的单位就是像素，所以可以直接拿它算抗锯齿覆盖度。
		//
		// 原理：圆角矩形 = 「缩小后的直角矩形」向外膨胀 rr。
		// 先把矩形每边内缩 rr 得到核心矩形，算点到核心矩形的距离，再减去 rr。
		// 这样四个角自然变成半径 rr 的圆弧，四条边仍是直线。
		static float RoundRectSdf(float px, float py, const SDL_FRect& r, float rad)
		{
			if (r.w <= 0.0f || r.h <= 0.0f) return 1e9f;   // 退化矩形：返回极大正值 = 处处在外部

			const float cx = r.x + r.w * 0.5f;   // 矩形中心 x
			const float cy = r.y + r.h * 0.5f;   // 矩形中心 y
			const float hw = r.w * 0.5f;         // 半宽
			const float hh = r.h * 0.5f;         // 半高
			// 圆角不能超过短边的一半，否则核心矩形会翻成负尺寸
			const float rr = std::min(rad, std::min(hw, hh));

			// 利用对称性：取绝对值把点折到第一象限，只需处理右上角一种情况。
			// 再减去核心矩形的半尺寸 (hw-rr, hh-rr)，得到相对核心矩形角点的偏移。
			// qx/qy > 0 表示超出了核心矩形的那条边。
			const float qx = std::fabs(px - cx) - (hw - rr);
			const float qy = std::fabs(py - cy) - (hh - rr);

			// 只保留正分量：两个都 > 0 时点在角外侧，距离是欧氏长度；
			// 有一个 <= 0 时点在边的正对区域，距离由另一个分量单独决定。
			const float ox = std::max(qx, 0.0f);
			const float oy = std::max(qy, 0.0f);

			// 三项合成标准圆角矩形 SDF：
			//   length(max(q,0))     —— 外部距离（角区是圆弧距离，边区退化成垂直距离）
			//   min(max(qx,qy), 0)   —— 内部距离（取较大的负分量，即到最近那条边的距离）
			//   - rr                 —— 把「核心矩形」还原成膨胀后的圆角矩形
			// 内外两支在边界处都等于 0，所以函数连续，不会出现台阶。
			return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - rr;
		}

		// 把一个颜色按 alpha 盖到目标像素上（src-over）；
		// 同时把目标 alpha 往不透明推，保证画在透明帧上也能留下痕迹
		static void BlendPx(uint8_t* px, float cr, float cg, float cb, float a)
		{
			if (a <= 0.0f) return;
			if (a > 1.0f) a = 1.0f;
			px[0] = (uint8_t)std::clamp((float)px[0] * (1.0f - a) + cr * a, 0.0f, 255.0f);
			px[1] = (uint8_t)std::clamp((float)px[1] * (1.0f - a) + cg * a, 0.0f, 255.0f);
			px[2] = (uint8_t)std::clamp((float)px[2] * (1.0f - a) + cb * a, 0.0f, 255.0f);
			px[3] = (uint8_t)std::clamp((float)px[3] * (1.0f - a) + 255.0f * a, 0.0f, 255.0f);
		}
	};
}
