import io

# ---- Button.hpp：加 keepIconColor 参数 ----
ph = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\Button.hpp"
s = io.open(ph, encoding="utf-8").read()
old = """    bool BuildMenuButtonTextures(SDL_GPUDevice* device, const MenuButton& button,
                                 SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
                                 int sidePx = 256);"""
new = """    // keepIconColor = true：图标保留原图颜色（不再统一染成白色剪影），给彩色图标用
    bool BuildMenuButtonTextures(SDL_GPUDevice* device, const MenuButton& button,
                                 SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
                                 int sidePx = 256, bool keepIconColor = false);"""
assert s.count(old) == 1, "hpp"
s = s.replace(old, new)
io.open(ph, "w", encoding="utf-8", newline="\n").write(s)

# ---- button.cpp ----
pc = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\button.cpp"
s = io.open(pc, encoding="utf-8").read()

# 1) 签名
old = """    static void RenderButtonRGBA(uint8_t* dst, int side, const MenuButton& button, bool hover)
    {"""
new = """    // keepColor = true 时按图标原色画（四通道都插值），否则只用 alpha 当遮罩、统一染色
    static void RenderButtonRGBA(uint8_t* dst, int side, const MenuButton& button, bool hover,
                                 bool keepColor = false)
    {"""
assert s.count(old) == 1, "sig"
s = s.replace(old, new)

# 2) 图标合成段
old = """                    const float aTop = (float)p00[3] + ((float)p10[3] - (float)p00[3]) * tx;
                    const float aBot = (float)p01[3] + ((float)p11[3] - (float)p01[3]) * tx;
                    over(iconR, iconG, iconB, (aTop + (aBot - aTop) * ty) / 255.0f);
                }

                o[0] = (uint8_t)std::clamp(outR + 0.5f, 0.0f, 255.0f);
                o[1] = (uint8_t)std::clamp(outG + 0.5f, 0.0f, 255.0f);
                o[2] = (uint8_t)std::clamp(outB + 0.5f, 0.0f, 255.0f);
                o[3] = (uint8_t)std::clamp(outA * 255.0f + 0.5f, 0.0f, 255.0f);
            }
        }
    }

    bool BuildMenuButtonTextures"""
new = """                    const float aTop = (float)p00[3] + ((float)p10[3] - (float)p00[3]) * tx;
                    const float aBot = (float)p01[3] + ((float)p11[3] - (float)p01[3]) * tx;
                    const float iconA = (aTop + (aBot - aTop) * ty) / 255.0f;

                    if (keepColor)
                    {
                        // 原色模式：颜色也做双线性插值（RGBA 全保留，只按 alpha 混合）
                        auto lerpCh = [&](int c)
                        {
                            const float top = (float)p00[c] + ((float)p10[c] - (float)p00[c]) * tx;
                            const float bot = (float)p01[c] + ((float)p11[c] - (float)p01[c]) * tx;
                            return top + (bot - top) * ty;
                        };
                        over(lerpCh(0), lerpCh(1), lerpCh(2), iconA);
                    }
                    else
                    {
                        over(iconR, iconG, iconB, iconA);
                    }
                }

                o[0] = (uint8_t)std::clamp(outR + 0.5f, 0.0f, 255.0f);
                o[1] = (uint8_t)std::clamp(outG + 0.5f, 0.0f, 255.0f);
                o[2] = (uint8_t)std::clamp(outB + 0.5f, 0.0f, 255.0f);
                o[3] = (uint8_t)std::clamp(outA * 255.0f + 0.5f, 0.0f, 255.0f);
            }
        }
    }

    bool BuildMenuButtonTextures"""
assert s.count(old) == 1, "icon block"
s = s.replace(old, new)

# 3) BuildMenuButtonTextures 签名与两次调用
old = """                                 SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
                                 int sidePx)
    {"""
new = """                                 SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
                                 int sidePx, bool keepIconColor)
    {"""
assert s.count(old) == 1, "impl sig"
s = s.replace(old, new)

old = """        RenderButtonRGBA(img.pixels.data(), sidePx, button, false);
        EnGine::CreateAndUploadTexture(device, img, normalTex);
        if (!normalTex) return false;

        RenderButtonRGBA(img.pixels.data(), sidePx, button, true);"""
new = """        RenderButtonRGBA(img.pixels.data(), sidePx, button, false, keepIconColor);
        EnGine::CreateAndUploadTexture(device, img, normalTex);
        if (!normalTex) return false;

        RenderButtonRGBA(img.pixels.data(), sidePx, button, true, keepIconColor);"""
assert s.count(old) == 1, "calls"
s = s.replace(old, new)
io.open(pc, "w", encoding="utf-8", newline="\n").write(s)

# ---- Window.cpp：SET 用原色 ----
pw = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(pw, encoding="utf-8").read()
old = """                        if (SDL5::BuildMenuButtonTextures(M_GPUDevice_Pointer, setBtn,
                                                          M_setTexNormal, M_setTexHover, 256))"""
new = """                        // 这枚是彩色/线稿图标，保留原图颜色（不染成白色剪影）
                        if (SDL5::BuildMenuButtonTextures(M_GPUDevice_Pointer, setBtn,
                                                          M_setTexNormal, M_setTexHover, 256, true))"""
assert s.count(old) == 1, "window call"
s = s.replace(old, new)
io.open(pw, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
