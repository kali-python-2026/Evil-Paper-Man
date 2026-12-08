# -*- coding: utf-8 -*-
# 主菜单：82 帧动画真正上传到 menuTexture[0..81]，主菜单循环每帧 blit 一张
import io, sys

P = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp'
src = io.open(P, encoding='utf-8', newline='').read()
orig = src
CRLF = '\r\n' in src
if CRLF:
    src = src.replace('\r\n', '\n')

HELPER = r'''
// ---------- 主菜单单帧呈现：把一张整图 blit 到交换链（等比居中，留黑边） ----------
// 不走 3D 管线：主菜单阶段没有任何场景，一次 copy/blit 就够，省掉整条 render pass。
namespace
{
    void PresentMainMenuFrame(SDL_GPUDevice* device, SDL_Window* window,
                              SDL_GPUTexture* tex, int texW, int texH)
    {
        if (!device || !window || !tex || texW <= 0 || texH <= 0) return;

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        if (!cmd) return;

        SDL_GPUTexture* swap = nullptr;
        Uint32 sw = 0, sh = 0;
        if (!SDL_AcquireGPUSwapchainTexture(cmd, window, &swap, &sw, &sh) || !swap)
        {
            SDL_SubmitGPUCommandBuffer(cmd);
            return;
        }

        Uint32 dw = sw, dh = sh, dx = 0, dy = 0;
        {
            const float sx = (float)sw / (float)texW;
            const float sy = (float)sh / (float)texH;
            const float s = sx < sy ? sx : sy;
            dw = (Uint32)(texW * s + 0.5f);
            dh = (Uint32)(texH * s + 0.5f);
            dx = (sw - dw) / 2;
            dy = (sh - dh) / 2;
        }

        SDL_GPUBlitInfo info{};
        info.source.texture = tex;
        info.source.w = (Uint32)texW;
        info.source.h = (Uint32)texH;
        info.destination.texture = swap;
        info.destination.x = dx;
        info.destination.y = dy;
        info.destination.w = dw;
        info.destination.h = dh;
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.clear_color = SDL_FColor{ 0.0f, 0.0f, 0.0f, 1.0f };
        info.filter = SDL_GPU_FILTER_LINEAR;
        info.flip_mode = SDL_FLIP_NONE;
        info.cycle = false;

        SDL_BlitGPUTexture(cmd, &info);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
}
'''

INIT_NEW = r'''bool SDL5::Window_debug::init_Game_main_menu()
{
    // ---------- 6. 纹理 + 采样器（全局 g_albedoTexture / g_albedoSampler） ----------
    EnGine::LoadIMAGE(M_GPUDevice_Pointer);

    // 主菜单是一段逐帧动画：1.png ~ Game_main_menu_image.png，每一帧一张独立 GPU 纹理，
    // 由主菜单循环按帧号顺序 blit 到交换链。缺一张只是少一帧，其余帧照常播。
    namespace fs = std::filesystem;
    int loaded = 0;
    int totalBytes = 0;

    for (int i = 0; i < (int)Game_main_menu_image; ++i)
    {
        menuTexture[i] = nullptr;
        menuWidth[i] = 0;
        menuHeight[i] = 0;

        const std::string name = std::to_string(i + 1) + ".png";
        const std::string candidates[] =
        {
            "resources/Animation/" + name,
            "../../OutPut/resources/Animation/" + name,
            "D:/Evil Luce/OutPut/resources/Animation/" + name,
            "D:/Evil Luce/Luce/resources/Animation/" + name,
        };

        std::string path;
        for (const std::string& c : candidates)
            if (fs::exists(c)) { path = c; break; }

        if (path.empty())
        {
            SDL_Log("[menu] 找不到 %s，跳过这一帧", name.c_str());
            continue;
        }

        M_Image = EnGine::LoadImageRGBA(path.c_str());
        if (M_Image.pixels.empty())
        {
            SDL_Log("[menu] %s 解码失败", path.c_str());
            continue;
        }

        if (!EnGine::CreateAndUploadTexture(M_GPUDevice_Pointer, M_Image, menuTexture[i]) || !menuTexture[i])
        {
            SDL_Log("[menu] %s 上传 GPU 失败", path.c_str());
            M_Image.pixels.clear();
            continue;
        }

        menuWidth[i] = M_Image.width;
        menuHeight[i] = M_Image.height;
        totalBytes += (int)M_Image.pixels.size();
        ++loaded;

        M_Image.pixels.clear();   // 上传完就放掉 CPU 副本，82 张一起驻留会吃掉 680 MB 内存
    }

    SDL_Log("[menu] 主菜单动画：%d / %d 帧已上传（约 %.1f MB 显存）",
        loaded, (int)Game_main_menu_image, totalBytes / 1024.0f / 1024.0f);

    return loaded > 0;
}
'''

LOOP_NEW = r'''main_menu:
    while (M_running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT) M_running = false;
            else if (event.type == SDL_EVENT_KEY_DOWN)
            {
                if (event.key.key == SDLK_ESCAPE) M_running = false;
                else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_SPACE)
                    Start_a_new_Game = true;   // 回车 / 空格 / 小键盘回车 → 进游戏
            }
        }
        if (!M_running) break;
        if (Start_a_new_Game)
        {
            Back_to_main_menu = false;
            goto main_game;
        }

        // 每帧切一张：从当前帧号往后找第一张真的上传成功的，blit 满屏
        for (int k = 0; k < menuCount; ++k)
        {
            const int idx = (menuFrame + k) % menuCount;
            if (!menuTexture[idx]) continue;
            PresentMainMenuFrame(M_GPUDevice_Pointer, M_Window_Pointer,
                menuTexture[idx], menuWidth[idx], menuHeight[idx]);
            break;
        }
        menuFrame = (menuFrame + 1) % menuCount;

        SDL_Delay(16);   // 60 FPS 节流：82 帧 ≈ 1.4 秒一轮；想慢就调大（33 ≈ 30 FPS）
    }

main_game:
'''

# ---------- 1. 插入 PresentMainMenuFrame ----------
anchor = '#include "../MAIN Header/Window.hpp"\n'
if src.count(anchor) != 1:
    print('ABORT: include 锚点不唯一'); sys.exit(1)
src = src.replace(anchor, anchor + HELPER, 1)

# ---------- 2. 换掉 init_Game_main_menu 整个函数 ----------
start = src.index('bool SDL5::Window_debug::init_Game_main_menu()\n')
end = src.index('SDL5::Window_debug::~Window_debug()')
if not (start < end):
    print('ABORT: 函数范围不对'); sys.exit(1)
src = src[:start] + INIT_NEW + '\n\n' + src[end:]

# ---------- 3. 主菜单循环 ----------
start = src.index('\nmain_menu:\n')
end = src.index('\nmain_game:\n')
if not (start < end):
    print('ABORT: main_menu 范围不对'); sys.exit(1)
src = src[:start] + '\n' + LOOP_NEW + src[end + len('\nmain_game:\n'):]

# ---------- 4. 帧号变量放在 goto 之外（C++ 不允许跳进带初始化的作用域） ----------
anchor = 'main_menu:\n    while (M_running)\n    {\n        SDL_Event event;'
if src.count(anchor) != 1:
    print('ABORT: 循环锚点不唯一'); sys.exit(1)
src = src.replace(anchor,
'''    int       menuFrame = 0;
    const int menuCount = (int)std::size(menuTexture);

''' + anchor, 1)

# ---------- 5. 析构里释放 82 张主菜单纹理 ----------
anchor = '    if (g_uiTextTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_uiTextTexture);\n'
if src.count(anchor) != 1:
    print('ABORT: 析构锚点不唯一'); sys.exit(1)
src = src.replace(anchor, anchor +
'''    for (int i = 0; i < (int)std::size(menuTexture); ++i)
        if (menuTexture[i]) { SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, menuTexture[i]); menuTexture[i] = nullptr; }
''', 1)

if CRLF:
    src = src.replace('\n', '\r\n')
io.open(P, 'w', encoding='utf-8', newline='').write(src)
print('PATCH OK  %d -> %d 行' % (orig.count('\n') + 1, src.count('\n') + 1))
