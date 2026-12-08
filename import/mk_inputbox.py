# -*- coding: utf-8 -*-
import io, os
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
assert not os.path.exists(p), "already exists"

src = u'''#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "../../../Kernel/FrameWork/SDL3/SDL.h"
#include "../../../Kernel/FrameWork/SDL3_ttf/SDL_ttf.h"

// ==================== 存档信息 / 输入框（SDL_GPU 版） ====================
// 独立组件：自己在 CPU 上合成一整块卡片（圆角、金边、渐变按钮、中文文字、
// 闪烁光标），交给 Window 上传成一张纹理，再走 material 6 的屏幕方片贴上去。
// 版式取自参考稿：深蓝半透明卡片 + 金色细边，顶部「存档信息」，
// 下面是「存档名称」输入框（羽毛 + 光标 + 清除 + 关闭叉），
// 再四行信息（世界区域 / 游戏时间 / 最后保存 / 存档状态+已同步），
// 底部「读取存档 / 删除存档 / 保存游戏」。
namespace SDL5
{
    // 一块 RGBA 画布（字节序 R,G,B,A，和 ImageData 完全一致，能直接上传纹理）
    struct InputPx
    {
        uint8_t* base = nullptr;
        int w = 0, h = 0, pitch = 0;

        inline void over(int x, int y, float r, float g, float b, float a) const
        {
            if (!base || a <= 0.0f || x < 0 || y < 0 || x >= w || y >= h) return;

            uint8_t* p = base + (size_t)y * (size_t)pitch + (size_t)x * 4u;
            const float da = (float)p[3] / 255.0f;
            const float na = a + da * (1.0f - a);
            if (na <= 0.0f) { p[0] = p[1] = p[2] = p[3] = 0; return; }

            p[0] = (uint8_t)std::clamp((r * a + (float)p[0] * da * (1.0f - a)) / na, 0.0f, 255.0f);
            p[1] = (uint8_t)std::clamp((g * a + (float)p[1] * da * (1.0f - a)) / na, 0.0f, 255.0f);
            p[2] = (uint8_t)std::clamp((b * a + (float)p[2] * da * (1.0f - a)) / na, 0.0f, 255.0f);
            p[3] = (uint8_t)std::clamp(na * 255.0f, 0.0f, 255.0f);
        }

        // 圆角矩形填充（圆角用 SDF 算覆盖度，边缘自带抗锯齿）；c0 顶部 → c1 底部
        inline void roundRect(float rx, float ry, float rw, float rh, float rad,
                              SDL_Color c0, SDL_Color c1, float alpha) const
        {
            if (rw <= 0.0f || rh <= 0.0f || alpha <= 0.0f) return;
            rad = std::min(rad, std::min(rw, rh) * 0.5f);

            const float cx = rx + rw * 0.5f, cy = ry + rh * 0.5f;
            const float hw = rw * 0.5f - rad, hh = rh * 0.5f - rad;
            const int x0 = (int)std::floor(rx), x1 = (int)std::ceil(rx + rw);
            const int y0 = (int)std::floor(ry), y1 = (int)std::ceil(ry + rh);

            for (int y = y0; y < y1; ++y)
            {
                const float t = std::clamp(((float)y + 0.5f - ry) / rh, 0.0f, 1.0f);
                const float cr = (float)c0.r + ((float)c1.r - (float)c0.r) * t;
                const float cg = (float)c0.g + ((float)c1.g - (float)c0.g) * t;
                const float cb = (float)c0.b + ((float)c1.b - (float)c0.b) * t;

                for (int x = x0; x < x1; ++x)
                {
                    const float dx = std::fabs((float)x + 0.5f - cx) - hw;
                    const float dy = std::fabs((float)y + 0.5f - cy) - hh;
                    const float qx = std::max(dx, 0.0f), qy = std::max(dy, 0.0f);
                    const float sdf = std::sqrt(qx * qx + qy * qy) - rad;
                    const float cover = std::clamp(0.5f - sdf, 0.0f, 1.0f);
                    over(x, y, cr, cg, cb, alpha * cover);
                }
            }
        }

        // 圆角矩形描边（取 |sdf| < thick/2 的部分）
        inline void roundRectStroke(float rx, float ry, float rw, float rh, float rad,
                                    float thick, SDL_Color c, float alpha) const
        {
            if (rw <= 0.0f || rh <= 0.0f || thick <= 0.0f || alpha <= 0.0f) return;
            rad = std::min(rad, std::min(rw, rh) * 0.5f);

            const float cx = rx + rw * 0.5f, cy = ry + rh * 0.5f;
            const float hw = rw * 0.5f - rad, hh = rh * 0.5f - rad;
            const float halfT = thick * 0.5f;
            const int x0 = (int)std::floor(rx), x1 = (int)std::ceil(rx + rw);
            const int y0 = (int)std::floor(ry), y1 = (int)std::ceil(ry + rh);

            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                {
                    const float dx = std::fabs((float)x + 0.5f - cx) - hw;
                    const float dy = std::fabs((float)y + 0.5f - cy) - hh;
                    const float qx = std::max(dx, 0.0f), qy = std::max(dy, 0.0f);
                    const float sdf = std::sqrt(qx * qx + qy * qy) - rad;
                    const float cover = std::clamp(halfT + 0.5f - std::fabs(sdf), 0.0f, 1.0f);
                    over(x, y, (float)c.r, (float)c.g, (float)c.b, alpha * cover);
                }
        }

        // 一个实心圆点（线段、羽毛用它堆出来）
        inline void dot(float cx, float cy, float rad, SDL_Color c, float alpha) const
        {
            if (rad <= 0.0f || alpha <= 0.0f) return;
            const int x0 = (int)std::floor(cx - rad), x1 = (int)std::ceil(cx + rad);
            const int y0 = (int)std::floor(cy - rad), y1 = (int)std::ceil(cy + rad);
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                {
                    const float d = std::sqrt(((float)x + 0.5f - cx) * ((float)x + 0.5f - cx) +
                                              ((float)y + 0.5f - cy) * ((float)y + 0.5f - cy));
                    const float cover = std::clamp(rad + 0.5f - d, 0.0f, 1.0f);
                    over(x, y, (float)c.r, (float)c.g, (float)c.b, alpha * cover);
                }
        }

        // 线段：按长度取步长，一路盖圆点（thick 就是线的粗细）
        inline void line(float ax, float ay, float bx, float by, float thick,
                         SDL_Color c, float alpha) const
        {
            const float dx = bx - ax, dy = by - ay;
            const float len = std::sqrt(dx * dx + dy * dy);
            const float rad = thick * 0.5f;
            const int steps = std::max(1, (int)std::ceil(len * 1.5f));
            for (int i = 0; i <= steps; ++i)
            {
                const float t = (float)i / (float)steps;
                dot(ax + dx * t, ay + dy * t, rad, c, alpha);
            }
        }
    };

    // ------------------------------------------------------------------
    // InputBox：一块「存档信息」卡片，含一个可编辑的输入框
    //   visible 由外部开关（点右下角齿轮 → Open()，再点 / 点叉 / Esc → Close()）
    //   Layout(pxW, pxH) 算屏幕矩形；Build() 烘出整块面板（内容没变就复用）
    // ------------------------------------------------------------------
    struct InputBox
    {
        bool visible = false;

        // 文案（都可在外部改）
        std::string title = "存档信息";
        std::string label = "存档名称";
        std::string text;                                   // 用户输入的内容
        std::string rowNames[4] = { "世界区域", "游戏时间", "最后保存", "存档状态" };
        std::string rowValues[4] = { "", "", "", "" };      // 值先留空，等存档系统接上再填
        std::string statusText = "已同步";
        std::string btnText[3] = { "读取存档", "删除存档", "保存游戏" };

        // 屏幕矩形（像素坐标，左上原点）
        SDL_FRect panel{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect field{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect clearHit{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect closeHit{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect btnLoad{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect btnDelete{ 0.0f, 0.0f, 0.0f, 0.0f };
        SDL_FRect btnSave{ 0.0f, 0.0f, 0.0f, 0.0f };

        float scale = 1.0f;                                 // 1080 高 → 1.0
        std::string fontPath;                               // 空就用内置候选

        // 字体（按 scale 开一次，比例变了就重开）
        TTF_Font* fTitle = nullptr;
        TTF_Font* fBody = nullptr;
        TTF_Font* fSmall = nullptr;
        TTF_Font* fBig = nullptr;
        float fontScale = 0.0f;

        // 烘图缓存
        SDL_Surface* surface = nullptr;
        std::string bakedKey;
        Uint64 blinkT0 = 0;                                 // 光标闪烁起点

        // ---------------- 字体 ----------------
        inline void ReleaseFonts()
        {
            if (fTitle) { TTF_CloseFont(fTitle); fTitle = nullptr; }
            if (fBody) { TTF_CloseFont(fBody); fBody = nullptr; }
            if (fSmall) { TTF_CloseFont(fSmall); fSmall = nullptr; }
            if (fBig) { TTF_CloseFont(fBig); fBig = nullptr; }
            fontScale = 0.0f;
        }

        inline TTF_Font* OpenFont(float px)
        {
            const std::string candidates[] =
            {
                fontPath,
                "D:/Evil Luce/OutPut/resources/Font/SmileySans-Oblique.ttf",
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

        inline bool EnsureFonts(float s)
        {
            if (fTitle && std::fabs(s - fontScale) < 0.02f) return true;
            ReleaseFonts();

            if (!TTF_WasInit() && !TTF_Init())
            {
                SDL_Log("[inputbox] TTF_Init 失败: %s", SDL_GetError());
                return false;
            }

            fTitle = OpenFont(30.0f * s);
            fBody = OpenFont(21.0f * s);
            fSmall = OpenFont(19.0f * s);
            fBig = OpenFont(27.0f * s);
            if (!fTitle || !fBody || !fSmall || !fBig)
            {
                SDL_Log("[inputbox] 字体打开失败（找不到 SmileySans）");
                ReleaseFonts();
                return false;
            }
            fontScale = s;
            return true;
        }

        // ---------------- 布局 ----------------
        inline void Layout(float pxW, float pxH)
        {
            const float s = std::max(0.35f, std::min(pxH / 1080.0f, pxW / 1920.0f));
            scale = s;

            panel.w = 560.0f * s;
            panel.h = 890.0f * s;
            panel.x = std::max(16.0f, pxW - panel.w - 40.0f * s);
            panel.y = std::max(16.0f, (pxH - panel.h) * 0.5f);

            field = SDL_FRect{ panel.x + 26.0f * s, panel.y + 96.0f * s, 508.0f * s, 168.0f * s };
            clearHit = SDL_FRect{ panel.x + 26.0f * s + 508.0f * s - 132.0f * s,
                                  panel.y + 96.0f * s + 168.0f * s - 62.0f * s, 122.0f * s, 50.0f * s };
            closeHit = SDL_FRect{ panel.x + 26.0f * s + 508.0f * s - 46.0f * s,
                                  panel.y + 96.0f * s + 6.0f * s, 40.0f * s, 40.0f * s };
            btnLoad = SDL_FRect{ panel.x + 26.0f * s, panel.y + 700.0f * s, 168.0f * s, 64.0f * s };
            btnDelete = SDL_FRect{ panel.x + 214.0f * s, panel.y + 700.0f * s, 320.0f * s, 64.0f * s };
            btnSave = SDL_FRect{ panel.x + 26.0f * s, panel.y + 780.0f * s, 508.0f * s, 84.0f * s };
        }

        inline bool HitTest(const SDL_FRect& r, float mx, float my) const
        {
            return r.w > 0.0f && r.h > 0.0f && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h;
        }

        // ---------------- 开关 / 文本编辑 ----------------
        inline void Open()
        {
            visible = true;
            blinkT0 = SDL_GetTicks();
        }

        inline void Close()
        {
            visible = false;
        }

        inline bool BlinkOn() const
        {
            return ((SDL_GetTicks() - blinkT0) / 480u) % 2u == 0u;
        }

        inline void Append(const char* utf8)
        {
            if (!utf8 || !utf8[0]) return;
            if (text.size() + std::strlen(utf8) > 96u) return;      // 名称别太长，画不下也存不进 ini
            text += utf8;
        }

        inline void Clear()
        {
            text.clear();
        }

        // 退格：按 UTF-8 编码往回退一个「字符」，不按字节退
        inline void Backspace()
        {
            if (text.empty()) return;
            size_t i = text.size();
            while (i > 0 && (text[i - 1] & 0xC0) == 0x80) --i;       // 跳过续接字节
            if (i > 0) --i;                                        // 再退掉首字节
            text.erase(i);
        }

        // ---------------- 绘制 ----------------
        inline void Release()
        {
            if (surface) { SDL_DestroySurface(surface); surface = nullptr; }
            bakedKey.clear();
            ReleaseFonts();
        }

        // 文字：直接在 surface 上 blit（SDL_ttf 自带 alpha），align 0 左 / 1 右 / 2 居中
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

        inline int TextWidth(TTF_Font* font, const std::string& str) const
        {
            int w = 0, h = 0;
            if (!font || str.empty()) return 0;
            if (!TTF_GetStringSize(font, str.c_str(), 0, &w, &h)) return 0;
            return w;
        }

        // 烘一张整面板；内容（文字 / 光标闪 / 缩放）没变就直接复用上一张
        inline SDL_Surface* Build()
        {
            if (!visible || panel.w <= 0.0f) return nullptr;

            const float s = scale;
            const std::string key = std::to_string((int)std::lround(s * 1000.0f)) + "|" +
                                    (BlinkOn() ? "1" : "0") + "|" + text + "|" + title + "|" + label;

            if (surface && key == bakedKey) return surface;

            if (!EnsureFonts(s)) return nullptr;

            if (surface) { SDL_DestroySurface(surface); surface = nullptr; }

            const int W = (int)std::lround(panel.w);
            const int H = (int)std::lround(panel.h);
            surface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32);
            if (!surface) return nullptr;
            bakedKey = key;

            SDL_FillSurfaceRect(surface, nullptr, 0);               // 全透明打底

            if (!SDL_LockSurface(surface))
            {
                InputPx c{ (uint8_t*)surface->pixels, surface->w, surface->h, surface->pitch };

                // ---- 卡片：深蓝半透明 + 金色细边 ----
                c.roundRect(0.0f, 0.0f, (float)W, (float)H, 18.0f * s,
                            SDL_Color{ 16, 21, 30, 255 }, SDL_Color{ 8, 11, 18, 255 }, 0.92f);
                c.roundRectStroke(0.8f * s, 0.8f * s, (float)W - 1.6f * s, (float)H - 1.6f * s,
                                  18.0f * s, 1.6f * s, SDL_Color{ 198, 164, 98, 255 }, 0.9f);

                // ---- 标题 + 金色短横线 ----
                c.roundRect(26.0f * s, 74.0f * s, 62.0f * s, 2.2f * s, 1.1f * s,
                            SDL_Color{ 206, 172, 104, 255 }, SDL_Color{ 206, 172, 104, 255 }, 0.95f);

                // ---- 输入框：底板 + 细边 + 左侧羽毛 + 右侧「清除」 ----
                {
                    const float fx = 26.0f * s, fy = 96.0f * s, fw = 508.0f * s, fh = 168.0f * s;
                    c.roundRect(fx, fy, fw, fh, 12.0f * s,
                                SDL_Color{ 20, 26, 38, 255 }, SDL_Color{ 14, 18, 28, 255 }, 0.78f);
                    c.roundRectStroke(fx, fy, fw, fh, 12.0f * s, 1.2f * s,
                                      SDL_Color{ 150, 160, 180, 255 }, 0.45f);

                    // 羽毛（茎 + 六根羽枝，纯几何画的不吃资源）
                    const SDL_Color feather{ 196, 202, 214, 255 };
                    const float bx = fx + 62.0f * s, by = fy + 156.0f * s;   // 茎底端
                    const float tx = fx + 30.0f * s, ty = fy + 92.0f * s;    // 茎顶端
                    c.line(bx, by, tx, ty, 1.8f * s, feather, 0.55f);
                    for (int i = 1; i <= 6; ++i)
                    {
                        const float t = (float)i / 7.0f;
                        const float px = bx + (tx - bx) * t;
                        const float py = by + (ty - by) * t;
                        const float len = 15.0f * s * (1.0f - t * 0.45f);
                        c.line(px, py, px - len * 0.82f, py - len * 0.16f, 1.2f * s, feather, 0.5f);
                        c.line(px, py, px - len * 0.2f, py + len * 0.55f, 1.2f * s, feather, 0.42f);
                    }

                    // 关闭叉（输入框右上角）
                    const SDL_Color cross{ 214, 220, 232, 255 };
                    const float cxp = fx + fw - 26.0f * s, cyp = fy + 26.0f * s, arm = 8.0f * s;
                    c.line(cxp - arm, cyp - arm, cxp + arm, cyp + arm, 2.0f * s, cross, 0.8f);
                    c.line(cxp - arm, cyp + arm, cxp + arm, cyp - arm, 2.0f * s, cross, 0.8f);

                    // 「清除」右对齐，压在输入框底部
                    c.line(fx + fw - 122.0f * s, fy + fh - 46.0f * s,
                           fx + fw - 22.0f * s, fy + fh - 46.0f * s, 1.0f * s,
                           SDL_Color{ 255, 255, 255, 255 }, 0.12f);
                }

                // ---- 四行信息 + 分隔线 ----
                for (int i = 0; i < 4; ++i)
                {
                    const float ly = 300.0f * s + 96.0f * s * i;
                    c.line(26.0f * s, ly, 534.0f * s, ly, 1.0f * s, SDL_Color{ 255, 255, 255, 255 }, 0.10f);
                }
                c.line(26.0f * s, 888.0f * s, 534.0f * s, 888.0f * s, 1.0f * s,
                       SDL_Color{ 255, 255, 255, 255 }, 0.0f);          // 占位（面板底边已是金框）

                // 「已同步」绿色胶囊（第四行右侧）
                {
                    const float cy0 = 300.0f * s + 96.0f * s * 3.0f + 26.0f * s;
                    c.roundRect(368.0f * s, cy0, 166.0f * s, 44.0f * s, 22.0f * s,
                                SDL_Color{ 40, 128, 64, 255 }, SDL_Color{ 28, 104, 52, 255 }, 0.95f);
                    // 勾
                    const SDL_Color tick{ 236, 246, 236, 255 };
                    const float tx0 = 386.0f * s, ty0 = cy0 + 24.0f * s;
                    c.line(tx0, ty0, tx0 + 5.0f * s, ty0 + 6.0f * s, 2.2f * s, tick, 0.95f);
                    c.line(tx0 + 5.0f * s, ty0 + 6.0f * s, tx0 + 14.0f * s, ty0 - 7.0f * s, 2.2f * s, tick, 0.95f);
                }

                // ---- 底部三枚按钮 ----
                {
                    // 读取存档：暗灰底 + 细边
                    c.roundRect(26.0f * s, 700.0f * s, 168.0f * s, 64.0f * s, 10.0f * s,
                                SDL_Color{ 44, 49, 60, 255 }, SDL_Color{ 28, 32, 40, 255 }, 0.95f);
                    c.roundRectStroke(26.0f * s, 700.0f * s, 168.0f * s, 64.0f * s, 10.0f * s,
                                      1.2f * s, SDL_Color{ 140, 148, 162, 255 }, 0.55f);

                    // 删除存档：红底 + 金边
                    c.roundRect(214.0f * s, 700.0f * s, 320.0f * s, 64.0f * s, 10.0f * s,
                                SDL_Color{ 180, 40, 36, 255 }, SDL_Color{ 132, 22, 20, 255 }, 0.95f);
                    c.roundRectStroke(214.0f * s, 700.0f * s, 320.0f * s, 64.0f * s, 10.0f * s,
                                      1.5f * s, SDL_Color{ 218, 168, 84, 255 }, 0.95f);

                    // 保存游戏：蓝色渐变大按钮 + 金边
                    c.roundRect(26.0f * s, 780.0f * s, 508.0f * s, 84.0f * s, 12.0f * s,
                                SDL_Color{ 30, 104, 228, 255 }, SDL_Color{ 52, 152, 255, 255 }, 0.97f);
                    c.roundRectStroke(26.0f * s, 780.0f * s, 508.0f * s, 84.0f * s, 12.0f * s,
                                      1.5f * s, SDL_Color{ 224, 186, 110, 255 }, 0.95f);

                    // 垃圾桶小图标（删除按钮内，靠左）
                    const SDL_Color bin{ 246, 244, 240, 255 };
                    c.roundRect(238.0f * s, 722.0f * s, 26.0f * s, 26.0f * s, 3.0f * s,
                                bin, bin, 0.92f);
                    c.roundRect(234.0f * s, 716.0f * s, 34.0f * s, 4.0f * s, 2.0f * s,
                                bin, bin, 0.92f);
                    c.roundRect(243.0f * s, 713.0f * s, 6.0f * s, 5.0f * s, 2.0f * s,
                                bin, bin, 0.92f);
                }

                SDL_UnlockSurface(surface);
            }

            // ---- 文字（blit 阶段，surface 已解锁）--  ---- 
            const SDL_Color ink{ 240, 245, 255, 255 };
            Blit(surface, fTitle, title, 26.0f * s, 16.0f * s, 0, ink);

            Blit(surface, fSmall, label, 50.0f * s, 108.0f * s, 0, SDL_Color{ 204, 214, 234, 255 });

            // 输入内容（空的时候给一句灰提示）
            {
                const std::string shown = text.empty() ? std::string("给这个存档起个名字") : text;
                const SDL_Color col = text.empty() ? SDL_Color{ 118, 128, 148, 255 } : ink;
                Blit(surface, fBody, shown, 104.0f * s, 176.0f * s, 0, col);

                // 光标
                if (BlinkOn())
                {
                    int tw = 0, th = 0;
                    if (TTF_GetStringSize(fBody, shown.c_str(), 0, &tw, &th))
                    {
                        const float cxp = 104.0f * s + (float)tw + 4.0f * s;
                        const float cy0 = 176.0f * s;
                        InputPx c{ (uint8_t*)surface->pixels, surface->w, surface->h, surface->pitch };
                        if (SDL_LockSurface(surface))
                        {
                            c.roundRect(cxp, cy0, 2.0f * s, (float)th + 4.0f * s, 1.0f * s,
                                        SDL_Color{ 96, 176, 255, 255 }, SDL_Color{ 96, 176, 255, 255 }, 0.95f);
                            SDL_UnlockSurface(surface);
                        }
                    }
                }
            }

            Blit(surface, fSmall, "清除", 512.0f * s, 214.0f * s, 1, SDL_Color{ 196, 204, 222, 255 });

            for (int i = 0; i < 4; ++i)
            {
                const float ly = 300.0f * s + 96.0f * s * i;
                Blit(surface, fBody, rowNames[i], 30.0f * s, ly + 26.0f * s, 0, SDL_Color{ 228, 236, 250, 255 });
                if (!rowValues[i].empty())
                    Blit(surface, fSmall, rowValues[i], 200.0f * s, ly + 30.0f * s, 0,
                         SDL_Color{ 170, 180, 198, 255 });
            }
            Blit(surface, fSmall, statusText, 470.0f * s, 762.0f * s, 0, SDL_Color{ 232, 246, 232, 255 });

            // 按钮文字（「删除存档」给图标留 34px）
            {
                const int wLoad = TextWidth(fSmall, btnText[0]);
                Blit(surface, fSmall, btnText[0], 110.0f * s - wLoad * 0.5f, 718.0f * s, 0,
                     SDL_Color{ 232, 238, 250, 255 });

                const int wDel = TextWidth(fBody, btnText[1]);
                const float groupW = (float)wDel + 52.0f * s;
                Blit(surface, fBody, btnText[1], 374.0f * s - groupW * 0.5f + 52.0f * s, 715.0f * s, 0,
                     SDL_Color{ 250, 246, 240, 255 });

                const int wSave = TextWidth(fBig, btnText[2]);
                Blit(surface, fBig, btnText[2], 280.0f * s - (float)wSave * 0.5f + 26.0f * s, 802.0f * s, 0,
                     SDL_Color{ 250, 252, 255, 255 });
            }

            return surface;
        }
    };
}
'''
io.open(p, "w", encoding="utf-8", newline="\n").write(src)
print("written", p, len(src))
