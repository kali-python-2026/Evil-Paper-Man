// Scanf.cpp —— 色块美术工具
//
// 定下以后别轻易改的三件事：
//   1) 画布坐标系：1000 x 1000 的整数格，原点在左上，y 向下。
//      以后你输入的 (x, y) 就是这套坐标，跟窗口多大无关。
//   2) 渲染后端用 SDL_Renderer。填充三角形走 SDL_RenderGeometry，
//      描边走 SDL_RenderLine，贝塞尔自己采样成折线再灌进去。
//   3) 导出的 png 只含作品：1000 x 1000、1:1、透明底，
//      不带网格 / 十字线 / 顶栏 / 顶点标记 / 控制柄 / 描边。
//
// 工具：
//   三角（T）：左键点 3 下 -> 闭合成三角 -> 用当前颜色填充
//   曲线（B）：左键点 4 下 -> 起点 P0、控制点 C1、C2、终点 P3
//              -> 三次贝塞尔采样成折线 -> 按当前粗细挤成一条色带
//              [ ] 调粗细，控制柄在编辑器里画虚线提示，不进导出
//   圆/椭圆（O）：左键点外接框的两个对角 -> 圆或椭圆；A 切实心/空心，S 切「正圆」
//   正多边形（N）：左键点圆心、再点一个顶点 -> 边数 , . 调（3~64），同样 A 切实心/空心
//              多边形的「角度」由第二个点定：点在右边是尖朝右，点在下面就是尖朝下
//
// 控制台（项目叫 Scanf，敲字是本行）：
//     "260 251 690 518 419 764"   3 个点 = 一个三角
//     "260 251 690 518 419 764 600 200"  4 个点 = 一条曲线
//     "260 251"                   一个点，攒够自动闭合
//     "tri" / "curve"             切工具
//     "width 16"                  改粗细
//     "2"                         选第 2 个色槽（同键盘 2）
//     "save" / "undo" / "clear" / "color 226 150 60"
//     "zoom 4" / "fit"            缩放倍率 / 复位视图
//
// 视图：滚轮以光标为锚点缩放，中键按住上下拖也缩放，右键拖平移，键盘 0 复位。
// 缩放只影响屏幕怎么摆，导出永远是 1000 x 1000 的 1:1。
//
// 填充不抗锯齿、不描边。实测相邻三角形共边处既不漏也不叠，导出图不会有网格线。

#include "../OutPut/Kernel/FrameWork/SDL3/SDL.h"
#include "../OutPut/Kernel/FrameWork/SDL3_image/SDL_image.h"
#include "../OutPut/Kernel/FrameWork/SDL3_ttf/SDL_ttf.h"
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <ctime>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>
#include <memory>
#include <filesystem>
#include <thread>
#include <mutex>
#include <queue>
#include <iostream>
#include <fstream>

// 统一输出口：走 stderr 且每行立刻 flush。
static void Log(const char* fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fflush(stderr);
}

// ---------- 画布 ----------
static constexpr float CANVAS_W = 1000.0f;
static constexpr float CANVAS_H = 1000.0f;
static constexpr float GRID_SIZE = 50.0f;
static constexpr float TOPBAR_H = 50.0f;

struct Pt { float x, y; };
struct Tri { Pt a, b, c; SDL_Color col; };
struct Curve { Pt p0, c1, c2, p3; float w; SDL_Color col; };

// 填充结果按扫描线存：每 3 个 int 是一段 [y, x0, x1)，x1 不含；1000 行顶天 3000 个 int，比抠一块位图省得多
struct Fill { SDL_Color col; std::vector<int> runs; int px = 0; };

// 矩形框：两点定对角，四条直带围一圈（圆头在角上叠成实角），框里的空白留给填充
struct RectS { Pt a, b; float w; SDL_Color col; };

// 圆 / 椭圆：中心 + 两个半轴，filled 决定是实心片还是空心环（空心环的带宽就是当前粗细 w）
// 手感跟矩形一致：点外接框的两个对角就能成形，正圆由 S 键锁定（rx = ry = 长边的一半）
struct Ell { Pt c; float rx, ry; float w; bool filled; SDL_Color col; };

// 正多边形：中心 + 外接圆半径 + 边数 + 起始角。第二个点既定半径也定角度（尖朝哪儿）
struct Poly { Pt c; float r; int n; float rot; float w; bool filled; SDL_Color col; };

// 像素块：一整块 RGBA 位图（1 画布像素 = 1 图素）。
// 移动工具要把「矩形里的所有像素」整块搬走，而填充/直线/曲线这些是矢量件、没法从中间抠一块，
// 所以第一次拖的时候把当前画布烧成位图：底图（挖掉选区）+ 补丁（选区里那块），之后两者整体平移。
struct Pix
{
	std::vector<unsigned char> rgba;   // w*h*4，RGBA8888，跟离屏纹理同格式，读出来能直接拷
	int w = 0, h = 0;
	SDL_Texture* tex = nullptr;        // 懒创建，和 renderer 同寿命（进程结束一起没）
	bool dirty = false;                // 像素被改过（橡皮），下帧重新上传纹理
	bool premul = false;               // rgba 里存的是「乘过 alpha」的预乘值（载入画布的半透明像素 / 烧出来的底片）
};

// 一件作品：三角 / 曲线（含直线）/ 填充 / 矩形框 / 圆 / 正多边形 / 像素块。
// 放进同一个列表，靠顺序决定叠放（后画的盖前面）
struct Item
{
	int      kind;       // 0 = 三角, 1 = 曲线, 2 = 直线, 3 = 填充, 4 = 矩形, 6 = 像素块, 8 = 圆, 9 = 正多边形
	Tri      tri{};
	Curve    curve{};
	Fill     fill{};
	RectS    rect{};
	Ell      ell{};
	Poly     poly{};
	std::shared_ptr<Pix> pix;   // 像素块（底图 / 补丁共用这套），空表示不是像素件
	int      px = 0, py = 0;    // 像素块左上角落在画布的哪一格
	SDL_Rect clip{ 0, 0, 0, 0 }; // 像素块的裁剪框（画布坐标，w/h 为 0 表示不裁）：补丁不许拖出矩形框
	bool     ghost = false;     // 矩形框专用：只当选区几何用，不再重画（像素已经烧进底图里了）
};

static constexpr int TOOL_TRI = 0;
static constexpr int TOOL_CURVE = 1;
static constexpr int TOOL_LINE = 2;
static constexpr int TOOL_FILL = 3;
static constexpr int TOOL_RECT = 4;
static constexpr int TOOL_MOVE = 5;
static constexpr int TOOL_PIX = 6;    // 内部件：烧成位图的那一块（不是可选工具）
static constexpr int TOOL_ERASE = 7;  // 橡皮：直接抹掉画布像素的 alpha
static constexpr int TOOL_ELL = 8;    // 圆 / 椭圆
static constexpr int TOOL_POLY = 9;   // 正多边形（边数固定，用 , . 调）

// 直线也用 Curve 存：控制点放在连线的 1/3、2/3 处，贝塞尔退化成一条精确的直带，
// 渲染、导出、撤销全部复用同一条通路，不额外写几何代码。
// 渲染时直线取 caps=true（圆头），两端各鼓出半个宽度的圆；平头版本实测会让 L 形外角缺点，故放弃。
static Curve MakeLine(const Pt& a, const Pt& b, float w, SDL_Color col)
{
	Pt c1{ a.x + (b.x - a.x) / 3.0f, a.y + (b.y - a.y) / 3.0f };
	Pt c2{ a.x + (b.x - a.x) * 2.0f / 3.0f, a.y + (b.y - a.y) * 2.0f / 3.0f };
	return Curve{ a, c1, c2, b, w, col };
}

static const char* ToolName(int t)
{
	if (t == TOOL_TRI)  return "三角";
	if (t == TOOL_LINE) return "直线";
	if (t == TOOL_FILL) return "填充";
	if (t == TOOL_RECT) return "矩形";
	if (t == TOOL_MOVE) return "移动";
	if (t == TOOL_PIX)  return "像素块";
	if (t == TOOL_ERASE) return "橡皮";
	if (t == TOOL_ELL)  return "圆";
	if (t == TOOL_POLY) return "正多边形";
	return "曲线";
}

// HSV <-> RGB：取色器用，h/s/v 都归一化到 0~1，h 允许负角
static SDL_Color HsvToRgb(float h, float s, float v)
{
	h -= std::floor(h);
	float r = v, g = v, b = v;
	if (s > 1e-6f)
	{
		float hh = h * 6.0f;
		int   i = (int)hh;
		float f = hh - (float)i;
		float p = v * (1.0f - s);
		float q = v * (1.0f - s * f);
		float t = v * (1.0f - s * (1.0f - f));
		switch ((i % 6 + 6) % 6)
		{
		case 0:  r = v; g = t; b = p; break;
		case 1:  r = q; g = v; b = p; break;
		case 2:  r = p; g = v; b = t; break;
		case 3:  r = p; g = q; b = v; break;
		case 4:  r = t; g = p; b = v; break;
		default: r = v; g = p; b = q; break;
		}
	}
	auto b8 = [](float x) { return (Uint8)std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f); };
	return SDL_Color{ b8(r), b8(g), b8(b), 255 };
}

static void RgbToHsv(SDL_Color c, float& h, float& s, float& v)
{
	float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
	float mx = (std::max)(r, (std::max)(g, b));
	float mn = (std::min)(r, (std::min)(g, b));
	float d = mx - mn;
	v = mx;
	s = (mx > 1e-6f) ? d / mx : 0.0f;
	if (d < 1e-6f) { h = 0.0f; return; }
	float hh;
	if (mx == r)      hh = (g - b) / d + (g < b ? 6.0f : 0.0f);
	else if (mx == g) hh = (b - r) / d + 2.0f;
	else              hh = (r - g) / d + 4.0f;
	h = hh / 6.0f;
}

// 调色板：36 色，6×6 摆进右侧弹板（P 开关）。
// 前 8 个同时是顶栏快捷槽，键盘 1-8 直接选；控制台 "color R G B" 改当前选中的那一格。
static constexpr int PAL_N = 36;
static SDL_Color PALETTE[PAL_N] = 
{
	// —— 前 8 个：顶栏快选（1-8），顺序别动，习惯了 ——
	{ 226, 150,  60, 255 },   // 1 橙
	{ 232, 196, 168, 255 },   // 2 浅肤
	{ 196,  88,  96, 255 },   // 3 红
	{  96, 150, 196, 255 },   // 4 蓝
	{ 110, 170, 120, 255 },   // 5 绿
	{ 240, 238, 232, 255 },   // 6 白
	{  60,  64,  72, 255 },   // 7 深灰
	{  26,  28,  34, 255 },   // 8 黑
	// —— 肤色 4 档（由浅到深，方便叠阴影）——
	{ 250, 214, 180, 255 },   // 9 米肤
	{ 208, 160, 120, 255 },   // 10 中肤
	{ 150, 102,  72, 255 },   // 11 深肤
	{  92,  58,  44, 255 },   // 12 深棕肤
	// —— 暖色 / 红紫 ——
	{ 255, 120,  90, 255 },   // 13 珊瑚
	{ 222,  60,  80, 255 },   // 14 玫红
	{ 150,  60, 110, 255 },   // 15 紫红
	{ 120,  90, 170, 255 },   // 16 紫
	// —— 冷色 ——
	{  70, 110, 170, 255 },   // 17 靛蓝
	{  40,  70, 120, 255 },   // 18 深蓝
	{  60, 160, 170, 255 },   // 19 青
	{  40, 120, 110, 255 },   // 20 深青
	// —— 黄绿 ——
	{ 140, 180,  90, 255 },   // 21 黄绿
	{ 200, 190,  80, 255 },   // 22 土黄
	{ 220, 170,  40, 255 },   // 23 金黄
	{ 170, 110,  40, 255 },   // 24 棕金
	// —— 棕 / 木 ——
	{ 120,  90,  70, 255 },   // 25 棕
	{  80,  60,  50, 255 },   // 26 深棕
	// —— 灰阶 4 档 ——
	{ 200, 200, 205, 255 },   // 27 亮灰
	{ 170, 174, 184, 255 },   // 28 中灰
	{ 110, 116, 128, 255 },   // 29 深灰
	{  70,  74,  84, 255 },   // 30 炭灰
	// —— 极端 + 补色 ——
	{ 255, 255, 255, 255 },   // 31 纯白
	{   0,   0,   0, 255 },   // 32 纯黑
	{ 255, 190, 120, 255 },   // 33 暖橙
	{ 120, 200, 150, 255 },   // 34 薄荷
	{ 150, 190, 230, 255 },   // 35 天蓝
	{ 210, 160, 200, 255 },   // 36 淡紫
};

struct View
{
	float scale = 1.0f, ox = 0.0f, oy = 0.0f;
	float zoom = 1.0f;                     // 相对「适配窗口」的倍率，1 = 刚好放下
	float panX = 0.0f, panY = 0.0f;        // 屏幕像素平移
	float lastW = 0.0f, lastH = 0.0f, lastTop = 0.0f;

	// 外面的调用方式不变：每帧给窗口尺寸，内部自己把 zoom/pan 叠上去
	void fit(float winW, float areaH, float top)
	{
		lastW = winW; lastH = areaH; lastTop = top;
		refit();
	}

	void refit()
	{
		float kx = lastW / CANVAS_W, ky = lastH / CANVAS_H;
		float base = (kx < ky) ? kx : ky;
		scale = base * zoom;
		ox = (lastW - CANVAS_W * scale) * 0.5f + panX;
		oy = lastTop + (lastH - CANVAS_H * scale) * 0.5f + panY;
	}

	// 以屏幕点 (px,py) 为锚点缩放：缩放前后，该点下面的画布坐标不动
	void zoomAt(float px, float py, float factor)
	{
		if (factor <= 0.0f) return;
		float cx = wx(px), cy = wy(py);
		zoom = std::clamp(zoom * factor, 0.15f, 64.0f);
		refit();
		panX += px - sx(cx);
		panY += py - sy(cy);
		refit();
	}

	void reset() { zoom = 1.0f; panX = panY = 0.0f; refit(); }

	float sx(float x) const { return ox + x * scale; }
	float sy(float y) const { return oy + y * scale; }
	float wx(float px) const { return (px - ox) / scale; }
	float wy(float py) const { return (py - oy) / scale; }
};

// ---------- 文字纹理缓存 ----------
struct TextTex
{
	SDL_Texture* tex = nullptr;
	std::string  text;
	SDL_Color    color{ 255, 255, 255, 255 };

	void release()
	{
		if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
	}

	void set(SDL_Renderer* r, TTF_Font* font, const std::string& s, SDL_Color c)
	{
		if (tex && s == text && c.r == color.r && c.g == color.g && c.b == color.b) return;
		release();
		text = s;
		color = c;
		if (!font || s.empty()) return;
		SDL_Surface* surf = TTF_RenderText_Blended(font, s.c_str(), 0, c);
		if (!surf) return;
		tex = SDL_CreateTextureFromSurface(r, surf);
		SDL_DestroySurface(surf);
		if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
	}

	SDL_FRect draw(SDL_Renderer* r, float x, float y) const
	{
		SDL_FRect dst{ x, y, 0, 0 };
		if (!tex) return dst;
		SDL_GetTextureSize(tex, &dst.w, &dst.h);
		SDL_RenderTexture(r, tex, nullptr, &dst);
		return dst;
	}
};

// ---------- 基础图元 ----------
static SDL_FColor ColF(SDL_Color c)
{
	SDL_FColor f;
	f.r = c.r / 255.0f; f.g = c.g / 255.0f;
	f.b = c.b / 255.0f; f.a = c.a / 255.0f;
	return f;
}

// 一个三角形，顶点已是「屏幕/纹理坐标」
static void FillTriVerts(SDL_Renderer* r, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_Color col)
{
	SDL_FColor fc = ColF(col);
	SDL_Vertex vtx[3];
	vtx[0].position = a; vtx[0].color = fc; vtx[0].tex_coord = SDL_FPoint{ 0.0f, 0.0f };
	vtx[1].position = b; vtx[1].color = fc; vtx[1].tex_coord = SDL_FPoint{ 0.0f, 0.0f };
	vtx[2].position = c; vtx[2].color = fc; vtx[2].tex_coord = SDL_FPoint{ 0.0f, 0.0f };
	SDL_RenderGeometry(r, nullptr, vtx, 3, nullptr, 0);
}

// 填一个三角形。
// 曾经想用「同色再描三条边」补共边的 1px 缝，实测没必要：
// SDL_RenderGeometry 在 D3D11 后端是严格填充规则、无抗锯齿，
// 相邻三角形共边处既不漏也不叠（32 个三角铺满 600x600，内部 356409 像素 0 透明）。
// 描边反而会把轮廓外扩 1px、破坏整数格对齐，所以不画。
static void TriFill(SDL_Renderer* r, const Tri& t, const View& v, SDL_Color col)
{
	// 顶点是「像素格角点」，整体挪半格让三角形压到像素中心上，
	// 跟线带（奇数宽度同样挪半格）保持同一套坐标含义
	float d = 0.5f * v.scale;
	FillTriVerts(r,
		SDL_FPoint{ v.sx(t.a.x) + d, v.sy(t.a.y) + d },
		SDL_FPoint{ v.sx(t.b.x) + d, v.sy(t.b.y) + d },
		SDL_FPoint{ v.sx(t.c.x) + d, v.sy(t.c.y) + d }, col);
}

static float TriArea(const Tri& t)
{
	return std::fabs((t.b.x - t.a.x) * (t.c.y - t.a.y) - (t.c.x - t.a.x) * (t.b.y - t.a.y)) * 0.5f;
}

// ---------- 三次贝塞尔 ----------
static void BezierAt(const Curve& c, float t, float& x, float& y)
{
	float mt = 1.0f - t;
	float a = mt * mt * mt, b = 3.0f * mt * mt * t, d = 3.0f * mt * t * t, e = t * t * t;
	x = a * c.p0.x + b * c.c1.x + d * c.c2.x + e * c.p3.x;
	y = a * c.p0.y + b * c.c1.y + d * c.c2.y + e * c.p3.y;
}

// 端头形状：true = 方头（切在端点上，1px 线放大也不鼓圆），false = 圆头（C 键切）
// 判据只看 w，不看缩放 —— 这样屏幕和导出永远一致
static bool g_squareEnds = true;

// 圆 / 正多边形工具的状态：
//   g_shapeFill = true  -> 实心（三角扇铺满整块）
//   g_shapeFill = false -> 空心（只画一圈带宽 = 当前粗细），跟矩形/三角的「先选色再成形」一致
// 放在全局，是因为预览、落件、导出三处都要读同一个开关，不然画前画后对不上
static bool g_shapeFill = true;         // A 键切
static bool g_circleUniform = false;    // S 键切：true = 强制 rx = ry（真圆），false = 按外接框拉成椭圆
static int  g_polySides = 6;            // 正多边形边数，, . 调，范围 3~64

// 像素对齐：画布坐标是「格线」坐标，用户点 (275,519) 指的是第 275 列、第 519 行那一格，
// 而 1px 带子的中心要落在格子中心 (519.5) 才刚好压住一整行像素。
// 所以奇数宽度（1、3、5…）整条带子挪半个画布像素；偶数宽度本来就对称，不挪。
// 不挪的后果：1px 横线 y=519 会骑在 518/519 的缝上，导出被挤到 518 行 —— 放大到 64x 时
// 屏幕上看就是「线跑到点击位置的上面半格」，画前画后对不上。
static inline float HalfPixelShift(float w)
{
	float wi = std::round(w);
	return ((((int)wi) & 1) ? 0.5f : 0.0f);
}

// 把曲线挤成色带：
//   先按 1.5 像素一段采样中心线，再沿每条采样点的「斜接法线」向两侧各推半个宽度，
//   得到连续的左右两条边线，最后连成一条三角带；两个端头各补一个圆。
//   所有顶点先攒进一个缓冲、最后只发一次 SDL_RenderGeometry。
//   早先每个采样点单独发几次调用，一条曲线 5000+ draw call；而且每段用自己的法线，
//   凸侧关节会留楔形缺角（宽 60 的 U 形弯上实测有针孔），所以改成斜接：边线连续就不漏。
//   斜接长度上限 2 倍半宽，防止急折处戳出长尖。
// 宽度 w 是「画布单位」，这里乘 scale 换算到屏幕；导出时 scale = 1，所以是 1:1。
static void StrokeCurve(SDL_Renderer* r, const Curve& c, const View& v, SDL_Color col, float wOverride = -1.0f, bool caps = true)
{
	float w = (wOverride > 0.0f) ? wOverride : c.w;
	float hw = w * 0.5f * v.scale;
	if (hw < 0.5f) hw = 0.5f;

	SDL_FColor fc = ColF(col);

	// 按「屏幕弧长」重采样，每 1.5 像素一个点。
	// 不用 t 均匀采样：曲线导数趋零的地方（尖点）会挤出一堆小于 0.1 像素的点，
	// 那里的法线会乱翻，带子被拧成一条细尾巴。按弧长走就自动疏密合适。
	float Lscreen = (std::hypot(c.c1.x - c.p0.x, c.c1.y - c.p0.y)
		+ std::hypot(c.c2.x - c.c1.x, c.c2.y - c.c1.y)
		+ std::hypot(c.p3.x - c.c2.x, c.p3.y - c.c2.y)) * v.scale;
	int probes = std::clamp((int)(Lscreen / 0.75f), 200, 6000);

	std::vector<SDL_FPoint> P;
	P.reserve((size_t)probes / 2 + 8);
	P.push_back(SDL_FPoint{ v.sx(c.p0.x), v.sy(c.p0.y) });
	float lastX = P[0].x, lastY = P[0].y;
	for (int i = 1; i <= probes; ++i)
	{
		float x, y;
		BezierAt(c, (float)i / (float)probes, x, y);
		float sx = v.sx(x), sy = v.sy(y);
		float dx = sx - lastX, dy = sy - lastY;
		if (dx * dx + dy * dy >= 2.25f)              // 1.5 像素
		{
			P.push_back(SDL_FPoint{ sx, sy });
			lastX = sx; lastY = sy;
		}
	}
	// 终点必须精确落在 P3 上，否则带子末端和别的件拼不上
	{
		SDL_FPoint end{ v.sx(c.p3.x), v.sy(c.p3.y) };
		float dx = end.x - P.back().x, dy = end.y - P.back().y;
		if (dx * dx + dy * dy > 0.16f) P.push_back(end);
		else                            P.back() = end;
	}

	int n = (int)P.size() - 1;
	if (n < 1) return;

	// 奇数宽度整条带子沿「法线」挪半像素，压到整行/整列像素上（见 HalfPixelShift 注释）。
	// 注意只能挪法线方向：整体 (+0.5,+0.5) 平移会在「沿笔迹方向」也挪半格，
	// 1:1 栅格化时这点沿轴偏移会被取整吃掉（导出看不出），但屏幕上是直接按几何顶点画的，
	// 于是预览和落笔就差半个像素 —— 放大后就是「起点对不上」。
	// 法线取 (|dy|,|dx|)/L：横线得到 (0,1) 往下挪半格，竖线得到 (1,0) 往右挪半格。
	{
		float ddx = c.p3.x - c.p0.x, ddy = c.p3.y - c.p0.y;
		float L = std::hypot(ddx, ddy);
		float sh = HalfPixelShift(w);
		if (sh != 0.0f && L > 1e-6f)
		{
			float nx = std::fabs(ddy) / L, ny = std::fabs(ddx) / L;
			float d = sh * v.scale;
			for (SDL_FPoint& p : P) { p.x += nx * d; p.y += ny * d; }
		}
	}

	std::vector<SDL_Vertex> buf;
	buf.reserve((size_t)n * 6 + 96);
	auto vert = [&](float x, float y)
	{
		SDL_Vertex vv;
		vv.position = SDL_FPoint{ x, y };
		vv.color = fc;
		vv.tex_coord = SDL_FPoint{ 0.0f, 0.0f };
		buf.push_back(vv);
	};

	// 每个采样点的斜接法线（未乘半宽）
	auto miterNormal = [&](int i, float& nx, float& ny)
	{
		float n1x = 0, n1y = 0, n2x = 0, n2y = 0;
		bool ok = false;

		if (i > 0)
		{
			float ax = P[i].x - P[i - 1].x, ay = P[i].y - P[i - 1].y;
			float la = std::sqrt(ax * ax + ay * ay);
			if (la > 1e-5f) { n1x = -ay / la; n1y = ax / la; ok = true; }
		}
		if (i < n)
		{
			float bx = P[i + 1].x - P[i].x, by = P[i + 1].y - P[i].y;
			float lb = std::sqrt(bx * bx + by * by);
			if (lb > 1e-5f) { n2x = -by / lb; n2y = bx / lb; }
		}

		if (n1x == 0 && n1y == 0) { nx = n2x; ny = n2y; return; }
		if (n2x == 0 && n2y == 0) { nx = n1x; ny = n1y; return; }

		float mx = n1x + n2x, my = n1y + n2y;
		float lm = std::sqrt(mx * mx + my * my);
		if (lm < 1e-4f) { nx = n1x; ny = n1y; return; }   // 180 度折返，取一侧
		mx /= lm; my /= lm;
		float dot = mx * n1x + my * n1y;                  // = cos(转角/2)
		float k = (dot > 0.5f) ? 1.0f / dot : 2.0f;       // 斜接上限 2 倍
		nx = mx * k; ny = my * k;
		(void)ok;
	};

	std::vector<SDL_FPoint> L((size_t)n + 1), R((size_t)n + 1);
	for (int i = 0; i <= n; ++i)
	{
		float nx, ny;
		miterNormal(i, nx, ny);
		L[i] = SDL_FPoint{ P[i].x + nx * hw, P[i].y + ny * hw };
		R[i] = SDL_FPoint{ P[i].x - nx * hw, P[i].y - ny * hw };
	}

	for (int i = 0; i < n; ++i)
	{
		vert(L[i].x, L[i].y); vert(L[i + 1].x, L[i + 1].y); vert(R[i + 1].x, R[i + 1].y);
		vert(L[i].x, L[i].y); vert(R[i + 1].x, R[i + 1].y); vert(R[i].x, R[i].y);
	}

	// 端头补圆，让带子两头是圆的（bar 状端头在拼接处容易看出来）
	auto cap = [&](float cx, float cy)
	{
		const int segs = 12;
		for (int i = 0; i < segs; ++i)
		{
			float a0 = 6.2831853f * i / segs, a1 = 6.2831853f * (i + 1) / segs;
			vert(cx, cy);
			vert(cx + hw * std::cos(a0), cy + hw * std::sin(a0));
			vert(cx + hw * std::cos(a1), cy + hw * std::sin(a1));
		}
	};
	if (caps) { cap(P[0].x, P[0].y); cap(P[n].x, P[n].y); }

	if (!buf.empty())
		SDL_RenderGeometry(r, nullptr, buf.data(), (int)buf.size(), nullptr, 0);
}

// 矩形框：四条方头直带 + 四个轴对齐的方块补角。
// 早先是靠圆头在角上叠成实角，但圆头在放大后会鼓成圆弧，跟「方头/方块像素」的调子不一致，
// 所以改成：带子 caps=false（切在角上），再在四个角各填一个 w x w 的方块，外角就是正方的。
static void RectStroke(SDL_Renderer* r, const RectS& q, const View& v, SDL_Color col)
{
	Pt p0{ q.a.x, q.a.y }, p1{ q.b.x, q.a.y }, p2{ q.b.x, q.b.y }, p3{ q.a.x, q.b.y };
	StrokeCurve(r, MakeLine(p0, p1, q.w, col), v, col, -1.0f, false);
	StrokeCurve(r, MakeLine(p1, p2, q.w, col), v, col, -1.0f, false);
	StrokeCurve(r, MakeLine(p2, p3, q.w, col), v, col, -1.0f, false);
	StrokeCurve(r, MakeLine(p3, p0, q.w, col), v, col, -1.0f, false);

	// 四个角的方块：以角点为中心、边长 w（画布单位），轴对齐；跟带子一起挪半像素保持贴合
	float hw = (q.w > 1.0f ? q.w : 1.0f) * 0.5f;
	float sh = HalfPixelShift(q.w);
	SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
	const Pt cs[4] = { p0, p1, p2, p3 };
	for (const Pt& p : cs)
	{
		SDL_FRect sq{ v.sx(p.x - hw + sh), v.sy(p.y - hw + sh), hw * 2.0f * v.scale, hw * 2.0f * v.scale };
		SDL_RenderFillRect(r, &sq);
	}
}

// 这一格是不是被这块色块盖住了（扫描线段是乱序的，直接线性扫；一块顶天 1000 行）
static bool FillHas(const Fill& f, int x, int y)
{
	for (size_t i = 0; i + 2 < f.runs.size(); i += 3)
		if (f.runs[i] == y)
			return x >= f.runs[i + 1] && x < f.runs[i + 2];
	return false;
}

// 点在三角形里（三个叉积同号；等于 0 算在边上）
static bool TriHas(const Tri& t, float x, float y)
{
	float d1 = (x - t.b.x) * (t.a.y - t.b.y) - (t.a.x - t.b.x) * (y - t.b.y);
	float d2 = (x - t.c.x) * (t.b.y - t.c.y) - (t.b.x - t.c.x) * (y - t.c.y);
	float d3 = (x - t.a.x) * (t.c.y - t.a.y) - (t.c.x - t.a.x) * (y - t.a.y);
	bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
	bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
	return !(neg && pos);
}

// ---------- 圆 / 椭圆 / 正多边形 ----------
// 顶点数只按「画布里的半径」定，跟屏幕缩放无关：预览和导出 PNG 用同一套顶点，1:1 完全重合。
// 1.15 是经验系数（r=100 约 115 段），半径再大也不会超过 160 段 —— 多了画布也就 1000 格
static int RingSegs(float radius)
{
	int n = (int)std::lround(radius * 1.15f);
	return std::clamp(n, 24, 160);
}

static void EllPoints(const Ell& e, std::vector<Pt>& out)
{
	int segs = RingSegs((std::max)(e.rx, e.ry));
	out.resize((size_t)segs);
	for (int i = 0; i < segs; ++i)
	{
		float a = 6.2831853f * (float)i / (float)segs;
		out[i] = Pt{ e.c.x + e.rx * std::cos(a), e.c.y + e.ry * std::sin(a) };
	}
}

static void PolyPoints(const Poly& p, std::vector<Pt>& out)
{
	int n = std::clamp(p.n, 3, 64);
	out.resize((size_t)n);
	for (int i = 0; i < n; ++i)
	{
		float a = p.rot + 6.2831853f * (float)i / (float)n;
		out[i] = Pt{ p.c.x + p.r * std::cos(a), p.c.y + p.r * std::sin(a) };
	}
}

// 实心：以中心为扇心，把一圈凸顶点铺成三角扇（椭圆和正多边形都是凸的，扇形三角化就够）。
// 顶点整体挪半格，跟 TriFill 同一个规矩 —— 1px 边界正好压在格线上，放大不糊
static void FillRing(SDL_Renderer* r, const std::vector<Pt>& ring, const Pt& center, const View& v, SDL_Color col)
{
	if (ring.size() < 3) return;
	SDL_FColor fc = ColF(col);
	float d = 0.5f * v.scale;
	std::vector<SDL_Vertex> vs;
	vs.reserve(ring.size() * 3);
	auto V = [&](float x, float y)
	{
		SDL_Vertex vt;
		vt.position = SDL_FPoint{ v.sx(x) + d, v.sy(y) + d };
		vt.color = fc;
		vt.tex_coord = SDL_FPoint{ 0, 0 };
		vs.push_back(vt);
	};
	for (size_t i = 0; i < ring.size(); ++i)
	{
		const Pt& a = ring[i];
		const Pt& b = ring[(i + 1) % ring.size()];
		V(center.x, center.y);
		V(a.x, a.y);
		V(b.x, b.y);
	}
	SDL_RenderGeometry(r, nullptr, vs.data(), (int)vs.size(), nullptr, 0);
}

// 把一串「屏幕坐标」点挤成带宽的折线 / 闭环。
// 斜接规则跟 StrokeCurve 完全一致：法线取相邻两段的平均、长度按 1/cos 拉伸、上限 2 倍半宽。
// closed = true 时首尾相连，接缝处「上一段」取最后一段，所以圆和正多边形都是无缝的环；
// 于是描边宽度、外扩量跟直线 / 矩形带子同一套调子（不描边外扩、不抗锯齿）。
static void StrokePolyline(SDL_Renderer* r, const std::vector<SDL_FPoint>& P, bool closed, float hw, SDL_Color col)
{
	int n = (int)P.size();
	if (n < 2) return;
	if (closed && n < 3) return;
	if (hw < 0.5f) hw = 0.5f;

	// 第 i 段 = P[i] -> P[i+1] 的右手法线（长度已归一）；退化段返回 0，调用处会跳过它
	auto segNormal = [&](int i, float& nx, float& ny)
	{
		const SDL_FPoint& a = P[(size_t)i];
		const SDL_FPoint& b = P[(size_t)((i + 1) % n)];
		float dx = b.x - a.x, dy = b.y - a.y;
		float L = std::sqrt(dx * dx + dy * dy);
		if (L < 1e-4f) { nx = 0.0f; ny = 0.0f; return; }
		nx = -dy / L; ny = dx / L;
	};

	std::vector<SDL_FPoint> Lp((size_t)n), Rp((size_t)n);
	for (int i = 0; i < n; ++i)
	{
		bool hasPrev = closed || i > 0;
		bool hasNext = closed || i < n - 1;
		float ax = 0, ay = 0, bx = 0, by = 0;
		if (hasPrev) segNormal((i - 1 + n) % n, ax, ay);
		if (hasNext) segNormal(i, bx, by);

		float nx = 0.0f, ny = 0.0f;
		if (ax == 0.0f && ay == 0.0f)      { nx = bx; ny = by; }   // 端头，只有一段
		else if (bx == 0.0f && by == 0.0f) { nx = ax; ny = ay; }
		else
		{
			float mx = ax + bx, my = ay + by;
			float lm = std::sqrt(mx * mx + my * my);
			if (lm < 1e-4f) { nx = ax; ny = ay; }                  // 来回折，两段正好反向
			else
			{
				mx /= lm; my /= lm;
				float dot = mx * ax + my * ay;
				float k = (dot > 0.5f) ? 1.0f / dot : 2.0f;        // 夹角 < 60° 就截断，别炸出长角
				nx = mx * k; ny = my * k;
			}
		}
		Lp[i] = SDL_FPoint{ P[i].x + nx * hw, P[i].y + ny * hw };
		Rp[i] = SDL_FPoint{ P[i].x - nx * hw, P[i].y - ny * hw };
	}

	SDL_FColor fc = ColF(col);
	std::vector<SDL_Vertex> buf;
	buf.reserve((size_t)n * 6 + 96);
	auto V = [&](float x, float y)
	{
		SDL_Vertex vt;
		vt.position = SDL_FPoint{ x, y };
		vt.color = fc;
		vt.tex_coord = SDL_FPoint{ 0, 0 };
		buf.push_back(vt);
	};
	int segs = closed ? n : n - 1;
	for (int i = 0; i < segs; ++i)
	{
		int j = (i + 1) % n;
		V(Lp[i].x, Lp[i].y); V(Lp[j].x, Lp[j].y); V(Rp[j].x, Rp[j].y);
		V(Lp[i].x, Lp[i].y); V(Rp[j].x, Rp[j].y); V(Rp[i].x, Rp[i].y);
	}
	// 开放折线两端补半个圆（和 StrokeCurve 的圆头同形）；方头模式不补，直接切在端点上
	if (!closed && !g_squareEnds)
	{
		auto cap = [&](float cx, float cy)
		{
			const int CSEG = 12;
			for (int i = 0; i < CSEG; ++i)
			{
				float a0 = 6.2831853f * (float)i / CSEG, a1 = 6.2831853f * (float)(i + 1) / CSEG;
				V(cx, cy);
				V(cx + hw * std::cos(a0), cy + hw * std::sin(a0));
				V(cx + hw * std::cos(a1), cy + hw * std::sin(a1));
			}
		};
		cap(P[0].x, P[0].y);
		cap(P[(size_t)n - 1].x, P[(size_t)n - 1].y);
	}
	if (!buf.empty()) SDL_RenderGeometry(r, nullptr, buf.data(), (int)buf.size(), nullptr, 0);
}

// 圆 / 椭圆：实心走三角扇，空心把椭圆采样成闭环再挤带子（带宽 = e.w，跟直线同一档粗细）
static void EllDraw(SDL_Renderer* r, const Ell& e, const View& v, SDL_Color col)
{
	if (e.rx < 0.5f && e.ry < 0.5f) return;
	std::vector<Pt> ring;
	EllPoints(e, ring);
	if (e.filled) { FillRing(r, ring, e.c, v, col); return; }

	float hw = (std::max)(1.0f, e.w) * 0.5f * v.scale;
	std::vector<SDL_FPoint> sp;
	sp.reserve(ring.size());
	for (const Pt& p : ring) sp.push_back(SDL_FPoint{ v.sx(p.x), v.sy(p.y) });
	StrokePolyline(r, sp, true, hw, col);
}

// 正多边形：同样是实心三角扇 / 空心闭环带子，只是顶点由边数决定（3 边就是三角形，64 边接近圆）
static void PolyDraw(SDL_Renderer* r, const Poly& p, const View& v, SDL_Color col)
{
	if (p.r < 0.5f) return;
	std::vector<Pt> ring;
	PolyPoints(p, ring);
	if (p.filled) { FillRing(r, ring, p.c, v, col); return; }

	float hw = (std::max)(1.0f, p.w) * 0.5f * v.scale;
	std::vector<SDL_FPoint> sp;
	sp.reserve(ring.size());
	for (const Pt& q : ring) sp.push_back(SDL_FPoint{ v.sx(q.x), v.sy(q.y) });
	StrokePolyline(r, sp, true, hw, col);
}

// 椭圆的外接框（空心时把带子的半宽也算进去，拖动夹紧才不会漏出画布）
static void EllBox(const Ell& e, int& minX, int& minY, int& maxX, int& maxY)
{
	float pad = e.filled ? 0.0f : (std::max)(1.0f, e.w) * 0.5f;
	minX = (int)std::floor(e.c.x - e.rx - pad);
	maxX = (int)std::ceil(e.c.x + e.rx + pad);
	minY = (int)std::floor(e.c.y - e.ry - pad);
	maxY = (int)std::ceil(e.c.y + e.ry + pad);
}

static void PolyBox(const Poly& p, int& minX, int& minY, int& maxX, int& maxY)
{
	std::vector<Pt> ring;
	PolyPoints(p, ring);
	float pad = p.filled ? 0.0f : (std::max)(1.0f, p.w) * 0.5f;
	float lx = CANVAS_W, ly = CANVAS_H, rx = 0.0f, ry = 0.0f;
	for (const Pt& q : ring)
	{
		lx = (std::min)(lx, q.x); rx = (std::max)(rx, q.x);
		ly = (std::min)(ly, q.y); ry = (std::max)(ry, q.y);
	}
	minX = (int)std::floor(lx - pad); maxX = (int)std::ceil(rx + pad);
	minY = (int)std::floor(ly - pad); maxY = (int)std::ceil(ry + pad);
}

// 这一格是不是落在这块椭圆 / 多边形里（移动工具抓块用；椭圆按归一化半径判，多边形按叉积同号判）
static bool EllHas(const Ell& e, float x, float y)
{
	if (e.rx < 0.5f || e.ry < 0.5f) return false;
	float u = (x - e.c.x) / e.rx, w = (y - e.c.y) / e.ry;
	return u * u + w * w <= 1.0f;
}

static bool PolyHas(const Poly& p, float x, float y)
{
	int n = std::clamp(p.n, 3, 64);
	int sgn = 0;
	for (int i = 0; i < n; ++i)
	{
		float a0 = p.rot + 6.2831853f * (float)i / (float)n;
		float a1 = p.rot + 6.2831853f * (float)((i + 1) % n) / (float)n;
		float ax = p.c.x + p.r * std::cos(a0), ay = p.c.y + p.r * std::sin(a0);
		float bx = p.c.x + p.r * std::cos(a1), by = p.c.y + p.r * std::sin(a1);
		float cr = (bx - ax) * (y - ay) - (by - ay) * (x - ax);
		int s = (cr > 0.0f) ? 1 : (cr < 0.0f ? -1 : 0);
		if (s == 0) continue;
		if (sgn == 0) sgn = s;
		else if (s != sgn) return false;
	}
	return true;
}

// 两点定形：外接框的两个对角 -> 圆 / 椭圆。预览和落件都调这一个函数，保证画前画后一模一样
static Ell EllFromCorners(const Pt& a, const Pt& b, float w, bool filled, SDL_Color col)
{
	Ell e{};
	e.c  = Pt{ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f };
	e.rx = std::fabs(b.x - a.x) * 0.5f;
	e.ry = std::fabs(b.y - a.y) * 0.5f;
	if (g_circleUniform)
	{
		float rad = (std::max)(e.rx, e.ry);
		e.rx = e.ry = rad;      // S 键锁正圆：取长边的一半，短边方向自然被撑成一个正圆
	}
	e.w = w; e.filled = filled; e.col = col;
	return e;
}

// 圆心 + 一个顶点 -> 正多边形：半径和起始角都由第二个点给，边数取全局 g_polySides
static Poly PolyFromCenter(const Pt& c, const Pt& v, float w, bool filled, SDL_Color col)
{
	Poly p{};
	p.c   = c;
	p.r   = std::hypot(v.x - c.x, v.y - c.y);
	p.rot = std::atan2(v.y - c.y, v.x - c.x);
	p.n   = std::clamp(g_polySides, 3, 64);
	p.w = w; p.filled = filled; p.col = col;
	return p;
}

// 控制多边形的虚线（纯编辑辅助）
static void DashLine(SDL_Renderer* r, float x0, float y0, float x1, float y1, float dash = 7.0f)
{
	float dx = x1 - x0, dy = y1 - y0;
	float len = std::sqrt(dx * dx + dy * dy);
	if (len < 0.01f) return;
	dx /= len; dy /= len;
	for (float d = 0; d < len; d += dash * 2.0f)
	{
		float e = d + dash; if (e > len) e = len;
		SDL_RenderLine(r, x0 + dx * d, y0 + dy * d, x0 + dx * e, y0 + dy * e);
	}
}

// ---------- 路径 ----------
static std::filesystem::path ExeDir()
{
	char buf[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, buf, MAX_PATH);
	return std::filesystem::path(buf).parent_path();
}

// ---------- 色板持久化：OutPut\palette.json ----------
static std::filesystem::path PalettePath()
{
	return ExeDir() / "OutPut" / "palette.json";
}

// 读回来；格式坏/文件没有就当没读过，返回成功吃进去的槽数
// ⚠ 这不是 JSON 解析器，只是「按 {} 切块 + 找 "slot" 和 '#'」的字符串扫描，
//   依赖 PaletteSave 的输出格式，两者必须同步改：
//     * 切块用 find('{') / find('}')，对象里不能再有嵌套 {};
//     * 槽号取 "slot" 后面第一个数字（跳过冒号），颜色取 '#' 后 6 位 hex；
//     * 任何一项对不上就 continue 跳过那一条，不会报错 —— 格式改坏的表现是「色板悄悄回到默认」。
static int PaletteLoad()
{
	std::error_code ec;
	std::filesystem::path f = PalettePath();
	if (!std::filesystem::is_regular_file(f, ec)) return 0;
	std::ifstream in(f, std::ios::binary);
	if (!in) return 0;
	std::string s((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

	int got = 0;
	size_t p = 0;
	while ((p = s.find('{', p)) != std::string::npos)
	{
		size_t e = s.find('}', p);
		if (e == std::string::npos) break;
		std::string obj = s.substr(p, e - p + 1);
		p = e + 1;
		size_t sp = obj.find("slot");
		size_t hp = obj.find('#');
		if (sp == std::string::npos || hp == std::string::npos || hp + 7 > obj.size()) continue;
		size_t dp = obj.find_first_of("0123456789", sp + 4);   // "slot": 12 里的数字，别把冒号喂给 atoi
		if (dp == std::string::npos || dp > hp) continue;
		int  idx = std::atoi(obj.c_str() + dp);
		long v = std::strtol(obj.c_str() + hp + 1, nullptr, 16);
		if (idx < 1 || idx > PAL_N) continue;
		PALETTE[idx - 1] = SDL_Color{ (Uint8)((v >> 16) & 0xFF), (Uint8)((v >> 8) & 0xFF), (Uint8)(v & 0xFF), 255 };
		++got;
	}
	return got;
}

// 整份重写 36 槽（trunc）到 OutPut\palette.json；返回 false 表示写失败（磁盘只读 / 目录建不出来）
static bool PaletteSave()
{
	std::error_code ec;
	std::filesystem::create_directories(PalettePath().parent_path(), ec);
	std::ofstream o(PalettePath(), std::ios::binary | std::ios::trunc);
	if (!o) return false;
	o << "{\n  \"palette\": [\n";
	for (int i = 0; i < PAL_N; ++i)
	{
		char hex[16];
		std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", PALETTE[i].r, PALETTE[i].g, PALETTE[i].b);
		o << "    { \"slot\": " << (i + 1) << ", \"hex\": \"" << hex << "\" }"
			<< (i + 1 < PAL_N ? "," : "") << "\n";
	}
	o << "  ]\n}\n";
	return (bool)o;
}

// 找 SmileySans 字体：exe 目录优先，其次当前工作目录（用相对路径跑 exe 时靠这条兜住）。
// 都找不到返回空串 —— 界面照常能开，只是按钮上没字（Log 里会提示一句）。
static std::string FindFont()
{	const char* relA = "OutPut\\resources\\Font\\SmileySans-Oblique.ttf";
	const char* relB = "OutPut/resources/Font/SmileySans-Oblique.ttf";
	std::vector<std::filesystem::path> cand = {
		ExeDir() / relA, ExeDir() / relB,
		std::filesystem::path(relA), std::filesystem::path(relB)
	};
	for (auto& c : cand)
	{
		std::error_code ec;
		if (std::filesystem::is_regular_file(c, ec)) return c.string();
	}
	return {};
}

// 填充：按扫描线段铺四边形，一次 SDL_RenderGeometry 发完
static void FillDraw(SDL_Renderer* r, const Fill& f, const View& v)
{
	if (f.runs.empty()) return;
	std::vector<SDL_Vertex> vs;
	vs.reserve(f.runs.size() / 3 * 6);
	SDL_FColor c = ColF(f.col);
	for (size_t i = 0; i + 2 < f.runs.size(); i += 3)
	{
		float y0 = v.sy((float)f.runs[i]);
		float y1 = v.sy((float)f.runs[i] + 1.0f);
		float x0 = v.sx((float)f.runs[i + 1]);
		float x1 = v.sx((float)f.runs[i + 2]);
		auto V = [&](float x, float y)
		{
			SDL_Vertex vt;
			vt.position = SDL_FPoint{ x, y };
			vt.color = c;
			vt.tex_coord = SDL_FPoint{ 0, 0 };
			vs.push_back(vt);
		};
		V(x0, y0); V(x1, y0); V(x1, y1);
		V(x0, y0); V(x1, y1); V(x0, y1);
	}
	SDL_RenderGeometry(r, nullptr, vs.data(), (int)vs.size(), nullptr, 0);
}

// 像素块：整块位图贴到画布坐标 (it.px, it.py)。
// 纹理懒创建一次，之后平移只改 dst 矩形的左上角，不重传像素。
// 最近邻采样 —— 放大时一块仍是一个硬边方块，和导出 1:1 一致
static void PixDraw(SDL_Renderer* r, const Item& it, const View& v)
{
	const std::shared_ptr<Pix>& p = it.pix;
	if (!p || p->w <= 0 || p->h <= 0 || p->rgba.empty()) return;
	if (!p->tex)
	{
		p->tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, p->w, p->h);
		if (!p->tex) return;
		SDL_SetTextureScaleMode(p->tex, SDL_SCALEMODE_NEAREST);
		SDL_SetTextureBlendMode(p->tex, p->premul ? SDL_BLENDMODE_BLEND_PREMULTIPLIED : SDL_BLENDMODE_BLEND);
		p->dirty = true;
	}
	if (p->dirty)
	{
		if (!SDL_UpdateTexture(p->tex, nullptr, p->rgba.data(), p->w * 4))
		{
			Log("[像素块] 上传纹理失败: %s\n", SDL_GetError());
			return;
		}
		p->dirty = false;
	}
	SDL_FRect dst{ v.sx((float)it.px), v.sy((float)it.py),
	               (float)p->w * v.scale, (float)p->h * v.scale };

	// 有裁剪框就套上（补丁拖出矩形时被框边切掉，不会糊到框外去）
	bool hadClip = SDL_RenderClipEnabled(r);
	SDL_Rect oldClip{ 0, 0, 0, 0 };
	if (hadClip) SDL_GetRenderClipRect(r, &oldClip);
	if (it.clip.w > 0 && it.clip.h > 0)
	{
		SDL_Rect cr;
		cr.x = (int)std::floor(v.sx((float)it.clip.x));
		cr.y = (int)std::floor(v.sy((float)it.clip.y));
		cr.w = (int)std::ceil((float)it.clip.w * v.scale);
		cr.h = (int)std::ceil((float)it.clip.h * v.scale);
		SDL_SetRenderClipRect(r, &cr);
	}
	// 放大用最近邻（硬边方块，跟导出一致）；缩小用线性，免得稀稀拉拉的麻点
	SDL_SetTextureScaleMode(p->tex, v.scale >= 1.0f ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
	SDL_RenderTexture(r, p->tex, nullptr, &dst);
	if (it.clip.w > 0 && it.clip.h > 0)
		SDL_SetRenderClipRect(r, hadClip ? &oldClip : nullptr);
}

// ---------- 画布内容（导出和填充取墙都用它）----------
static void DrawArtwork(SDL_Renderer* r, const std::vector<Item>& items, bool withFills = true)
{
	View one;                                  // 单位变换：画布坐标 == 纹理像素
	one.scale = 1.0f; one.ox = 0.0f; one.oy = 0.0f;
	for (const Item& it : items)
	{
		if (it.kind == TOOL_PIX)       PixDraw(r, it, one);
		else if (it.kind == TOOL_TRI)       TriFill(r, it.tri, one, it.tri.col);
		else if (it.kind == TOOL_FILL) { if (withFills) FillDraw(r, it.fill, one); }
		else if (it.kind == TOOL_RECT) { if (!it.ghost) RectStroke(r, it.rect, one, it.rect.col); }
		else if (it.kind == TOOL_ELL)      EllDraw(r, it.ell, one, it.ell.col);
		else if (it.kind == TOOL_POLY)     PolyDraw(r, it.poly, one, it.poly.col);
		// 直线用圆头，和曲线一致；端头会往外鼓半个宽度
		else                           StrokeCurve(r, it.curve, one, it.curve.col, -1.0f, !g_squareEnds);
	}
}

// 扫描线洪水填充：Wall 里非 0 的格子是墙，从 (sx,sy) 四连通铺开，结果写进 runs
static int FloodFillRuns(const std::vector<Uint8>& wall, int W, int H, int sx, int sy, std::vector<int>& runs)
{
	if (sx < 0 || sy < 0 || sx >= W || sy >= H) return 0;
	if (wall[(size_t)sy * W + sx]) return 0;

	std::vector<Uint8> seen((size_t)W * H, 0);
	std::vector<std::pair<int, int>> stack;
	stack.emplace_back(sx, sy);
	int total = 0;

	while (!stack.empty())
	{
		auto [x, y] = stack.back();
		stack.pop_back();
		size_t row = (size_t)y * W;
		if (seen[row + x] || wall[row + x]) continue;

		int xl = x, xr = x;
		while (xl > 0 && !wall[row + xl - 1] && !seen[row + xl - 1]) --xl;
		while (xr < W - 1 && !wall[row + xr + 1] && !seen[row + xr + 1]) ++xr;
		for (int i = xl; i <= xr; ++i) seen[row + i] = 1;
		runs.push_back(y); runs.push_back(xl); runs.push_back(xr + 1);
		total += xr - xl + 1;

		// 上下两行里找新的种子
		for (int ny : { y - 1, y + 1 })
		{
			if (ny < 0 || ny >= H) continue;
			size_t nrow = (size_t)ny * W;
			bool inRun = false;
			for (int i = xl; i <= xr; ++i)
			{
				bool open = !wall[nrow + i] && !seen[nrow + i];
				if (open && !inRun) { stack.emplace_back(i, ny); inRun = true; }
				else if (!open) inRun = false;
			}
		}
	}
	return total;
}

// 导出作品 PNG：OutPut\parts\part_<yyyyMMdd_HHmmss>.png，1000×1000、透明底、只含作品
// ⚠ 文件名精度只到秒 —— 同一秒内按两次保存，后一张会把前一张覆盖掉。
static bool SaveCanvasPng(SDL_Renderer* r, SDL_Texture* target, const std::vector<Item>& items, std::string& outPath)
{
	if (!target) return false;

	std::error_code ec;
	std::filesystem::path dir = ExeDir() / "OutPut" / "parts";
	std::filesystem::create_directories(dir, ec);

	char stamp[32] = {};
	std::time_t t = std::time(nullptr);
	std::tm tmv{};
	localtime_s(&tmv, &t);
	std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &tmv);

	std::filesystem::path file = dir / (std::string("part_") + stamp + ".png");

	// 画到离屏纹理：临时把渲染缩放复位到 1，屏上的缩放不能带进来
	if (!SDL_SetRenderTarget(r, target)) { Log("[保存] SetRenderTarget 失败: %s\n", SDL_GetError()); return false; }
	SDL_SetRenderScale(r, 1.0f, 1.0f);
	SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
	SDL_RenderClear(r);
	DrawArtwork(r, items);
	SDL_Surface* surf = SDL_RenderReadPixels(r, nullptr);
	SDL_SetRenderTarget(r, nullptr);           // 立刻切回来，别把后面的 UI 画进纹理

	if (!surf) { Log("[保存] ReadPixels 失败: %s\n", SDL_GetError()); return false; }

	// 半透明像素：GPU 混出来的 RGB 是乘过 alpha 的预乘值，直接存 PNG 会发暗。
	// 存之前按内存字节序还原成直通 alpha（RGBA32 = 内存顺序 R,G,B,A）
	SDL_Surface* pngSurf = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32);
	if (!pngSurf) pngSurf = surf;
	if (pngSurf->format == SDL_PIXELFORMAT_RGBA32)
	{
		for (int y = 0; y < pngSurf->h; ++y)
		{
			Uint8* ln = (Uint8*)pngSurf->pixels + (size_t)y * pngSurf->pitch;
			for (int x = 0; x < pngSurf->w; ++x)
			{
				Uint8* p = ln + (size_t)x * 4;
				int a = p[3];
				if (a == 0) { p[0] = p[1] = p[2] = 0; continue; }
				if (a == 255) continue;
				for (int c = 0; c < 3; ++c)
				{
					int v = (p[c] * 255 + a / 2) / a;
					p[c] = (Uint8)((std::min)(v, 255));
				}
			}
		}
	}
	bool ok = IMG_SavePNG(pngSurf, file.string().c_str());
	if (pngSurf != surf) SDL_DestroySurface(pngSurf);
	Log("[保存] %s  %d x %d  %zu 件  %s\n", ok ? "OK" : "失败", surf->w, surf->h, items.size(), file.string().c_str());
	SDL_DestroySurface(surf);

	if (ok) outPath = file.string();
	return ok;
}

// 把当前作品按 1:1 渲进离屏纹理再读回来，得到 1000x1000 的 RGBA 底片。
// 移动工具要靠它把画布「烧」成像素：矢量件没法从中间挖洞，位图可以
static bool CaptureCanvasRgba(SDL_Renderer* r, SDL_Texture* target, const std::vector<Item>& items,
                              std::vector<unsigned char>& out, int& outW, int& outH)
{
	if (!target) return false;
	if (!SDL_SetRenderTarget(r, target)) { Log("[像素] SetRenderTarget 失败: %s\n", SDL_GetError()); return false; }
	SDL_SetRenderScale(r, 1.0f, 1.0f);
	SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
	SDL_RenderClear(r);
	DrawArtwork(r, items);
	SDL_Surface* surf = SDL_RenderReadPixels(r, nullptr);
	SDL_SetRenderTarget(r, nullptr);

	if (!surf) { Log("[像素] ReadPixels 失败: %s\n", SDL_GetError()); return false; }
	SDL_Surface* src = surf;
	if (surf->format != SDL_PIXELFORMAT_RGBA8888)
	{
		src = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA8888);
		SDL_DestroySurface(surf);
		if (!src) { Log("[像素] 转格式失败: %s\n", SDL_GetError()); return false; }
	}

	outW = src->w; outH = src->h;
	out.assign((size_t)outW * outH * 4, 0);
	for (int y = 0; y < outH; ++y)
		std::memcpy(out.data() + (size_t)y * outW * 4,
		            (const unsigned char*)src->pixels + (size_t)y * src->pitch,
		            (size_t)outW * 4);
	SDL_DestroySurface(src);
	return true;
}

// ---------- 控制台输入 ----------
static std::mutex          g_qm;
static std::queue<std::string> g_q;

static void StartStdinReader()
{
	std::thread([]()
	{
		std::string line;
		while (std::getline(std::cin, line))
		{
			std::lock_guard<std::mutex> lk(g_qm);
			g_q.push(line);
		}
	}).detach();
}

static void CollectNums(const std::string& s, std::vector<float>& out)
{
	const char* p = s.c_str();
	while (*p)
	{
		char* end = nullptr;
		double v = std::strtod(p, &end);
		if (end == p) { ++p; continue; }
		out.push_back((float)v);
		p = end;
	}
}

static std::string FirstWord(const std::string& s)
{
	size_t i = s.find_first_not_of(" \t\r\n");
	if (i == std::string::npos) return {};
	size_t j = s.find_first_of(" \t\r\n", i);
	std::string w = s.substr(i, (j == std::string::npos) ? std::string::npos : j - i);
	for (char& ch : w) ch = (char)tolower((unsigned char)ch);
	return w;
}

// ---------- 参考图：只画在窗口里当底稿，不进导出的 PNG ----------
static SDL_Texture* g_refTex = nullptr;
static int   g_refW = 0, g_refH = 0;
static float g_refAlpha = 0.42f;          // 0.08 ~ 1.00
static std::mutex  g_refMtx;
static std::string g_refPick;             // 对话框 / 拖放回来的路径，主循环里再载入
static std::string g_canvasPick;          // 「载入画布」对话框回来的路径

static void SDLCALL OnRefFileChosen(void*, const char* const* files, int)
{
	std::lock_guard<std::mutex> lk(g_refMtx);
	g_refPick = (files && files[0]) ? files[0] : "";
}

static void SDLCALL OnCanvasFileChosen(void*, const char* const* files, int)
{
	std::lock_guard<std::mutex> lk(g_refMtx);
	g_canvasPick = (files && files[0]) ? files[0] : "";
}

int main()
{
	// ========================================================================
	// main 有 1700+ 行，按出现顺序分七段，找东西直接按段跳（行号会随改动漂，名字不会）：
	//   §1 初始化       SDL / TTF / 色板读盘 / 窗口 / renderer / 两张离屏纹理 / 字体
	//                   —— target 是 1000×1000 的「作品离屏」，pixTex 是它的最近邻放大版
	//   §2 全局状态     items（作品列表，顺序即叠放）、pending（待定点）、
	//                   颜色 / 取色器、工具号、网格与视图开关、拖动 / 橡皮的一堆临时量
	//   §3 lambda       say（吐司）· loadRef/dropRef/askRef（参考图，只进窗口不进导出）·
	//                   loadCanvas（把图当画布本身）· tapSlot（点色槽）· addPoint（攒点落件）·
	//                   undo（快照优先）· doSave · doFill（扫描线灌色）· 拖动 / 橡皮 ·
	//                   runConsoleLine（控制台命令分发）
	//   §4 启动 stdin 读线程（控制台输入是异步的，主循环不能阻塞在 getline 上）
	//   §5 while(running) 主循环：算布局 → 泵事件 → 画。每帧全量重画，没有脏矩形，
	//                   因为画布只有 1000×1000，实测 250+FPS
	//   §6 事件分支：MOUSE_BUTTON_DOWN 里是「点击优先级链」，见那里的注释
	//   §7 收尾：销毁纹理 / 字体 / renderer / window，SDL_Quit
	// ========================================================================
	SetConsoleOutputCP(CP_UTF8);

	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		Log("[Scanf] SDL_Init 失败: %s\n", SDL_GetError());
		return 1;
	}
	if (!TTF_Init()) Log("[Scanf] TTF_Init 失败: %s\n", SDL_GetError());

	// 先把上次存的色板读回来，再让 curColor 从槽 1 出发
	int loadedSlots = PaletteLoad();
	if (loadedSlots > 0) Log("[色板] 读回 %d 槽  %s\n", loadedSlots, PalettePath().string().c_str());

	int winW = 1400, winH = 1000;
	int count = 0;
	SDL_DisplayID* displays = SDL_GetDisplays(&count);
	if (displays && count > 0)
	{
		const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(displays[0]);
		if (mode) { winW = (int)(mode->w * 0.72f); winH = (int)(mode->h * 0.86f); }
	}

	SDL_Window* window = SDL_CreateWindow("Scanf", winW, winH, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!window)
	{
		Log("[Scanf] SDL_CreateWindow 失败: %s\n", SDL_GetError());
		SDL_Quit();
		return 1;
	}

	SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
	if (!renderer)
	{
		Log("[Scanf] SDL_CreateRenderer 失败: %s\n", SDL_GetError());
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	SDL_SetRenderVSync(renderer, 1);
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

	SDL_Texture* target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
		SDL_TEXTUREACCESS_TARGET, (int)CANVAS_W, (int)CANVAS_H);
	if (!target) Log("[Scanf] 离屏纹理创建失败: %s\n", SDL_GetError());

	// 屏幕像素视图：作品先在 1000x1000 里按 1:1 画一遍，再最近邻放大贴到画布上，
	// 这样放大后每个画布像素就是一个硬边方块，端头永远是方的，跟导出图一模一样
	SDL_Texture* pixTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
		SDL_TEXTUREACCESS_TARGET, (int)CANVAS_W, (int)CANVAS_H);
	if (pixTex)
	{
		SDL_SetTextureScaleMode(pixTex, SDL_SCALEMODE_NEAREST);
		SDL_SetTextureBlendMode(pixTex, SDL_BLENDMODE_BLEND);
	}
	else Log("[Scanf] 像素视图纹理创建失败: %s\n", SDL_GetError());

	std::string fontPath = FindFont();
	TTF_Font* font = fontPath.empty() ? nullptr : TTF_OpenFont(fontPath.c_str(), 18.0f);
	TTF_Font* fontSm = fontPath.empty() ? nullptr : TTF_OpenFont(fontPath.c_str(), 15.0f);
	if (font) Log("[Scanf] 字体: %s\n", fontPath.c_str());
	else      Log("[Scanf] 没找到字体，按钮只有色块没有文字\n");

	Log("[Scanf] 画布 %.0f x %.0f，窗口 %d x %d\n", CANVAS_W, CANVAS_H, winW, winH);
	Log("[Scanf] 三角：左键点 3 下 | 曲线：左键点 4 下（起点/控制1/控制2/终点）\n");
	Log("[Scanf] 圆：点外接框两角（O）| 正多边形：点圆心 + 一个顶点（N），, . 调边数\n");
	Log("[Scanf] T 三角 B 曲线 L 直线 D 矩形 O 圆 N 多边形 F 填充 M 移动 X 橡皮 C 端头 方/圆 [ ] 粗细 1-8 选色 Ctrl+Z 撤销 E 描边 G 网格 R 清空 F12 保存 ESC 退出\n");
	Log("[Scanf] 圆/多边形 A 切实心/空心 S 切正圆；控制台 circle / poly / sides N / shape fill|stroke\n");
	Log("[Scanf] 滚轮/中键拖 缩放，右键拖 平移，0 复位；控制台 zoom <倍率> / fit\n");
	Log("[Scanf] P 打开 36 色色板（1-8 仍是顶栏快选），ESC 先关色板再退出\n");

	View view;
	std::vector<Item> items;
	std::vector<Pt>   pending;
	int   colorIdx = 0;
	// 当前生效的颜色：色板格子只是「装进去」，色环可以随时把它改成任意色
	SDL_Color curColor = PALETTE[0];
	float hue = 0.0f, sat = 1.0f, val = 1.0f;
	bool  colorFromSlot = true;      // true = 当前色就是某个槽，格子上打白框
	int   pickDrag = 0;              // 0 没拖 / 1 色环 / 2 内方块
	RgbToHsv(curColor, hue, sat, val);
	// 取色器几何（每帧按面板重算）
	SDL_FPoint pickC{ 0, 0 };
	float pickR0 = 0.0f, pickR1 = 0.0f;
	SDL_FRect  pickSq{ 0, 0, 0, 0 };

	// 双击存色用：上一次点的是哪个槽、什么时候、点之前手里是什么色
	int       lastSlotClick = -1;
	Uint64    lastSlotTick = 0;
	SDL_Color slotPrev = PALETTE[0];
	int   tool = TOOL_TRI;
	float penW = 12.0f;
	bool  showGrid = true;
	bool  pixelView = true;         // 放大时按 1:1 像素块显示（V 键切）
	bool  showEdges = true;
	bool  showPal = false;          // P 打开的 36 色弹板
	bool  running = true;

	// 移动工具：按住左键拖一块色块（填充块 / 三角块 / 圆 / 正多边形 / 矩形里的所有像素）到别处。
	// dragKind: 0 没在拖 / 1 拖填充 / 2 拖三角 / 3 拖矩形选区里的像素（位图补丁）
	//           4 拖圆 / 椭圆 / 5 拖正多边形
	// runs/三角顶点先存一份原件，每次从原件算偏移
	int   dragKind = 0;
	int   dragIdx = -1;
	std::vector<int> dragRuns0;     // 拖动前的原始扫描线段，每次都从它算偏移，不会累积误差
	Tri   dragTri0{};
	Ell   dragEll0{};               // 拖圆时存的原始几何：只改圆心，半径和粗细一个字节都不动
	Poly  dragPoly0{};
	int   dragSelX0 = 0, dragSelY0 = 0, dragSelW = 0, dragSelH = 0;   // 像素拖动：选区左上角 + 尺寸
	std::vector<std::vector<Item>> undoSnaps;   // 「烧成位图」前的整份 items 快照，撤销时整份还原
	int   dragMinY = 0, dragMaxY = 0, dragMinX = 0, dragMaxX = 0;
	float dragFromX = 0.0f, dragFromY = 0.0f;
	int   dragDX = 0, dragDY = 0;   // 当前偏移（整数格）

	// 橡皮：一笔就是一次左键按下到松开，笔刷是正方形（边长 = 当前粗细），整数格对齐
	bool  eraseOn = false;
	Pt    eraseLast{ 0, 0 };
	int   eraseDabs = 0;

	TextTex tSave, tHint, tToast, tPalTitle, tPalBtn, tImgBtn, tCanvasBtn;
	SDL_FRect btnRect{ 16, 12, 96, 34 };
	SDL_FRect palBtn{ 0, 0, 0, 0 };
	SDL_FRect canvasBtn{ 0, 0, 0, 0 };
	SDL_FRect imgBtn{ 0, 0, 0, 0 };
	SDL_FRect swRect[8];
	SDL_FRect palBox{ 0, 0, 0, 0 };
	SDL_FRect palRect[PAL_N];
	char titleBuf[256] = {};
	char lastTitle[256] = {};
	std::string toast;
	Uint64 toastUntil = 0;

	auto say = [&](const std::string& s, Uint64 ms = 2200)
	{
		toast = s;
		toastUntil = SDL_GetTicks() + ms;
	};

	// 参考图：载入一张图当底稿（只画在窗口里，导出 PNG 永远不含它）
	auto loadRef = [&](const std::string& path)
	{
		SDL_Surface* s = IMG_Load(path.c_str());
		if (!s) { Log("[载图] 失败 %s : %s\n", path.c_str(), SDL_GetError()); say("载图失败，看控制台"); return; }
		SDL_Texture* t = SDL_CreateTextureFromSurface(renderer, s);
		if (!t)
		{
			Log("[载图] 建纹理失败 %s : %s\n", path.c_str(), SDL_GetError());
			SDL_DestroySurface(s);
			say("载图失败，看控制台");
			return;
		}
		if (g_refTex) SDL_DestroyTexture(g_refTex);
		g_refTex = t; g_refW = s->w; g_refH = s->h;
		SDL_DestroySurface(s);
		SDL_SetTextureBlendMode(g_refTex, SDL_BLENDMODE_BLEND);
		Log("[载图] OK %s  %d x %d  透明度 %.0f%%\n", path.c_str(), g_refW, g_refH, g_refAlpha * 100.0f);
		say("参考图 " + std::to_string(g_refW) + "x" + std::to_string(g_refH) + "（仅窗口）");
	};

	auto dropRef = [&]()
	{
		if (!g_refTex) { say("本来就没图"); return; }
		SDL_DestroyTexture(g_refTex);
		g_refTex = nullptr; g_refW = g_refH = 0;
		Log("[载图] 卸下\n");
		say("已卸下参考图");
	};

	auto askRef = [&]()
	{
		static SDL_DialogFileFilter filt{ "图片", "png;jpg;jpeg;bmp;webp;tga" };
		SDL_ShowOpenFileDialog(OnRefFileChosen, nullptr, window, &filt, 1, nullptr, false);
		Log("[载图] 打开文件对话框\n");
	};

	// 载入画布：把一张图当「画布本身」——落在 1000x1000 画布坐标里，1:1 像素对齐，
	// 插到最底层（已有笔迹留在上面，不清空），之后橡皮 / 移动 / 填充都能改它，导出也带着它
	auto loadCanvas = [&](const std::string& path)
	{
		SDL_Surface* s = IMG_Load(path.c_str());
		if (!s) { Log("[画布] 载入失败 %s : %s\n", path.c_str(), SDL_GetError()); say("载入画布失败，看控制台"); return; }

		SDL_Surface* src = s;
		if (s->format != SDL_PIXELFORMAT_RGBA8888)
		{
			src = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA8888);
			SDL_DestroySurface(s);
			if (!src) { Log("[画布] 转格式失败: %s\n", SDL_GetError()); say("载入画布失败"); return; }
		}

		// 比画布大的只取左上 1000x1000（整数裁，不缩放，免得像素糊掉）
		int w = (std::min)(src->w, (int)CANVAS_W);
		int h = (std::min)(src->h, (int)CANVAS_H);
		auto px = std::make_shared<Pix>();
		px->w = w; px->h = h;
		px->rgba.assign((size_t)w * h * 4, 0);
		px->premul = true;                 // 半透明像素先乘 alpha，叠出来的结果才和导出 1:1
		const SDL_PixelFormatDetails* fd = SDL_GetPixelFormatDetails(src->format);
		const SDL_PixelFormatDetails* o8 = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888);
		for (int y = 0; y < h; ++y)
		{
			const unsigned char* in = (const unsigned char*)src->pixels + (size_t)y * src->pitch;
			unsigned char* o = px->rgba.data() + (size_t)y * w * 4;
			for (int x = 0; x < w; ++x)
			{
				Uint8 r = 0, g = 0, b = 0, a = 0, r2 = 0, g2 = 0, b2 = 0, a2 = 0;
				Uint32 raw = 0;
				std::memcpy(&raw, in + (size_t)x * 4, 4);
				SDL_GetRGBA(raw, fd, nullptr, &r, &g, &b, &a);
				Uint32 v = SDL_MapRGBA(o8, nullptr, (Uint8)((r * a + 127) / 255), (Uint8)((g * a + 127) / 255),
				                       (Uint8)((b * a + 127) / 255), a);
				SDL_GetRGBA(v, o8, nullptr, &r2, &g2, &b2, &a2);
				std::memcpy(o + (size_t)x * 4, &v, 4);
			}
		}
		int ow = src->w, oh = src->h;
		SDL_DestroySurface(src);

		undoSnaps.push_back(items);
		Item it{};
		it.kind = TOOL_PIX; it.pix = px; it.px = 0; it.py = 0;
		// 插在已有画布层之上、笔迹之下：重新载入能看见新图，旧画布也不丢（可撤销）
		size_t pos = 0;
		while (pos < items.size() && items[pos].kind == TOOL_PIX && items[pos].px == 0 && items[pos].py == 0
			&& items[pos].pix && items[pos].pix->w >= (int)CANVAS_W && items[pos].pix->h >= (int)CANVAS_H)
			++pos;
		items.insert(items.begin() + pos, it);

		Log("[画布] 载入 %s  %d x %d -> 画布 %d x %d（第 %zu 层）\n", path.c_str(), ow, oh, w, h, pos + 1);
		std::string fn = std::filesystem::path(path).filename().string();
		if (ow > w || oh > h)
			say("画布 " + std::to_string(ow) + "x" + std::to_string(oh) + " 超框，只取左上 " + std::to_string(w) + "x" + std::to_string(h), 3000);
		else
			say("画布 ← " + fn, 2600);
	};

	auto askCanvas = [&]()
	{
		static SDL_DialogFileFilter filt{ "图片", "png;jpg;jpeg;bmp;webp;tga" };
		SDL_ShowOpenFileDialog(OnCanvasFileChosen, nullptr, window, &filt, 1, nullptr, false);
		Log("[画布] 打开文件对话框\n");
	};

	// 取色器命中：1 = 色环，2 = 内方块，0 = 都不是
	auto pickHit = [&](float x, float y) -> int
	{
		float dx = x - pickC.x, dy = y - pickC.y;
		float d = std::sqrt(dx * dx + dy * dy);
		if (d >= pickR0 - 3.0f && d <= pickR1 + 3.0f) return 1;
		if (x >= pickSq.x && x <= pickSq.x + pickSq.w && y >= pickSq.y && y <= pickSq.y + pickSq.h) return 2;
		return 0;
	};

	// 按当前拖拽对象把坐标换成 hue / S / V
	auto applyPick = [&](float x, float y)
	{
		if (pickDrag == 1)
		{
			float dx = x - pickC.x, dy = y - pickC.y;
			if (dx == 0.0f && dy == 0.0f) return;
			float a = std::atan2(dy, dx);              // 屏幕 y 向下；取负 = 逆时针增色相，和 SAI 一致
			hue = -a / 6.2831853f;
			if (hue < 0.0f) hue += 1.0f;
			if (hue >= 1.0f) hue -= 1.0f;
		}
		else if (pickDrag == 2)
		{
			sat = std::clamp((x - pickSq.x) / pickSq.w, 0.0f, 1.0f);
			val = std::clamp(1.0f - (y - pickSq.y) / pickSq.h, 0.0f, 1.0f);
		}
		else return;
		curColor = HsvToRgb(hue, sat, val);
		colorFromSlot = false;
	};

	// 点色槽：单击 = 取用该槽颜色；350ms 内在同一格再点一次 = 把「点之前手里的色」写进该槽
	auto tapSlot = [&](int i)
	{
		Uint64 now = SDL_GetTicks();
		bool dbl = (i == lastSlotClick && now - lastSlotTick < 350);
		if (dbl)
		{
			PALETTE[i] = slotPrev;
			PALETTE[i].a = 255;
			colorIdx = i;
			curColor = PALETTE[i];
			RgbToHsv(curColor, hue, sat, val);
			colorFromSlot = true;
			lastSlotClick = -1;
			PaletteSave();
			Log("[存色] 槽 %d <- #%02X%02X%02X\n", i + 1, PALETTE[i].r, PALETTE[i].g, PALETTE[i].b);
			say("已存入槽 " + std::to_string(i + 1));
			return;
		}
		slotPrev = curColor;                 // 双击时会用到「点之前」的颜色
		lastSlotClick = i;
		lastSlotTick = now;
		colorIdx = i;
		curColor = PALETTE[i];
		RgbToHsv(curColor, hue, sat, val);
		colorFromSlot = true;
		Log("[选色] 槽 %d  #%02X%02X%02X\n", i + 1, PALETTE[i].r, PALETTE[i].g, PALETTE[i].b);
	};

	// 加一个点：三角攒 3 个、曲线攒 4 个，直线/矩形/圆/正多边形都是两点成形（第二个点即时落件）
	auto addPoint = [&](Pt p)
	{
		pending.push_back(p);
		int need = (tool == TOOL_TRI) ? 3
			: ((tool == TOOL_LINE || tool == TOOL_RECT || tool == TOOL_ELL || tool == TOOL_POLY) ? 2 : 4);
		Log("[待定 %zu/%d] (%d, %d)\n", pending.size(), need, (int)p.x, (int)p.y);
		if ((int)pending.size() < need) return;

		if (tool == TOOL_TRI)
		{
			Tri t{ pending[0], pending[1], pending[2], curColor };
			float area = TriArea(t);
			if (area < 1.0f)
			{
				Log("[三角] 三点共线或重合，忽略（面积 %.2f）\n", area);
				say("三点共线，换个点");
				pending.pop_back();
				return;
			}
			Item it{ TOOL_TRI };
			it.tri = t;
			items.push_back(it);
			pending.clear();
			Log("[三角 #%zu] (%d,%d) (%d,%d) (%d,%d) 色 #%02X%02X%02X 面积 %.0f\n",
				items.size(), (int)t.a.x, (int)t.a.y, (int)t.b.x, (int)t.b.y, (int)t.c.x, (int)t.c.y,
				t.col.r, t.col.g, t.col.b, area);
			say("三角 #" + std::to_string(items.size()));
		}
		else if (tool == TOOL_LINE)
		{
			float L = std::hypot(pending[1].x - pending[0].x, pending[1].y - pending[0].y);
			if (L < 2.0f)
			{
				Log("[直线] 两点重合，忽略（长 %.2f）\n", L);
				say("两点重合，换个点");
				pending.pop_back();
				return;
			}
			Curve cv = MakeLine(pending[0], pending[1], penW, curColor);
			Item it{ TOOL_LINE };
			it.curve = cv;
			items.push_back(it);
			pending.clear();
			Log("[直线 #%zu] (%d,%d) -> (%d,%d) 长 %.0f 宽 %.0f 色 #%02X%02X%02X\n",
				items.size(), (int)cv.p0.x, (int)cv.p0.y, (int)cv.p3.x, (int)cv.p3.y, L, cv.w,
				cv.col.r, cv.col.g, cv.col.b);
			say("直线 #" + std::to_string(items.size()));
		}
		else if (tool == TOOL_RECT)
		{
			RectS q{ pending[0], pending[1], penW, curColor };
			float w = std::fabs(q.b.x - q.a.x), h = std::fabs(q.b.y - q.a.y);
			if (w < 2.0f || h < 2.0f)
			{
				Log("[矩形] 太窄，忽略（%.0f x %.0f）\n", w, h);
				say("矩形太窄，换个点");
				pending.pop_back();
				return;
			}
			Item it{ TOOL_RECT };
			it.rect = q;
			items.push_back(it);
			pending.clear();
			Log("[矩形 #%zu] (%d,%d)-(%d,%d)  %.0f x %.0f  宽 %.0f  色 #%02X%02X%02X\n",
				items.size(), (int)q.a.x, (int)q.a.y, (int)q.b.x, (int)q.b.y, w, h, q.w,
				q.col.r, q.col.g, q.col.b);
			say("矩形 #" + std::to_string(items.size()));
		}
		else if (tool == TOOL_ELL)
		{
			// 外接框两角 -> 圆心 + 半轴。太扁（任一边 < 2）就当没点过，别留一个看不见的件
			Ell e = EllFromCorners(pending[0], pending[1], penW, g_shapeFill, curColor);
			if (e.rx < 1.0f || e.ry < 1.0f)
			{
				Log("[圆] 外接框太窄，忽略（%.0f x %.0f）\n", e.rx * 2.0f, e.ry * 2.0f);
				say("太扁了，换个位置");
				pending.pop_back();
				return;
			}
			Item it{ TOOL_ELL };
			it.ell = e;
			items.push_back(it);
			pending.clear();
			Log("[圆 #%zu] 心 (%d,%d)  rx %.0f ry %.0f  %s  宽 %.0f  色 #%02X%02X%02X\n",
				items.size(), (int)e.c.x, (int)e.c.y, e.rx, e.ry, e.filled ? "实心" : "空心", e.w,
				e.col.r, e.col.g, e.col.b);
			say((e.filled ? "实心" : "空心") + std::string("圆 #") + std::to_string(items.size()));
		}
		else if (tool == TOOL_POLY)
		{
			// 圆心 + 一个顶点：半径和「尖朝哪儿」都由第二个点给
			Poly py = PolyFromCenter(pending[0], pending[1], penW, g_shapeFill, curColor);
			if (py.r < 2.0f)
			{
				Log("[正多边形] 半径太小，忽略（%.2f）\n", py.r);
				say("半径太小，点远一点");
				pending.pop_back();
				return;
			}
			Item it{ TOOL_POLY };
			it.poly = py;
			items.push_back(it);
			pending.clear();
			Log("[正多边形 #%zu] 心 (%d,%d)  %d 边  半径 %.0f  起角 %.1f°  %s  宽 %.0f  色 #%02X%02X%02X\n",
				items.size(), (int)py.c.x, (int)py.c.y, py.n, py.r, py.rot * 57.29578f,
				py.filled ? "实心" : "空心", py.w, py.col.r, py.col.g, py.col.b);
			say(std::to_string(py.n) + " 边形 #" + std::to_string(items.size()));
		}
		else
		{
			Curve cv{ pending[0], pending[1], pending[2], pending[3], penW, curColor };
			float L = std::hypot(cv.c1.x - cv.p0.x, cv.c1.y - cv.p0.y)
				+ std::hypot(cv.c2.x - cv.c1.x, cv.c2.y - cv.c1.y)
				+ std::hypot(cv.p3.x - cv.c2.x, cv.p3.y - cv.c2.y);
			if (L < 2.0f)
			{
				Log("[曲线] 四个点几乎重合，忽略（控制多边形长 %.2f）\n", L);
				say("四点重合，换位置");
				pending.pop_back();
				return;
			}
			Item it{ TOOL_CURVE };
			it.curve = cv;
			items.push_back(it);
			pending.clear();
			Log("[曲线 #%zu] P0(%d,%d) C1(%d,%d) C2(%d,%d) P3(%d,%d) 宽 %.0f 色 #%02X%02X%02X\n",
				items.size(), (int)cv.p0.x, (int)cv.p0.y, (int)cv.c1.x, (int)cv.c1.y,
				(int)cv.c2.x, (int)cv.c2.y, (int)cv.p3.x, (int)cv.p3.y, cv.w,
				cv.col.r, cv.col.g, cv.col.b);
			say("曲线 #" + std::to_string(items.size()));
		}
	};

	auto undo = [&]()
	{
		// 整份快照优先：把画布烧成位图那一步撤不回来（矢量件已经变成像素了），只能整份还原
		if (!undoSnaps.empty())
		{
			items = undoSnaps.back();
			undoSnaps.pop_back();
			Log("[撤销] 还原一步，现在 %zu 件\n", items.size());
			return;
		}
		if (!pending.empty())
		{
			pending.pop_back();
			Log("[撤销] 待定点 -1，剩 %zu\n", pending.size());
			return;
		}
		if (!items.empty())
		{
			int k = items.back().kind;
			items.pop_back();
			Log("[撤销] %s -1，剩 %zu\n", ToolName(k), items.size());
			return;
		}
		Log("[撤销] 没东西可撤\n");
	};

	auto doSave = [&]()
	{
		std::string path;
		if (SaveCanvasPng(renderer, target, items, path))
			say("已保存  " + std::filesystem::path(path).filename().string());
		else
			say("保存失败（详细看控制台）", 3000);
	};

	// 填充：现有笔迹（不含旧填充）当墙，从落点灌满一块连通区域
	auto doFill = [&](Pt at)
	{
		int sx = (int)std::floor(at.x), sy = (int)std::floor(at.y);
		if (sx < 0 || sy < 0 || sx >= (int)CANVAS_W || sy >= (int)CANVAS_H) return;
		if (!target) { say("填充失败：没有离屏纹理", 3000); return; }

		// 先把墙画出来：1:1、不缩放，且不含已有填充（这样同一块地方能反复改色）
		if (!SDL_SetRenderTarget(renderer, target)) { say("填充失败：设渲染目标", 3000); return; }
		SDL_SetRenderScale(renderer, 1.0f, 1.0f);
		SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
		SDL_RenderClear(renderer);
		DrawArtwork(renderer, items, false);
		SDL_Surface* raw = SDL_RenderReadPixels(renderer, nullptr);
		SDL_SetRenderTarget(renderer, nullptr);

		if (!raw) { say("填充失败：读像素", 3000); return; }
		SDL_Surface* surf = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32);
		SDL_DestroySurface(raw);
		if (!surf) { say("填充失败：转格式", 3000); return; }

		int W = surf->w, H = surf->h;
		std::vector<Uint8> wall((size_t)W * H, 0);
		const Uint8* px = (const Uint8*)surf->pixels;
		for (int y = 0; y < H; ++y)
		{
			const Uint8* ln = px + (size_t)y * surf->pitch;
			for (int x = 0; x < W; ++x)
				wall[(size_t)y * W + x] = (ln[x * 4 + 3] > 8) ? 1 : 0;
		}
		SDL_DestroySurface(surf);

		if (wall[(size_t)sy * W + sx] != 0)
		{
			Log("[填充] 点 (%d,%d) 落在线上，跳过\n", sx, sy);
			say("这里是线，换个地方点");
			return;
		}

		Fill f;
		f.col = curColor;
		f.px = FloodFillRuns(wall, W, H, sx, sy, f.runs);
		if (f.px <= 0) { Log("[填充] 点 (%d,%d) 没铺开\n", sx, sy); say("没法填充"); return; }

		Item it{ TOOL_FILL };
		it.fill = f;
		items.push_back(it);
		Log("[填充 #%zu] (%d,%d) 色 #%02X%02X%02X  %d 像素  %zu 段\n",
			items.size(), sx, sy, f.col.r, f.col.g, f.col.b, f.px, f.runs.size() / 3);
		say("填充 #" + std::to_string(items.size()) + "  " + std::to_string(f.px) + " px");
	};

	// 移动：按住左键抓住一块色块，拖到画布别处松手。
	// 线段整数平移，不做插值 —— 这套管线没有抗锯齿，半像素位移只会糊成一格灰边。
	// 优先看矩形：D 画的框就是一个「选区」，框里不管用 L 直线、D 空心框、还是填充画的东西，
	// 一律按像素整块搬走（矢量件没法抠一块，所以这一步把画布烧成位图）。
	auto beginPixDrag = [&](Pt at, const RectS& rc) -> bool
	{
		// 框内壁：带子中心压在格线上，框内第一格 = 起点 + w/2 向上取整
		float hw = (std::max)(1.0f, rc.w) * 0.5f;
		float lx = (std::min)(rc.a.x, rc.b.x), rx = (std::max)(rc.a.x, rc.b.x);
		float ly = (std::min)(rc.a.y, rc.b.y), ry = (std::max)(rc.a.y, rc.b.y);
		int x0 = (int)std::ceil(lx + hw), x1 = (int)std::floor(rx - hw);
		int y0 = (int)std::ceil(ly + hw), y1 = (int)std::floor(ry - hw);
		x0 = std::clamp(x0, 0, (int)CANVAS_W); x1 = std::clamp(x1, 0, (int)CANVAS_W);
		y0 = std::clamp(y0, 0, (int)CANVAS_H); y1 = std::clamp(y1, 0, (int)CANVAS_H);
		if (x1 - x0 < 1 || y1 - y0 < 1)
		{
			Log("[移动] 矩形框太窄，里面没有可用像素\n");
			say("框太窄，里面没有能搬的像素", 2500);
			return false;
		}

		int cw = 0, ch = 0;
		std::vector<unsigned char> flat;
		if (!CaptureCanvasRgba(renderer, target, items, flat, cw, ch))
		{
			say("搬像素失败：读不到画布", 3000);
			return false;
		}

		int pw = x1 - x0, ph = y1 - y0;
		auto base = std::make_shared<Pix>();
		base->w = cw; base->h = ch; base->rgba = std::move(flat);   // 底图（马上要在里面挖洞）
		base->premul = true;
		auto patch = std::make_shared<Pix>();
		patch->w = pw; patch->h = ph;
		patch->rgba.assign((size_t)pw * ph * 4, 0);
		patch->premul = true;

		int opaque = 0;
		for (int y = 0; y < ph; ++y)
		{
			unsigned char* src = base->rgba.data() + ((size_t)(y0 + y) * cw + x0) * 4;
			std::memcpy(patch->rgba.data() + (size_t)y * pw * 4, src, (size_t)pw * 4);
			std::memset(src, 0, (size_t)pw * 4);            // 原件挖空，才叫「搬走」不是「复制」
			for (int x = 0; x < pw; ++x)
				if (patch->rgba[((size_t)y * pw + x) * 4 + 3] > 0) ++opaque;
		}
		if (opaque == 0)
		{
			Log("[移动] 框内 %dx%d 全透明，没东西可搬\n", pw, ph);
			say("框里还没画东西", 2500);
			return false;
		}

		// 烧成：底图 + 补丁 + 当选区的那个框。
		// 框单独留着，下次还能框选同一块；其余件全进了底图，不能留（留着会被重画回原位，看着像没搬走）
		undoSnaps.push_back(items);
		std::vector<Item> keep;
		Item bi{}; bi.kind = TOOL_PIX; bi.pix = base;  bi.px = 0;  bi.py = 0;  keep.push_back(bi);
		Item pi{}; pi.kind = TOOL_PIX; pi.pix = patch; pi.px = x0; pi.py = y0;
		pi.clip.x = x0; pi.clip.y = y0; pi.clip.w = pw; pi.clip.h = ph;   // 拖出框就被框边切掉
		keep.push_back(pi);
		for (const Item& it : items)
			if (it.kind == TOOL_RECT && it.rect.a.x == rc.a.x && it.rect.a.y == rc.a.y &&
			    it.rect.b.x == rc.b.x && it.rect.b.y == rc.b.y && it.rect.w == rc.w)
			{
				keep.push_back(it);
				keep.back().ghost = true;   // 像素已在底图里，别再画一遍（画了以后橡皮就擦不掉框）
				break;
			}
		items.swap(keep);

		dragKind = 3; dragIdx = 1;
		dragSelX0 = x0; dragSelY0 = y0; dragSelW = pw; dragSelH = ph;
		dragMinX = x0; dragMaxX = x1 - 1;
		dragMinY = y0; dragMaxY = y1 - 1;
		dragFromX = at.x; dragFromY = at.y;
		dragDX = dragDY = 0;
		Log("[移动] 抓住矩形内像素  (%d,%d) 开始  选区 %dx%d  %d px\n", x0, y0, pw, ph, opaque);
		say("抓住 " + std::to_string(opaque) + " 个像素，拖到别处松手");
		return true;
	};

	auto beginDrag = [&](Pt at)
	{
		int x = (int)std::floor(at.x), y = (int)std::floor(at.y);
		dragKind = 0; dragIdx = -1;
		// 先看框：从最后画的往前找，点在框的 bbox 里（含框边本身）就按这个框当选区
		for (int i = (int)items.size() - 1; i >= 0; --i)
		{
			const Item& it = items[i];
			if (it.kind != TOOL_RECT) continue;
			const RectS& rc = it.rect;
			float lx = (std::min)(rc.a.x, rc.b.x), rx = (std::max)(rc.a.x, rc.b.x);
			float ly = (std::min)(rc.a.y, rc.b.y), ry = (std::max)(rc.a.y, rc.b.y);
			if ((float)x >= lx - 1.0f && (float)x <= rx && (float)y >= ly - 1.0f && (float)y <= ry)
			{
				if (beginPixDrag(at, rc)) return;
				break;
			}
		}
		for (int i = (int)items.size() - 1; i >= 0; --i)
		{
			Item& it = items[i];
			if (it.kind == TOOL_FILL && FillHas(it.fill, x, y))
			{
				dragKind = 1; dragIdx = i;
				dragRuns0 = it.fill.runs;
				bool first = true;
				for (size_t k = 0; k + 2 < dragRuns0.size(); k += 3)
				{
					int yy = dragRuns0[k], x0 = dragRuns0[k + 1], x1 = dragRuns0[k + 2];
					if (first) { dragMinY = dragMaxY = yy; dragMinX = x0; dragMaxX = x1; first = false; }
					dragMinY = (std::min)(dragMinY, yy); dragMaxY = (std::max)(dragMaxY, yy);
					dragMinX = (std::min)(dragMinX, x0); dragMaxX = (std::max)(dragMaxX, x1);
				}
				dragFromX = at.x; dragFromY = at.y;
				dragDX = dragDY = 0;
				Log("[移动] 抓住填充 #%d  %d px  起点 (%d,%d)\n", i + 1, it.fill.px, x, y);
				say("抓住色块，拖到别处松手");
				return;
			}
			if (it.kind == TOOL_TRI && TriHas(it.tri, (float)x, (float)y))
			{
				dragKind = 2; dragIdx = i;
				dragTri0 = it.tri;
				dragMinX = (int)(std::min)((std::min)(it.tri.a.x, it.tri.b.x), it.tri.c.x);
				dragMaxX = (int)(std::max)((std::max)(it.tri.a.x, it.tri.b.x), it.tri.c.x);
				dragMinY = (int)(std::min)((std::min)(it.tri.a.y, it.tri.b.y), it.tri.c.y);
				dragMaxY = (int)(std::max)((std::max)(it.tri.a.y, it.tri.b.y), it.tri.c.y);
				dragFromX = at.x; dragFromY = at.y;
				dragDX = dragDY = 0;
				Log("[移动] 抓住三角 #%d  起点 (%d,%d)\n", i + 1, x, y);
				say("抓住三角块，拖到别处松手");
				return;
			}
			if (it.kind == TOOL_ELL && EllHas(it.ell, (float)x, (float)y))
			{
				dragKind = 4; dragIdx = i;
				dragEll0 = it.ell;
				EllBox(it.ell, dragMinX, dragMinY, dragMaxX, dragMaxY);
				dragFromX = at.x; dragFromY = at.y;
				dragDX = dragDY = 0;
				Log("[移动] 抓住圆 #%d  心 (%d,%d)  rx %.0f ry %.0f\n",
					i + 1, (int)it.ell.c.x, (int)it.ell.c.y, it.ell.rx, it.ell.ry);
				say("抓住圆块，拖到别处松手");
				return;
			}
			if (it.kind == TOOL_POLY && PolyHas(it.poly, (float)x, (float)y))
			{
				dragKind = 5; dragIdx = i;
				dragPoly0 = it.poly;
				PolyBox(it.poly, dragMinX, dragMinY, dragMaxX, dragMaxY);
				dragFromX = at.x; dragFromY = at.y;
				dragDX = dragDY = 0;
				Log("[移动] 抓住正多边形 #%d  %d 边  半径 %.0f\n", i + 1, it.poly.n, it.poly.r);
				say("抓住多边形块，拖到别处松手");
				return;
			}
		}
		Log("[移动] (%d,%d) 这里没有色块\n", x, y);
	};

	// 每次移动都从原件重算偏移，拖动过程里来回晃不会积误差；整块不许出画布
	auto applyDrag = [&](float wx, float wy)
	{
		if (dragKind == 0) return;
		int dx = (int)std::lround(wx - dragFromX);
		int dy = (int)std::lround(wy - dragFromY);
		dx = std::clamp(dx, -(int)dragMinX, (int)CANVAS_W - (int)dragMaxX);
		dy = std::clamp(dy, -(int)dragMinY, (int)CANVAS_H - 1 - (int)dragMaxY);
		if (dx == dragDX && dy == dragDY) return;
		dragDX = dx; dragDY = dy;

		if (dragKind == 1)
		{
			Fill& f = items[dragIdx].fill;
			f.runs = dragRuns0;
			for (size_t k = 0; k + 2 < f.runs.size(); k += 3)
			{
				f.runs[k]     += dy;
				f.runs[k + 1] += dx;
				f.runs[k + 2] += dx;
			}
		}
		else if (dragKind == 2)
		{
			Tri& t = items[dragIdx].tri;
			t = dragTri0;
			t.a.x += (float)dx; t.a.y += (float)dy;
			t.b.x += (float)dx; t.b.y += (float)dy;
			t.c.x += (float)dx; t.c.y += (float)dy;
		}
		else if (dragKind == 3)
		{
			// 位图补丁只改左上角，像素不动 —— 整数格平移，放大后不会糊边
			items[dragIdx].px = dragSelX0 + dx;
			items[dragIdx].py = dragSelY0 + dy;
		}
		else if (dragKind == 4)
		{
			// 圆只挪圆心：半轴、粗细、实心开关全部照原件，拖多少次半径都不会变
			Ell& e = items[dragIdx].ell;
			e = dragEll0;
			e.c.x += (float)dx; e.c.y += (float)dy;
		}
		else if (dragKind == 5)
		{
			Poly& p = items[dragIdx].poly;
			p = dragPoly0;
			p.c.x += (float)dx; p.c.y += (float)dy;
		}
	};

	auto endDrag = [&]()
	{
		if (dragKind == 0) return;
		if (dragKind == 3)
		{
			Log("[移动] 矩形内像素 偏移 (%d,%d)  选区 %dx%d 落位 (%d,%d)\n",
				dragDX, dragDY, dragSelW, dragSelH, dragSelX0 + dragDX, dragSelY0 + dragDY);
			if (dragDX || dragDY)
				say("像素块移到 (" + std::to_string(dragDX) + ", " + std::to_string(dragDY) + ")");
			else
				undoSnaps.pop_back();   // 原地没动，别留一份没用的快照
		}
		else
		{
			const char* what = (dragKind == 1) ? "填充" : (dragKind == 2) ? "三角"
			                 : (dragKind == 4) ? "圆"   : "正多边形";
			Log("[移动] #%d %s 偏移 (%d,%d)\n", dragIdx + 1, what, dragDX, dragDY);
			if (dragDX || dragDY)
				say("色块移到 (" + std::to_string(dragDX) + ", " + std::to_string(dragDY) + ")");
		}
		dragKind = 0; dragIdx = -1; dragDX = dragDY = 0;
	};

	// ---------- 橡皮 ----------
	// 矢量件擦不了（擦一半的直线没法用几何表达），所以第一次下笔先把画布烧成一张位图底片，
	// 之后橡皮只改位图的 alpha：把那一格的四个字节清零，就是真的擦透了，导出也是透明
	auto ensureRaster = [&]() -> Pix*
	{
		// 只有「底图之上啥都没有」时才能接着改这张位图；上面还有笔迹（比如刚载入的画布）就先重烧一份
		bool reusable = !items.empty() && items[0].kind == TOOL_PIX && items[0].pix &&
		                items[0].pix->w >= (int)CANVAS_W && items[0].pix->h >= (int)CANVAS_H;
		if (reusable)
			for (size_t i = 1; i < items.size(); ++i)
				if (!(items[i].kind == TOOL_RECT && items[i].ghost)) { reusable = false; break; }
		if (reusable) return items[0].pix.get();

		int cw = 0, ch = 0;
		std::vector<unsigned char> flat;
		if (!CaptureCanvasRgba(renderer, target, items, flat, cw, ch)) return nullptr;

		auto base = std::make_shared<Pix>();
		base->w = cw; base->h = ch; base->rgba = std::move(flat);
		base->premul = true;   // 离屏纹理里存的就是预乘值

		undoSnaps.push_back(items);       // 烧之前是矢量，撤销时整份还原
		std::vector<Item> keep;
		Item bi{}; bi.kind = TOOL_PIX; bi.pix = base; keep.push_back(bi);
		// 矩形框只留几何（ghost）：像素已经在底图里，再画一遍等于擦不掉框
		for (const Item& it : items)
			if (it.kind == TOOL_RECT) { keep.push_back(it); keep.back().ghost = true; }
		items.swap(keep);
		Log("[橡皮] 画布烧成位图  %dx%d\n", cw, ch);
		return items[0].pix.get();
	};

	auto eraseDab = [&](Pix* px, float cx, float cy)
	{
		int w = (int)std::lround(penW);
		if (w < 1) w = 1;
		int x0 = (int)std::floor(cx + 0.5f) - w / 2;      // 笔刷左上角：光标那格作为中心
		int y0 = (int)std::floor(cy + 0.5f) - w / 2;
		int x1 = (std::min)(x0 + w, px->w), y1 = (std::min)(y0 + w, px->h);
		x0 = (std::max)(x0, 0); y0 = (std::max)(y0, 0);
		for (int y = y0; y < y1; ++y)
			std::memset(px->rgba.data() + ((size_t)y * px->w + x0) * 4, 0, (size_t)(x1 - x0) * 4);
		px->dirty = true;
		++eraseDabs;
	};

	// 按下与移动之间补齐：鼠标甩得快时事件是跳的，不插值就会留下断点
	auto eraseTo = [&](Pt a, Pt b)
	{
		Pix* px = ensureRaster();
		if (!px) return;
		float dx = b.x - a.x, dy = b.y - a.y;
		float len = std::sqrt(dx * dx + dy * dy);
		float step = (std::max)(0.5f, penW * 0.35f);
		int n = (int)std::ceil(len / step);
		if (n < 1) n = 1;
		for (int i = 0; i <= n; ++i)
		{
			float t = (float)i / (float)n;
			eraseDab(px, a.x + dx * t, a.y + dy * t);
		}
	};

	auto eraseBegin = [&](Pt at)
	{
		Pix* px = ensureRaster();
		if (!px) { say("橡皮失败：读不到画布", 3000); return; }

		// 一笔一份快照：底图得深拷一份，不然撤销栈里那份和正在擦的是同一块内存
		auto old = std::make_shared<Pix>(*px);
		old->tex = nullptr; old->dirty = false;
		std::vector<Item> snap = items;
		snap[0].pix = old;
		undoSnaps.push_back(snap);

		eraseOn = true; eraseLast = at; eraseDabs = 0;
		eraseTo(at, at);
	};

	auto eraseEnd = [&]()
	{
		if (!eraseOn) return;
		eraseOn = false;
		Log("[橡皮] 擦了一笔  宽 %.0f  笔刷落点 %d 次\n", penW, eraseDabs);
	};

	// 控制台命令分发：一条 if 链，靠 FirstWord 取首词匹配，顺序无所谓（都是全词比较）。
	// 完整命令表（和 "help" 打印的一致）：
	//   文件/画布  save · undo · clear · open <路径> · unref · opencanvas <路径> · refalpha 0~1|0~100
	//   工具       tri · line · curve · rect [x0 y0 x1 y1] · fill [x y] · move · erase
	//              circle/ellipse [x0 y0 x1 y1] · poly/polygon [cx cy vx vy] · sides N · shape fill|stroke · uniform on|off
	//   样式       width N · color R G B · slot N（把当前色存进槽 N，会落盘）
	//   视图       zoom N · fit · pixelview on/off · grid · edge · cap round|square
	//   其它       palette · state（打印视图参数，排 bug 用）· help · quit
	// 兜底分支：纯数字 → 偶数个数字按 (x y) 逐点喂给 addPoint（这就是最常用的输入方式）。
	auto runConsoleLine = [&](const std::string& line)
	{
		std::string w = FirstWord(line);
		if (w.empty()) return;
		if (w == "save")  { doSave(); return; }
		if (w == "undo")  { undo(); return; }
		if (w == "clear") { items.clear(); pending.clear(); undoSnaps.clear(); Log("[清空] 0 件\n"); return; }
		if (w == "palette") { showPal = !showPal; Log("[色板] %s\n", showPal ? "开" : "关"); return; }
		if (w == "slot")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (!n.empty())
			{
				int i = std::clamp((int)n[0] - 1, 0, PAL_N - 1);
				PALETTE[i] = curColor; PALETTE[i].a = 255;
				colorIdx = i; colorFromSlot = true;
				PaletteSave();
				Log("[存色] 槽 %d <- #%02X%02X%02X\n", i + 1, PALETTE[i].r, PALETTE[i].g, PALETTE[i].b);
			}
			return;
		}
		if (w == "grid")  { showGrid = !showGrid; Log("[网格] %s\n", showGrid ? "开" : "关"); return; }
		if (w == "state")
		{
			Log("[视图] zoom=%.2f scale=%.4f ox=%.2f oy=%.2f 窗口=%dx%d 顶栏=%d\n",
				view.zoom, view.scale, view.ox, view.oy, winW, winH, (int)TOPBAR_H);
			return;
		}
		if (w == "pixelview")
		{
			std::string a = FirstWord(line.substr(line.find(w) + w.size()));
			if (a == "on") pixelView = true;
			else if (a == "off") pixelView = false;
			else pixelView = !pixelView;
			Log("[像素视图] %s\n", pixelView ? "开" : "关");
			return;
		}
		if (w == "edge")  { showEdges = !showEdges; Log("[描边] %s\n", showEdges ? "开" : "关"); return; }
		if (w == "cap")
		{
			std::string a = FirstWord(line.substr(line.find(w) + w.size()));
			if (a == "round") g_squareEnds = false;
			else if (a == "square" || a == "butt") g_squareEnds = true;
			else g_squareEnds = !g_squareEnds;
			Log("[端头] %s\n", g_squareEnds ? "方头" : "圆头");
			return;
		}
		if (w == "quit")  { running = false; return; }
		if (w == "fit")   { view.reset(); Log("[视图] 复位 zoom=1.00\n"); return; }
		if (w == "zoom")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (!n.empty())
			{
				float cx = view.lastW * 0.5f, cy = view.lastTop + view.lastH * 0.5f;
				float target = std::clamp(n[0], 0.15f, 64.0f);
				view.zoomAt(cx, cy, target / view.zoom);
				Log("[缩放] %.2fx\n", view.zoom);
			}
			return;
		}
		if (w == "tri")   { tool = TOOL_TRI; pending.clear(); Log("[工具] 三角\n"); return; }
		if (w == "line")  { tool = TOOL_LINE; pending.clear(); Log("[工具] 直线，粗细 %.0f\n", penW); return; }
		if (w == "curve") { tool = TOOL_CURVE; pending.clear(); Log("[工具] 曲线，粗细 %.0f\n", penW); return; }
		if (w == "fill")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (n.size() >= 2) doFill(Pt{ std::floor(n[0]), std::floor(n[1]) });   // fill x y 直接灌
			else { tool = TOOL_FILL; pending.clear(); Log("[工具] 填充，左键点哪儿灌哪儿\n"); }
			return;
		}
		if (w == "rect")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (n.size() >= 4)
			{
				int keep = tool;
				tool = TOOL_RECT; pending.clear();
				addPoint(Pt{ std::floor(n[0]), std::floor(n[1]) });
				addPoint(Pt{ std::floor(n[2]), std::floor(n[3]) });
				tool = keep;
			}
			else { tool = TOOL_RECT; pending.clear(); Log("[工具] 矩形，左键点对角两点\n"); }
			return;
		}
		if (w == "move") { tool = TOOL_MOVE; pending.clear(); Log("[工具] 移动：矩形框内拖 = 搬走框里所有像素；框外拖 = 搬填充块 / 三角块 / 圆 / 多边形\n"); return; }
		if (w == "circle" || w == "ell" || w == "ellipse")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (n.size() >= 4)   // circle x0 y0 x1 y1：直接按外接框落一个
			{
				int keep = tool;
				tool = TOOL_ELL; pending.clear();
				addPoint(Pt{ std::floor(n[0]), std::floor(n[1]) });
				addPoint(Pt{ std::floor(n[2]), std::floor(n[3]) });
				tool = keep;
			}
			else { tool = TOOL_ELL; pending.clear(); Log("[工具] 圆/椭圆：左键点外接框两角，%s；S 键切正圆\n", g_shapeFill ? "实心" : "空心"); }
			return;
		}
		if (w == "poly" || w == "polygon")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (n.size() >= 4)   // poly cx cy vx vy：圆心 + 一个顶点
			{
				int keep = tool;
				tool = TOOL_POLY; pending.clear();
				addPoint(Pt{ std::floor(n[0]), std::floor(n[1]) });
				addPoint(Pt{ std::floor(n[2]), std::floor(n[3]) });
				tool = keep;
			}
			else { tool = TOOL_POLY; pending.clear(); Log("[工具] 正多边形：左键点圆心、再点一个顶点，%d 边，%s\n", g_polySides, g_shapeFill ? "实心" : "空心"); }
			return;
		}
		if (w == "sides")     // 正多边形边数
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (!n.empty()) { g_polySides = std::clamp((int)n[0], 3, 64); Log("[边数] %d\n", g_polySides); }
			return;
		}
		if (w == "shape")     // 实心 / 空心（圆和多边形共用一个开关）
		{
			std::string a = FirstWord(line.substr(line.find(w) + w.size()));
			if (a == "fill" || a == "solid" || a == "on")       g_shapeFill = true;
			else if (a == "stroke" || a == "hollow" || a == "off") g_shapeFill = false;
			else g_shapeFill = !g_shapeFill;
			Log("[实心] %s\n", g_shapeFill ? "实心" : "空心");
			return;
		}
		if (w == "uniform")   // 正圆开关（S 键的控制台版）
		{
			std::string a = FirstWord(line.substr(line.find(w) + w.size()));
			if (a == "on")  g_circleUniform = true;
			else if (a == "off") g_circleUniform = false;
			else g_circleUniform = !g_circleUniform;
			Log("[正圆] %s\n", g_circleUniform ? "开" : "关");
			return;
		}
		if (w == "erase" || w == "eraser") { tool = TOOL_ERASE; pending.clear(); Log("[工具] 橡皮，笔刷边长 %.0f\n", penW); return; }
		if (w == "width")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (!n.empty()) { penW = std::clamp(n[0], 1.0f, 200.0f); Log("[粗细] %.0f\n", penW); }
			return;
		}
		if (w == "color")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (n.size() >= 3)
			{
				PALETTE[colorIdx].r = (Uint8)std::clamp((int)n[0], 0, 255);
				PALETTE[colorIdx].g = (Uint8)std::clamp((int)n[1], 0, 255);
				PALETTE[colorIdx].b = (Uint8)std::clamp((int)n[2], 0, 255);
				PALETTE[colorIdx].a = 255;
				curColor = PALETTE[colorIdx];              // 立刻生效，取色器跟着走
				RgbToHsv(curColor, hue, sat, val);
				colorFromSlot = true;
				PaletteSave();
				Log("[颜色] 槽 %d -> #%02X%02X%02X\n", colorIdx + 1, PALETTE[colorIdx].r, PALETTE[colorIdx].g, PALETTE[colorIdx].b);
			}
			return;
		}
		if (w == "open")
		{
			std::string p = line.substr(line.find(w) + w.size());
			size_t a = p.find_first_not_of(" \t\"");
			size_t b = p.find_last_not_of(" \t\"");
			if (a != std::string::npos && b != std::string::npos && b >= a) loadRef(p.substr(a, b - a + 1));
			else askRef();
			return;
		}
		if (w == "unref")   { dropRef(); return; }
		if (w == "opencanvas" || w == "canvas")
		{
			std::string p = line.substr(line.find(w) + w.size());
			size_t a = p.find_first_not_of(" \t\"");
			size_t b = p.find_last_not_of(" \t\"");
			if (a != std::string::npos && b != std::string::npos && b >= a) loadCanvas(p.substr(a, b - a + 1));
			else askCanvas();
			return;
		}
		if (w == "refalpha")
		{
			std::vector<float> n;
			CollectNums(line.substr(line.find(w) + w.size()), n);
			if (!n.empty())
			{
				float a = (n[0] > 1.0f) ? n[0] / 100.0f : n[0];   // 42 或 0.42 都认
				g_refAlpha = std::clamp(a, 0.08f, 1.0f);
				Log("[载图] 透明度 %.0f%%\n", g_refAlpha * 100.0f);
			}
			return;
		}
		if (w == "help")
		{
			Log("  三角: \"x1 y1 x2 y2 x3 y3\"   直线: 两点   曲线: \"x1 y1 ... x4 y4\"（起点 C1 C2 终点）\n");
			Log("  命令: save / undo / clear / tri / line / curve / rect [x0 y0 x1 y1] / fill [x y] / move / erase / width N / palette / grid / edge / color R G B\n");
			Log("        open <图片路径> / unref / refalpha 0.42 / opencanvas <图片路径> / slot N / quit\n");
			return;
		}

		std::vector<float> n;
		CollectNums(line, n);
		// 单个 1-8 的数字 = 选色槽
		if (n.size() == 1)
		{
			int slot = (int)n[0];
			if (slot >= 1 && slot <= 8) { colorIdx = slot - 1; Log("[选色] 槽 %d\n", slot); return; }
		}
		if (n.size() < 2 || (n.size() % 2) != 0)
		{
			Log("[输入] 看不懂: %s（要偶数个数字，每个点 x y）\n", line.c_str());
			return;
		}
		for (size_t i = 0; i + 1 < n.size(); i += 2)
			addPoint(Pt{ std::roundf(n[i]), std::roundf(n[i + 1]) });
	};

	StartStdinReader();

	while (running)
	{
		int ww = 0, wh = 0, pw = 0, ph = 0;
		SDL_GetWindowSize(window, &ww, &wh);
		SDL_GetWindowSizeInPixels(window, &pw, &ph);
		if (ww > 0 && wh > 0) view.fit((float)ww, (float)wh - TOPBAR_H, TOPBAR_H);

		// 布局先算好：按钮宽度跟文字走，色板贴右边；点击和绘制共用同一份
		tSave.set(renderer, font, "保存 PNG", SDL_Color{ 235, 238, 245, 255 });
		float bw = 96.0f, bh = 34.0f, tw = 0.0f, th = 0.0f;
		if (tSave.tex)
		{
			SDL_GetTextureSize(tSave.tex, &tw, &th);
			bw = tw + 28.0f;
		}
		btnRect = { 16, 12, bw, bh };

		// 保存按钮右边的「色板」按钮，点开 36 色弹板
		tPalBtn.set(renderer, font, "色板", SDL_Color{ 235, 238, 245, 255 });
		float pbw = 78.0f;
		if (tPalBtn.tex) { float ptw = 0.0f, pth = 0.0f; SDL_GetTextureSize(tPalBtn.tex, &ptw, &pth); pbw = ptw + 26.0f; }
		palBtn = { btnRect.x + btnRect.w + 10.0f, 12, pbw, bh };

		// 色板右边的「载入画布」按钮：把一张图当画布底，能编辑、能导出
		tCanvasBtn.set(renderer, font, "载入画布", SDL_Color{ 235, 238, 245, 255 });
		float cbw = 100.0f;
		if (tCanvasBtn.tex) { float ctw = 0.0f, cth = 0.0f; SDL_GetTextureSize(tCanvasBtn.tex, &ctw, &cth); cbw = ctw + 26.0f; }
		canvasBtn = { palBtn.x + palBtn.w + 10.0f, 12, cbw, bh };

		// 再右边的「载入图」按钮：选一张图当底稿，只显示不导出
		tImgBtn.set(renderer, font, "载入图", SDL_Color{ 235, 238, 245, 255 });
		float ibw = 78.0f;
		if (tImgBtn.tex) { float itw = 0.0f, ith = 0.0f; SDL_GetTextureSize(tImgBtn.tex, &itw, &ith); ibw = itw + 26.0f; }
		imgBtn = { canvasBtn.x + canvasBtn.w + 10.0f, 12, ibw, bh };

		const float SW = 24.0f, SGAP = 6.0f, SPAD = 16.0f;
		float px0 = (float)ww - SPAD - (8 * SW + 7 * SGAP);
		if (px0 < btnRect.x + btnRect.w + 24) px0 = btnRect.x + btnRect.w + 24;
		for (int i = 0; i < 8; ++i) swRect[i] = { px0 + i * (SW + SGAP), 18, SW, SW };

		// 色板面板：上面 SAI 式取色器（色环 + 内方块），下面 6×6 快捷格
		{
			const float PC = 30.0f, PG = 4.0f, PPAD = 12.0f, HDR = 26.0f;
			const float WHEEL = 156.0f, WGAP = 10.0f;
			const int   PCOLS = 6, PROWS = PAL_N / PCOLS;
			float pw2 = PPAD * 2 + PCOLS * PC + (PCOLS - 1) * PG;
			if (pw2 < WHEEL + PPAD * 2) pw2 = WHEEL + PPAD * 2;
			float ph2 = PPAD * 2 + HDR + WHEEL + WGAP + PROWS * PC + (PROWS - 1) * PG;
			palBox = { (float)ww - pw2 - 16.0f, (float)TOPBAR_H + 12.0f, pw2, ph2 };

			pickC  = SDL_FPoint{ palBox.x + pw2 * 0.5f, palBox.y + PPAD + HDR + WHEEL * 0.5f };
			pickR1 = WHEEL * 0.5f;                 // 色环外径
			pickR0 = pickR1 - 20.0f;               // 色环内径
			float hside = pickR0 * 1.34f;          // 内方块边长（内接在环里）
			pickSq = SDL_FRect{ pickC.x - hside * 0.5f, pickC.y - hside * 0.5f, hside, hside };

			float sy0 = palBox.y + PPAD + HDR + WHEEL + WGAP;
			for (int i = 0; i < PAL_N; ++i)
			{
				int c = i % PCOLS, r = i / PCOLS;
				palRect[i] = SDL_FRect{ palBox.x + PPAD + c * (PC + PG),
				                        sy0 + r * (PC + PG), PC, PC };
			}
		}

		// ---- 控制台命令 ----
		{
			std::queue<std::string> local;
			{ std::lock_guard<std::mutex> lk(g_qm); std::swap(local, g_q); }
			while (!local.empty()) { runConsoleLine(local.front()); local.pop(); }
		}

		// 文件对话框 / 拖放回来的路径，放到主线程这里载入
		{
			std::string pick;
			{ std::lock_guard<std::mutex> lk(g_refMtx); std::swap(pick, g_refPick); }
			if (!pick.empty()) loadRef(pick);
		}
		{
			std::string pick;
			{ std::lock_guard<std::mutex> lk(g_refMtx); std::swap(pick, g_canvasPick); }
			if (!pick.empty()) loadCanvas(pick);
		}

		SDL_Event ev;
		while (SDL_PollEvent(&ev))
		{
			switch (ev.type)
			{
			case SDL_EVENT_QUIT:
				running = false;
				break;

			// 从资源管理器把图拖进来就是参考图
			case SDL_EVENT_DROP_FILE:
			{
				std::lock_guard<std::mutex> lk(g_refMtx);
				g_refPick = ev.drop.data ? ev.drop.data : "";
				break;
			}

			case SDL_EVENT_KEY_DOWN:
			{
				bool ctrl = (ev.key.mod & SDL_KMOD_CTRL) != 0;
				if (ev.key.key == SDLK_ESCAPE)
				{
					if (showPal) { showPal = false; Log("[色板] 关\n"); }   // 先关弹板，再按一次才退出
					else running = false;
				}
				else if (ev.key.key == SDLK_P) { showPal = !showPal; Log("[色板] %s\n", showPal ? "开" : "关"); }
				else if (ev.key.key == SDLK_G) showGrid = !showGrid;
				else if (ev.key.key == SDLK_V)
				{
					pixelView = !pixelView;
					Log("[像素视图] %s\n", pixelView ? "开" : "关");
					say(pixelView ? "像素视图：开" : "像素视图：关");
				}
				else if (ev.key.key == SDLK_E) showEdges = !showEdges;
				else if (ev.key.key == SDLK_0) { view.reset(); Log("[视图] 复位 zoom=1.00\n"); }
				else if (ev.key.key == SDLK_T) { tool = TOOL_TRI; pending.clear(); Log("[工具] 三角\n"); }
				else if (ev.key.key == SDLK_L) { tool = TOOL_LINE; pending.clear(); Log("[工具] 直线，粗细 %.0f\n", penW); }
				else if (ev.key.key == SDLK_B) { tool = TOOL_CURVE; pending.clear(); Log("[工具] 曲线，粗细 %.0f\n", penW); }
				else if (ev.key.key == SDLK_F) { tool = TOOL_FILL; pending.clear(); Log("[工具] 填充\n"); }
				else if (ev.key.key == SDLK_D) { tool = TOOL_RECT; pending.clear(); Log("[工具] 矩形，粗细 %.0f\n", penW); }
				else if (ev.key.key == SDLK_M) { tool = TOOL_MOVE; pending.clear(); Log("[工具] 移动：矩形框内拖 = 搬走框里所有像素；框外拖 = 搬填充块 / 三角块 / 圆 / 多边形\n"); }
				else if (ev.key.key == SDLK_X) { tool = TOOL_ERASE; pending.clear(); Log("[工具] 橡皮，笔刷边长 %.0f（[ ] 调大小）\n", penW); }
				else if (ev.key.key == SDLK_O) { tool = TOOL_ELL; pending.clear(); Log("[工具] 圆/椭圆，%s，%s（点外接框两角）\n", g_shapeFill ? "实心" : "空心", g_circleUniform ? "正圆" : "可拉成椭圆"); }
				else if (ev.key.key == SDLK_N) { tool = TOOL_POLY; pending.clear(); Log("[工具] 正多边形，%d 边，%s（点圆心 + 一个顶点）\n", g_polySides, g_shapeFill ? "实心" : "空心"); }
				else if (ev.key.key == SDLK_A)
				{
					g_shapeFill = !g_shapeFill;
					Log("[实心] %s\n", g_shapeFill ? "实心" : "空心");
					say(g_shapeFill ? "圆/多边形：实心" : "圆/多边形：空心");
				}
				else if (ev.key.key == SDLK_S)
				{
					g_circleUniform = !g_circleUniform;
					Log("[正圆] %s\n", g_circleUniform ? "开（rx=ry）" : "关（外接框拉椭圆）");
					say(g_circleUniform ? "正圆：开" : "正圆：关");
				}
				else if (ev.key.key == SDLK_COMMA)      // , 边数 -1
				{
					g_polySides = (std::max)(3, g_polySides - 1);
					Log("[边数] %d\n", g_polySides);
				}
				else if (ev.key.key == SDLK_PERIOD)     // . 边数 +1
				{
					g_polySides = (std::min)(64, g_polySides + 1);
					Log("[边数] %d\n", g_polySides);
				}
				else if (ev.key.key == SDLK_C)
				{
					g_squareEnds = !g_squareEnds;
					Log("[端头] %s\n", g_squareEnds ? "方头" : "圆头");
					say(g_squareEnds ? "端头：方头" : "端头：圆头");
				}
				// 细线要能一格一格调：宽 <=10 时步长 1，否则 2，下限 1
				else if (ev.key.key == SDLK_LEFTBRACKET)
				{
					penW = (std::max)(1.0f, penW - (penW <= 10.0f ? 1.0f : 2.0f));
					Log("[粗细] %.0f\n", penW);
				}
				else if (ev.key.key == SDLK_RIGHTBRACKET)
				{
					penW = (std::min)(200.0f, penW + (penW < 10.0f ? 1.0f : 2.0f));
					Log("[粗细] %.0f\n", penW);
				}
				else if (ev.key.key == SDLK_R) { items.clear(); pending.clear(); undoSnaps.clear(); Log("[清空] 0 件\n"); }
				else if (ev.key.key == SDLK_F12) doSave();
				else if (ev.key.key == SDLK_Z && ctrl) undo();
				else if (ev.key.key == SDLK_U) { if (g_refTex) dropRef(); else askRef(); }
				else if (ev.key.key == SDLK_MINUS || ev.key.key == SDLK_KP_MINUS)
				{
					g_refAlpha = (std::max)(0.08f, g_refAlpha - 0.08f);
					Log("[载图] 透明度 %.0f%%\n", g_refAlpha * 100.0f);
				}
				else if (ev.key.key == SDLK_EQUALS || ev.key.key == SDLK_KP_PLUS)
				{
					g_refAlpha = (std::min)(1.0f, g_refAlpha + 0.08f);
					Log("[载图] 透明度 %.0f%%\n", g_refAlpha * 100.0f);
				}
				else if (ev.key.key >= SDLK_1 && ev.key.key <= SDLK_8)
				{
					colorIdx = (int)(ev.key.key - SDLK_1);
					curColor = PALETTE[colorIdx];
					RgbToHsv(curColor, hue, sat, val);
					colorFromSlot = true;
				}
				break;
			}

			// 滚轮：以光标为锚点缩放（顶栏上滚轮不缩放，避免滚过按钮时画面乱动）
			case SDL_EVENT_MOUSE_WHEEL:
				if (ev.wheel.mouse_y > TOPBAR_H && ev.wheel.y != 0.0f)
				{
					view.zoomAt(ev.wheel.mouse_x, ev.wheel.mouse_y, std::pow(1.15f, ev.wheel.y));
				}
				break;

			// 中键按住上下拖 = 缩放；右键拖 = 平移；左键按住取色 = 连续取色
			case SDL_EVENT_MOUSE_MOTION:
				if (eraseOn && !(ev.motion.state & SDL_BUTTON_LMASK)) eraseEnd();   // 松手事件丢了也能收尾
				if (eraseOn && (ev.motion.state & SDL_BUTTON_LMASK))
				{
					Pt cur{ view.wx(ev.motion.x), view.wy(ev.motion.y) };
					eraseTo(eraseLast, cur);
					eraseLast = cur;
					break;
				}
				if (dragKind != 0 && (ev.motion.state & SDL_BUTTON_LMASK))
				{
					applyDrag(view.wx(ev.motion.x), view.wy(ev.motion.y));
					break;
				}
				if (pickDrag && (ev.motion.state & SDL_BUTTON_LMASK))
				{
					applyPick(ev.motion.x, ev.motion.y);
					break;
				}
				if (ev.motion.state & SDL_BUTTON_MMASK)
				{
					view.zoomAt(ev.motion.x, ev.motion.y, std::exp(-ev.motion.yrel * 0.006f));
				}
				else if (ev.motion.state & SDL_BUTTON_RMASK)
				{
					view.panX += ev.motion.xrel;
					view.panY += ev.motion.yrel;
					view.refit();
				}
				break;

			case SDL_EVENT_MOUSE_BUTTON_UP:
				if (ev.button.button == SDL_BUTTON_LEFT) { pickDrag = 0; endDrag(); eraseEnd(); }
				break;

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
				// 点击优先级链（自上而下，命中就 break，所以下层永远拿不到这个事件）：
				//   1. 顶栏四个按钮：保存 / 色板 / 载入画布 / 载入参考图
				//   2. 顶栏 8 个色槽（Tap 一次选色，双击把当前色写进槽）
				//   3. 色板弹板开着时：取色器（色环 / 内方块，拖动持续取色）→ 36 个格子 → 弹板空白
				//      弹板空白也吞事件，否则会穿透到底下画布上点出一个点
				//   4. 画布：按当前工具分派 —— 填充 / 移动起拖 / 橡皮起笔 / 其余攒点
				if (ev.button.button == SDL_BUTTON_LEFT)
				{
					if (ev.button.x >= btnRect.x && ev.button.x <= btnRect.x + btnRect.w &&
						ev.button.y >= btnRect.y && ev.button.y <= btnRect.y + btnRect.h)
					{
						doSave();
						break;
					}
					if (ev.button.x >= palBtn.x && ev.button.x <= palBtn.x + palBtn.w &&
						ev.button.y >= palBtn.y && ev.button.y <= palBtn.y + palBtn.h)
					{
						showPal = !showPal;
						Log("[色板] %s\n", showPal ? "开" : "关");
						break;
					}
					if (ev.button.x >= canvasBtn.x && ev.button.x <= canvasBtn.x + canvasBtn.w &&
						ev.button.y >= canvasBtn.y && ev.button.y <= canvasBtn.y + canvasBtn.h)
					{
						askCanvas();
						break;
					}
					if (ev.button.x >= imgBtn.x && ev.button.x <= imgBtn.x + imgBtn.w &&
						ev.button.y >= imgBtn.y && ev.button.y <= imgBtn.y + imgBtn.h)
					{
						askRef();
						break;
					}
					bool hitSw = false;
					for (int i = 0; i < 8; ++i)
					{
						if (ev.button.x >= swRect[i].x && ev.button.x <= swRect[i].x + swRect[i].w &&
							ev.button.y >= swRect[i].y && ev.button.y <= swRect[i].y + swRect[i].h)
						{
							tapSlot(i);
							hitSw = true;
							break;
						}
					}
					if (hitSw) break;

					// 弹板优先：先看取色器，再看格子；点空白处也不许落到画布上
					if (showPal)
					{
						int pk = pickHit(ev.button.x, ev.button.y);
						if (pk)
						{
							pickDrag = pk;
							applyPick(ev.button.x, ev.button.y);
							Log("[取色] #%02X%02X%02X  H %.0f  S %.0f%%  V %.0f%%\n",
								curColor.r, curColor.g, curColor.b, hue * 360.0f, sat * 100.0f, val * 100.0f);
							break;
						}
						bool hitPal = false;
						for (int i = 0; i < PAL_N; ++i)
						{
							if (ev.button.x >= palRect[i].x && ev.button.x <= palRect[i].x + palRect[i].w &&
								ev.button.y >= palRect[i].y && ev.button.y <= palRect[i].y + palRect[i].h)
							{
								tapSlot(i);
								hitPal = true;
								break;
							}
						}
						if (hitPal) break;
						if (ev.button.x >= palBox.x && ev.button.x <= palBox.x + palBox.w &&
							ev.button.y >= palBox.y && ev.button.y <= palBox.y + palBox.h)
							break;
					}

					float wx = view.wx(ev.button.x), wy = view.wy(ev.button.y);
					if (wx >= 0.0f && wx <= CANVAS_W && wy >= 0.0f && wy <= CANVAS_H)
					{
						if (tool == TOOL_FILL)      doFill(Pt{ std::floor(wx), std::floor(wy) });
						else if (tool == TOOL_MOVE) beginDrag(Pt{ std::floor(wx), std::floor(wy) });
						else if (tool == TOOL_ERASE) eraseBegin(Pt{ std::floor(wx), std::floor(wy) });
						else                        addPoint(Pt{ std::roundf(wx), std::roundf(wy) });
					}
				}
				break;

			default:
				break;
			}
		}

		if (ww > 0 && wh > 0)
			SDL_SetRenderScale(renderer, (float)pw / (float)ww, (float)ph / (float)wh);

		SDL_SetRenderDrawColor(renderer, 28, 30, 34, 255);
		SDL_RenderClear(renderer);

		// ---- 顶栏 ----
		SDL_FRect bar{ 0, 0, (float)ww, TOPBAR_H };
		SDL_SetRenderDrawColor(renderer, 38, 40, 46, 255);
		SDL_RenderFillRect(renderer, &bar);
		SDL_SetRenderDrawColor(renderer, 60, 64, 72, 255);
		SDL_RenderLine(renderer, 0, TOPBAR_H - 1, (float)ww, TOPBAR_H - 1);

		// ---- 画布底 ----
		SDL_FRect canvas{ view.sx(0), view.sy(0), CANVAS_W * view.scale, CANVAS_H * view.scale };
		SDL_SetRenderDrawColor(renderer, 46, 48, 54, 255);
		SDL_RenderFillRect(renderer, &canvas);

		if (showGrid)
		{
			// 放大到 10 格 >= 15 像素时补一层细网格，方便对坐标（1x 时不画，免得糊）
			if (view.scale * 10.0f >= 15.0f)
			{
				SDL_SetRenderDrawColor(renderer, 54, 58, 66, 255);
				for (float x = 10.0f; x < CANVAS_W; x += 10.0f)
					SDL_RenderLine(renderer, view.sx(x), view.sy(0), view.sx(x), view.sy(CANVAS_H));
				for (float y = 10.0f; y < CANVAS_H; y += 10.0f)
					SDL_RenderLine(renderer, view.sx(0), view.sy(y), view.sx(CANVAS_W), view.sy(y));
			}

			SDL_SetRenderDrawColor(renderer, 62, 66, 74, 255);
			for (float x = GRID_SIZE; x < CANVAS_W; x += GRID_SIZE)
				SDL_RenderLine(renderer, view.sx(x), view.sy(0), view.sx(x), view.sy(CANVAS_H));
			for (float y = GRID_SIZE; y < CANVAS_H; y += GRID_SIZE)
				SDL_RenderLine(renderer, view.sx(0), view.sy(y), view.sx(CANVAS_W), view.sy(y));

			SDL_SetRenderDrawColor(renderer, 92, 98, 110, 255);
			for (float x = 200.0f; x < CANVAS_W; x += 200.0f)
				SDL_RenderLine(renderer, view.sx(x), view.sy(0), view.sx(x), view.sy(CANVAS_H));
			for (float y = 200.0f; y < CANVAS_H; y += 200.0f)
				SDL_RenderLine(renderer, view.sx(0), view.sy(y), view.sx(CANVAS_W), view.sy(y));
		}

		// ---- 参考图：等比放进画布居中，低透明度压在网格上、作品下面 ----
		if (g_refTex && g_refW > 0 && g_refH > 0)
		{
			float k = (std::min)(CANVAS_W / (float)g_refW, CANVAS_H / (float)g_refH);
			float dw = (float)g_refW * k, dh = (float)g_refH * k;
			SDL_FRect dst{ view.sx((CANVAS_W - dw) * 0.5f), view.sy((CANVAS_H - dh) * 0.5f),
			               dw * view.scale, dh * view.scale };
			SDL_SetTextureAlphaMod(g_refTex, (Uint8)std::clamp((int)(g_refAlpha * 255.0f + 0.5f), 0, 255));
			SDL_RenderTexture(renderer, g_refTex, nullptr, &dst);
		}

		// ---- 作品 ----
		// 放大到 1:1 以上时走「像素视图」：先在 1000x1000 纹理里 1:1 画作品，再最近邻放大贴上去。
		// 结果就是每个画布像素变成一个硬边方块，1px 线端头是方的，和导出 PNG 完全一致。
		if (pixelView && pixTex && view.scale >= 1.0f)
		{
			SDL_SetRenderTarget(renderer, pixTex);
			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
			SDL_RenderClear(renderer);
			DrawArtwork(renderer, items);
			SDL_SetRenderTarget(renderer, nullptr);
			SDL_RenderTexture(renderer, pixTex, nullptr, &canvas);
		}
		else
		{
			for (const Item& it : items)
			{
				if (it.kind == TOOL_PIX)       PixDraw(renderer, it, view);
				else if (it.kind == TOOL_TRI)       TriFill(renderer, it.tri, view, it.tri.col);
				else if (it.kind == TOOL_FILL) FillDraw(renderer, it.fill, view);
				else if (it.kind == TOOL_RECT) { if (!it.ghost) RectStroke(renderer, it.rect, view, it.rect.col); }
				else if (it.kind == TOOL_ELL)  EllDraw(renderer, it.ell, view, it.ell.col);
				else if (it.kind == TOOL_POLY) PolyDraw(renderer, it.poly, view, it.poly.col);
				else                           StrokeCurve(renderer, it.curve, view, it.curve.col, -1.0f, !g_squareEnds);
			}
		}

		// 拖动中的色块：黄虚线框标出正在动的是哪一块（跟着偏移走）
		if (dragKind != 0)
		{
			float x0 = view.sx((float)(dragMinX + dragDX)) - 2.0f;
			float y0 = view.sy((float)(dragMinY + dragDY)) - 2.0f;
			float x1 = view.sx((float)(dragMaxX + dragDX)) + 2.0f;
			float y1 = view.sy((float)(dragMaxY + 1 + dragDY)) + 2.0f;
			SDL_SetRenderDrawColor(renderer, 255, 205, 80, 230);
			DashLine(renderer, x0, y0, x1, y0);
			DashLine(renderer, x1, y0, x1, y1);
			DashLine(renderer, x1, y1, x0, y1);
			DashLine(renderer, x0, y1, x0, y0);
		}

		// ---- 编辑辅助：三角描边 ----
		if (showEdges)
		{
			for (const Item& it : items)
			{
				if (it.kind != TOOL_TRI) continue;
				const Tri& t = it.tri;
				int lum = (int)(0.299f * t.col.r + 0.587f * t.col.g + 0.114f * t.col.b);
				if (lum > 140) SDL_SetRenderDrawColor(renderer, 18, 20, 26, 130);
				else           SDL_SetRenderDrawColor(renderer, 236, 242, 252, 110);

				float ax = view.sx(t.a.x), ay = view.sy(t.a.y);
				float bx = view.sx(t.b.x), by = view.sy(t.b.y);
				float cx = view.sx(t.c.x), cy = view.sy(t.c.y);
				SDL_RenderLine(renderer, ax, ay, bx, by);
				SDL_RenderLine(renderer, bx, by, cx, cy);
				SDL_RenderLine(renderer, cx, cy, ax, ay);
			}
		}

		SDL_SetRenderDrawColor(renderer, 120, 128, 142, 255);
		SDL_RenderRect(renderer, &canvas);

		// ---- 鼠标 ----
		float mx = 0.0f, my = 0.0f;
		SDL_GetMouseState(&mx, &my);
		float wmx = view.wx(mx), wmy = view.wy(my);
		bool inCanvas = (wmx >= 0.0f && wmx <= CANVAS_W && wmy >= 0.0f && wmy <= CANVAS_H);
		Pt cur{ std::roundf(wmx), std::roundf(wmy) };
		// 光标所在的「那一格」的屏幕中心：十字线、待定点标记都用它，保证和笔迹落点重合
		float pxCx = view.sx(cur.x + 0.5f), pxCy = view.sy(cur.y + 0.5f);
		// 画布坐标 -> 像素格中心：虚线预览、锚点小框也统一走这套，
		// 不然放大后虚线骑在格线上、笔迹压在格子里，看着就是「画前画后对不上」
		auto csx = [&](float x) { return view.sx(std::round(x) + 0.5f); };
		auto csy = [&](float y) { return view.sy(std::round(y) + 0.5f); };

		// ---- 待定点的实时预览 ----
		if (!pending.empty())
		{
			if (tool == TOOL_TRI)
			{
				if (inCanvas)
				{
					if (pending.size() == 2)
					{
						SDL_Color pre = curColor;
						pre.a = 70;
						FillTriVerts(renderer,
							SDL_FPoint{ csx(pending[0].x), csy(pending[0].y) },
							SDL_FPoint{ csx(pending[1].x), csy(pending[1].y) },
							SDL_FPoint{ pxCx, pxCy }, pre);
					}
					SDL_SetRenderDrawColor(renderer, 255, 190, 70, 200);
					SDL_RenderLine(renderer, csx(pending.back().x), csy(pending.back().y), pxCx, pxCy);
					if (pending.size() == 2)
						SDL_RenderLine(renderer, pxCx, pxCy, csx(pending[0].x), csy(pending[0].y));
				}
			}
			else if (tool == TOOL_LINE)
			{
				// 直线模式：起点已定，鼠标就是终点，画虚线 + 半透明预览
				if (inCanvas)
				{
					SDL_SetRenderDrawColor(renderer, 90, 200, 220, 150);
					DashLine(renderer, csx(pending[0].x), csy(pending[0].y), pxCx, pxCy);

					Curve pre = MakeLine(pending[0], cur, penW, curColor);
					SDL_Color pc = curColor;
					pc.a = 110;
					StrokeCurve(renderer, pre, view, pc, -1.0f, !g_squareEnds);   // 端头跟落件一致
				}
			}
			else if (tool == TOOL_RECT)
			{
				// 矩形：起点已定，鼠标是另一个角，虚线框 + 半透明实描预览
				if (inCanvas && !pending.empty())
				{
					Pt a = pending[0];
					float x0 = csx(a.x), y0 = csy(a.y);
					SDL_SetRenderDrawColor(renderer, 90, 200, 220, 150);
					DashLine(renderer, x0, y0, pxCx, y0);
					DashLine(renderer, pxCx, y0, pxCx, pxCy);
					DashLine(renderer, pxCx, pxCy, x0, pxCy);
					DashLine(renderer, x0, pxCy, x0, y0);

					RectS q{ a, Pt{ std::roundf(wmx), std::roundf(wmy) }, penW, curColor };
					SDL_Color pc = curColor;
					pc.a = 110;
					RectStroke(renderer, q, view, pc);
				}
			}
			else if (tool == TOOL_ELL)
			{
				// 圆 / 椭圆：外接框两角，虚线框 + 半透明实形预览（跟落件共用 EllFromCorners，画前画后一致）
				if (inCanvas && !pending.empty())
				{
					Ell e = EllFromCorners(pending[0], cur, penW, g_shapeFill, curColor);
					int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
					EllBox(e, bx0, by0, bx1, by1);
					float x0 = view.sx((float)bx0), y0 = view.sy((float)by0);
					float x1 = view.sx((float)bx1), y1 = view.sy((float)by1);
					SDL_SetRenderDrawColor(renderer, 90, 200, 220, 150);
					DashLine(renderer, x0, y0, x1, y0);
					DashLine(renderer, x1, y0, x1, y1);
					DashLine(renderer, x1, y1, x0, y1);
					DashLine(renderer, x0, y1, x0, y0);

					SDL_Color pc = curColor;
					pc.a = 110;
					EllDraw(renderer, e, view, pc);

					// 圆心小十字：拉椭圆时好判断中心落在哪一格
					float ccx = csx(e.c.x), ccy = csy(e.c.y);
					SDL_SetRenderDrawColor(renderer, 255, 190, 70, 220);
					SDL_RenderLine(renderer, ccx - 5, ccy, ccx + 5, ccy);
					SDL_RenderLine(renderer, ccx, ccy - 5, ccx, ccy + 5);
				}
			}
			else if (tool == TOOL_POLY)
			{
				// 正多边形：圆心 + 顶点，虚线标半径，再半透明预览整块（边数取当前 , . 值）
				if (inCanvas && !pending.empty())
				{
					Poly py = PolyFromCenter(pending[0], cur, penW, g_shapeFill, curColor);
					SDL_SetRenderDrawColor(renderer, 90, 200, 220, 150);
					DashLine(renderer, csx(pending[0].x), csy(pending[0].y), pxCx, pxCy);

					SDL_Color pc = curColor;
					pc.a = 110;
					PolyDraw(renderer, py, view, pc);

					// 半径端点打白框：这一格就是多边形的一个角
					SDL_SetRenderDrawColor(renderer, 236, 240, 252, 220);
					SDL_FRect q{ pxCx - 4, pxCy - 4, 8, 8 };
					SDL_RenderRect(renderer, &q);
				}
			}
			else if (tool == TOOL_FILL)
			{
				// 填充模式没有预览几何
			}
			else
			{
				std::vector<Pt> poly = pending;
				if (inCanvas && poly.size() < 4) poly.push_back(cur);

				SDL_SetRenderDrawColor(renderer, 90, 200, 220, 150);
				for (size_t i = 0; i + 1 < poly.size(); ++i)
					DashLine(renderer, csx(poly[i].x), csy(poly[i].y),
						csx(poly[i + 1].x), csy(poly[i + 1].y));

				if (inCanvas && pending.size() == 3)
				{
					Curve pre{ pending[0], pending[1], pending[2], cur, penW, curColor };
					SDL_Color pc = curColor;
					pc.a = 110;
					StrokeCurve(renderer, pre, view, pc, -1.0f, !g_squareEnds);
				}

				// 锚点（起点/终点）白框，控制柄（C1/C2）青框
				int idx = 0;
				for (const Pt& p : poly)
				{
					float x = csx(p.x), y = csy(p.y);
					bool anchor = (idx == 0 || idx == 3);
					SDL_SetRenderDrawColor(renderer, anchor ? 236 : 90, anchor ? 240 : 200, anchor ? 252 : 220, 220);
					SDL_FRect q{ x - 4, y - 4, 8, 8 };
					SDL_RenderRect(renderer, &q);
					++idx;
				}
			}
		}

		// 待定点标记：画在「那一格像素的中心」，跟笔迹落点重合
		SDL_SetRenderDrawColor(renderer, 255, 190, 70, 255);
		for (const Pt& p : pending)
		{
			float x = view.sx(std::floor(p.x) + 0.5f), y = view.sy(std::floor(p.y) + 0.5f);
			SDL_RenderLine(renderer, x - 7, y, x + 7, y);
			SDL_RenderLine(renderer, x, y - 7, x, y + 7);
		}

		// 填充模式：光标处点一个「油漆桶落点」小方框
		if (tool == TOOL_FILL && inCanvas)
		{
			SDL_SetRenderDrawColor(renderer, 255, 190, 70, 210);
			SDL_FRect q{ pxCx - 6, pxCy - 6, 12, 12 };
			SDL_RenderRect(renderer, &q);
		}

		// 鼠标十字线：走像素中心，别再骑在格线上
		if (inCanvas)
		{
			SDL_SetRenderDrawColor(renderer, 90, 150, 255, 120);
			SDL_RenderLine(renderer, view.sx(0), pxCy, view.sx(CANVAS_W), pxCy);
			SDL_RenderLine(renderer, pxCx, view.sy(0), pxCx, view.sy(CANVAS_H));
		}

		// 橡皮笔刷预览：方框就是会擦掉的格子范围（跟 eraseDab 同一套取整）
		if (tool == TOOL_ERASE && inCanvas)
		{
			int bw = (std::max)(1, (int)std::lround(penW));
			int bx = (int)std::floor(cur.x + 0.5f) - bw / 2;
			int by = (int)std::floor(cur.y + 0.5f) - bw / 2;
			SDL_FRect br{ view.sx((float)bx), view.sy((float)by), bw * view.scale, bw * view.scale };
			SDL_SetRenderDrawColor(renderer, 255, 255, 255, 220);
			SDL_RenderRect(renderer, &br);
			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 140);
			SDL_FRect br2{ br.x - 1, br.y - 1, br.w + 2, br.h + 2 };
			SDL_RenderRect(renderer, &br2);
		}

		// ---- 保存按钮 ----
		bool hover = (mx >= btnRect.x && mx <= btnRect.x + btnRect.w && my >= btnRect.y && my <= btnRect.y + btnRect.h);
		SDL_SetRenderDrawColor(renderer, hover ? 70 : 54, hover ? 130 : 96, hover ? 210 : 150, 255);
		SDL_RenderFillRect(renderer, &btnRect);
		SDL_SetRenderDrawColor(renderer, 120, 170, 235, 255);
		SDL_RenderRect(renderer, &btnRect);
		tSave.draw(renderer, btnRect.x + 14, btnRect.y + (bh - (float)th) * 0.5f);

		// ---- 色板按钮 ----
		bool hovPal = (mx >= palBtn.x && mx <= palBtn.x + palBtn.w && my >= palBtn.y && my <= palBtn.y + palBtn.h);
		if (showPal)      SDL_SetRenderDrawColor(renderer, 60, 118, 190, 255);
		else if (hovPal)  SDL_SetRenderDrawColor(renderer, 58, 84, 128, 255);
		else              SDL_SetRenderDrawColor(renderer, 46, 50, 60, 255);
		SDL_RenderFillRect(renderer, &palBtn);
		SDL_SetRenderDrawColor(renderer, showPal ? 150 : 96, showPal ? 200 : 104, showPal ? 255 : 120, 255);
		SDL_RenderRect(renderer, &palBtn);
		tPalBtn.draw(renderer, palBtn.x + 13, palBtn.y + (bh - 20.0f) * 0.5f);

		// ---- 载入画布按钮 ----
		bool hovCv = (mx >= canvasBtn.x && mx <= canvasBtn.x + canvasBtn.w && my >= canvasBtn.y && my <= canvasBtn.y + canvasBtn.h);
		bool hasCanvas = (!items.empty() && items[0].kind == TOOL_PIX && items[0].px == 0 && items[0].py == 0);
		if (hovCv)        SDL_SetRenderDrawColor(renderer, 58, 84, 128, 255);
		else if (hasCanvas) SDL_SetRenderDrawColor(renderer, 60, 78, 58, 255);   // 底图已载入时偏绿，一眼看出状态
		else              SDL_SetRenderDrawColor(renderer, 46, 50, 60, 255);
		SDL_RenderFillRect(renderer, &canvasBtn);
		SDL_SetRenderDrawColor(renderer, 96, hasCanvas ? 190 : 104, hasCanvas ? 120 : 120, 255);
		SDL_RenderRect(renderer, &canvasBtn);
		tCanvasBtn.draw(renderer, canvasBtn.x + 13, canvasBtn.y + (bh - 20.0f) * 0.5f);

		// ---- 载入图按钮 ----
		bool hovImg = (mx >= imgBtn.x && mx <= imgBtn.x + imgBtn.w && my >= imgBtn.y && my <= imgBtn.y + imgBtn.h);
		if (g_refTex)     SDL_SetRenderDrawColor(renderer, 46, 92, 74, 255);   // 有图时偏绿，一眼看出状态
		else if (hovImg)  SDL_SetRenderDrawColor(renderer, 58, 84, 128, 255);
		else              SDL_SetRenderDrawColor(renderer, 46, 50, 60, 255);
		SDL_RenderFillRect(renderer, &imgBtn);
		SDL_SetRenderDrawColor(renderer, g_refTex ? 120 : 96, g_refTex ? 200 : 104, g_refTex ? 150 : 120, 255);
		SDL_RenderRect(renderer, &imgBtn);
		tImgBtn.draw(renderer, imgBtn.x + 13, imgBtn.y + (bh - 20.0f) * 0.5f);

		// ---- 顶栏 8 个快选格 ----
		for (int i = 0; i < 8; ++i)
		{
			SDL_SetRenderDrawColor(renderer, PALETTE[i].r, PALETTE[i].g, PALETTE[i].b, 255);
			SDL_RenderFillRect(renderer, &swRect[i]);
			if (colorFromSlot && i == colorIdx)
			{
				SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
				SDL_FRect o{ swRect[i].x - 2, swRect[i].y - 2, swRect[i].w + 4, swRect[i].h + 4 };
				SDL_RenderRect(renderer, &o);
			}
			else
			{
				SDL_SetRenderDrawColor(renderer, 70, 74, 84, 255);
				SDL_RenderRect(renderer, &swRect[i]);
			}
		}

		// ---- 36 色弹板（P）----
		if (showPal)
		{
			SDL_SetRenderDrawColor(renderer, 22, 24, 29, 242);
			SDL_RenderFillRect(renderer, &palBox);
			SDL_SetRenderDrawColor(renderer, 96, 104, 120, 255);
			SDL_RenderRect(renderer, &palBox);

			char hdr[96];
			snprintf(hdr, sizeof(hdr), "色板  #%02X%02X%02X   P 关闭",
				curColor.r, curColor.g, curColor.b);
			tPalTitle.set(renderer, fontSm, hdr, SDL_Color{ 176, 182, 196, 255 });
			tPalTitle.draw(renderer, palBox.x + 12, palBox.y + 8);

			// --- 色环（72 段三角扇，外圈=全饱和全亮）---
			{
				const int SEG = 72;
				std::vector<SDL_Vertex> rv;
				rv.reserve(SEG * 6);
				auto V = [&](float ang, float rad, SDL_FColor c)
				{
					SDL_Vertex v;
					v.position = SDL_FPoint{ pickC.x + std::cos(ang) * rad, pickC.y + std::sin(ang) * rad };
					v.color = c;
					v.tex_coord = SDL_FPoint{ 0, 0 };
					rv.push_back(v);
				};
				for (int i = 0; i < SEG; ++i)
				{
					float a0 = 6.2831853f * (float)i / SEG;
					float a1 = 6.2831853f * (float)(i + 1) / SEG;
					SDL_FColor c0 = ColF(HsvToRgb(1.0f - (float)i / SEG, 1.0f, 1.0f));
					SDL_FColor c1 = ColF(HsvToRgb(1.0f - (float)(i + 1) / SEG, 1.0f, 1.0f));
					V(a0, pickR0, c0); V(a0, pickR1, c0); V(a1, pickR1, c1);
					V(a0, pickR0, c0); V(a1, pickR1, c1); V(a1, pickR0, c1);
				}
				SDL_RenderGeometry(renderer, nullptr, rv.data(), (int)rv.size(), nullptr, 0);
			}

			// --- 内方块：横向 S、纵向 V（上亮下暗）---
			{
				const int GS = 12;
				std::vector<SDL_Vertex> sv;
				sv.reserve(GS * GS * 6);
				for (int j = 0; j < GS; ++j)
				{
					for (int i = 0; i < GS; ++i)
					{
						float u0 = (float)i / GS, u1 = (float)(i + 1) / GS;
						float v0 = 1.0f - (float)j / GS, v1 = 1.0f - (float)(j + 1) / GS;
						float x0 = pickSq.x + u0 * pickSq.w, x1 = pickSq.x + u1 * pickSq.w;
						float y0 = pickSq.y + (float)j * pickSq.h / GS, y1 = pickSq.y + (float)(j + 1) * pickSq.h / GS;
						SDL_FColor c00 = ColF(HsvToRgb(hue, u0, v0)), c10 = ColF(HsvToRgb(hue, u1, v0));
						SDL_FColor c11 = ColF(HsvToRgb(hue, u1, v1)), c01 = ColF(HsvToRgb(hue, u0, v1));
						auto V = [&](float x, float y, SDL_FColor c)
						{
							SDL_Vertex v;
							v.position = SDL_FPoint{ x, y };
							v.color = c;
							v.tex_coord = SDL_FPoint{ 0, 0 };
							sv.push_back(v);
						};
						V(x0, y0, c00); V(x1, y0, c10); V(x1, y1, c11);
						V(x0, y0, c00); V(x1, y1, c11); V(x0, y1, c01);
					}
				}
				SDL_RenderGeometry(renderer, nullptr, sv.data(), (int)sv.size(), nullptr, 0);
			}

			// --- 两个小标记：色环上的角度、方块里的 S/V 位置 ---
			// 取色器标记点：角度按 hue 反推（与上面的逆时针对应）
			{
				float a = -hue * 6.2831853f;
				float rm = (pickR0 + pickR1) * 0.5f;
				float rx = pickC.x + std::cos(a) * rm, ry = pickC.y + std::sin(a) * rm;
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
				SDL_FRect r1{ rx - 6, ry - 6, 12, 12 }; SDL_RenderRect(renderer, &r1);
				SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
				SDL_FRect r2{ rx - 4.5f, ry - 4.5f, 9, 9 }; SDL_RenderRect(renderer, &r2);

				float sx2 = pickSq.x + sat * pickSq.w;
				float sy2 = pickSq.y + (1.0f - val) * pickSq.h;
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
				SDL_FRect s1{ sx2 - 5, sy2 - 5, 10, 10 }; SDL_RenderRect(renderer, &s1);
				SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
				SDL_FRect s2{ sx2 - 4, sy2 - 4, 8, 8 }; SDL_RenderRect(renderer, &s2);
			}

			// 当前色小样，贴在表头右边
			SDL_SetRenderDrawColor(renderer, curColor.r, curColor.g, curColor.b, 255);
			SDL_FRect chip{ palBox.x + palBox.w - 12 - 20, palBox.y + 7, 20, 14 };
			SDL_RenderFillRect(renderer, &chip);
			SDL_SetRenderDrawColor(renderer, 210, 214, 224, 255);
			SDL_RenderRect(renderer, &chip);

			for (int i = 0; i < PAL_N; ++i)
			{
				SDL_SetRenderDrawColor(renderer, PALETTE[i].r, PALETTE[i].g, PALETTE[i].b, 255);
				SDL_RenderFillRect(renderer, &palRect[i]);
				bool sel = (colorFromSlot && i == colorIdx);
				bool hov = (mx >= palRect[i].x && mx <= palRect[i].x + palRect[i].w &&
				            my >= palRect[i].y && my <= palRect[i].y + palRect[i].h);
				if (sel)
				{
					SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
					SDL_FRect o{ palRect[i].x - 2, palRect[i].y - 2, palRect[i].w + 4, palRect[i].h + 4 };
					SDL_RenderRect(renderer, &o);
				}
				else if (hov)
				{
					SDL_SetRenderDrawColor(renderer, 205, 218, 242, 230);
					SDL_RenderRect(renderer, &palRect[i]);
				}
				else
				{
					SDL_SetRenderDrawColor(renderer, 46, 50, 58, 255);
					SDL_RenderRect(renderer, &palRect[i]);
				}
			}
		}

		// ---- 提示条 ----
		{
			const char* longTri = "左键点 3 下成三角  ·  L 直线  B 曲线  F 填充  ·  1-8 选色  ·  滚轮缩放  ·  右键拖 平移  ·  F12 存图";
			const char* shortTri = "左键 3 点成三角 · L 直线 B 曲线 F 填充 · 滚轮缩放";
			const char* longCur = "左键点 4 下成曲线（起点 控制1 控制2 终点）  ·  [ ] 粗细  ·  F 填充  ·  P 色板  ·  滚轮缩放";
			const char* shortCur = "左键 4 点成曲线 · [ ] 粗细 · F 填充 · 滚轮缩放";
			const char* longLine = "左键点 2 下成直线  ·  [ ] 粗细  ·  F 填充  ·  P 色板  ·  T 三角  B 曲线  ·  滚轮缩放";
			const char* shortLine = "左键 2 点成直线 · [ ] 粗细 · F 填充 · 滚轮缩放";
			const char* longFill = "填充：左键点闭合区域内部灌色（线是墙）  ·  D 矩形  ·  M 移动  ·  再点同一块可改色  ·  Ctrl+Z 撤销";
			const char* shortFill = "左键点区域内部灌色 · D 矩形 · M 移动 · Ctrl+Z 撤销";
			const char* longRect = "矩形：左键点对角两点  ·  框内的空白可以 F 填充  ·  [ ] 粗细  ·  M 移动色块  ·  滚轮缩放";
			const char* shortRect = "左键点对角两点成矩形 · F 填充 · M 移动 · 滚轮缩放";
			const char* longMove = "移动：矩形框里拖 = 搬走框内所有像素，框外拖 = 搬填充块 / 三角块 / 圆 / 多边形（整数格平移）  ·  D 矩形  ·  F 填充  ·  Ctrl+Z 撤销";
			const char* shortMove = "左键按住色块拖动 · D 矩形 · F 填充 · Ctrl+Z 撤销";
			const char* longErase = "橡皮：左键按住擦，笔刷是正方形、边长 = 当前粗细  ·  [ ] 调大小  ·  Ctrl+Z 撤销一笔";
			const char* shortErase = "左键按住擦 · [ ] 调大小 · Ctrl+Z 撤销";
			const char* longEll = "圆/椭圆：左键点外接框两角  ·  A 切实心/空心（空心用当前粗细描边）  ·  S 锁正圆  ·  M 移动  ·  Ctrl+Z 撤销";
			const char* shortEll = "点外接框两角成圆 · A 实心/空心 · S 正圆";
			const char* longPoly = "正多边形：左键点圆心、再点一个顶点  ·  , . 调边数（标题栏显示当前边数）  ·  A 实心/空心  ·  M 移动  ·  Ctrl+Z 撤销";
			const char* shortPoly = "点圆心+顶点成多边形 · , . 边数 · A 实心/空心";
			float hintX = imgBtn.x + imgBtn.w + 14.0f;
			float avail = swRect[0].x - hintX - 12.0f;
			int hw = 0, hh = 0;
			if (fontSm) TTF_GetStringSize(fontSm, longMove, 0, &hw, &hh);
			bool longFits = (float)hw <= avail;
			const char* hint = (tool == TOOL_TRI) ? (longFits ? longTri : shortTri)
				: (tool == TOOL_LINE ? (longFits ? longLine : shortLine)
				: (tool == TOOL_FILL ? (longFits ? longFill : shortFill)
				: (tool == TOOL_RECT ? (longFits ? longRect : shortRect)
				: (tool == TOOL_ELL ? (longFits ? longEll : shortEll)
				: (tool == TOOL_POLY ? (longFits ? longPoly : shortPoly)
				: (tool == TOOL_MOVE ? (longFits ? longMove : shortMove)
				: (tool == TOOL_ERASE ? (longFits ? longErase : shortErase)
				: (longFits ? longCur : shortCur))))))));
			tHint.set(renderer, fontSm, hint, SDL_Color{ 150, 156, 168, 255 });
			tHint.draw(renderer, hintX, 21.0f);
		}

		// ---- toast ----
		if (!toast.empty() && SDL_GetTicks() < toastUntil)
		{
			tToast.set(renderer, font, toast, SDL_Color{ 255, 255, 255, 255 });
			float tw2 = 0.0f, th2 = 0.0f;
			if (tToast.tex) SDL_GetTextureSize(tToast.tex, &tw2, &th2);
			SDL_FRect box{ (ww - tw2) * 0.5f - 18, (float)wh - 64, tw2 + 36, th2 + 18 };
			SDL_SetRenderDrawColor(renderer, 30, 34, 40, 230);
			SDL_RenderFillRect(renderer, &box);
			SDL_SetRenderDrawColor(renderer, 120, 200, 140, 255);
			SDL_RenderRect(renderer, &box);
			tToast.draw(renderer, box.x + 18, box.y + 9);
		}

		SDL_RenderPresent(renderer);

		int nTri = 0, nLine = 0, nCur = 0, nFill = 0, nRect = 0, nEll = 0, nPoly = 0;
		for (const Item& it : items)
		{
			if (it.kind == TOOL_TRI) ++nTri;
			else if (it.kind == TOOL_LINE) ++nLine;
			else if (it.kind == TOOL_FILL) ++nFill;
			else if (it.kind == TOOL_RECT) ++nRect;
			else if (it.kind == TOOL_ELL) ++nEll;
			else if (it.kind == TOOL_POLY) ++nPoly;
			else if (it.kind != TOOL_PIX) ++nCur;   // 像素块不算曲线件，别把底图数进去
		}

		int needNow = (tool == TOOL_TRI) ? 3
			: ((tool == TOOL_LINE || tool == TOOL_RECT || tool == TOOL_ELL || tool == TOOL_POLY) ? 2
			: (tool == TOOL_FILL || tool == TOOL_MOVE ? 0 : 4));
		// 圆 / 多边形工具下多带一个状态：实心还是空心；多边形再带边数
		char shapeBuf[96] = {};
		if (tool == TOOL_ELL || tool == TOOL_POLY)
			snprintf(shapeBuf, sizeof(shapeBuf), "  %s%s%s  |",
				g_shapeFill ? "实心" : "空心",
				(tool == TOOL_ELL) ? (g_circleUniform ? " 正圆" : "") : "",
				(tool == TOOL_POLY) ? (" " + std::to_string(g_polySides) + " 边").c_str() : "");
		snprintf(titleBuf, sizeof(titleBuf),
			"Scanf  |  (%d, %d) %s  |  %s 宽 %.0f 端头%s%s  缩放 %.2fx  |  三角 %d 直线 %d 曲线 %d 矩形 %d 圆 %d 多边形 %d 填充 %d  待定 %zu/%d  |  色 #%02X%02X%02X",
			(int)cur.x, (int)cur.y, inCanvas ? "画布内" : "画布外",
			ToolName(tool), penW, g_squareEnds ? "方" : "圆", shapeBuf,
			view.zoom,
			nTri, nLine, nCur, nRect, nEll, nPoly, nFill, pending.size(), needNow,
			curColor.r, curColor.g, curColor.b);
		if (strcmp(titleBuf, lastTitle) != 0)
		{
			SDL_SetWindowTitle(window, titleBuf);
			memcpy(lastTitle, titleBuf, sizeof(titleBuf));
		}
	}

	PaletteSave();          // 退出前再落一次盘，兜住所有改动
	Log("[Scanf] 退出。\n");
	tSave.release(); tHint.release(); tToast.release();
	tPalTitle.release(); tPalBtn.release(); tImgBtn.release();
	if (g_refTex) { SDL_DestroyTexture(g_refTex); g_refTex = nullptr; }
	if (font) TTF_CloseFont(font);
	if (fontSm) TTF_CloseFont(fontSm);
	if (target) SDL_DestroyTexture(target);
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	TTF_Quit();
	SDL_Quit();
	return 0;
}
