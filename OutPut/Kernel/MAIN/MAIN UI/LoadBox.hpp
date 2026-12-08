#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "InputBox.hpp"          // 复用 InputPx 画布工具 + 同一套字体候选

// ==================== 加载存档面板（SDL_GPU 版） ====================
// 从「存档信息」面板点「读取存档」切过来：输入存档编号（0000-0000-0001），
// 点「确认加载」去读对应 World archive N；点「返回」退回存档信息面板。
// 版式和存档信息卡片同一套配色：深蓝卡 + 金边，但内容只有
// 标题 / 一个黑边不填充的输入框 / 两枚按钮。
namespace SDL5
{
    struct LoadBox
    {
        bool visible = false;                   // 由 Open / Close 控制；false 时 Build 直接返回 nullptr
        int purpose = 0;                        // 0 = 加载存档，1 = 删除存档（标题和确认按钮跟着变）

        std::string title = "加载存档";
        std::string hint = "请输入存档编号";   // 输入框空着时显示的灰字
        std::string text;                       // 用户敲的编号
        std::string notice;                     // 输入框下面那行提示（读档 / 删档结果）
        bool noticeBad = false;                 // true → 提示用红色
        std::string btnText[2] = { "确认加载", "返回" };

        // 屏幕矩形（像素坐标，左上原点），由 Layout 按窗口尺寸算出
        SDL_FRect panel{ 0.0f, 0.0f, 0.0f, 0.0f };        // 整块卡片
        SDL_FRect field{ 0.0f, 0.0f, 0.0f, 0.0f };        // 编号输入框
        SDL_FRect btnConfirm{ 0.0f, 0.0f, 0.0f, 0.0f };   // 确认加载 / 确认删除
        SDL_FRect btnBack{ 0.0f, 0.0f, 0.0f, 0.0f };      // 返回

        float scale = 1.0f;                     // 1080 高 → 1.0，所有版式数字都乘它
        std::string fontPath;                   // 自定义字体路径；空就用内置候选

        // 字体（按 scale 开一次，比例变了才重开）
        TTF_Font* fTitle = nullptr;             // 标题 30px
        TTF_Font* fBody = nullptr;              // 正文 / 按钮 23px
        TTF_Font* fSmall = nullptr;             // 提示行 20px
        float fontScale = 0.0f;                 // 当前字体是按哪个 scale 开的

        SDL_Surface* surface = nullptr;         // 烘好的整块面板（RGBA32，可直接上传纹理）
        std::string bakedKey;                   // 上一次烘图的内容指纹，用来判断能否复用
        Uint64 blinkT0 = 0;                     // 光标闪烁计时起点

        // ---------------- 字体 ----------------
        // 关掉三档字体并清掉 fontScale，下次 EnsureFonts 会重新打开
        inline void ReleaseFonts()
        {
            if (fTitle) { TTF_CloseFont(fTitle); fTitle = nullptr; }
            if (fBody) { TTF_CloseFont(fBody); fBody = nullptr; }
            if (fSmall) { TTF_CloseFont(fSmall); fSmall = nullptr; }
            fontScale = 0.0f;
        }

        // 按候选路径依次试着打开字体（自定义路径优先，其次绝对路径和几个相对路径），
        // 全都打不开返回 nullptr；px 最小按 8 算，避免 scale 太小时开出 0 号字
        // ⚠ 第二个候选是写死的 D:/Evil Paper Man/... 绝对路径，只在这台开发机上有效。
        //   它排在相对路径前面，意味着"本机一定用 D 盘那份"；打包分发前必须删掉这一行，
        //   否则换台机器会静默落到后面的相对路径（看着没问题，其实字体可能不是预期那份）。
        inline TTF_Font* OpenFont(float px)
        {
            const std::string candidates[] =
            {
                fontPath,
                "D:/Evil Paper Man/OutPut/resources/Font/SmileySans-Oblique.ttf",
                "fonts/SmileySans-Oblique.ttf",
                "resources/Font/SmileySans-Oblique.ttf",
                "../../../resources/Font/SmileySans-Oblique.ttf",
            };
            for (const std::string& p : candidates)
            {
                if (p.empty()) continue;
                TTF_Font* f = TTF_OpenFont(p.c_str(), (double)std::max(px, 8.0f));
                if (f) return f;
            }
            return nullptr;
        }

        // 保证三档字体可用：scale 变化不到 0.02 就沿用旧的，否则整套重开
        inline bool EnsureFonts(float s)
        {
            if (fTitle && std::fabs(s - fontScale) < 0.02f) return true;
            ReleaseFonts();

            if (!TTF_WasInit() && !TTF_Init())
            {
                SDL_Log("[loadbox] TTF_Init 失败: %s", SDL_GetError());
                return false;
            }

            fTitle = OpenFont(30.0f * s);
            fBody = OpenFont(23.0f * s);
            fSmall = OpenFont(20.0f * s);
            if (!fTitle || !fBody || !fSmall)
            {
                SDL_Log("[loadbox] 字体打开失败（找不到 SmileySans）");
                ReleaseFonts();
                return false;
            }
            fontScale = s;
            return true;
        }

        // ---------------- 布局 ----------------
        // 按窗口尺寸算 scale 并居中摆放；所有内部坐标都是「设计稿像素 × scale」，
        // 与 Build() 里的绘制坐标一一对应，改一处必须同步改另一处
        inline void Layout(float pxW, float pxH)
        {
            const float s = std::max(0.35f, std::min(pxH / 1080.0f, pxW / 1920.0f));
            scale = s;

            panel.w = 560.0f * s;
            panel.h = 372.0f * s;
            panel.x = std::max(16.0f, (pxW - panel.w) * 0.5f);
            panel.y = std::max(16.0f, (pxH - panel.h) * 0.5f);

            field = SDL_FRect{ panel.x + 26.0f * s, panel.y + 104.0f * s, 508.0f * s, 84.0f * s };
            btnConfirm = SDL_FRect{ panel.x + 26.0f * s, panel.y + 250.0f * s, 258.0f * s, 76.0f * s };
            btnBack = SDL_FRect{ panel.x + 298.0f * s, panel.y + 250.0f * s, 236.0f * s, 76.0f * s };
        }

        // 点是否落在矩形内（左闭右开；w/h 为 0 的隐藏控件永远不命中）
        inline bool HitTest(const SDL_FRect& r, float mx, float my) const
        {
            return r.w > 0.0f && r.h > 0.0f && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h;
        }

        // ---------------- 开关 / 编辑 ----------------
        // 打开面板：p=0 加载、p=1 删除；每次打开都清空上次的输入和提示
        inline void Open(int p = 0)
        {
            purpose = p;
            visible = true;
            text.clear();
            notice.clear();
            noticeBad = false;
            blinkT0 = SDL_GetTicks();
        }

        // 关闭面板（不清输入内容，重新 Open 时才清）
        inline void Close() { visible = false; }

        // 光标是否处于「亮」的半周期：每 480ms 翻转一次
        inline bool BlinkOn() const
        {
            return ((SDL_GetTicks() - blinkT0) / 480u) % 2u == 0u;
        }

        // 编号只收数字和连字符，别的字符直接丢掉
        inline void Append(const char* utf8)
        {
            if (!utf8) return;
            for (const char* p = utf8; *p; ++p)
            {
                if (*p >= '0' && *p <= '9') text.push_back(*p);
                else if (*p == '-') text.push_back(*p);
                if (text.size() >= 24u) break;
            }
        }

        // 退格：编号只含 ASCII 数字和连字符，所以按字节退一个就是退一个字符
        inline void Backspace()
        {
            if (!text.empty()) text.pop_back();
        }

        // 清空输入
        inline void Clear() { text.clear(); }

        // ---------------- 绘制 ----------------
        // 释放烘图缓存和字体（窗口销毁 / 长时间不用时调）
        inline void Release()
        {
            if (surface) { SDL_DestroySurface(surface); surface = nullptr; }
            bakedKey.clear();
            ReleaseFonts();
        }

        // 把一行文字画到 surface 上（SDL_ttf 渲染自带 alpha）；
        // align：0 左对齐 / 1 右对齐 / 2 居中，都是相对传入的 x
        inline void Blit(SDL_Surface* dst, TTF_Font* font, const std::string& str,
                         float x, float y, int align, SDL_Color color) const
        {
            if (!dst || !font || str.empty()) return;

            SDL_Surface* s = TTF_RenderText_Blended(font, str.c_str(), 0, color);
            if (!s) return;

            int px = (int)std::lround(x);
            if (align == 1) px -= s->w;
            else if (align == 2) px -= s->w / 2;

            SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_BLEND);
            SDL_Rect d{ px, (int)std::lround(y), 0, 0 };
            SDL_BlitSurface(s, nullptr, dst, &d);
            SDL_DestroySurface(s);
        }

        // 量一段文字的像素宽度（给按钮文字居中用）；失败返回 0
        inline int TextWidth(TTF_Font* font, const std::string& str) const
        {
            int w = 0, h = 0;
            if (!font || str.empty()) return 0;
            if (!TTF_GetStringSize(font, str.c_str(), 0, &w, &h)) return 0;
            return w;
        }

        // 烘一张整面板：把 scale / 用途 / 光标相位 / 输入 / 提示拼成 key，
        // key 没变就直接复用上一张，避免每帧重画。
        // 绘制分两阶段：先在写锁内画几何（卡片、边框、按钮底），解锁后再 blit 文字。
        // 指纹里故意没放 panel.w/h：矩形尺寸完全由 scale 推导，scale 进 key 就够了；
        // 光标相位（BlinkOn）必须进 key，否则光标永远停在第一次烘图的那个状态。
        inline SDL_Surface* Build()
        {
            if (!visible || panel.w <= 0.0f) return nullptr;

            const float s = scale;
            const std::string key = std::to_string((int)std::lround(s * 1000.0f)) + "|" +
                                    std::to_string(purpose) + "|" + (BlinkOn() ? "1" : "0") + "|" + text + "|" +
                                    notice + "|" + (noticeBad ? "1" : "0");

            if (surface && key == bakedKey) return surface;
            if (!EnsureFonts(s)) return nullptr;

            if (surface) { SDL_DestroySurface(surface); surface = nullptr; }

            const int W = (int)std::lround(panel.w);
            const int H = (int)std::lround(panel.h);
            surface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32);
            if (!surface) return nullptr;
            bakedKey = key;

            SDL_FillSurfaceRect(surface, nullptr, 0);

            if (SDL_LockSurface(surface))          // SDL3：true 才是拿到写锁
            {
                InputPx c{ (uint8_t*)surface->pixels, surface->w, surface->h, surface->pitch };

                // 卡片：深蓝渐变 + 金边（和存档信息面板一致）
                c.roundRect(0.0f, 0.0f, (float)W, (float)H, 18.0f * s,
                            SDL_Color{ 22, 28, 40, 255 }, SDL_Color{ 12, 16, 24, 255 }, 1.0f);
                c.roundRectStroke(0.8f * s, 0.8f * s, (float)W - 1.6f * s, (float)H - 1.6f * s,
                                  18.0f * s, 1.6f * s, SDL_Color{ 198, 164, 98, 255 }, 0.9f);

                // 标题下的金色短横线
                c.roundRect(26.0f * s, 74.0f * s, 62.0f * s, 2.2f * s, 1.1f * s,
                            SDL_Color{ 206, 172, 104, 255 }, SDL_Color{ 206, 172, 104, 255 }, 0.95f);

                // 输入框：只描黑边，内部不填充（透出卡片底色）
                {
                    const float fx = 26.0f * s, fy = 104.0f * s, fw = 508.0f * s, fh = 84.0f * s;
                    c.roundRectStroke(fx, fy, fw, fh, 10.0f * s, 2.0f * s,
                                      SDL_Color{ 0, 0, 0, 255 }, 1.0f);
                }

                // 确认按钮：加载 → 蓝色渐变；删除 → 红底（和存档信息面板的删除按钮同色）
                if (purpose == 1)
                    c.roundRect(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                                SDL_Color{ 180, 40, 36, 255 }, SDL_Color{ 132, 22, 20, 255 }, 0.97f);
                else
                    c.roundRect(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                                SDL_Color{ 30, 104, 228, 255 }, SDL_Color{ 52, 152, 255, 255 }, 0.97f);
                c.roundRectStroke(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                                  1.5f * s, SDL_Color{ 224, 186, 110, 255 }, 0.95f);

                // 返回：暗灰底 + 细边
                c.roundRect(298.0f * s, 250.0f * s, 236.0f * s, 76.0f * s, 12.0f * s,
                            SDL_Color{ 44, 49, 60, 255 }, SDL_Color{ 28, 32, 40, 255 }, 0.95f);
                c.roundRectStroke(298.0f * s, 250.0f * s, 236.0f * s, 76.0f * s, 12.0f * s,
                                  1.2f * s, SDL_Color{ 140, 148, 162, 255 }, 0.55f);

                SDL_UnlockSurface(surface);
            }

            // ---- 文字 ----
            const SDL_Color ink{ 240, 245, 255, 255 };
            const std::string head = (purpose == 1) ? std::string("删除存档") : title;
            Blit(surface, fTitle, head, 26.0f * s, 16.0f * s, 0, ink);

            // 输入内容（空的时候给灰提示），左侧和标题对齐
            {
                const std::string shown = text.empty() ? hint : text;
                const SDL_Color col = text.empty() ? SDL_Color{ 118, 128, 148, 255 } : ink;
                Blit(surface, fBody, shown, 50.0f * s, 128.0f * s, 0, col);

                if (BlinkOn())
                {
                    int tw = 0, th = 0;
                    if (TTF_GetStringSize(fBody, shown.c_str(), 0, &tw, &th))
                    {
                        const float cxp = 50.0f * s + (float)tw + 4.0f * s;
                        InputPx c{ (uint8_t*)surface->pixels, surface->w, surface->h, surface->pitch };
                        if (SDL_LockSurface(surface))
                        {
                            c.roundRect(cxp, 128.0f * s, 2.0f * s, (float)th + 4.0f * s, 1.0f * s,
                                        SDL_Color{ 96, 176, 255, 255 }, SDL_Color{ 96, 176, 255, 255 }, 0.95f);
                            SDL_UnlockSurface(surface);
                        }
                    }
                }
            }

            // 输入框下面那行提示：删除模式平时挂一句"会进回收站"，出错时换成红字
            {
                const std::string tip = !notice.empty() ? notice
                                      : (purpose == 1 ? std::string("删除后会移进 Windows 回收站")
                                                      : std::string());
                if (!tip.empty())
                {
                    SDL_Color col = SDL_Color{ 150, 220, 170, 255 };
                    if (noticeBad)                col = SDL_Color{ 250, 128, 120, 255 };
                    else if (notice.empty())      col = SDL_Color{ 150, 160, 180, 255 };
                    Blit(surface, fSmall, tip, 50.0f * s, 200.0f * s, 0, col);
                }
            }

            // 按钮文字居中
            {
                const std::string ok = (purpose == 1) ? std::string("确认删除") : btnText[0];
                const int wC = TextWidth(fBody, ok);
                Blit(surface, fBody, ok, (26.0f + 258.0f * 0.5f) * s - (float)wC * 0.5f,
                     266.0f * s, 0, SDL_Color{ 250, 252, 255, 255 });

                const int wB = TextWidth(fBody, btnText[1]);
                Blit(surface, fBody, btnText[1], (298.0f + 236.0f * 0.5f) * s - (float)wB * 0.5f,
                     266.0f * s, 0, SDL_Color{ 232, 238, 250, 255 });
            }

            return surface;
        }
    };
}
