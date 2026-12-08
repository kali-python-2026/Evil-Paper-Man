#pragma once
#include "../../../Kernel/FrameWork/SDL3/SDL.h"
#include "../../../Kernel/FrameWork/SDL3_image/SDL_image.h"
#include "../../../Kernel/FrameWork/SDL3_ttf/SDL_ttf.h"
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
// ==================== SDL5 主菜单图标按钮（SDL_GPU 版） ====================
// 上面 ui_tools 那套 Button 走 SDL_Renderer + SDL_Texture；本工程主菜单是 SDL_GPU，
// 所以在这里另起一套：Button.hpp 里声明、button.cpp 里实现，Window.cpp 只管调用。
// 图标是 512×512 的纯黑剪影 png，绘制时用 alpha 当遮罩画成"圆角底板 + 白色剪影"。
namespace SDL5
{
    struct MenuButton
    {
        const char* name = "";     // 逻辑名（gift / settings / undo-alt ...），外部按它分派点击
        std::string path;          // 实际命中的图标文件路径；找不到时留空

        float xRatio = 0.0f;   // 左上角 x = xRatio × 画面宽
        float yRatio = 0.0f;   // 左上角 y = yRatio × 画面高（absY < 0 时才用）
        float absY = -1.0f;    // >= 0 时直接用这个像素 y

        std::vector<uint8_t> iconPixels;   // 图标原始 RGBA8888；空 = 没加载成功，绘制和命中都会跳过
        int iconW = 0;
        int iconH = 0;

        SDL_FRect rect{ 0.0f, 0.0f, 0.0f, 0.0f };   // 当前画面像素下的实际矩形（w=0 表示隐藏）
        bool hovered = false;                       // 由外部命中测试写入；true 时换暖色剪影 + 淡蓝底板
        // 按下反馈：0 = 正常，1 = 刚按下。窗口每帧按时间衰减到 0，绘制时按它把整块按钮
        // 以中心为锚点缩小（见 CompositeMenuFrame 的 kPressSquash）。只是视觉，不影响命中。
        float pressAnim = 0.0f;
        std::function<void()> onClick;              // 点击回调，由 Window 绑定具体行为
    };

    // 按下时缩到的最小比例（1.0 = 不缩）；改这里就能调手感
    const float kPressSquash = 0.84f;
    // 一次按下反馈持续多久（秒）。合成帧是 ~25 FPS，0.24s 约 6 帧，缩——回弹看得清
    const float kPressSeconds = 0.24f;

    // 载入 9 张图标：gift / shopping-cart / settings / rotate-right / list /
    // crossed-eye / sign-out-alt / gamepad / undo-alt，返回成功张数
    // 其中 rotate-right 与 list 下标保留但坐标是负比例（永久隐藏，不画不命中）
    int LoadMenuButtons(std::vector<MenuButton>& buttons);

    // 按画面像素尺寸排布：x = 宽/10 × 1..10，y = 高/6 × 5（第 7 个固定 y = 100）
    // 越界的往画面内收，互相重叠的往下让位
    void LayoutMenuButtons(std::vector<MenuButton>& buttons, int W, int H);

    // 鼠标命中测试（画面像素坐标），返回下标，-1 表示没命中
    int HitTestMenuButtons(const std::vector<MenuButton>& buttons, float x, float y);

    // 把一个按钮（圆角底板 + 白色剪影）按 alpha 混合进目标 RGBA 帧；hover 时换暖色 + 蓝底
    void BlendMenuButton(uint8_t* dst, int dstW, int dstH, const MenuButton& button);
    // 把按钮画成一张带 alpha 的方图（圆角底板 + 剪影），再上传成两张 GPU 纹理
    // （正常 / 悬停），给"游戏内屏幕方片"（material 6）用；sidePx 是纹理边长
    // keepIconColor = true：图标保留原图颜色（不再统一染成白色剪影），给彩色图标用
    bool BuildMenuButtonTextures(SDL_GPUDevice* device, const MenuButton& button, SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
    int sidePx = 256, bool keepIconColor = false);
}