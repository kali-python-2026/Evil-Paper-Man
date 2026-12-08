#ifndef NOMINMAX
#define NOMINMAX   // 别让 windows.h 的 min/max 宏踩 std::min / std::max
#endif
#include "Button.hpp"
#include <filesystem>
#include "../Common.h"
// ==================== SDL5 主菜单图标按钮：实现 ====================
// 位置规则照原工程 m_buttons[]：x = 宽/10 × 1..10（每格一张），y = 高/6 × 5；
// 第 7 个（sign-out-alt）固定 y = 100；右侧 gamepad y = 高/10、undo-alt y = 高/10 且 x 贴右。
namespace SDL5
{
    // 按 alpha 把颜色盖到目标像素上；只动 RGB，不改目标 alpha
    //（菜单帧本来就是不透明的动画画面，不需要再动 alpha 通道）
    static void BlendSoftPixel(uint8_t* px, float cr, float cg, float cb, float a)
    {
        if (a <= 0.0f) return;
        px[0] = (uint8_t)std::clamp((float)px[0] * (1.0f - a) + cr * a, 0.0f, 255.0f);
        px[1] = (uint8_t)std::clamp((float)px[1] * (1.0f - a) + cg * a, 0.0f, 255.0f);
        px[2] = (uint8_t)std::clamp((float)px[2] * (1.0f - a) + cb * a, 0.0f, 255.0f);
    }

    // ---------------- 缺图标时的程序化占位图标 ----------------
    // 新工程（Evil Paper Man）不带美术素材，Desktop 目录是空的：
    // 按 kDefs 的名字画一个 512×512 的白色线稿剪影（alpha 当遮罩，颜色由 BlendMenuButton 统一染），
    // 这样主菜单的按钮依然看得见、点得到。等你自己用 Scanf 画好真图标，放回 resources/Desktop 就自动替换。
    static void MakePlaceholderIcon(int index, MenuButton& b)
    {
        const int S = 512;
        b.iconPixels.assign((size_t)S * (size_t)S * 4u, 0);
        b.iconW = S;
        b.iconH = S;

        // 归一化坐标下的基本图元（0..1）
        auto rect    = [](float nx, float ny, float x0, float y0, float x1, float y1)
        { return nx >= x0 && nx <= x1 && ny >= y0 && ny <= y1; };
        auto rectRing = [rect](float nx, float ny, float x0, float y0, float x1, float y1, float t)
        { return rect(nx, ny, x0, y0, x1, y1) &&
                 !rect(nx, ny, x0 + t, y0 + t, x1 - t, y1 - t); };
        auto disc    = [](float nx, float ny, float cx, float cy, float r)
        { const float dx = nx - cx, dy = ny - cy; return dx * dx + dy * dy <= r * r; };
        auto ring    = [](float nx, float ny, float cx, float cy, float r0, float r1)
        { const float dx = nx - cx, dy = ny - cy; const float d2 = dx * dx + dy * dy;
          return d2 >= r0 * r0 && d2 <= r1 * r1; };
        auto tri     = [](float nx, float ny, float ax, float ay, float bx, float by, float cx, float cy)
        {
            auto cross = [](float px, float py, float qx, float qy, float rx, float ry)
            { return (px - rx) * (qy - ry) - (qx - rx) * (py - ry); };
            const float d1 = cross(nx, ny, ax, ay, bx, by);
            const float d2 = cross(nx, ny, bx, by, cx, cy);
            const float d3 = cross(nx, ny, cx, cy, ax, ay);
            const bool neg = d1 < 0.0f || d2 < 0.0f || d3 < 0.0f;
            const bool pos = d1 > 0.0f || d2 > 0.0f || d3 > 0.0f;
            return !(neg && pos);
        };
        auto seg     = [](float nx, float ny, float ax, float ay, float bx, float by, float t)
        {
            const float px = nx - ax, py = ny - ay, qx = bx - ax, qy = by - ay;
            const float dot = px * qx + py * qy;
            const float len2 = qx * qx + qy * qy;
            float k = (len2 > 0.0f) ? dot / len2 : 0.0f;
            k = std::clamp(k, 0.0f, 1.0f);
            const float dx = nx - (ax + qx * k), dy = ny - (ay + qy * k);
            return dx * dx + dy * dy <= t * t;
        };

        const float t = 0.045f;   // 线宽

        for (int y = 0; y < S; ++y)
        {
            const float ny = (float)y / (float)(S - 1);
            uint8_t* row = b.iconPixels.data() + (size_t)y * (size_t)S * 4u;
            for (int x = 0; x < S; ++x)
            {
                const float nx = (float)x / (float)(S - 1);
                bool fill = false;

                switch (index)
                {
                case 0:   // gift：礼盒 + 盖 + 缎带 + 蝴蝶结
                    fill = rectRing(nx, ny, 0.20f, 0.44f, 0.80f, 0.84f, t)
                        || rectRing(nx, ny, 0.15f, 0.34f, 0.85f, 0.46f, t)
                        || rect(nx, ny, 0.465f, 0.34f, 0.535f, 0.84f)
                        || ring(nx, ny, 0.40f, 0.27f, 0.035f, 0.085f)
                        || ring(nx, ny, 0.60f, 0.27f, 0.035f, 0.085f);
                    break;

                case 1:   // shopping-cart：车斗 + 拉手 + 两个轮子
                    fill = rectRing(nx, ny, 0.24f, 0.42f, 0.72f, 0.64f, t)
                        || seg(nx, ny, 0.14f, 0.26f, 0.24f, 0.42f, t)
                        || seg(nx, ny, 0.36f, 0.64f, 0.36f, 0.72f, t)
                        || seg(nx, ny, 0.60f, 0.64f, 0.60f, 0.72f, t)
                        || disc(nx, ny, 0.36f, 0.79f, 0.065f)
                        || disc(nx, ny, 0.60f, 0.79f, 0.065f);
                    break;

                case 2:   // settings：齿轮 = 圆环 + 四颗齿
                    fill = ring(nx, ny, 0.5f, 0.5f, 0.20f, 0.29f)
                        || rect(nx, ny, 0.455f, 0.11f, 0.545f, 0.21f)
                        || rect(nx, ny, 0.455f, 0.79f, 0.545f, 0.89f)
                        || rect(nx, ny, 0.11f, 0.455f, 0.21f, 0.545f)
                        || rect(nx, ny, 0.79f, 0.455f, 0.89f, 0.545f);
                    break;

                case 5:   // crossed-eye：闭眼 = 眼形轮廓 + 斜杠
                    fill = ring(nx, ny, 0.5f, 0.5f, 0.24f, 0.31f)
                        || disc(nx, ny, 0.5f, 0.5f, 0.06f)
                        || seg(nx, ny, 0.26f, 0.72f, 0.74f, 0.28f, 0.06f);
                    break;

                case 6:   // sign-out-alt：门 + 向右的箭头
                    fill = rectRing(nx, ny, 0.20f, 0.20f, 0.50f, 0.80f, t)
                        || rect(nx, ny, 0.50f, 0.465f, 0.76f, 0.535f)
                        || tri(nx, ny, 0.80f, 0.50f, 0.64f, 0.38f, 0.64f, 0.62f);
                    break;

                case 7:   // gamepad：机身 + 十字键 + 两颗按钮
                    fill = rectRing(nx, ny, 0.14f, 0.38f, 0.86f, 0.72f, t)
                        || rect(nx, ny, 0.225f, 0.515f, 0.395f, 0.585f)
                        || rect(nx, ny, 0.275f, 0.465f, 0.345f, 0.635f)
                        || disc(nx, ny, 0.690f, 0.520f, 0.032f)
                        || disc(nx, ny, 0.610f, 0.600f, 0.032f);
                    break;

                default:  // 其余（rotate-right / list / undo-alt）本来是永久隐藏的，随便给个圆环
                    fill = ring(nx, ny, 0.5f, 0.5f, 0.22f, 0.30f);
                    break;
                }

                uint8_t* o = row + (size_t)x * 4u;
                o[0] = 255; o[1] = 255; o[2] = 255;
                o[3] = fill ? 255 : 0;
            }
        }
    }

    // 载入 9 张主菜单图标：按候选目录找文件 → 解码成 RGBA8888。
    // 单张失败只跳过它（iconPixels 留空，后续绘制和命中都会忽略），不影响其余按钮。
    // 返回值是成功张数；buttons 始终是 9 个元素，下标与 kDefs 一一对应。
    int LoadMenuButtons(std::vector<MenuButton>& buttons)
    {
        // xr / yr：占屏宽高的比例；ay >= 0 时用固定像素 y 覆盖 yr；
        // 负比例是「故意隐藏」的约定（见 LayoutMenuButtons）
        struct Def { const char* name; const char* file; float xr; float yr; float ay; };
        static const Def kDefs[9] =
        {
            { "gift",          "gift.png",          1.0f / 10, 5.0f / 6,  -1.0f },
            { "shopping-cart", "shopping-cart.png", 2.0f / 10, 5.0f / 6,  -1.0f },
            { "settings",      "settings.png",      3.0f / 10, 5.0f / 6,  -1.0f },
            // rotate-right 与 list 已停用：负比例 = 永久隐藏（见 LayoutMenuButtons 的约定），
            // rect 会被清零，既不画也不参与命中。这两条留在这里只是为了不打乱 0..8 的下标
            // （Window.cpp 里按下标挂 onClick / 建撤销贴图）。
            { "rotate-right",  "rotate-right.png",  -100.0f,   -100.0f, -1.0f },
            { "list",          "list.png",          -100.0f,   -100.0f, -1.0f },
            // 闭眼按钮原来是 6/10，现在挪进 rotate-right 空出来的 4/10 那一格
            { "crossed-eye",   "crossed-eye.png",   4.0f / 10, 5.0f / 6,  -1.0f },
            { "sign-out-alt",  "sign-out-alt.png",  9.0f / 10, 0.0f,     100.0f },
            { "gamepad",       "gamepad.png",       1.0f / 10, 1.0f / 10, -1.0f },
            { "undo-alt",      "undo-alt.png",      -100.0f,   -100.0f, -1.0f },
        };

        namespace fs = std::filesystem;

        buttons.clear();
        buttons.resize(9);

        int ok = 0;
        for (int i = 0; i < 9; ++i)
        {
            MenuButton& b = buttons[i];
            b.name = kDefs[i].name;
            b.xRatio = kDefs[i].xr;
            b.yRatio = kDefs[i].yr;
            b.absY = kDefs[i].ay;

            const std::string candidates[] =
            {
                "OutPut/resources/Desktop/" + std::string(kDefs[i].file),
                "D:/Evil Paper Man/OutPut/resources/Desktop/" + std::string(kDefs[i].file),
                "resources/Desktop/" + std::string(kDefs[i].file),
            };

            std::string path;
            for (const std::string& c : candidates)
                if (fs::exists(c)) { path = c; break; }

            if (path.empty())
            {
                // 新工程没美术素材：不"跳过"，直接画一个程序化占位图标，
                // 按钮照样可见可点；之后把真图标放进 resources/Desktop 就会自动用真的
                MakePlaceholderIcon(i, b);
                SDL_Log("[button] 找不到图标 %s，改用程序化占位图标", kDefs[i].file);
                ++ok;
                continue;
            }

            b.path = path;
            ImageData img = EnGine::LoadImageRGBA(path.c_str());
            if (img.pixels.empty())
            {
                SDL_Log("[button] %s 解码失败", path.c_str());
                continue;
            }

            b.iconPixels = std::move(img.pixels);
            b.iconW = img.width;
            b.iconH = img.height;
            ++ok;
        }

        SDL_Log("[button] 主菜单图标按钮：%d / 9 张已载入", ok);
        return ok;
    }

    // 按当前画面尺寸排布：边长取「一格宽 / 一格高」较小者的 0.74，保证正方形不畸变。
    // 每次窗口尺寸变化都要重算；越界的往画面内收，互相重叠的往下让位。
    void LayoutMenuButtons(std::vector<MenuButton>& buttons, int W, int H)
    {
        if (W <= 0 || H <= 0) return;

        const float side = std::min(W / 10.0f, H / 6.0f) * 0.74f;   // 一格宽高的 0.74
        std::vector<SDL_FRect> placed;
        placed.reserve(buttons.size());

        for (MenuButton& b : buttons)
        {
            // 负比例 = 故意放到屏幕外（例如"撤销按钮初始不显示"），直接判定为隐藏，
            // 不要被下面的 clamp 拉回屏幕里
            if (b.iconPixels.empty() || b.xRatio < 0.0f || b.yRatio < 0.0f)
            {
                b.rect = SDL_FRect{ 0,0,0,0 };
                continue;
            }

            float x = b.xRatio * (float)W;
            float y = (b.absY >= 0.0f) ? b.absY : b.yRatio * (float)H;

            x = std::clamp(x, 6.0f, (float)W - side - 6.0f);
            y = std::clamp(y, 6.0f, (float)H - side - 6.0f);
            b.rect = SDL_FRect{ x, y, side, side };

            // 原工程里 sign-out-alt(9/10, 100) 和 gamepad(9/10, 高/10) 会叠在一起：
            // 这里做一次"自动避让"——和已放好的按钮相交就往下推，推到出界就贴底
            for (int iter = 0; iter < 12; ++iter)
            {
                bool moved = false;
                for (const SDL_FRect& o : placed)
                {
                    const bool overlap =
                        b.rect.x < o.x + o.w + 4.0f && b.rect.x + b.rect.w + 4.0f > o.x &&
                        b.rect.y < o.y + o.h + 4.0f && b.rect.y + b.rect.h + 4.0f > o.y;
                    if (overlap)
                    {
                        b.rect.y = std::min(o.y + o.h + 8.0f, (float)H - side - 6.0f);
                        moved = true;
                    }
                }
                if (!moved) break;
            }

            placed.push_back(b.rect);
        }
    }

    // 命中测试（画面像素坐标）：返回第一个命中的下标，-1 表示没命中。
    // 按数组顺序返回，所以视觉上叠在一起时靠前的按钮优先。
    int HitTestMenuButtons(const std::vector<MenuButton>& buttons, float x, float y)
    {
        for (int i = 0; i < (int)buttons.size(); ++i)
        {
            const SDL_FRect& r = buttons[i].rect;
            if (r.w <= 0.0f) continue;
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return i;
        }
        return -1;
    }

    // 图标是纯黑剪影（512×512，alpha 当遮罩）。黑图标压在动画画面上根本看不见，
    // 所以这里画成「半透明深色圆角底板 + 白色剪影像」（hover 变暖色 + 底板泛蓝）。
    // dst 必须是紧凑排列的 RGBA32（行距 = dstW*4），这里没有 pitch 参数。
    void BlendMenuButton(uint8_t* dst, int dstW, int dstH, const MenuButton& button)
    {
        const SDL_FRect& r = button.rect;
        if (!dst || button.iconW <= 0 || button.iconH <= 0 || r.w <= 0.0f || r.h <= 0.0f) return;

        const float cx = r.x + r.w * 0.5f;
        const float cy = r.y + r.h * 0.5f;
        const float hw = r.w * 0.5f;
        const float hh = r.h * 0.5f;
        const float rad = r.w * 0.26f;

        const bool hover = button.hovered;

        const float plateR = hover ? 78.0f : 16.0f;
        const float plateG = hover ? 118.0f : 18.0f;
        const float plateB = hover ? 196.0f : 26.0f;
        // 主菜单也统一成"平时只有白色剪影、悬停才浮出淡蓝底板"，
        // 深色底板压在亮画面上会显成一块灰方块
        const float plateA = hover ? 0.62f : 0.0f;

        const float iconR = hover ? 255.0f : 238.0f;
        const float iconG = hover ? 236.0f : 244.0f;
        const float iconB = hover ? 168.0f : 255.0f;

        const int x0 = std::max(0, (int)r.x), y0 = std::max(0, (int)r.y);
        const int x1 = std::min(dstW, (int)(r.x + r.w)), y1 = std::min(dstH, (int)(r.y + r.h));
        // 缩放步长：目标每前进 1 像素，源图要前进多少像素（512 → 60 时约 8.5）
        const float sxStep = (float)button.iconW / r.w;
        const float syStep = (float)button.iconH / r.h;

        const uint8_t* icon = button.iconPixels.data();

        for (int y = y0; y < y1; ++y)
        {
            uint8_t* row = dst + ((size_t)y * dstW) * 4u;

            // 目标像素中心 → 源图采样坐标，三步换算：
            //   (y - r.y + 0.5)  归到按钮内的像素中心（0.5, 1.5, ...）
            //   * syStep         缩放到源图尺度
            //   - 0.5            从「像素中心」换回「像素格点」，好取相邻两行做插值
            const float fy = ((float)y - r.y + 0.5f) * syStep - 0.5f;
            const int   iy0 = std::clamp((int)std::floor(fy), 0, button.iconH - 1);  // 上一行
            const int   iy1 = std::clamp(iy0 + 1, 0, button.iconH - 1);              // 下一行（边界处夹住）
            const float ty = std::clamp(fy - (float)iy0, 0.0f, 1.0f);                // 两行之间的插值权重

            // 圆角矩形 SDF（只为算底板覆盖度）
            const float dy = std::fabs((float)y + 0.5f - cy);
            const float qy = std::max(dy - (hh - rad), 0.0f);

            for (int x = x0; x < x1; ++x)
            {
                uint8_t* o = row + (size_t)x * 4u;

                // ---- 1) 圆角底板 ----
                const float dx = std::fabs((float)x + 0.5f - cx);
                const float qx = std::max(dx - (hw - rad), 0.0f);
                const float sdf = std::sqrt(qx * qx + qy * qy) - rad;
                const float cover = std::clamp(0.5f - sdf, 0.0f, 1.0f);
                if (cover > 0.0f)
                    BlendSoftPixel(o, plateR, plateG, plateB, plateA * cover);

                // ---- 2) 图标剪影（alpha 遮罩，双线性缩放）----
                const float fx = ((float)x - r.x + 0.5f) * sxStep - 0.5f;   // 同 fy 的换算
                const int   ix0 = std::clamp((int)std::floor(fx), 0, button.iconW - 1);  // 左列
                const int   ix1 = std::clamp(ix0 + 1, 0, button.iconW - 1);              // 右列
                const float tx = std::clamp(fx - (float)ix0, 0.0f, 1.0f);                // 横向权重

                // 取 2×2 邻域四个像素（命名 pXY：X 是列偏移，Y 是行偏移）
                const uint8_t* p00 = icon + ((size_t)iy0 * button.iconW + ix0) * 4u;   // 左上
                const uint8_t* p10 = icon + ((size_t)iy0 * button.iconW + ix1) * 4u;   // 右上
                const uint8_t* p01 = icon + ((size_t)iy1 * button.iconW + ix0) * 4u;   // 左下
                const uint8_t* p11 = icon + ((size_t)iy1 * button.iconW + ix1) * 4u;   // 右下

                // 双线性插值 = 先横向插两次，再纵向插一次：
                //   aTop = lerp(左上, 右上, tx)
                //   aBot = lerp(左下, 右下, tx)
                //   a    = lerp(aTop, aBot, ty) / 255
                // 只插 alpha：图标是纯黑剪影，形状信息全在 alpha 里，颜色由外面统一染。
                const float aTop = (float)p00[3] + ((float)p10[3] - (float)p00[3]) * tx;
                const float aBot = (float)p01[3] + ((float)p11[3] - (float)p01[3]) * tx;
                const float a = (aTop + (aBot - aTop) * ty) / 255.0f;

                if (a > 0.0f)
                    BlendSoftPixel(o, iconR, iconG, iconB, a);
            }
        }
    }
}

// ==================== 游戏内屏幕按钮：把按钮烘成一张带 alpha 的方图 ====================
// 主菜单那套是把图标 CPU 合成进菜单帧；游戏画面是 GPU 渲染的，走不了 CPU 合成，
// 于是这里把"圆角底板 + 剪影"预渲染成一张 RGBA（直通 alpha）纹理，
// 之后每帧只用 material 6 的屏幕空间方片贴上去（和 UI 文字 / 桌面图标同一条路）。
namespace SDL5
{
    // 把「圆角底板 + 图标」烘进一张 side×side 的 RGBA 方图（直通 alpha）。
    // 与 BlendMenuButton 的区别：这里是往全透明画布上合成、要写 alpha 通道，
    // 所以用完整的 src-over 公式而不是简单插值。
    // keepColor = true 时按图标原色画（四通道都插值），否则只用 alpha 当遮罩、统一染色。
    static void RenderButtonRGBA(uint8_t* dst, int side, const MenuButton& button, bool hover,
                                 bool keepColor = false)
    {
        const float rad = (float)side * 0.26f;      // 圆角半径，和主菜单同一个比例
        const float hw = (float)side * 0.5f;
        const float hh = (float)side * 0.5f;
        const float cx = hw, cy = hh;

        const float plateR = hover ? 78.0f : 16.0f;
        const float plateG = hover ? 118.0f : 18.0f;
        const float plateB = hover ? 196.0f : 26.0f;
        // 游戏内按钮平时不要底板（深色半透明压在亮天空上会显成一块灰底），
        // 只有鼠标悬停时才浮出淡蓝底板 + 暖白剪影
        const float plateA = hover ? 0.62f : 0.0f;

        const float iconR = hover ? 255.0f : 238.0f;
        const float iconG = hover ? 236.0f : 244.0f;
        const float iconB = hover ? 168.0f : 255.0f;

        const float sxStep = (button.iconW > 0) ? (float)button.iconW / (float)side : 1.0f;
        const float syStep = (button.iconH > 0) ? (float)button.iconH / (float)side : 1.0f;

        for (int y = 0; y < side; ++y)
        {
            for (int x = 0; x < side; ++x)
            {
                uint8_t* o = dst + ((size_t)y * (size_t)side + (size_t)x) * 4u;

                float outR = 0.0f, outG = 0.0f, outB = 0.0f, outA = 0.0f;

                // ---- 一层一层 over 上去（straight alpha）----
                // 累加器上的 src-over（公式同 InputPx::over，只是目标是本地变量而非像素）：
                //   na = as + ad*(1-as)
                //   C  = (Cs*as + Cd*ad*(1-as)) / na   ← 除 na 还原成直通 alpha
                auto over = [&](float cr, float cg, float cb, float sa)
                {
                    if (sa <= 0.0f) return;
                    const float na = sa + outA * (1.0f - sa);
                    if (na > 0.0f)   // na==0 时保持颜色为 0，避免除零
                    {
                        outR = (cr * sa + outR * outA * (1.0f - sa)) / na;
                        outG = (cg * sa + outG * outA * (1.0f - sa)) / na;
                        outB = (cb * sa + outB * outA * (1.0f - sa)) / na;
                    }
                    outA = na;
                };

                // ---- 1) 圆角底板（圆角矩形 SDF 算覆盖度）----
                const float dx = std::fabs((float)x + 0.5f - cx);
                const float dy = std::fabs((float)y + 0.5f - cy);
                const float qx = std::max(dx - (hw - rad), 0.0f);
                const float qy = std::max(dy - (hh - rad), 0.0f);
                const float sdf = std::sqrt(qx * qx + qy * qy) - rad;
                const float cover = std::clamp(0.5f - sdf, 0.0f, 1.0f);
                over(plateR, plateG, plateB, plateA * cover);

                // ---- 2) 图标剪影（alpha 遮罩，双线性缩放）----
                if (button.iconW > 0 && button.iconH > 0)
                {
                    const float fx = ((float)x + 0.5f) * sxStep - 0.5f;
                    const float fy = ((float)y + 0.5f) * syStep - 0.5f;
                    const int ix0 = std::clamp((int)std::floor(fx), 0, button.iconW - 1);
                    const int iy0 = std::clamp((int)std::floor(fy), 0, button.iconH - 1);
                    const int ix1 = std::clamp(ix0 + 1, 0, button.iconW - 1);
                    const int iy1 = std::clamp(iy0 + 1, 0, button.iconH - 1);
                    const float tx = std::clamp(fx - (float)ix0, 0.0f, 1.0f);
                    const float ty = std::clamp(fy - (float)iy0, 0.0f, 1.0f);

                    const uint8_t* p00 = button.iconPixels.data() + ((size_t)iy0 * button.iconW + ix0) * 4u;
                    const uint8_t* p10 = button.iconPixels.data() + ((size_t)iy0 * button.iconW + ix1) * 4u;
                    const uint8_t* p01 = button.iconPixels.data() + ((size_t)iy1 * button.iconW + ix0) * 4u;
                    const uint8_t* p11 = button.iconPixels.data() + ((size_t)iy1 * button.iconW + ix1) * 4u;

                    const float aTop = (float)p00[3] + ((float)p10[3] - (float)p00[3]) * tx;
                    const float aBot = (float)p01[3] + ((float)p11[3] - (float)p01[3]) * tx;
                    const float iconA = (aTop + (aBot - aTop) * ty) / 255.0f;

                    if (keepColor)
                    {
                        // 原色模式：颜色也做双线性插值（RGBA 全保留，只按 alpha 混合）
                        // c 是通道下标（0=R,1=G,2=B），套用与 alpha 完全相同的两次 lerp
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

                // 量化回 8bit：+0.5 再截断 = 四舍五入（直接强转会一律向下取整，整体偏暗）
                o[0] = (uint8_t)std::clamp(outR + 0.5f, 0.0f, 255.0f);
                o[1] = (uint8_t)std::clamp(outG + 0.5f, 0.0f, 255.0f);
                o[2] = (uint8_t)std::clamp(outB + 0.5f, 0.0f, 255.0f);
                o[3] = (uint8_t)std::clamp(outA * 255.0f + 0.5f, 0.0f, 255.0f);
            }
        }
    }

    // 生成「正常 / 悬停」两张 GPU 纹理，供游戏内屏幕方片（material 6）切换使用。
    // 两个纹理引用是 inout：传进来非空会先释放旧纹理，避免重复调用时泄漏。
    // 任一张创建失败即返回 false（此时 normalTex 可能已建好、hoverTex 为空，
    // 调用方应把两张都当作不可用并自行释放）。
    bool BuildMenuButtonTextures(SDL_GPUDevice* device, const MenuButton& button,
                                 SDL_GPUTexture*& normalTex, SDL_GPUTexture*& hoverTex,
                                 int sidePx, bool keepIconColor)
    {
        if (!device || sidePx <= 0 || button.iconPixels.empty()) return false;

        ImageData img;
        img.width = sidePx;
        img.height = sidePx;
        img.channels = 4;
        img.pixels.assign((size_t)sidePx * (size_t)sidePx * 4u, 0);

        if (normalTex) { SDL_ReleaseGPUTexture(device, normalTex); normalTex = nullptr; }
        if (hoverTex) { SDL_ReleaseGPUTexture(device, hoverTex); hoverTex = nullptr; }

        RenderButtonRGBA(img.pixels.data(), sidePx, button, false, keepIconColor);
        EnGine::CreateAndUploadTexture(device, img, normalTex);
        if (!normalTex) return false;

        RenderButtonRGBA(img.pixels.data(), sidePx, button, true, keepIconColor);
        EnGine::CreateAndUploadTexture(device, img, hoverTex);
        return hoverTex != nullptr;
    }
}
