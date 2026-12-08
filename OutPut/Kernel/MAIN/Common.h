#pragma once
// ============================================================================
// Common.h —— 引擎的"公共头"：几乎所有 TU（Luce / Start_Game / Scanf）都从它起步
//
// 这个文件不是"工具函数集合"，而是整个渲染器的地基。阅读顺序建议按下面的分区走：
//
//   §1 cbuffer 结构体         ConstantBuffer（VS，512B）/ PsConstants（FS）——
//                             字段顺序 == HLSL cbuffer 顺序，改这里必须同步改 vertex.hlsl
//   §2 数据模型               ModelInstance（一次绘制）/ Vertex（一个顶点）
//   §3 相机 + 输入            g_camPos / g_yaw / g_pitch 一组 inline 全局；
//                             HandleMouseEvent / HandleKeyEvent 是唯一的输入入口
//   §4 几何上传              CreateAndUploadVertexBuffer / IndexBuffer
//   §5 每帧常量              BuildFrameConstants（MVP）/ PushFragmentConstants（光照材质）
//   §6 着色器装载 + 图形管线  Load*Shader / Create*Pipeline（主 / 描边 / spa / 阴影）
//   §7 纹理与 RenderTarget    EnsureDepthTexture / EnsureShadowTexture / LoadIMAGE（含全部程序化贴图）
//   §8 主渲染帧              RenderFrame —— shadow pass → 主 pass（背景 → 描边壳 → 本体 → UI）
//
// 几条贯穿全文件的约定，先记住能省很多事：
//   * 一切"开关"都走环境变量（CUTEKALI_NPR / CUTEKALI_VOLFOG / CUTEKALI_SDFFINAL …），
//     且一律在**启动时**读一次（包在 static lambda 里），运行期改不了 —— 想 A/B 只能重启。
//   * 一切"调试通道"都不写盘、不改默认值，只在本次进程内有效（g_nprHotOn 这类）。
//   * 所有可能为空的 GPU 资源（贴图 / 缓冲）在绑定前都必须判空：
//     D3D12 绑空描述符不是"画不出来"，是直接崩或者 PSO 创建失败。
//   * push constant 块按 256 字节对齐（SDL_GPU 后端槽位步长），所以 ConstantBuffer 补齐到 512B。
// ============================================================================

// 抑制 stb_image / CRT 的 getenv、dupenv_s 等不安全警告
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef EMPTYPOINTER
#define EMPTYPOINTER nullptr
#endif
#ifndef CONSTANT
#define CONSTANT constexpr
#endif
#include <vector>
#include <string>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <algorithm>
#include <map>
#include "../../Kernel/FrameWork/SDL3/SDL.h"
#include "../../Kernel/FrameWork/SDL3/SDL_gpu.h"



#include "rtw_stb_image.hpp"
#include <DirectXMath.h>

// ========== cbuffer 结构体：字段顺序 = HLSL cbuffer 顺序 ==========
struct alignas(16) ConstantBuffer
{
    DirectX::XMFLOAT4X4 model;      
    DirectX::XMFLOAT4X4 view;
    DirectX::XMFLOAT4X4 proj;
    DirectX::XMFLOAT4X4 modelInvTrans;
    // 描边 pass 专用：x/y = 每像素对应的 NDC 偏移量（2*线宽/屏幕宽, 2*线宽/屏幕高），z = 方位序号，w 留空。
    // 主 pass / 阴影 pass 都填 0，不用它的着色器拿到的就是 0，不会影响原有行为
    DirectX::XMFLOAT4 xExtra;

    // 风摆参数（只给高草丛这类植物面片用）：x = 累计时间(秒), y = 尖端最大摆幅(世界单位),
    // z = 摆动角速度, w = 风向角(弧度)。y = 0 表示这个实例不摆，其余几何拿到的全是 0，行为不变。
    DirectX::XMFLOAT4 xWind;

    // ⚠ D3D12 的 push constant 块必须按 256 字节对齐（SDL_GPU 后端的槽位步长就是 256）：
    // 结构一旦跨进下一个槽，同一 pass 里连续多次 push 就会互相踩踏
    // （表现：8 份描边副本全部拿到最后一次 push 的参数）。所以补齐到 512 字节。
    // 分件：枢轴（cell 归一化，v 向上）+ 本部件角度的 cos/sin（CPU 预算好，VS 不再调三角函数）
    DirectX::XMFLOAT4 pdPiv;
    // 分件：x = 1 表示这一块随角度旋转（标志位走 VS 自己的 space1，跨 stage 读会失败）
    DirectX::XMFLOAT4 pdAux;

    // 补齐用：4 个矩阵 = 256B，加 xExtra / xWind / pdPiv / pdAux 共 320B，
    // 再补 12 个 float4 = 192B → 512B，正好两个 256B 槽，绝不会跨槽被踩。
    // 这 12 个分量目前没人读，但**不能删**：删了结构就不是 512 了，push 的步长会崩。
    DirectX::XMFLOAT4 xPad[12];
};
/*
1. `model` 模型矩阵 —— 把物体从自身局部坐标放到世界坐标，也就是实例平移和旋转。
2. `view` 视图矩阵 —— 把世界坐标搬到相机坐标，即相机位置和朝向的逆变换。
3. `proj` 投影矩阵 —— 把相机坐标压成裁剪空间，决定透视或正交以及视野大小。
4. `modelInvTrans` 不是坐标变换，它是 `model` 的逆转置，专门用来变换法线；有非等比缩放时，法线不能直接乘 `model`，否则方向会歪

*/

// 片元阶段常量（PS cbuffer，D3D12 space3）：光源位置 / 颜色 / 相机位置 / 高光参数
struct alignas(16) PsConstants // ps 常量
{
    DirectX::XMFLOAT4 lightPos;    // xyz：点光源世界位置，w 留空
    DirectX::XMFLOAT4 lightColor;  // rgb：光源颜色，w 留空
    DirectX::XMFLOAT4 eyePos;      // xyz：相机世界位置（算视线方向 / 高光用）
    DirectX::XMFLOAT4 params;      // x=exposure 曝光, y=ambient 环境光, z=specular 高光强度, w=shininess 光泽度
    DirectX::XMFLOAT4 spotPos;    // xyz：聚光灯世界位置，w 留空
    DirectX::XMFLOAT4 spotDir;     // xyz：聚光灯朝向（灯→场景，已归一），w 留空
    DirectX::XMFLOAT4 spotCone;   // x=innerCos 内锥余弦, y=outerCos 外锥余弦, z=强度, w 留空
    DirectX::XMFLOAT4 parallax;  // x=视差缩放, 其余留空
    DirectX::XMFLOAT4X4 lightVP;  // 聚光灯视角 view*proj（世界→光源裁剪空间，阴影用）
    DirectX::XMFLOAT4 material;  // x=材质标志(0普通/1玻璃/2自发光), y=菲涅尔F0, z=玻璃底色强度, w=自发光强度
    DirectX::XMFLOAT4 pbr;     // x=粗糙度标量(乘贴图), y=金属度标量(乘贴图), z/w 留空
    DirectX::XMFLOAT4 fillLight; // xyz：补光方向(片元→灯, 已归一), w=强度

    // ---- 控制点探针（material 11）：平面上的基准控制点 + 相机仰角，投影在片元里做 ----
    // 坐标是平面坐标 p ∈ [-0.5, 0.5]^2（和探针方片 1:1）
    DirectX::XMFLOAT4 shape0;     // 脸方片：左上.xy / 右上.xy
    DirectX::XMFLOAT4 shape1;     // 脸方片：右下.xy / 左下.xy
    DirectX::XMFLOAT4 shape2;     // 眼三角顶点：左眼.xy / 右眼.xy
    DirectX::XMFLOAT4 shape3;     // 左眼底边：A.xy / B.xy
    DirectX::XMFLOAT4 shape4;     // 右眼底边：A.xy / B.xy
    DirectX::XMFLOAT4 probe;      // x=虚拟相机到平面的距离 D, y=sinφ, z=cosφ, w 留空
    // ---- 体积雾：x=启用(0/1), y=密度(每单位), z=灯光散射强度, w=高度衰减(每单位 y) ----
    // x=0 时片元走原来的「一次距离 lerp」，逐像素和加这个功能之前一致
    DirectX::XMFLOAT4 fog;
    // ---- 雾的环境散射色：rgb=场景环境色（线性，半球辐照度），w=散射强度 ----
    // 以前是死取 SKY_HORIZON×0.42，雾永远冷白；现在由 EnvAmbientColor() 从同一套天空渐变
    // 加草地反弹算半球平均，换场景只改这一个颜色，雾就跟着环境走。
    DirectX::XMFLOAT4 fogAmb;
    // ---- 灯色相掺入：x=掺入比例(0..1)，y=灯色度放大倍数，z/w 留空 ----
    // 受光处不再一律用环境色：按 x 掺入灯的色相（只借色相不借亮度），光柱就有暖调。
    DirectX::XMFLOAT4 fogLit;
    // ---- 三渲二 NPR 混合（material 9 角色）：x=启用(0/1)，y=环境下限，z/w 留空 ----
    // 环境照旧走 PBR，只有导入角色换成软 toon —— 混合发生在材质级。
    DirectX::XMFLOAT4 npr;
    // ---- ramp 图集档位：x=0 关（解析式）/1 行0~3（复刻，验通路）/2 行4~7（分区色相） ----
    // z = material 15 家族的变体号（0 石头 / 1 木头 / 2 陶 / 3 铁 / 4 树叶），其余材质为 0；w 留空
    DirectX::XMFLOAT4 npr2;
    // 分件（CUTEKALI_PD）：本部件的图集 UV 矩形 (u0, v0, du, dv)，由 json 的 rect 归一化得到（只给片元读）
    DirectX::XMFLOAT4 pdRect;
};

// 场景中一个模型实例：各自的世界变换参数，最终在 CPU 合成一份世界矩阵
struct ModelInstance
{
    DirectX::XMFLOAT3 position; // 世界平移
    float yaw;                  // 自身绕 Y 角（弧度）
    float pitch;                // 自身绕 X 角（弧度）
    float scale;                // 均匀缩放
    int shape;                   // 几何类型：0=草方块地面, 1=躯干+头, 2=左腿, 3=右腿, 4=左臂, 5=右臂, 6=眼睛
    int material;                // 材质：0=普通 Phong, 1=玻璃（菲涅尔+反射）, 2=自发光（只输出基础色）
    // 实例基础色：只有 material==15（实体块面道具）读它，其余材质忽略。
    // 放在最后，前面那些 {pos, yaw, pitch, scale, shape, material} 的位置初始化照样成立。
    DirectX::XMFLOAT3 tint{ 0.62f, 0.63f, 0.66f };  // 默认中性灰（石头）
    // material 15 家族内的变体：0=石头 1=木头 2=陶器 3=铁件 4=树叶。
    // 只切着色器里的参数表（台阶边界/暗亮色/高光/轮廓光），不新开材质 ID —— 见 vertex.hlsl 的 cNpr2.z。
    // 一棵树出两条实例：树干 1（木头）、叶团 4（树叶），除了 shape / tint / variant 之外字段必须完全相同。
    int variant{ 0 };
};

// C++ 顶点结构体（与 HLSL VSInput 一一对应）
struct Vertex
{
    float pos[3];     // xyz 局部坐标
    float normal[3];   // 局部法线
    float tangent[3]; // 局部切线（TBN 用）
    float uv[2];      // uv 贴图坐标
};

struct float2
{
    float x;
    float y;
};

struct Vec3
{
    float x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator-(const Vec3& b) const
    {
        return Vec3(x - b.x, y - b.y, z - b.z);
    }
};

// 叉乘，用来求面法线
inline Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return Vec3
    (
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

// 点积
inline float Dot(const Vec3& a, const Vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// 向量归一化
inline Vec3 Normalize(const Vec3 v)
{
    float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (len < 1e-6f) return Vec3(0, 0, 0);
    float inv = 1.0f / len;
    return Vec3(v.x * inv, v.y * inv, v.z * inv);
}

// CPU 侧图片像素（RGBA8，逐行从上到下）
struct ImageData
{
    std::vector<uint8_t> pixels;
    int width = 0;
    int height = 0;
    int channels = 0;
};



namespace EnGine
{
    // ========== 鼠标拖拽状态（inline 变量，头文件可被多个 TU 安全包含） ==========
    inline float g_yaw = 0.45f;      // 绕 Y 轴：左右拖动（初始偏转角，露出侧壁厚度）
    inline float g_pitch = 0.12f;    // 绕 X 轴：上下拖动
    inline bool  g_dragging = false;
    inline Sint32 g_lastX = 0, g_lastY = 0;

    // ========== 自由相机：位置 + yaw/pitch 朝向（不再是"绕原点转"的环绕相机） ==========
    // 相机有自己的世界坐标 g_camPos，视线方向由 yaw/pitch 决定，不再强行看向原点。
    // WASD / 滚轮沿"视线方向"平移（不是沿世界 z 轴），所以视角转了多少，走的方向就跟着转多少。
    inline DirectX::XMFLOAT3 g_camPos{ 0.0f, 0.0f, 0.0f };
    inline bool  g_camPosInit = false;
    inline DirectX::XMFLOAT3 g_camSpawnPos{ 0.0f, 0.0f, 0.0f };   // 出生点：光照支架的参考原点
    inline float g_cameraDistance = 5.0f;   // 仅用于启动时把相机摆到原环绕位置（之后它是走过的位置）

    inline CONSTANT float CAMERA_MOVE_SPEED  = 4.5f;   // WASD 平移速度（单位/秒，≈ 原版走路速度）
    inline CONSTANT float CAMERA_WHEEL_STEP  = 1.2f;   // 滚轮一格沿视线前进/后退多少单位
    // 世界水平边界：区块是流式生成的，理论上可以一直走；这里给一个很大的硬边界，
    // 只用于防止坐标溢出（方块坐标存的是 int16，上限 ±32767，3000 有充足余量）
    inline CONSTANT float CAMERA_WORLD_LIMIT = 3000.0f;
    inline CONSTANT float CAMERA_MAX_EYE_Y   = 80.0f;  // 抬头飞行的高度上限

    // WASD 的按住状态（W = 相机前进，S = 相机后退，A / D = 相机左右平移）
    inline bool g_keyCamForward = false;
    inline bool g_keyCamBack    = false;
    inline bool g_keyCamLeft    = false;
    inline bool g_keyCamRight   = false;

    // 点光源：球面坐标绕原点（右键拖拽环绕）
    inline float g_lightYaw = 2.606f;      // 绕 Y 角
    inline float g_lightPitch = 0.729f;    // 俯仰角
    inline float g_lightRadius = 2.99f;    // 光源到原点距离
    inline bool  g_lightDragging = false;
    inline CONSTANT float LIGHT_SPEED = 0.006f;
    inline CONSTANT float LIGHT_PITCH_LIMIT = 1.45f;

    // 聚光灯：固定在左上角，朝场景原点照射（锥形，不参与右键拖拽）
    inline const DirectX::XMFLOAT3 g_spotPosition = { -3.0f, 3.2f, -0.6f };
    inline const DirectX::XMFLOAT3 g_spotTarget   = { 0.0f, 0.0f, 0.0f };
    inline CONSTANT float SPOT_INNER_DEG  = 25.0f;  // 内锥半角（以内全亮）
    inline CONSTANT float SPOT_OUTER_DEG   = 42.0f; // 外锥半角（以外全暗）
    inline CONSTANT float SPOT_INTENSITY   = 1.0f;

    // 暗侧弱补光：方向光（无阴影、无距离衰减），从背阴的后上侧铺光，缩小明暗分界
    inline const DirectX::XMFLOAT3 g_fillDir   = { -0.55f, 0.55f, 0.75f };
    inline CONSTANT float FILL_INTENSITY     = 0.28f;
    inline CONSTANT float PARALLAX_SCALE    = 0.02f; // 视差位移缩放（掠射角过大时易飘，取小值）
    inline CONSTANT float PARALLAX_MAX_OFFSET = 0.06f; // 单像素 UV 偏移长度上限，防掠射角 UV 飘飞

    // 阴影贴图：光源视角深度图分辨率 / 视锥参数
    inline CONSTANT Uint32 SHADOW_MAP_SIZE = 1024;
    inline CONSTANT float SHADOW_LIGHT_FOV_DEG = 60.0f;
    inline CONSTANT float SHADOW_NEAR = 0.1f;
    inline CONSTANT float SHADOW_FAR = 20.0f;

    // MSAA 抗锯齿采样数：默认 4x，设备不支持时在 main 里回退到 2x / 1x
    inline SDL_GPUSampleCount g_msaaSamples = SDL_GPU_SAMPLECOUNT_4;

    // 曝光 / 环境光（键盘 PageUp / PageDown 调曝光）
    inline float g_exposure = 1.0f;
    inline float g_ambient = 0.80f;
    inline CONSTANT float EXPOSURE_SPEED = 0.1f;
    inline CONSTANT float MIN_EXPOSURE = 0.2f;
    inline CONSTANT float MAX_EXPOSURE = 3.0f;
    inline CONSTANT float SPECULAR_STRENGTH = 0.6f;  // Phong 高光强度
    inline CONSTANT float SHININESS = 32.0f;         // Phong 光泽度（越大高光越窄）
    inline CONSTANT float EMISSIVE_STRENGTH = 1.25f; // 自发光材质亮度倍数（乘基础色，1.0≈不发光的原色）

    inline CONSTANT float ROTATE_SPEED = 0.005f;  // 拖拽灵敏度
    inline CONSTANT float PITCH_LIMIT = 1.5f;     // 俯仰角上限，防止翻转
    // 相机俯仰：0 = 平视，正 = 低头看下方，负 = 抬头看天（自由相机，上下都要能看到）
    inline CONSTANT float CAMERA_PITCH_MIN = -1.40f;
    inline CONSTANT float CAMERA_PITCH_MAX = 1.40f;
    // 相机最低高度：草皮顶面在 y = -0.7，相机不能低于 -0.15，否则会钻进草方块里
    inline CONSTANT float CAMERA_MIN_EYE_Y = -0.15f;

    // ========== 自由相机的姿态与位置工具 ==========
    // 相机旋转基（yaw 绕 Y、pitch 绕 X）：视线方向和"上"方向都由它算
    inline DirectX::XMMATRIX CameraRotation()
    {
        return DirectX::XMMatrixRotationX(g_pitch) * DirectX::XMMatrixRotationY(g_yaw);
    }

    // 视线方向（世界空间单位向量）：相机本地 +Z 经姿态旋转得到
    inline DirectX::XMVECTOR CameraForward()
    {
        return DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(
            DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f), CameraRotation()));
    }

    // 位置约束：不钻到草皮下面、不飞出天空球
    inline void ClampCameraPos()
    {
        if (g_camPos.y < CAMERA_MIN_EYE_Y)  g_camPos.y = CAMERA_MIN_EYE_Y;
        if (g_camPos.y > CAMERA_MAX_EYE_Y)  g_camPos.y = CAMERA_MAX_EYE_Y;
        if (g_camPos.x >  CAMERA_WORLD_LIMIT) g_camPos.x =  CAMERA_WORLD_LIMIT;
        if (g_camPos.x < -CAMERA_WORLD_LIMIT) g_camPos.x = -CAMERA_WORLD_LIMIT;
        if (g_camPos.z >  CAMERA_WORLD_LIMIT) g_camPos.z =  CAMERA_WORLD_LIMIT;
        if (g_camPos.z < -CAMERA_WORLD_LIMIT) g_camPos.z = -CAMERA_WORLD_LIMIT;
    }

    // 首次调用时把相机摆到原来的环绕位置：eye = R(yaw, pitch) * (0, 0, -g_cameraDistance)
    // 这样改成自由相机后，第一帧画面和之前的环绕视角一模一样，不会"一开就跳一下"
    inline void EnsureCameraPos()
    {
        if (g_camPosInit) return;
        DirectX::XMVECTOR eye = DirectX::XMVector3TransformCoord(
        DirectX::XMVectorSet(0.0f, 0.0f, -g_cameraDistance, 1.0f), CameraRotation());
        DirectX::XMStoreFloat3(&g_camPos, eye);
        g_camSpawnPos = g_camPos;          // 记下出生点，光照支架以它为原点（出生时 anchor = 0）
        ClampCameraPos();   // 老版本每帧都把 eye 抬到 CAMERA_MIN_EYE_Y 以上，这里保持同一口径
        g_camPosInit = true;
    }

    // 光照支架：点光源 / 聚光灯 / 阴影视锥整体跟着相机水平平移（减掉出生点）。
    // 这样走到哪光照强弱都一样，不会"越走越暗"；而在出生点 anchor 恰好是 0，画面和以前完全一致。
    inline DirectX::XMFLOAT3 LightAnchor()
    {
        EnsureCameraPos();
        return DirectX::XMFLOAT3(g_camPos.x - g_camSpawnPos.x, 0.0f, g_camPos.z - g_camSpawnPos.z);
    }

    // 沿视线平移相机（前后方向各自独立，用于 WASD / 滚轮）
    // 只用 yaw 的水平方向：视线本身带俯仰角，直接沿视线走的话"后退"会一路把人抬上天
    // （出生点相机是微微低头的姿态，后退一步就升高一点）。上下高度交给 ＋ / －。
    inline void MoveCameraAlongView(float step)
    {
        EnsureCameraPos();
        const float yaw = g_yaw;
        DirectX::XMFLOAT3 f;
        f.x = std::sin(yaw);
        f.y = 0.0f;
        f.z = std::cos(yaw);
        g_camPos.x += f.x * step;
        g_camPos.y += f.y * step;
        g_camPos.z += f.z * step;
        ClampCameraPos();
    }

    // 沿视线"右方向"平移相机（WASD 的 A / D）：只取水平的右向量，跟前后移动同一口径
    inline void MoveCameraSide(float step)
    {
        EnsureCameraPos();
        const float yaw = g_yaw;
        // forward = (sin yaw, 0, cos yaw)  =>  right = (cos yaw, 0, -sin yaw)
        g_camPos.x += std::cos(yaw) * step;
        g_camPos.z += -std::sin(yaw) * step;
        ClampCameraPos();
    }

    // 调试用 NPR 热切换状态：中键 / N 键翻转（只在本次运行内有效，不写盘、不改默认值）。
    // 用途是同一帧、同一机位 A/B —— 相机固定在原点，靠环境变量只能重启进程，前后两帧对不齐，量不出暗部。
    // 走中键是因为 SendInput 的键盘事件到不了非前台窗口，而鼠标事件（拖拽）实测可靠。
    inline bool g_nprHotOn = false;

    // 鼠标消息总入口：左键拖 = 转视角，右键拖 = 绕原点转点光源，中键 = NPR 热切换，滚轮 = 沿视线前后推。
    // 只在 Window.cpp 的消息泵里转发 SDL_EVENT_*，本函数不做任何渲染相关的事，
    // 改的只有 g_yaw / g_pitch / g_camPos / g_light* 这几个全局，下一帧读它们。
    inline void HandleMouseEvent(const SDL_Event& e)
    {
        switch (e.type)
        {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_LEFT)
            {
                g_dragging = true;
                g_lastX = (Sint32)e.button.x;
                g_lastY = (Sint32)e.button.y;
            }
            else if (e.button.button == SDL_BUTTON_RIGHT)
            {
                g_lightDragging = true;
                g_lastX = (Sint32)e.button.x;
                g_lastY = (Sint32)e.button.y;
            }
            else if (e.button.button == SDL_BUTTON_MIDDLE)   // 调试：热切换 NPR
            {
                g_nprHotOn = !g_nprHotOn;
                SDL_Log("[npr] hot toggle = %d", g_nprHotOn ? 1 : 0);
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button == SDL_BUTTON_LEFT)
                g_dragging = false;
            else if (e.button.button == SDL_BUTTON_RIGHT)
                g_lightDragging = false;
            break;

        case SDL_EVENT_MOUSE_MOTION:
        {
            Sint32 dx = (Sint32)e.motion.x - g_lastX;
            Sint32 dy = (Sint32)e.motion.y - g_lastY;

            if (g_dragging)
            {
                g_yaw += (float)dx * ROTATE_SPEED;
                g_pitch += (float)dy * ROTATE_SPEED;

                // 自由相机：pitch 直接就是"低头/抬头"的角度，上下都要放开
                if (g_pitch > CAMERA_PITCH_MAX) g_pitch = CAMERA_PITCH_MAX;
                if (g_pitch < CAMERA_PITCH_MIN) g_pitch = CAMERA_PITCH_MIN;
            }
            else if (g_lightDragging)
            {
                // 右键拖拽：环绕拖动点光源
                g_lightYaw += (float)dx * LIGHT_SPEED;
                g_lightPitch += (float)dy * LIGHT_SPEED;

                if (g_lightPitch > LIGHT_PITCH_LIMIT) g_lightPitch = LIGHT_PITCH_LIMIT;
                if (g_lightPitch < -LIGHT_PITCH_LIMIT) g_lightPitch = -LIGHT_PITCH_LIMIT;
            }

            g_lastX = (Sint32)e.motion.x;
            g_lastY = (Sint32)e.motion.y;
        }
        break;

        case SDL_EVENT_MOUSE_WHEEL:
        {
            // 自由相机没有"环绕距离"了，滚轮改成沿视线前后推进（每格 CAMERA_WHEEL_STEP 个单位）
            float wheelY = e.wheel.y;
            if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wheelY = -wheelY;
            if (wheelY != 0.0f) MoveCameraAlongView(wheelY * CAMERA_WHEEL_STEP);
        }
        break;

        default:
            break;
        }
    }

    // ========== 方向键移动：驱动"模型"的世界位置与朝向 ==========
    // 约定（相机在 -Z 侧朝 +Z 看）：W = 向前（-Z，靠近镜头）、S = 向后（+Z）
    //                                D = 向右（+X）、A = 向左（-X）
    inline CONSTANT float MODEL_MOVE_SPEED = 0.9f;   // 每秒移动多少个单位（八重神子模型改动后放慢，减少脚底打滑）
    inline CONSTANT float MODEL_MOVE_LIMIT = 3.6f;   // 位移上限：地面 9×9，别走出草方块
    inline CONSTANT float MODEL_TURN_SPEED = 2.0f;   // ＋ / － 旋转速度（弧度/秒，约 115°/秒）

    // ========== CuteKali 帧图示例（Q / E 换格子）==========
    // 素材是 D:\\Evil Paper Man\frames\0..102.png（103 张带透明通道的帧图），离线拼成一张 8 列 × 13 行的图集
    // textures/luce_frames.png。原图一张没动、没删，游戏里只用这张拼好的图集。
    // 渲染上只有一块 material 14 的纸片：Q / E 改的只是"这一帧采样哪一格"，不换贴图、不重传显存。
    inline CONSTANT int   CUTEKALI_FRAME_COUNT = 103;      // 总帧数
    inline CONSTANT int   CUTEKALI_FRAME_COLS  = 8;        // 图集列数
    inline CONSTANT int   CUTEKALI_FRAME_ROWS  = 13;       // 图集行数（8×13 = 104 格，用掉 103 格）
    inline CONSTANT float CUTEKALI_FRAME_STEP  = 0.10f;    // 按住时每 100ms 切一张（约 10 张/秒，103 张走完约 10 秒）
    inline int   g_cuteKaliFrameIndex = 0;                 // 当前显示的帧号
    inline float g_cuteKaliFrameTimer = 0.0f;              // 距下一张还差多少秒
    inline int   g_cuteKaliFrameDir   = 0;                 // -1 = Q 按住（0→102→101…倒着切），+1 = E 按住（0→1→2…正着切），0 = 松开
    inline int   g_cuteKaliFrameHold  = 0;                 // 当前是否有一个换帧键正被按住（防止 Q/E 同时按互相打架）
    inline SDL_GPUTexture* g_cuteKaliFrameTexture = EMPTYPOINTER;   // 帧图集（3136×7644）

    // 帧号 → 图集格子：x,y = 格子左上角的 UV，z = 格宽，w = -格高（负号 = 竖着翻）。
    // 方片自己的 uv.y = 0 在脚底、1 在头顶，而贴图的 v 轴是"往下走"（图集第 0 行贴在上面），
    // 所以 v 方向要给负的步长，脚底才对到格子的下沿。不这么写整个人是倒立贴上去的（实测过）。
    inline DirectX::XMFLOAT4 CuteKaliFrameCell(int index)
    {
        if (index < 0) index = 0;
        if (index >= CUTEKALI_FRAME_COUNT) index = CUTEKALI_FRAME_COUNT - 1;
        const float cw = 1.0f / (float)CUTEKALI_FRAME_COLS;
        const float ch = 1.0f / (float)CUTEKALI_FRAME_ROWS;
        const int col = index % CUTEKALI_FRAME_COLS;
        const int row = index / CUTEKALI_FRAME_COLS;
        return DirectX::XMFLOAT4((float)col * cw, (float)(row + 1) * ch, cw, -ch);
    }

    // 按住 Q / E 时按固定节拍推进帧号；松开后 dir=0 直接返回，画面就停在松开那一刻的那一张。
    inline void UpdateCuteKaliFrame(float dt)
    {
        if (g_cuteKaliFrameDir == 0 || dt <= 0.0f) return;
        g_cuteKaliFrameTimer += dt;
        while (g_cuteKaliFrameTimer >= CUTEKALI_FRAME_STEP)
        {
            g_cuteKaliFrameTimer -= CUTEKALI_FRAME_STEP;
            g_cuteKaliFrameIndex = (g_cuteKaliFrameIndex + g_cuteKaliFrameDir + CUTEKALI_FRAME_COUNT) % CUTEKALI_FRAME_COUNT;
            // 逐帧日志默认关；排查"到底切了哪些张"时设环境变量 CUTEKALI_FRAME_LOG=1 打开
            static const bool frameLog = (std::getenv("CUTEKALI_FRAME_LOG") != nullptr);
            if (frameLog) SDL_Log("[frame] -> %d", g_cuteKaliFrameIndex);
        }
    }

    inline bool g_keyW = false;   // 四个按键的按下状态（按住持续移动）
    inline bool g_keyA = false;
    inline bool g_keyS = false;
    inline bool g_keyD = false;
    inline bool g_keyQ = false;   // － = 左转，＋ = 右转（原来绑 Q/E，已解绑）
    inline bool g_keyE = false;

    // 手柄按钮状态（SDL5::Gamepad 的回调写这里）：和键盘是"或"关系，谁按住都算走
    inline bool g_padForward = false;
    inline bool g_padBack    = false;
    inline bool g_padLeft    = false;
    inline bool g_padRight   = false;
    inline float g_modelOffsetX = 0.0f;  // 相对出生点的累计位移
    inline float g_modelOffsetZ = 0.0f;

    inline float g_modelYaw = 0.0f;      // 模型朝向（弧度，绕 Y，0 = 面朝 -Z 即镜头方向）


    // ========== 行走动画状态（方向键真的在走时才动，站住自动收势） ==========
    inline CONSTANT float WALK_PHASE_SPEED = 6.5f;   // 脚步相位推进速度（弧度/秒，约 1 步循环/秒）
    inline CONSTANT float WALK_FADE_SPEED  = 8.0f;   // 动画权重淡入淡出速度（1/秒）
    inline float g_walkPhase  = 0.0f;   // 脚步相位：sin() 同时驱动腿/臂摆幅
    inline float g_walkAmount = 0.0f;   // 动画权重：0 = 站定，1 = 正常行走

    // ========== 世界时间（整个世界里唯一的一只钟） ==========
    // 所有"会随时间变的东西"都只认这一个时钟：高草随风摆、史莱姆呼吸、走路相位、
    // 怪物扣血、CuteKali 回血，将来还有昼夜循环的光照/天色。它只在"世界在跑"的时候推进 ——
    // 游戏内齿轮面板（存档 / 读档）一开 = 时间暂停，上面这些全部定格，但渲染照常出帧。
    // 用 double 是为了长时间跑档不丢精度（float 在 10 万秒之后一步就只有 0.0078 秒了）。
    inline double g_worldTime   = 0.0;      // 世界时间（秒，从进入世界开始累加）
    inline bool   g_worldPaused = false;    // true = 时间停住（主循环每帧按面板状态刷新）
    inline CONSTANT double WORLD_DAY_SECONDS = 1200.0;   // 一个游戏日 = 1200 世界秒（20 分钟，跟 Minecraft 同节奏，昼夜一圈就用它）

    // 主循环每帧调一次：返回"这一帧世界走了多少秒"。暂停时返回 0，下游全部拿它当 dt 用，
    // 所以不需要在每个系统里各写一遍 if (暂停)。返回 0 时下面的东西自然一动不动：
    // UpdateCameraMove / UpdateModelMove / UpdateCuteKaliFrame / UpdateProbePitch、史莱姆呼吸、回血。
    inline float AdvanceWorldTime(float dtReal)
    {
        if (dtReal < 0.0f) dtReal = 0.0f;
        if (g_worldPaused) return 0.0f;
        g_worldTime += dtReal;
        return dtReal;
    }

    // 派生量：第几天（从 1 起）、当天进度 0..1、24 小时制钟点。
    // 昼夜渲染以后从这里取相位（0 = 午夜，0.5 = 正午），不用再存第二份时间。
    inline int   WorldDay()      { return 1 + (int)(g_worldTime / WORLD_DAY_SECONDS); }
    inline float WorldDayPhase() { return (float)((g_worldTime - (double)(WorldDay() - 1) * WORLD_DAY_SECONDS) / WORLD_DAY_SECONDS); }
    inline float WorldHour()     { return WorldDayPhase() * 24.0f; }

    // ========== 风（高草丛随风摆）：相位直接读世界时间，时间一停草就定住 ==========
    inline CONSTANT float WIND_SPEED    = 1.6f;    // 摆动角速度（弧度/秒，约 0.25 个来回/秒）
    inline CONSTANT float WIND_ANGLE    = 0.55f;   // 风向（弧度，约 31°，沿 +X 略偏 +Z）
    inline CONSTANT float WIND_SWAY_AMP = 0.22f;   // 草尖最大水平位移（世界单位，约 1/4 格）
    inline float g_windSeed = 0.0f;                 // 每局随机种子：让每次启动的草摆动序列都不一样
    inline float g_paperSector = 0.0f;               // 纸片人方向扇区：0 正 / 1 侧 / 2 背 / 3 侧镜像（每帧按实例算）
    inline float g_paperSectorOverride = -1.0f;      // 调试：>=0 时强制固定扇区；-1 = 跟随相机自动算

    // ===== 控制点探针（material 11）：仰角 φ 与扫描控制 =====
    // φ > 0 = 相机在下方往上看（仰视）。±24° 之内方片仍投成凸四边形，不会自交，也都能装进探针网格
    inline constexpr float PROBE_CAM_D     = 0.50f;    // 虚拟相机到平面的距离（平面单位）
    inline constexpr float PROBE_PITCH_MAX = 0.6109f;  // ±35°
    inline float g_probePitch    = 0.0f;               // 当前仰角（弧度）
    inline bool  g_keyProbeUp     = false;             // [ 键：往仰视方向抬
    inline bool  g_keyProbeDown   = false;             // ] 键：往俯视方向压
    inline float g_probeHold      = 0.0f;              // 手动调整后暂停自动扫描的剩余秒数

    inline void UpdateOrbitCam(float dt);              // 定义在下面（真相机俯仰）

    // 平面上的基准控制点（p ∈ [-0.5, 0.5]^2）：
    //   [0..3] 脸方片 左上 / 右上 / 右下 / 左下；[4..6] 左眼 顶点 / 底A / 底B；[7..9] 右眼
    inline const DirectX::XMFLOAT2 PROBE_PTS[10] =
    {
        { -0.170f,  0.200f }, {  0.170f,  0.200f }, {  0.155f, -0.200f }, { -0.155f, -0.200f },
        { -0.085f,  0.135f }, { -0.130f,  0.045f }, { -0.040f,  0.045f },
        {  0.085f,  0.135f }, {  0.040f,  0.045f }, {  0.130f,  0.045f },
    };

    // 每帧调用：按住 [ / ] 手动改仰角，松手 5 秒后回到自动慢扫（自己来回演一遍仰俯）
    inline void UpdateProbePitch(float dt)
    {
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;   // 卡帧时别一帧跨太远

        if (g_keyProbeUp || g_keyProbeDown)
        {
            g_probePitch += (g_keyProbeUp ? 0.55f : -0.55f) * dt;
            g_probeHold = 5.0f;
        }
        else if (g_probeHold > 0.0f)
        {
            g_probeHold -= dt;
            if (g_probeHold < 0.0f) g_probeHold = 0.0f;
        }
        else
        {
            g_probePitch = PROBE_PITCH_MAX * std::sin((float)g_worldTime * 1.1f);   // 自动慢扫（世界时间停住它就停）
        }

        if (g_probePitch >  PROBE_PITCH_MAX) g_probePitch =  PROBE_PITCH_MAX;
        if (g_probePitch < -PROBE_PITCH_MAX) g_probePitch = -PROBE_PITCH_MAX;

        UpdateOrbitCam(dt);   // 同一个 [ / ] 键：让真相机也俯仰（见下）
    }

    // ===== 真相机俯仰：把相机摆到以角色为心的圆弧上 =====
    // 之前 [ / ] 只改 g_probePitch（一个可视化参数），世界纹丝不动 —— 所谓"仰视"是片元反解造出来的。
    // 这里改成真的动相机：仰角 φ 一变，相机位置沿圆弧升降、朝向始终对准角色，
    // view 矩阵里就带着真实的 pitch，地面/草/天空/角色一起跟着变，透视完全由 model·view·proj 决定。
    inline bool  g_orbitOn  = false;
    inline float g_orbitPhi = 0.0f;                                        // >0 = 相机在下方往上仰视
    inline const DirectX::XMFLOAT3 ORBIT_TARGET{ -0.70f, 0.75f, 0.30f };   // 对着她的头部 —— 仰视要抬头看的就是这颗头
    inline CONSTANT float ORBIT_DIST = 1.90f;                              // 1.9 m：贴近才有真实仰角（远了只能平视）
    inline float g_orbitNx = 0.0f, g_orbitNz = 1.0f;                       // 水平方位（首次进入时按当前机位定）

    inline void UpdateOrbitCam(float dt)
    {
        // 首帧：把当前机位相对目标的水平方位记下来（之后只改高度，不绕着转）；
        // 同时允许用环境变量 CUTEKALI_ORBIT_PHI 直接钉一个仰角（截图自检用，正常玩不必设）
        static bool inited = false;
        if (!inited)
        {
            inited = true;
            float dx = g_camPos.x - ORBIT_TARGET.x, dz = g_camPos.z - ORBIT_TARGET.z;
            float len = std::sqrt(dx * dx + dz * dz);
            if (len < 1e-3f) { dx = 0.0f; dz = 1.0f; len = 1.0f; }
            g_orbitNx = dx / len;
            g_orbitNz = dz / len;
            const char* s = SDL_getenv("CUTEKALI_ORBIT_PHI");
            if (s && *s)
            {
                g_orbitPhi = (float)std::atof(s);
                g_orbitOn  = true;
            }
            // CUTEKALI_ORBIT_AZ：绝对水平方位角（度）。AZ=0 表示相机放在她正前方（+Z），
            // 90 表示相机挪到她的 +X 侧。只用于截图自检三视图切换，正常玩不必设。
            const char* az = SDL_getenv("CUTEKALI_ORBIT_AZ");
            if (az && *az)
            {
                const float a = (float)std::atof(az) * 3.14159265f / 180.0f;
                g_orbitNx = std::sin(a);   // 与 ViewSel 里的 atan2(ax, az) 完全同一套约定
                g_orbitNz = std::cos(a);
                g_orbitOn = true;
            }
        }

        // 自检：CUTEKALI_ORBIT_SWEEP=<度/秒> 让机位匀速绕角色水平转（可负数），用来验收切图迟滞。
        // 正常玩不必设；键鼠注入在这台机上不生效，只能靠这个模拟"人在绕着看"。
        {
            static float s_azAng = 0.0f;
            static bool  s_azInit = false;
            if (!s_azInit) { s_azInit = true; s_azAng = std::atan2(g_orbitNx, g_orbitNz); }
            const char* sw = SDL_getenv("CUTEKALI_ORBIT_SWEEP");
            if (sw && *sw)
            {
                s_azAng += (float)std::atof(sw) * 3.14159265f / 180.0f * dt;
                g_orbitNx = std::sin(s_azAng);
                g_orbitNz = std::cos(s_azAng);
                g_orbitOn = true;
            }
        }

        if (g_keyProbeUp || g_keyProbeDown)
        {
            g_orbitOn = true;
            g_orbitPhi += (g_keyProbeUp ? 1.0f : -1.0f) * 0.55f * dt;
            if (g_orbitPhi >  0.6109f) g_orbitPhi =  0.6109f;    // ±35°
            if (g_orbitPhi < -0.6109f) g_orbitPhi = -0.6109f;
        }
        // 一按方向键就把相机交还给玩家：环绕只管俯仰，不抢走路
        if (g_keyW || g_keyS || g_keyA || g_keyD) { g_orbitOn = false; return; }
        if (!g_orbitOn) return;

        float dh = ORBIT_DIST * std::cos(g_orbitPhi);
        float dv = ORBIT_DIST * std::sin(g_orbitPhi);
        g_camPos.x = ORBIT_TARGET.x + g_orbitNx * dh;
        g_camPos.z = ORBIT_TARGET.z + g_orbitNz * dh;
        g_camPos.y = ORBIT_TARGET.y - dv;                 // φ>0 → 相机沉到目标下方
        if (g_camPos.y < CAMERA_MIN_EYE_Y) g_camPos.y = CAMERA_MIN_EYE_Y;
        ClampCameraPos();
    }

    // 每帧调用：方向键推进位移 + ＋/－ 推进朝向（dt 单位秒）
    inline void UpdateModelMove(float dt)
    {
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;   // 卡帧时不要让一步跨太远

        // ---------- 1. 平移 ----------
        float dx = 0.0f, dz = 0.0f;
        if (g_keyW || g_padForward) dz -= 1.0f;   // 向前（朝镜头）
        if (g_keyS || g_padBack) dz += 1.0f;   // 向后
        if (g_keyD || g_padRight) dx += 1.0f;   // 向右
        if (g_keyA || g_padLeft) dx -= 1.0f;   // 向左

        // 斜向同时按两个键时归一化，避免斜着走比直走快 1.414 倍
        if (dx != 0.0f && dz != 0.0f)
        {
            const float k = 0.70710678f;
            dx *= k; dz *= k;
        }

        if (dx != 0.0f || dz != 0.0f)
        {
            g_modelOffsetX += dx * MODEL_MOVE_SPEED * dt;
            g_modelOffsetZ += dz * MODEL_MOVE_SPEED * dt;

            g_modelOffsetX = std::clamp(g_modelOffsetX, -MODEL_MOVE_LIMIT, MODEL_MOVE_LIMIT);
            g_modelOffsetZ = std::clamp(g_modelOffsetZ, -MODEL_MOVE_LIMIT, MODEL_MOVE_LIMIT);
        }

        // ---------- 2. 行走动画：有位移输入就淡入，松开淡出；相位只在权重非零时推进 ----------
        const bool walking = (dx != 0.0f || dz != 0.0f);
        const float walkTarget = walking ? 1.0f : 0.0f;
        g_walkAmount += (walkTarget - g_walkAmount) * std::min(1.0f, dt * WALK_FADE_SPEED);
        if (g_walkAmount < 0.001f) g_walkAmount = 0.0f;   // 收干净，避免残留微小抖动
        if (g_walkAmount > 1.000f) g_walkAmount = 1.0f;
        // W 往镜头走 → 步伐正向推进；S 往后退 → 步伐倒放（像倒退走路）
        const float walkDir = (dz < 0.0f) ? 1.0f : ((dz > 0.0f) ? -1.0f : ((dx != 0.0f) ? 1.0f : 0.0f));
        g_walkPhase += dt * WALK_PHASE_SPEED * g_walkAmount * walkDir;
        const float TWO_PI = 6.28318548f;
        while (g_walkPhase > TWO_PI) g_walkPhase -= TWO_PI;   // 相位收敛到 [0, 2π)
        while (g_walkPhase < 0.0f)   g_walkPhase += TWO_PI;

        // ---------- 3. 旋转（绕 Y 轴） ----------
        float turn = 0.0f;
        if (g_keyQ) turn += 1.0f;   // 左转：yaw 增大（-Z 方向朝 -X 偏）
        if (g_keyE) turn -= 1.0f;   // 右转
        if (turn != 0.0f)
        {
            g_modelYaw += turn * MODEL_TURN_SPEED * dt;
            // 收到 [-π, π]，避免长时间转下去数字无限增大
            const float PI = 3.14159265f;
            while (g_modelYaw > PI)  g_modelYaw -= 2.0f * PI;
            while (g_modelYaw < -PI) g_modelYaw += 2.0f * PI;
        }
    }

    // 每帧调用：WASD 沿"视线方向"平移相机（W/S 前进后退、A/D 左右平移，dt 单位秒）
    // 注意走的方向是视线方向、不是世界 -Z：视角转过多少，前进方向就跟着转多少
    inline void UpdateCameraMove(float dt)
    {
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;   // 卡帧时不要让一帧跨太远

        float fwd = 0.0f, side = 0.0f;
        if (g_keyCamForward) fwd += 1.0f;
        if (g_keyCamBack)    fwd -= 1.0f;
        if (g_keyCamRight)   side += 1.0f;
        if (g_keyCamLeft)    side -= 1.0f;
        if (fwd == 0.0f && side == 0.0f) return;

        // 斜着走（W+A）不该比直走快，按向量长度归一
        const float len = std::sqrt(fwd * fwd + side * side);
        const float step = CAMERA_MOVE_SPEED * dt;
        if (fwd  != 0.0f) MoveCameraAlongView(fwd  / len * step);
        if (side != 0.0f) MoveCameraSide     (side / len * step);
    }

    // ===== 可改键：设置页（Window.cpp）会改写这几项，HandleKeyEvent 立刻按新键判定 =====
    // 用 scancode（物理键位）而不是 keycode，输入法 / 键盘布局换了也还是同一个位置
    // 默认绑"小方向键"：角色（八重神子）走位；相机那组 WASD 固定不开放改键
    inline SDL_Scancode g_bindForward = SDL_SCANCODE_UP;     // 前进 → g_keyW
    inline SDL_Scancode g_bindBack    = SDL_SCANCODE_DOWN;   // 后退 → g_keyS
    inline SDL_Scancode g_bindLeft    = SDL_SCANCODE_LEFT;   // 左移 → g_keyA
    inline SDL_Scancode g_bindRight   = SDL_SCANCODE_RIGHT;  // 右移 → g_keyD

    // 键盘事件：PageUp/PageDown 调曝光；WASD 记相机、方向键记角色、＋/－ 转身
    inline void HandleKeyEvent(const SDL_Event& e)
    {
        const bool isDown = (e.type == SDL_EVENT_KEY_DOWN);
        const bool isUp   = (e.type == SDL_EVENT_KEY_UP);

        // 按住状态：按下置位、松开清零（不处理 repeat，状态本来就一致）
        // 用 scancode 判键：跟物理键位绑定，不受输入法/键盘布局影响
        if (isDown || isUp)
        {
            // WASD：相机平移（W/S 前后、A/D 左右）。
            // scancode 判一次、keycode 再兜底判一次，远端注入 / 远程桌面发的按键有可能不带扫描码
            const bool camF = (e.key.scancode == SDL_SCANCODE_W) || (e.key.key == SDLK_W);
            const bool camB = (e.key.scancode == SDL_SCANCODE_S) || (e.key.key == SDLK_S);
            const bool camL = (e.key.scancode == SDL_SCANCODE_A) || (e.key.key == SDLK_A);
            const bool camR = (e.key.scancode == SDL_SCANCODE_D) || (e.key.key == SDLK_D);
            if (camF) g_keyCamForward = isDown;
            if (camB) g_keyCamBack    = isDown;
            if (camL) g_keyCamLeft    = isDown;
            if (camR) g_keyCamRight   = isDown;

            // 控制点探针的仰角：[ 抬高（往仰视）/ ] 压低（往俯视）。松手后 5 秒回到自动慢扫
            const bool bracketUp   = (e.key.scancode == SDL_SCANCODE_LEFTBRACKET)  || (e.key.key == SDLK_LEFTBRACKET);
            const bool bracketDown = (e.key.scancode == SDL_SCANCODE_RIGHTBRACKET) || (e.key.key == SDLK_RIGHTBRACKET);
            if (bracketUp)   g_keyProbeUp   = isDown;
            if (bracketDown) g_keyProbeDown = isDown;

            // 角色转向：＋ / －（主键盘的 Shift+= 和小键盘的 + 都算 ＋；- 同理）。
            // Q / E 已解绑，按了没有任何反应
            const bool turnRight = (e.key.scancode == SDL_SCANCODE_EQUALS)   // 主键盘 + 键（不按 Shift 也认）
                                || (e.key.scancode == SDL_SCANCODE_KP_PLUS)
                                || (e.key.key == SDLK_PLUS)
                                || (e.key.key == SDLK_KP_PLUS);
            const bool turnLeft  = (e.key.scancode == SDL_SCANCODE_MINUS)
                                || (e.key.scancode == SDL_SCANCODE_KP_MINUS)
                                || (e.key.key == SDLK_MINUS)
                                || (e.key.key == SDLK_KP_MINUS);
            if (turnRight) g_keyE = isDown;
            if (turnLeft)  g_keyQ = isDown;

            // CuteKali 帧图示例：按住 Q 倒着切（0 → 102 → 101 …），按住 E 正着切（0 → 1 → 2 …）。
            // 按下那一刻先归位到 0.png，之后按 CUTEKALI_FRAME_STEP 的节拍一张一张走；松开就停在当前那张。
            const bool frameDownQ = (e.key.scancode == SDL_SCANCODE_Q) || (e.key.key == SDLK_Q);
            const bool frameDownE = (e.key.scancode == SDL_SCANCODE_E) || (e.key.key == SDLK_E);
            if (frameDownQ || frameDownE)
            {
                const int wantDir = frameDownQ ? -1 : 1;
                // 按下：只有在"这个键本来没按着"时才算一次新的换帧序列。
                // 按住不放时系统会一直发重复的 KEY_DOWN（repeat 标记，有的输入路径还不带标记），
                // 那些重复事件必须忽略 —— 否则每次都把帧号打回 0.png，看起来就像"只切了几张又回去了"。
                const bool freshPress = isDown && !e.key.repeat && (g_cuteKaliFrameHold != wantDir);
                if (isDown)
                {
                    if (!freshPress) { /* 重复事件：什么都不做，序列继续往前跑 */ }
                    else
                    {
                        g_cuteKaliFrameHold  = wantDir;
                        g_cuteKaliFrameDir   = wantDir;
                        // 重按不再回到 0.png：从当前显示的这一张继续往前/往后切。
                        // 只有第一次按（还没切过任何一张）才是 0.png。
                        g_cuteKaliFrameTimer = 0.0f;
                        SDL_Log("[frame] Q/E 换帧：%s，从 %d 继续", frameDownQ ? "倒序" : "正序", g_cuteKaliFrameIndex);
                    }
                }
                else
                {
                    // 只认"当前按着的那个键松开"，另一个键（如果同时按了）松开不该停掉正在跑的序列
                    if (g_cuteKaliFrameHold == wantDir)
                    {
                        g_cuteKaliFrameDir  = 0;
                        g_cuteKaliFrameHold = 0;
                        SDL_Log("[frame] 停在 %d.png", g_cuteKaliFrameIndex);
                    }
                }
            }

            // 角色走位走"可改键"表（设置页改完 g_bind*，下一次按键就用新键），默认就是方向键
            if      (e.key.scancode == g_bindForward) g_keyW = isDown;
            else if (e.key.scancode == g_bindBack)    g_keyS = isDown;
            else if (e.key.scancode == g_bindLeft)    g_keyA = isDown;
            else if (e.key.scancode == g_bindRight)   g_keyD = isDown;
        }

        if (!isDown) return;
        switch (e.key.key)
        {
        case SDLK_R:   // 调试：每按一次切换纸片人扇区 0 -> 1 -> 2 -> 3 -> 回到自动
            g_paperSectorOverride = (g_paperSectorOverride < -0.5f) ? 0.0f : g_paperSectorOverride + 1.0f;
            if (g_paperSectorOverride > 3.5f) g_paperSectorOverride = -1.0f;
            SDL_Log("[paper] sector override = %.0f", g_paperSectorOverride);
            break;
        case SDLK_N:   // 调试：热切换 NPR（同一帧 A/B，验暗部用）
            g_nprHotOn = !g_nprHotOn;
            SDL_Log("[npr] hot toggle = %d", g_nprHotOn ? 1 : 0);
            break;
        case SDLK_PAGEUP:   // 曝光提高（原来在 ＋ 键上，＋ / － 让位给角色转向后挪到这里）
            g_exposure += EXPOSURE_SPEED;
            if (g_exposure > MAX_EXPOSURE) g_exposure = MAX_EXPOSURE;
            break;
        case SDLK_PAGEDOWN: // 曝光降低
            g_exposure -= EXPOSURE_SPEED;
            if (g_exposure < MIN_EXPOSURE) g_exposure = MIN_EXPOSURE;
            break;
        default:
            break;
        }
    }

    // ========== 顶点输入布局 ==========
    inline const SDL_GPUVertexBufferDescription VertexBufferDesc =
    {
        0,                                              // slot
        sizeof(Vertex),                                 // pitch
        SDL_GPU_VERTEXINPUTRATE_VERTEX,                 // input_rate
        0,                                              // instance_step_rate（保留，置 0）
    };
    // 顶点属性
    inline const SDL_GPUVertexAttribute VertexAttributes[] =
    {
        // POSITION
        { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, pos) },
        // NORMAL
        { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, normal) },
        // TANGENT
        { 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, tangent) },
        // TEXCOORD
        { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv) },
    };

    // ==========  创建并上传顶点缓冲  ==========
    inline SDL_GPUBuffer* CreateAndUploadVertexBuffer(
        SDL_GPUDevice* device,
        const std::vector<Vertex>& vertices,
        uint32_t& outVertexCount)
    {
        const Uint32 vertexSize = (Uint32)(vertices.size() * sizeof(Vertex));
        outVertexCount = (uint32_t)vertices.size();

        SDL_GPUBufferCreateInfo vbufInfo{};
        vbufInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        vbufInfo.size = vertexSize;
        SDL_GPUBuffer* vbuf = SDL_CreateGPUBuffer(device, &vbufInfo);

        SDL_GPUTransferBufferCreateInfo tbufInfo{};
        tbufInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbufInfo.size = vertexSize;
        SDL_GPUTransferBuffer* tbuf = SDL_CreateGPUTransferBuffer(device, &tbufInfo);

        void* mapped = SDL_MapGPUTransferBuffer(device, tbuf, false);
        std::memcpy(mapped, vertices.data(), vertexSize);
        SDL_UnmapGPUTransferBuffer(device, tbuf);

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);

        SDL_GPUTransferBufferLocation srcLoc{};
        srcLoc.transfer_buffer = tbuf;
        srcLoc.offset = 0;

        SDL_GPUBufferRegion dstReg{};
        dstReg.buffer = vbuf;
        dstReg.offset = 0;
        dstReg.size = vertexSize;

        SDL_UploadToGPUBuffer(copyPass, &srcLoc, &dstReg, false);

        SDL_EndGPUCopyPass(copyPass);
        SDL_SubmitGPUCommandBuffer(cmd);

        SDL_ReleaseGPUTransferBuffer(device, tbuf);
        return vbuf;
    }
    //  ==========  创建并上传索引缓冲  ==========
    inline SDL_GPUBuffer* CreateAndUploadIndexBuffer(
        SDL_GPUDevice* device,
        const std::vector<uint32_t>& indices,
        uint32_t& outIndexCount)
    {
        const Uint32 indexSize = (Uint32)(indices.size() * sizeof(uint32_t));
        outIndexCount = (uint32_t)indices.size();

        SDL_GPUBufferCreateInfo ibufInfo{};
        ibufInfo.usage = SDL_GPU_BUFFERUSAGE_INDEX;
        ibufInfo.size = indexSize;
        SDL_GPUBuffer* ibuf = SDL_CreateGPUBuffer(device, &ibufInfo);

        SDL_GPUTransferBufferCreateInfo tbufInfo{};
        tbufInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbufInfo.size = indexSize;
        SDL_GPUTransferBuffer* tbuf = SDL_CreateGPUTransferBuffer(device, &tbufInfo);

        void* mapped = SDL_MapGPUTransferBuffer(device, tbuf, false);
        std::memcpy(mapped, indices.data(), indexSize);
        SDL_UnmapGPUTransferBuffer(device, tbuf);

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);

        SDL_GPUTransferBufferLocation srcLoc{};
        srcLoc.transfer_buffer = tbuf;
        srcLoc.offset = 0;

        SDL_GPUBufferRegion dstReg{};
        dstReg.buffer = ibuf;
        dstReg.offset = 0;
        dstReg.size = indexSize;

        SDL_UploadToGPUBuffer(copyPass, &srcLoc, &dstReg, false);

        SDL_EndGPUCopyPass(copyPass);
        SDL_SubmitGPUCommandBuffer(cmd);

        SDL_ReleaseGPUTransferBuffer(device, tbuf);
        return ibuf;
    }

    // ========== 法线矩阵：Model 左上 3×3 的逆转置 ==========
    inline DirectX::XMMATRIX InverseTransposeModel3x3(DirectX::XMMATRIX model)
    {
        DirectX::XMFLOAT4X3 m3;
        XMStoreFloat3x3((DirectX::XMFLOAT3X3*)&m3, model);

        DirectX::XMMATRIX m3x3 = DirectX::XMMatrixSet
        (
            m3.m[0][0], m3.m[0][1], m3.m[0][2], 0.0f,
            m3.m[1][0], m3.m[1][1], m3.m[1][2], 0.0f,
            m3.m[2][0], m3.m[2][1], m3.m[2][2], 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        );

        DirectX::XMMATRIX inv = XMMatrixInverse(EMPTYPOINTER, m3x3);
        DirectX::XMMATRIX invT = XMMatrixTranspose(inv);
        return invT;
    }

    // ========== CuteKali 分件（paperdoll parts）==========
    // CUTEKALI_PD=1：色块角色改由「身体 / 手臂 / 绶带条」三块共面竖板拼出来，同位置三个实例，
    //            按实例表顺序叠（body → arm → sash）；手臂那一块在片元里绕肩枢轴做 2D 旋转。
    //            图集换成 paperdoll_atlas.png（2×2：body / arm / sash / 空）。
    // 默认关，整条老路径（单块正片 + 补面层）不受影响。
    // ========== 分件数据（json 驱动）==========
    // 每个部件自带「图集矩形 + 枢轴」，不再有全局 pivot、不再硬编码整格 320×480。
    // 抄 spine 的做法：RegionAttachment 自己带 offsetX/offsetY/width/height，世界顶点由骨骼仿射算出。
    struct PdPart
    {
        char  name[16];
        float rx, ry, rw, rh;   // 图集矩形：左上角 + 宽高，单位 = 图集像素，y 向下
        float px, py;           // 枢轴：cell 像素，y 向下（与美术出图坐标一致）
        int   rot;              // 1 = 这一块随角度绕枢轴转；0 = 不转
    };

    // 极简 json 取数：只认本文件这套扁平结构（"parts": [ {…}, … ]），不引第三方库。
    // 支持两种写法：数组（"rect": [0,0,320,480]）和标量（"rot": 1）——两者都能取。
    inline void PdReadNums(const char* obj, const char* key, float* dst, int n)
    {
        const char* p = std::strstr(obj, key);
        if (!p) return;
        p = std::strchr(p, ':');
        if (!p) return;
        ++p;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        const bool arr = (*p == '[');
        if (arr) ++p;
        for (int i = 0; i < n; ++i)
        {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',') ++p;
            if (!*p || *p == ']' || *p == '}') return;
            dst[i] = (float)std::atof(p);
            while (*p && *p != ',' && *p != ']' && *p != '}' && *p != '\n') ++p;
            if (!arr) return;                  // 标量只取第一个
            if (*p == ',') ++p;
        }
    }

    inline std::vector<PdPart>& PdPartList()
    {
        static std::vector<PdPart> s_parts = [] {
            std::vector<PdPart> v;
            // 兜底：与 textures/paperdoll_parts.json 的出厂内容逐字一致
            v.push_back({ "body", 0.0f,   0.0f,   320.0f, 480.0f, 160.0f, 240.0f, 0 });
            v.push_back({ "arm",  320.0f, 0.0f,   320.0f, 480.0f, 132.3f, 124.0f, 1 });
            v.push_back({ "sash", 0.0f,   480.0f, 320.0f, 480.0f, 160.0f, 240.0f, 0 });

            std::ifstream f("textures/paperdoll_parts.json");
            if (!f) { SDL_Log("[pd] 没读到 paperdoll_parts.json，用内置三块"); return v; }
            std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            const size_t key = s.find("\"parts\"");
            if (key == std::string::npos) { SDL_Log("[pd] json 里没有 parts，用内置三块"); return v; }

            const char* arr = std::strchr(s.c_str() + key, '[');
            if (!arr) { SDL_Log("[pd] parts 不是数组，用内置三块"); return v; }

            std::vector<PdPart> parsed;
            const char* p = arr;
            // 只认带 "name" 的对象：parts 数组之后紧跟着的 "motion" 这类对象没有 name，遇到就停
            while ((p = std::strchr(p, '{')) != nullptr)
            {
                const char* end = std::strchr(p, '}');
                if (!end) break;
                std::string obj(p, end + 1);
                PdPart part{};
                // 取名字：定位 "name"，再取它后面第一个引号对里的内容（不是键名）
                const char* nm = std::strstr(obj.c_str(), "\"name\"");
                if (nm) { const char* c = std::strchr(nm + 6, '"');
                    if (c) { const char* e2 = std::strchr(c + 1, '"');
                        if (e2) { std::string name(c + 1, e2); std::snprintf(part.name, sizeof(part.name), "%s", name.c_str()); } } }
                float rect[4] = { 0, 0, 320, 480 }, piv[2] = { 160, 240 }, rot = 0;
                PdReadNums(obj.c_str(), "\"rect\"",  rect, 4);
                PdReadNums(obj.c_str(), "\"pivot\"", piv,  2);
                PdReadNums(obj.c_str(), "\"rot\"",   &rot, 1);
                part.rx = rect[0]; part.ry = rect[1]; part.rw = rect[2]; part.rh = rect[3];
                part.px = piv[0];  part.py = piv[1];  part.rot = (rot > 0.5f) ? 1 : 0;
                if (part.name[0]) parsed.push_back(part);
                else break;                      // 没有 name 的对象（如 "motion"）就是 parts 数组之外了
                p = end + 1;
                if (parsed.size() >= 8) break;
            }
            if (parsed.size() < 2) { SDL_Log("[pd] json 解析出 %d 块，太少，用内置三块", (int)parsed.size()); return v; }
            SDL_Log("[pd] json 载入 %d 个部件：%s / %s / %s", (int)parsed.size(),
                parsed[0].name, parsed.size() > 1 ? parsed[1].name : "-", parsed.size() > 2 ? parsed[2].name : "-");
            return parsed;
        }();
        return s_parts;
    }

    // 图集像素尺寸（json 的 "atlas"）。归一化 rect 用它算，所以改分辨率只要改 json + 重出图，
    // 引擎不用动；读不到就按出厂 640x960。
    inline DirectX::XMFLOAT2 PdAtlas()
    {
        static const DirectX::XMFLOAT2 s_wh = [] {
            DirectX::XMFLOAT2 wh(640.0f, 960.0f);
            std::ifstream f("textures/paperdoll_parts.json");
            if (f) {
                std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                float a[2] = { 640.0f, 960.0f };
                PdReadNums(s.c_str(), "\"atlas\"", a, 2);
                if (a[0] > 1.0f && a[1] > 1.0f) wh = DirectX::XMFLOAT2(a[0], a[1]);
            }
            SDL_Log("[pd] atlas %.0fx%.0f", wh.x, wh.y);
            return wh;
        }();
        return s_wh;
    }

    inline bool PdParts()
    {
        static const bool s_on = [] {
            const char* e = std::getenv("CUTEKALI_PD");
            return e ? (std::atoi(e) != 0) : true;   // 分件默认开；CUTEKALI_PD=0 退回单块正片
        }();
        return s_on;
    }

    // CUTEKALI_PD_ANIM=1：手臂按 θ(t) = -A·(1-cos(2πt/T))/2 连续摆动（T=992ms，A=|CUTEKALI_PD_ANGLE|），
    //                 与离线 loop_c_smooth.gif 同一条曲线；不开则用 CUTEKALI_PD_ANGLE 的静态角度。
    inline bool PdAnim()
    {
        static const bool s_on = [] {
            const char* e = std::getenv("CUTEKALI_PD_ANIM");
            return e && std::atoi(e) != 0;
        }();
        return s_on;
    }

    // 手臂旋转角度（度，负 = 向后摆）。
    inline float PdAngle()
    {
        static const float s_deg = [] {
            const char* e = std::getenv("CUTEKALI_PD_ANGLE");
            return e ? (float)std::atof(e) : 0.0f;   // 默认 0：静置即不摆（-16 会永久露补画脏色）
        }();
        if (!PdAnim()) return s_deg;
        // 时间驱动：t0 取第一次调用时刻，之后每帧重算，帧间由 GPU 插值（顶点里直接算，天然连续）
        static const Uint64 s_t0 = SDL_GetTicks();
        const float T    = 0.992f;                                   // 一圈，秒
        const float tsec = (float)(SDL_GetTicks() - s_t0) * 0.001f;
        const float ph   = tsec / T * 6.28318530718f;                 // 2πt/T
        const float amp  = (s_deg < 0.0f ? -s_deg : s_deg);           // 振幅 = |静态角|
        const float half = amp * 0.5f * (1.0f - std::cos(ph));        // 0 → amp → 0
        return (s_deg < 0.0f) ? -half : half;                         // 符号跟随 CUTEKALI_PD_ANGLE
    }

    // ========== 每帧常量：MVP + 法线矩阵（model 按传入实例生成） ==========
    inline ConstantBuffer BuildFrameConstants(Uint32 windowW, Uint32 windowH, const ModelInstance& inst)
    {
        // 缩放：按实例均匀缩放
        DirectX::XMMATRIX S = DirectX::XMMatrixScaling(inst.scale, inst.scale, inst.scale);

        // 自身旋转：实例各自的 yaw(绕Y) / pitch(绕X)
        DirectX::XMMATRIX localR =
            DirectX::XMMatrixRotationY(inst.yaw) * DirectX::XMMatrixRotationX(inst.pitch);

        // 环视完全交给相机（见 BuildFrameConstants）：场景自身不再带全局旋转，
        // 这样 yaw 只转视角、pitch 只抬相机，1 格厚的草地板永远不会挡住模型
        DirectX::XMMATRIX globalR = DirectX::XMMatrixIdentity();

        // 平移：实例世界位置
        DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(inst.position.x, inst.position.y, inst.position.z);

        // 行主序 SRT：先缩放 → 自身旋转 → 全局环视旋转 → 最后平移
        DirectX::XMMATRIX model = S * localR * globalR * T;

        // View：自由相机 —— 位置取 g_camPos，朝向由 yaw/pitch 决定，不再强行看向原点。
        // target 用"位置 + 视线方向"表示，所以抬头低头、走到哪儿都不会被拉回原点
        EnsureCameraPos();
        DirectX::XMMATRIX camRot = CameraRotation();
        DirectX::XMVECTOR eye  = DirectX::XMVectorSet(g_camPos.x, g_camPos.y, g_camPos.z, 1.0f);
        DirectX::XMMATRIX view;
        if (g_orbitOn)
        {
            // 真相机俯仰（环绕）：相机位置已由 UpdateOrbitCam 摆在圆上，朝向直接对准目标点。
            // pitch 全部落在 LookAt 里 —— 角色那张竖板被斜着看，近大远小是 proj 算出来的。
            DirectX::XMVECTOR tgtO = DirectX::XMVectorSet(ORBIT_TARGET.x, ORBIT_TARGET.y, ORBIT_TARGET.z, 1.0f);
            DirectX::XMVECTOR upO  = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
            view = DirectX::XMMatrixLookAtLH(eye, tgtO, upO);
        }
        else
        {
        DirectX::XMVECTOR fwd  = DirectX::XMVector3TransformNormal(
            DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f), camRot);
        DirectX::XMVECTOR target = DirectX::XMVectorAdd(eye, fwd);
        DirectX::XMVECTOR up = DirectX::XMVector3TransformNormal(
            DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), camRot);
        view = DirectX::XMMatrixLookAtLH(eye, target, up);
        }

        // Projection：LH 透视，深度 [0,1]
        float aspect = (windowW > 0 && windowH > 0)
            ? (float)windowW / (float)windowH : 1.0f;
        DirectX::XMMATRIX proj = DirectX::XMMatrixPerspectiveFovLH(
            DirectX::XMConvertToRadians(60.0f), aspect, 0.1f, 400.0f);   // far 400：天空球半径 150，相机最远 45 → 最远片元约 195，不能被裁掉

        // Model 逆转置（法线用）
        DirectX::XMMATRIX modelInvTrans = InverseTransposeModel3x3(model);

        ConstantBuffer cb{};   // 零初始化（含 512 字节里的填充位）
        XMStoreFloat4x4(&cb.model, model);
        XMStoreFloat4x4(&cb.view, view);
        XMStoreFloat4x4(&cb.proj, proj);
        XMStoreFloat4x4(&cb.modelInvTrans, modelInvTrans);
        cb.xExtra = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
        // 纸片人 / 控制点探针：xExtra.w = 1 让 vs_main 把方片转成正对相机的公告板
        // 色块角色（material 12）：w = 2 → 竖直立板，俯仰交给真实 view/proj（见 vs_main 分支）
        if (inst.material == 10 || inst.material == 11) cb.xExtra.w = 1.0f;
        // 色块角色（material 12）：w = 2 → 竖直立板，俯仰交给真实 view/proj（见 vs_main 分支）
        else if (inst.material == 12)
        {
            cb.xExtra.w = 2.0f;
            // 分件模式：手臂/绶带要压在身体之上，三块共面靠实例顺序混，但深度若写死会互相挡掉，
            // 所以按层号往相机方向挪 4mm / 8mm（w=3 分支 + 负的 xExtra.x = 往近处移）。
            if (PdParts())
            {
                const int layer = (int)std::lround(inst.pitch);
                if (layer > 0)
                {
                    cb.xExtra.w = 3.0f;
                    cb.xExtra.x = -0.004f * (float)layer;
                }

                // 每部件自带 rect / pivot（json 驱动）；角度 cos/sin 在这里预算好，VS 不再调三角函数。
                // ⚠ rect 只能给片元（space3），pivot/标志只能给顶点（space1）：跨 stage 读同一个 cbuffer
                //    会让 D3D12 的 PSO 创建直接失败（0x80070057），实测踩过一次。
                const auto& parts = PdPartList();
                const int li = (layer >= 0 && layer < (int)parts.size()) ? layer : 0;
                const PdPart& part = parts[li];
                const float cw = (part.rw > 1.0f) ? part.rw : 320.0f;
                const float ch = (part.rh > 1.0f) ? part.rh : 480.0f;
                cb.pdAux = DirectX::XMFLOAT4(part.rot ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
                // 符号：几何旋转在「x 向右 / y 向上」的板平面里转，默认取 −1 让 θ<0 = 手臂后摆，
                // 与老路径（采样坐标旋转）实测方向一致：老 PD0→PD16 手臂质心 −17.3 px，这里 −7.8 px（同向）。
                // CUTEKALI_PD_GEOSIGN=1 可现场翻向，不用重编 shader。
                static const float s_geo = [] {
                    const char* e = std::getenv("CUTEKALI_PD_GEOSIGN");
                    return (e && std::atof(e) > 0.0) ? 1.0f : -1.0f;
                }();
                const float angDeg = part.rot ? PdAngle() * s_geo : 0.0f;
                const float angRad = DirectX::XMConvertToRadians(angDeg);
                // 枢轴：cell 像素（y 向下）→ cell 归一化（v 向上），与顶点 uv 同一套坐标
                cb.pdPiv = DirectX::XMFLOAT4(part.px / cw, 1.0f - part.py / ch,
                                             std::cos(angRad), std::sin(angRad));
            }
        }
        else if (inst.material == 13)
        {
            // 后退量可调：CUTEKALI_BACK_DZ（米）。0.08 太厚、侧边会露出一圈明显暗边；
            // 0.02~0.04 才是"纸板厚度"该有的量级（仰视时 ≈2~6 像素）。
            static const float s_backDz = [] {
                const char* e = std::getenv("CUTEKALI_BACK_DZ");
                return e ? (float)std::atof(e) : 0.02f;
            }();
            cb.xExtra.w = 3.0f;
            cb.xExtra.x = s_backDz;
        }
        else if (inst.material == 14)
        {
            // CuteKali 帧图：和色块角色同一块方片，也用"竖直立板"口径（w = 2），仰视时按真实透视压缩
            cb.xExtra.w = 2.0f;
        }
        // 自检开关：CUTEKALI_BILLBOARD 把角色也变成"完全贴屏"的公告板（w=1），
        // 用来分离"竖直板几何算错"和"图集/视图选错"两类问题
        if (std::getenv("CUTEKALI_BILLBOARD") && (inst.material == 12 || inst.material == 13))
            cb.xExtra.w = 1.0f;
        if (std::getenv("CUTEKALI_PSDEBUG") && inst.material == 12) cb.xExtra.x = -1234.0f;   // VS 自检通道

        // 风摆：只有高草丛（shape 8 静态摆的几丛 / shape 12 世界里合批的那批）吃这份参数，
        // 其余实例 y 分量为 0，着色器里 if 不进去，行为完全不变
        float windAmp = 0.0f;
        if (inst.material == 8 && (inst.shape == 8 || inst.shape == 12))
        {
            windAmp = WIND_SWAY_AMP;
            // 着色器用 xExtra.z 当随机种子（vs_main 不用 z，vs_outline 的方位序号走另一条 push 路径，不会串）
            cb.xExtra.z = g_windSeed;
        }
        cb.xWind = DirectX::XMFLOAT4((float)g_worldTime, windAmp, WIND_SPEED, WIND_ANGLE);
        return cb;
    }

    // 合成实例世界矩阵（缩放→自身旋转→全局环视→平移），阴影 pass 与主 pass 共用 创作模型
    inline DirectX::XMMATRIX ComposeModel(const ModelInstance& inst)
    {
        DirectX::XMMATRIX S = DirectX::XMMatrixScaling(inst.scale, inst.scale, inst.scale);
        DirectX::XMMATRIX localR =
        DirectX::XMMatrixRotationY(inst.yaw) * DirectX::XMMatrixRotationX(inst.pitch);
        // 环视由相机负责（见 BuildFrameConstants），场景自身不带全局旋转
        DirectX::XMMATRIX globalR = DirectX::XMMatrixIdentity();
        DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(inst.position.x, inst.position.y, inst.position.z);
        return S * localR * globalR * T;
    }

    // 聚光灯视角矩阵（阴影深度 pass 与主 pass 阴影查询共用）
    inline void BuildLightMatrices // 构建光照矩阵
    (
        DirectX::XMMATRIX& outView,
        DirectX::XMMATRIX& outProj,
        DirectX::XMMATRIX& outVP)
    {
        const DirectX::XMFLOAT3 la = LightAnchor();   // 阴影视锥同样跟着相机，否则走远后阴影贴图落在出生点附近
        DirectX::XMVECTOR eye = DirectX::XMVectorSet(g_spotPosition.x + la.x, g_spotPosition.y, g_spotPosition.z + la.z, 1.0f);
        DirectX::XMVECTOR target = DirectX::XMVectorSet(g_spotTarget.x + la.x, g_spotTarget.y, g_spotTarget.z + la.z, 1.0f);
        DirectX::XMVECTOR up = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
        outView = DirectX::XMMatrixLookAtLH(eye, target, up);
        outProj = DirectX::XMMatrixPerspectiveFovLH(
            DirectX::XMConvertToRadians(SHADOW_LIGHT_FOV_DEG), 1.0f, SHADOW_NEAR, SHADOW_FAR);
        outVP = outView * outProj;
    }

    // 阴影 pass 顶点常量：model 同主 pass，view/proj 换成聚光灯视角矩阵 构建阴影常量
    inline ConstantBuffer BuildShadowConstants(const ModelInstance& inst)
    {
        DirectX::XMMATRIX model = ComposeModel(inst);
        DirectX::XMMATRIX lightView, lightProj, lightVP;
        BuildLightMatrices(lightView, lightProj, lightVP);

        ConstantBuffer cb{};
        XMStoreFloat4x4(&cb.model, model);
        XMStoreFloat4x4(&cb.view, lightView);
        XMStoreFloat4x4(&cb.proj, lightProj);
        XMStoreFloat4x4(&cb.modelInvTrans, DirectX::XMMatrixIdentity());
        cb.xExtra = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
        return cb;
    }

    inline void PushShadowVertexConstants( SDL_GPUCommandBuffer* cmd, Uint32 slot, const ModelInstance& inst)
    {
        ConstantBuffer cb = BuildShadowConstants(inst);
        SDL_PushGPUVertexUniformData(cmd, slot, &cb, (Uint32)sizeof(ConstantBuffer));
    }

    // Push 顶点常量：挂在外层已有的 command buffer 上，slot ↔ HLSL register(b0)
    inline void PushVertexConstants(
        SDL_GPUCommandBuffer* cmd,
        Uint32 windowW,
        Uint32 windowH,
        Uint32 slot,
        const ModelInstance& inst)
    {
        ConstantBuffer cb = BuildFrameConstants(windowW, windowH, inst);
        SDL_PushGPUVertexUniformData(
            cmd,
            slot,
            &cb,
            (Uint32)sizeof(ConstantBuffer));
    }

    // 描边 pass 顶点常量：矩阵和主 pass 一样，额外带"每像素对应多少 NDC"，
    // 着色器按 SV_InstanceID 选 8 个方向之一，把顶点在屏幕上外扩 widthPx 像素
    inline void PushOutlineVertexConstants(
        SDL_GPUCommandBuffer* cmd,
        Uint32 windowW,
        Uint32 windowH,
        Uint32 slot,
        const ModelInstance& inst,
        float widthPx)
    {
        ConstantBuffer cb = BuildFrameConstants(windowW, windowH, inst);
        cb.xExtra.x = (windowW > 0) ? (2.0f * widthPx / (float)windowW) : 0.0f;
        cb.xExtra.y = (windowH > 0) ? (2.0f * widthPx / (float)windowH) : 0.0f;
        cb.xExtra.z = 0.0f;
        cb.xExtra.w = 0.0f;
        SDL_PushGPUVertexUniformData(cmd, slot, &cb, (Uint32)sizeof(ConstantBuffer));
    }

    // 由球面角算出点光源世界位置（y 轴向上）
    inline DirectX::XMFLOAT4 ComputeLightPosition()
    {
        float cosPitch = std::cos(g_lightPitch);
        const DirectX::XMFLOAT3 a = LightAnchor();   // 光源跟着相机走，走到远处也还是同样的明暗
        DirectX::XMFLOAT4 p;
        p.x = g_lightRadius * cosPitch * std::sin(g_lightYaw) + a.x;
        p.y = g_lightRadius * std::sin(g_lightPitch);
        p.z = g_lightRadius * cosPitch * std::cos(g_lightYaw) + a.z;
        p.w = 0.0f;
        return p;
    }

    // ========== 三视图选择（material 12/13 用）==========
    // 相机绕角色转，按方位角每 45° 选一张图：<22.5° 用正面、22.5~67.5° 用 45°、>67.5° 用 90°。
    // 图只画了"绕左"一组，右侧靠片元水平镜像顶替（帽檐/缎带左右并不对称，会略有失真，
    // 比再多烘三张侧面便宜得多）。角色正面朝 +Z，相机在 -X 侧看到的是她的右脸，正对应"绕左"那组。
    inline int ViewSel(const DirectX::XMFLOAT3& p, int& mirror)
    {
        const float ax = g_camPos.x - p.x;
        const float az = g_camPos.z - p.z;
        const float deg = std::atan2(ax, az) * 57.29578f;   // 0 = 正前
        const float a = (deg < 0.0f ? -deg : deg);
        int k = (int)(a / 45.0f + 0.5f);                    // 22.5° / 67.5° 处硬切
        if (k > 2) k = 2;                                   // 超过 90° 暂当 90°（等 135/180 的图补上再细分）
        // 迟滞状态（提前声明：背面区决定 mir 时要用到上一帧的 mir）
        static int   s_vi = -1, s_mir = 0;
        int mir = (deg > 0.0f) ? 1 : 0;
        // 背面区（>135°）左右几乎对称，atan2 跨 ±180 时符号会翻，别让镜像跟着闪
        if (a > 135.0f) mir = s_mir;

        // ---------- 切图迟滞 ----------
        // 硬切那一跳在角色掩码内平均差 83（68% 像素变化>25），静止凝视时最容易看出。
        // 人的视觉只在"她正在快速转"时对形状突变不敏感，所以把切换攒到快转那一帧：
        //   角速度 ≥ 4°/s        → 立刻切（跳变被运动掩盖）
        //   偏离当前档中心 > 40° → 强制切（避免长期错档，慢速摇一圈也不会一直正面）
        //   其余情况保持当前档   → 静止/慢转时绝不切图
        // CUTEKALI_HYST_OFF=1 关掉迟滞（A/B 对照）；CUTEKALI_HYST_DBG=1 打切换日志。
        static float s_lastDeg = deg;
        static Uint64 s_lastMs = SDL_GetTicks();
        const Uint64 now = SDL_GetTicks();
        float dt = (float)(now - s_lastMs) * 0.001f;
        if (dt < 0.0005f) dt = 0.0005f;
        if (dt > 0.2f) dt = 0.2f;                      // 掉帧/暂停时不把速度算成 0
        float dDeg = deg - s_lastDeg;                  // 走最短角差，否则跨 ±180 会算出 25000°/s 的假高速
        if (dDeg > 180.0f) dDeg -= 360.0f;
        if (dDeg < -180.0f) dDeg += 360.0f;
        const float instW = std::fabs(dDeg) / dt;
        s_lastDeg = deg;
        s_lastMs = now;
        // 每帧会调两次（m12/m13 各一次），瞬时速度有一半是 0；再叠上"进游戏时机位瞬移"的
        // 单帧尖峰（实测能算成 150°/s）。取最近 5 个采样的中位数，两个问题一起滤掉。
        static float s_hist[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        static int   s_hi = 0;
        s_hist[s_hi] = instW;
        s_hi = (s_hi + 1) % 5;
        float srt[5];
        for (int i = 0; i < 5; i++) srt[i] = s_hist[i];
        for (int i = 1; i < 5; i++)
        {
            float v = srt[i]; int j = i - 1;
            while (j >= 0 && srt[j] > v) { srt[j + 1] = srt[j]; j--; }
            srt[j + 1] = v;
        }
        const float wDegPerSec = srt[2];

        const bool hystOff = SDL_getenv("CUTEKALI_HYST_OFF") != nullptr;
        if (s_vi < 0) { s_vi = k; s_mir = mir; }        else if (k != s_vi || mir != s_mir)
        {
            const float dev = std::fabs(a - (float)s_vi * 45.0f);
            const bool fast = wDegPerSec >= 4.0f;
            const bool farOff = dev > 40.0f;
            if (hystOff || fast || farOff)
            {
                if (SDL_getenv("CUTEKALI_HYST_DBG"))
                    std::fprintf(stderr, "[hyst] deg=%.1f w=%.1f vi %d->%d mir %d->%d (%s)\n",
                        deg, wDegPerSec, s_vi, k, s_mir, mir, fast ? "fast" : (farOff ? "far" : "hystoff"));
                s_vi = k; s_mir = mir;
            }
        }
        k = s_vi;
        mir = s_mir;

        // CUTEKALI_FORCE_VI：强制某个视图 + 强制镜像，用来把"几何问题"和"图集问题"分开（自检用）
        const char* fv = SDL_getenv("CUTEKALI_FORCE_VI");
        if (fv && *fv)
        {
            int f = std::atoi(fv);
            k = (f < 0 || f > 2) ? 0 : f;
            mir = (f < 0) ? 0 : mir;
        }
        mirror = mir;
        if (SDL_getenv("CUTEKALI_DBG_VIEW"))
        {
            static int dbg = 0;
            if (dbg < 8) { dbg++; std::fprintf(stderr, "[view] cam=(%.2f,%.2f,%.2f) inst=(%.2f,%.2f,%.2f) deg=%.1f vi=%d mir=%d\n",
                g_camPos.x, g_camPos.y, g_camPos.z, p.x, p.y, p.z, deg, k, mirror); }
        }
        return k;
    }

    // 每个视图在图集里实际烘了多少层（图集里没写的格子 A=0，会被片元误当成"深处内部"→纯黑，
    // 所以必须把真实层数告诉 shader）。三个数必须和 bake_views.py 的产出严格对齐。
    // 预烘最终图开关（CUTEKALI_SDFFINAL=1）：图集从「每视图 320 格层 + 逐像素 240 次采样」
    // 换成「每视图一张最终 RGBA」—— 离线已把颜色/墨线/AA 全算进像素，运行时 1 次采样。
    // 已验收（三个视图同机位 A/B：差均值 4.2~6.4、>60 灰阶 <2.3%，只在轮廓墨线；
    // 显存 1.48 GB → 0.32 GB，FPS 254 → 260），故默认开。
    // 回退：设 CUTEKALI_SDFFINAL=0 即走原来的逐层路径，图集 sdf_char.png 必须还在。
    inline bool SdfFinalMode()
    {
        static const bool on = [] { const char* e = std::getenv("CUTEKALI_SDFFINAL"); return !(e && e[0] == '0'); }();
        return on;
    }

    inline int ViewLayers(int vi)
    {
        static const int kLayers[3] = { 215, 320, 233 };
        return kLayers[(vi < 0 || vi > 2) ? 0 : vi];
    }

    // 体积雾开关（CUTEKALI_VOLFOG=1）：默认关 —— 关时片元走原来的「一次距离 lerp」，输出逐像素不变。
    // 参数可单独覆盖：CUTEKALI_VF_DENS 密度(默认 0.035/单位；实测 0.035 在 40~80 单位处 +26 级、
    //                近处 6 单位内 0 变化；0.08 会把中景洗成一片白，0.15 连脚边地面都 +45)
    //                CUTEKALI_VF_SUN  灯光散射强度(默认 1.6；越大光柱越亮)
    //                CUTEKALI_VF_HEIGHT 高度衰减(默认 0.45/单位 y；越大雾越贴地)
    // 只在启动时读一次（和 CUTEKALI_SDFFINAL 同一套规矩，改完要重启才生效）。
    inline bool VolFogMode()
    {
        static const bool on = [] { const char* e = std::getenv("CUTEKALI_VOLFOG"); return e && e[0] != '0'; }();
        return on;
    }
    inline float VolFogParam(const char* name, float def)
    {
        const char* e = std::getenv(name);
        return (e && e[0] != '\0') ? (float)std::atof(e) : def;
    }
    // 三个参数只解析一次：PushFragmentConstants 每实例每帧都会调用，不能在里面反复 getenv
    struct VolFogCfg { float dens, sun, height, tint, tintSat; };
    inline const VolFogCfg& VolFogParams()
    {
        static const VolFogCfg c = {
            VolFogParam("CUTEKALI_VF_DENS",   0.035f),
            VolFogParam("CUTEKALI_VF_SUN",    3.4f),
            VolFogParam("CUTEKALI_VF_HEIGHT", 0.45f),
            VolFogParam("CUTEKALI_VF_TINT",   1.0f),    // 受光处掺入灯色相的比例（0=纯环境色, 1=色相完全取灯）
            VolFogParam("CUTEKALI_VF_TINTSAT", 3.0f)    // 灯色度放大（灯本身近白，不放大等于没掺）
        };
        return c;
    }

    // ===== 三渲二 NPR 混合（material 9 的导入角色）=====
    // 默认 OFF，C 档试跑用 CUTEKALI_NPR=1 打开：角色从「二值赛璐璐」换成「软 toon ramp + 固定 ambient 下限」，
    // 环境不受影响（其余材质仍是 PBR）—— 这就是参考作品那种"环境全 PBR、角色走 NPR"的混合管线。
    // 环境变量只留两个（参数越少回归面越小，SOFT 已验证 0.03~0.20 差异不改变判断，钉死 0.07）：
    //   CUTEKALI_NPR=1       开 C 档；=0 或不设 → 原来的二值赛璐璐 + 粗描边
    //   CUTEKALI_NPR_FLOOR   暗面环境下限（0.42；越大暗面越亮，0 = 允许压到黑）
    //   CUTEKALI_NPR_OUTLINE 描边宽度倍数（0.45=细线，1=原样 3.4/1.8px，0=完全不画）
    //   CUTEKALI_NPR_SPECADD=1  高光改到加法层（不随 ramp 衰减），默认 0 = 旧行为，仅用于 A/B
    // 和别的开关一样只在启动时读一次。
    // 调试用热切换：状态 g_nprHotOn 已在上方（HandleKeyEvent 之前）定义，N 键翻转。
    // 用途是同一帧、同一机位下 A/B——相机固定，靠环境变量只能重启进程，前后两帧对不齐，量不出暗部。
    inline bool NprMode()
    {
        static const bool on = [] { const char* e = std::getenv("CUTEKALI_NPR"); return e && e[0] != '0'; }();
        return on || g_nprHotOn;
    }
    inline float NprParam(const char* name, float def)
    {
        const char* e = std::getenv(name);
        return (e && e[0] != '\0') ? (float)std::atof(e) : def;
    }
    inline float NprFloor()   { static const float v = NprParam("CUTEKALI_NPR_FLOOR",   0.42f); return v; }
    inline float NprSoft()    { return 0.07f; }   // 台阶过渡宽度：钉死，不给美术调（0.03/0.20 实测差异不改变判断）
    inline float NprOutline() { static const float v = NprParam("CUTEKALI_NPR_OUTLINE", 0.45f); return v; }

    // 高光所在层：0（默认）= 旧行为，高光乘 ramp，暗部基本没有反光点；
    //               1 = 加法层，高光只按阴影图轻压，不随 ramp 衰减（StarRail / NonToon 的做法）。
    // 单独一个开关是为了同机位真 A/B，验过再决定要不要把 1 设成默认。
    inline float NprSpecAdd()
    {
        static const bool on = [] { const char* e = std::getenv("CUTEKALI_NPR_SPECADD"); return e && e[0] != '0'; }();
        return on ? 1.0f : 0.0f;
    }

    // ramp 图集档位（material 9 的 NPR）：0=关，走解析式；1=采样行 0~3（逐像素复刻解析式，证明换贴图无损）；
    // 2=采样行 4~7（分区色相：脸偏暖 / 白裙偏冷 / 红发偏品红，亮度归一只换色相）。
    // 贴图 yae_ramp.png 是 256×8，横轴=阴影坐标 s，纵轴=分区行；行号由图集象限决定，不额外传材质 ID。
    inline float NprRampMode()
    {
        static const int m = [] {
            const char* e = std::getenv("CUTEKALI_NPR_RAMP");
            return (e && e[0] != '\0') ? std::atoi(e) : 0;
        }();
        return (m == 1 || m == 2) ? (float)m : 0.0f;
    }





    // ===== 雾的环境散射色 =====
    // 雾的"底色"不该是写死的冷白，而应该是这个场景真正照到雾上的环境光。这里按两半球辐照度算：
    //   上半球 = 天空竖直渐变的余弦加权平均（辐照度 E = ∫L·cosθ dΩ，所以天顶权重大），
    //   下半球 = 草地反弹（反照率估 (0.30,0.46,0.20)，只按面积权重取 20% —— 地面比天空暗得多）。
    // 天空那三个色和 shader 里的 SKY_ZENITH / SKY_HORIZON 是同一组值，改天空时两边要一起改。
    // 想手动染色就不设默认值，直接用 CUTEKALI_VF_AMB_R/G/B 覆盖（0..1 线性）。
    inline DirectX::XMFLOAT4 EnvAmbientColor()
    {
        static DirectX::XMFLOAT4 cached = [] -> DirectX::XMFLOAT4
        {
            // 竖直渐变上取三个仰角（15° / 45° / 75°），权重 ∝ sinθ·cosθ → 0.25 / 0.50 / 0.25
            const DirectX::XMFLOAT3 zen { 0.30f, 0.50f, 0.92f };
            const DirectX::XMFLOAT3 hor { 0.62f, 0.76f, 0.95f };
            auto atElev = [&](float sinE)
            {
                const float t = std::pow(sinE, 0.65f);   // 和 shader 穹顶同一条曲线
                return DirectX::XMFLOAT3{
                    hor.x + (zen.x - hor.x) * t,
                    hor.y + (zen.y - hor.y) * t,
                    hor.z + (zen.z - hor.z) * t };
            };
            const DirectX::XMFLOAT3 e15 = atElev(0.259f);
            const DirectX::XMFLOAT3 e45 = atElev(0.707f);
            const DirectX::XMFLOAT3 e75 = atElev(0.966f);
            const float skyR = e15.x * 0.25f + e45.x * 0.50f + e75.x * 0.25f;
            const float skyG = e15.y * 0.25f + e45.y * 0.50f + e75.y * 0.25f;
            const float skyB = e15.z * 0.25f + e45.z * 0.50f + e75.z * 0.25f;
            // 草地反弹（估算的反照率，不是贴图均值 —— 反照率乘了环境 0.8 后才是亮度）
            const float gndR = 0.30f, gndG = 0.46f, gndB = 0.20f;
            // 天空 / 地面权重：纯物理算的话天空更亮、权重要更高，但那样雾会发蓝，
            // 和贴地这层草地的青绿不搭。雾是贴地的一层，收到的光里有相当一部分是草地反弹，
            // 所以给到 60/40 —— 实测这一档远处草坡是化进青绿，不是化进一片蓝白。
            const float kSky = 0.60f, kGnd = 0.40f;
            DirectX::XMFLOAT4 c;
            c.x = skyR * kSky + gndR * kGnd;
            c.y = skyG * kSky + gndG * kGnd;
            c.z = skyB * kSky + gndB * kGnd;
            c.w = VolFogParam("CUTEKALI_VF_AMB_GAIN", 0.42f);            // 散射强度（原来的 0.42 留作默认）
            c.x = VolFogParam("CUTEKALI_VF_AMB_R", c.x);
            c.y = VolFogParam("CUTEKALI_VF_AMB_G", c.y);
            c.z = VolFogParam("CUTEKALI_VF_AMB_B", c.z);
            return c;
        }();
        return cached;
    }

    // Push 片元常量：光源位置 / 颜色 / 相机位置 / 高光参数 / 材质（PS cbuffer，slot ↔ HLSL b0 space3）
    inline void PushFragmentConstants(SDL_GPUCommandBuffer* cmd, Uint32 slot, const ModelInstance& inst)
    {
        PsConstants psc{};
        psc.lightPos = ComputeLightPosition();
        psc.lightColor = DirectX::XMFLOAT4(1.0f, 0.96f, 0.88f, 1.0f);
        // 相机实际位置：直接取自由相机的 g_camPos（高光/视线方向/雾距都要用真实 eye）
        EnsureCameraPos();
        const DirectX::XMFLOAT3 a = LightAnchor();   // 光源/聚光灯支架偏移（跟随相机）
        psc.eyePos = DirectX::XMFLOAT4(g_camPos.x, g_camPos.y, g_camPos.z, 1.0f);
        psc.params = DirectX::XMFLOAT4(g_exposure, g_ambient, SPECULAR_STRENGTH, SHININESS);

        // 聚光灯：位置 + 朝向（灯→目标，归一）+ 内外锥余弦 + 强度
        DirectX::XMVECTOR spotP = DirectX::XMVectorSet(g_spotPosition.x + a.x, g_spotPosition.y, g_spotPosition.z + a.z, 0.0f);
        DirectX::XMVECTOR spotT = DirectX::XMVectorSet(g_spotTarget.x + a.x, g_spotTarget.y, g_spotTarget.z + a.z, 0.0f);
        DirectX::XMVECTOR spotDirV = DirectX::XMVector3Normalize(DirectX::XMVectorSubtract(spotT, spotP));
        DirectX::XMFLOAT3 spotDir3;
        DirectX::XMStoreFloat3(&spotDir3, spotDirV);
        psc.spotPos = DirectX::XMFLOAT4(g_spotPosition.x + a.x, g_spotPosition.y, g_spotPosition.z + a.z, 0.0f);
        psc.spotDir = DirectX::XMFLOAT4(spotDir3.x, spotDir3.y, spotDir3.z, 0.0f);
        float innerCos = std::cos(DirectX::XMConvertToRadians(SPOT_INNER_DEG));
        float outerCos = std::cos(DirectX::XMConvertToRadians(SPOT_OUTER_DEG));
        psc.spotCone = DirectX::XMFLOAT4(innerCos, outerCos, SPOT_INTENSITY, 0.0f);
        psc.parallax = DirectX::XMFLOAT4(PARALLAX_SCALE, PARALLAX_MAX_OFFSET, 0.0f, 0.0f);
        DirectX::XMMATRIX lightView, lightProj, lightVP;
        BuildLightMatrices(lightView, lightProj, lightVP);
        XMStoreFloat4x4(&psc.lightVP, lightVP);
        // 材质：x=标志(0普通/1玻璃/2自发光), y=菲涅尔 F0(玻璃≈0.04) / 自发光不透明度, z=透射底色强度 / 自发光白化比, w=自发光强度
        float matY = 0.04f, matZ = 0.35f, matW = 0.0f;
        if (inst.material == 2)
        {
            matY = 1.0f; matZ = 0.0f; matW = EMISSIVE_STRENGTH;
        }
        psc.material = DirectX::XMFLOAT4((float)inst.material, matY, matZ, matW);
        // 世界地面顶面（shape 23，material 8）：借 material.y 当"走草/泥等值线"的开关。
        // 这一套网格同时盖住草格和泥格，片元要按世界 XZ 现算地形噪声才知道这个像素该是草还是土。
        // 别的 material 8 实例（草方块侧面、高草、矮草丛）不置位，仍走原来的贴图直通。
        if (inst.material == 8 && inst.shape == 23)
            psc.material.y = 1.0f;
        // 石头（material 15）：yzw 借来当 per-instance 基础色（石头不吃贴图，换石头只换这三个数）
        if (inst.material == 15)
            psc.material = DirectX::XMFLOAT4(15.0f, inst.tint.x, inst.tint.y, inst.tint.z);
        // 史莱姆（material 18）：同一套通道，yzw = 果冻自身的颜色（青绿/蓝绿由实例决定）
        if (inst.material == 18)
            psc.material = DirectX::XMFLOAT4(18.0f, inst.tint.x, inst.tint.y, inst.tint.z);
        // PBR 标量：x=粗糙度乘数(乘贴图 R), y=金属度乘数(乘贴图 R)；无实例字段时给全局默认
        // z = 纸片人方向扇区（0 正 / 1 侧 / 2 背 / 3 侧镜像），w = 是否纸片人；普通材质这两个分量没人读
        psc.pbr = DirectX::XMFLOAT4(0.55f, 0.0f, g_paperSector, (inst.material == 10) ? 1.0f : 0.0f);

        // 控制点探针（material 11）：只发「平面上的基准点 + 相机仰角」，透视投影交给片元自己算。
        // 每帧 CPU 只算 sin/cos 两个数，形状是 GPU 逐像素推出来的 —— 所以鼠标／按键改 φ 是即时变形。
        if (inst.material == 11)
        {
            psc.shape0 = DirectX::XMFLOAT4(PROBE_PTS[0].x, PROBE_PTS[0].y, PROBE_PTS[1].x, PROBE_PTS[1].y);
            psc.shape1 = DirectX::XMFLOAT4(PROBE_PTS[2].x, PROBE_PTS[2].y, PROBE_PTS[3].x, PROBE_PTS[3].y);
            psc.shape2 = DirectX::XMFLOAT4(PROBE_PTS[4].x, PROBE_PTS[4].y, PROBE_PTS[7].x, PROBE_PTS[7].y);
            psc.shape3 = DirectX::XMFLOAT4(PROBE_PTS[5].x, PROBE_PTS[5].y, PROBE_PTS[6].x, PROBE_PTS[6].y);
            psc.shape4 = DirectX::XMFLOAT4(PROBE_PTS[8].x, PROBE_PTS[8].y, PROBE_PTS[9].x, PROBE_PTS[9].y);
            psc.probe  = DirectX::XMFLOAT4(PROBE_CAM_D, std::sin(g_probePitch), std::cos(g_probePitch), 0.0f);
        }
        // 色块角色（material 12）：同一份 φ 也发给它 —— 图集是平面上的色块，仰视反解在片元里做，
        // 所以按住 [ / ] 时角色和探针一起"抬头看"，形状真变形而不是整体缩放。
        // 虚拟相机距离比探针远一些（1.10 而不是 0.50）：探针要夸张到一眼看出"上边被压短"，
        // 角色要的是"看起来像 3D 转身"，D 太近会变成鱼眼（头大得离谱）。
        // 色块角色（material 12）：现在几何是"世界竖直立板"，俯仰由 view/proj 直接算，
        // 片元里不再做反解 —— probe 置零，ps_main 的 cProbe.z > 0.05 分支自然跳过。
        // （老方案：probe = (1.60, sin, cos, 0) 在片元里反解，已作为对照保留在 shader 注释里）
        // 色块角色（material 12）：三视图版。probe.x = 视图号（0 正 / 1 绕左45° / 2 绕左90°），
        // probe.y = 是否水平镜像（另一侧用镜像顶替），probe.z 保持 0（片元里 cProbe.z>0.05 那段反解继续不启用）。
        // 视图号由「相机相对角色的方位角」决定，每 45° 一档、在 22.5°/67.5° 处硬切（见 ViewSel）。
        else if (inst.material == 12)
        {
            int mirror = 0;
            int vi = ViewSel(inst.position, mirror);
            if (const char* fm = std::getenv("CUTEKALI_FORCE_MIR")) mirror = std::atoi(fm);   // 自检：强制镜像位
            // 分件模式：probe.y 的 bit2(=4) 告诉片元「这不是视图选择，是层选择」，
            // 层号走 probe.w（0=body 1=arm 2=sash）。图集是 2×2，四格刚好塞得下三层。
            const int layer = PdParts() ? (int)std::lround(inst.pitch) : 0;
            const int partsBit = PdParts() ? 4 : 0;
            psc.probe = DirectX::XMFLOAT4((float)vi, (float)(mirror + (SdfFinalMode() ? 2 : 0) + partsBit), 0.0f,
                                          PdParts() ? (float)layer : (float)ViewLayers(vi));
            if (PdParts())
            {
                // 片元采样用的图集矩形：json 的 rect（图集像素）按 json 的 atlas 尺寸归一化
                const auto& parts = PdPartList();
                const int li = (layer >= 0 && layer < (int)parts.size()) ? layer : 0;
                const PdPart& part = parts[li];
                const DirectX::XMFLOAT2 at = PdAtlas();
                psc.pdRect = DirectX::XMFLOAT4(part.rx / at.x, part.ry / at.y,
                                               part.rw / at.x, part.rh / at.y);
                static int s_logged = 0;
                if (s_logged < (int)parts.size())
                {
                    ++s_logged;
                    SDL_Log("[pd] CPU layer=%d rect=(%.3f,%.3f,%.3f,%.3f) piv=(%.3f,%.3f) aux=%.0f ang=%.1f",
                            layer, psc.pdRect.x, psc.pdRect.y, psc.pdRect.z, psc.pdRect.w,
                            part.px / ((part.rw > 1.0f) ? part.rw : 320.0f),
                            1.0f - part.py / ((part.rh > 1.0f) ? part.rh : 480.0f), part.rot ? 1.0f : 0.0f, PdAngle());
                }
            }
            if (std::getenv("CUTEKALI_PSDEBUG")) { psc.probe.z = -1.0f; }   // 片元改画 right 轴（自检）
        }
        // 补面层（material 13）：视图/镜像必须和正片一致，probe.z 则当"可见度"用 —— 只在相机
        // 真的在下面往上仰（g_orbitPhi>0）时才画，平视时整片丢弃，否则那 2cm 视差会在轮廓边上
        // 露出一圈暗边（对平视是纯负资产）。
        else if (inst.material == 13)
        {
            int mirror = 0;
            int vi = ViewSel(inst.position, mirror);
            float vis = (g_orbitPhi - 0.02f) / 0.14f;
            vis = vis < 0.0f ? 0.0f : (vis > 1.0f ? 1.0f : vis);
            psc.probe = DirectX::XMFLOAT4((float)vi, (float)(mirror + (SdfFinalMode() ? 2 : 0)), vis, (float)ViewLayers(vi));
        }
        // CuteKali 帧图（material 14）：只要一格 rect —— 当前帧在图集里的位置，片元直接按它取样
        else if (inst.material == 14)
        {
            psc.pdRect = CuteKaliFrameCell(g_cuteKaliFrameIndex);
        }

        DirectX::XMVECTOR fillDirV = DirectX::XMVector3Normalize(
            DirectX::XMVectorSet(g_fillDir.x, g_fillDir.y, g_fillDir.z, 0.0f));
        DirectX::XMFLOAT3 fillDir3;
        DirectX::XMStoreFloat3(&fillDir3, fillDirV);
        psc.fillLight = DirectX::XMFLOAT4(fillDir3.x, fillDir3.y, fillDir3.z, FILL_INTENSITY);
        // 体积雾：x=启用, y=密度, z=灯光散射, w=高度衰减。没开时 x=0，片元里 FogMix 直接走老公式。
        const VolFogCfg& vf = VolFogParams();
        psc.fog = DirectX::XMFLOAT4(VolFogMode() ? 1.0f : 0.0f, vf.dens, vf.sun, vf.height);
        psc.fogAmb = EnvAmbientColor();
        psc.fogLit = DirectX::XMFLOAT4(vf.tint, vf.tintSat, 0.0f, 0.0f);
        psc.npr = DirectX::XMFLOAT4(NprMode() ? 1.0f : 0.0f, NprFloor(), NprSoft(), NprSpecAdd());
        psc.npr2 = DirectX::XMFLOAT4(NprRampMode(), PdAngle(),
                                     (inst.material == 15) ? (float)inst.variant : 0.0f, 0.0f);
        SDL_PushGPUFragmentUniformData(
            cmd,
            slot,
            &psc,
            (Uint32)sizeof(PsConstants));
    }

    // ========== 着色器装载 ==========
    inline std::vector<uint8_t> ReadFileBytes(const char* path)
    {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        std::vector<uint8_t> data;
        if (!f) return data;
        std::streamsize size = f.tellg();
        data.resize((size_t)size);
        f.seekg(0, std::ios::beg);
        f.read((char*)data.data(), size);
        return data;
    }
    // 加载顶点着色器
    inline SDL_GPUShader* LoadVertexShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "vs_main";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 1;

        return SDL_CreateGPUShader(device, &info);
    }
    // 加载像素着色器
    inline SDL_GPUShader* LoadPixelShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "ps_main";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 9;          // t0..t5 + t6（material 9 NPR 的 ramp 图集）+ t7（土面）+ t8（金面）
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 1;

        return SDL_CreateGPUShader(device, &info);
    }

    // 阴影深度 pass 顶点着色器：只做光源空间变换，1 个顶点常量缓冲 加载阴影顶点着色器
    inline SDL_GPUShader* LoadShadowVertexShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "vs_shadow";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 1;

        return SDL_CreateGPUShader(device, &info);
    }

    // 阴影深度 pass 片元着色器：纯深度管线，无采样器 / 无常量缓冲 / 无颜色输出 加载阴影像素着色器
    inline SDL_GPUShader* LoadShadowPixelShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "ps_shadow";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 0;

        return SDL_CreateGPUShader(device, &info);
    }

    // 描边顶点着色器：入口 vs_outline，1 个顶点常量缓冲，无采样器
    inline SDL_GPUShader* LoadOutlineVertexShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "vs_outline";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 1;

        return SDL_CreateGPUShader(device, &info);
    }

    // 描边片元着色器：只输出一坨墨色，不采样任何贴图
    inline SDL_GPUShader* LoadOutlinePixelShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "ps_outline";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 0;

        return SDL_CreateGPUShader(device, &info);
    }

    // 亮边片元着色器：同一个顶点着色器，只把输出色换成冷白（黑体外面那层亮边）
    inline SDL_GPUShader* LoadOutlineBrightPixelShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "ps_outline_bright";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 0;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 0;

        return SDL_CreateGPUShader(device, &info);
    }

    // spa 高光片元着色器：复用 vs_main 的顶点输出，只采一张高光贴图（1 纹理 + 1 采样器 + PS 常量）
    inline SDL_GPUShader* LoadSpaPixelShader(SDL_GPUDevice* device, const char* csoPath)
    {
        std::vector<uint8_t> code = ReadFileBytes(csoPath);

        SDL_GPUShaderCreateInfo info{};
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.code = code.data();
        info.code_size = code.size();
        info.entrypoint = "ps_spa";
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
        info.num_samplers = 1;
        info.num_storage_textures = 0;
        info.num_storage_buffers = 0;
        info.num_uniform_buffers = 1;

        return SDL_CreateGPUShader(device, &info);
    }

    // ========== 图形管线 ==========
    // 主 pass：MSAA 4x、深度 LESS+写、alpha 混合开、不剔除（cull NONE —— 方片是单面的，剔除会把背面朝相机的片删掉）
    inline SDL_GPUGraphicsPipeline* CreatePipeline
    (
        SDL_GPUDevice* device, // 设备
        SDL_GPUShader* vs,
        SDL_GPUShader* ps,
        SDL_GPUTextureFormat swapchainFormat, // 交换链格式
        SDL_GPUTextureFormat depthFormat // 深度格式
    )
    {
        // 顶点输入布局
        SDL_GPUVertexInputState vertexInput{};
        vertexInput.num_vertex_buffers = 1; // 顶点缓冲区数量
        vertexInput.vertex_buffer_descriptions = &VertexBufferDesc; // 顶点缓冲区描述 ...
        vertexInput.num_vertex_attributes = 4; // 顶点属性数量
        vertexInput.vertex_attributes = VertexAttributes; // 顶点属性 ...

        // 光栅化状态
        SDL_GPURasterizerState rasterizer{};
        rasterizer.fill_mode = SDL_GPU_FILLMODE_FILL; // 填充模式 填充
        rasterizer.cull_mode = SDL_GPU_CULLMODE_NONE; // 剔除模式 无
        rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE; // 正面  前面逆时针
        rasterizer.enable_depth_bias = false; // false启用深度偏移
        rasterizer.enable_depth_clip = true; // 启用深度裁剪

        // 深度模板状态
        SDL_GPUDepthStencilState depthState{};
        depthState.enable_depth_test = true; // 启用深度测试  <--|
        depthState.enable_depth_write = true; // 启用深度写入    |
        depthState.enable_stencil_test = false; // 启用模板测试  |
        depthState.compare_op = SDL_GPU_COMPAREOP_LESS; // 比较操作 - `LESS`：近的赢（你现在，正常渲染）
        //-`GREATER`：远的赢，远处物体盖住近处（几乎不用）
         //   - `ALWAYS`： * *永远通过深度测试 * *，不做遮挡判断，物体后画的直接覆盖先画的（画家算法）

        // 颜色混合：标准 alpha 混合（src.rgb*src.a + dst.rgb*(1-src.a)）。
        // 不透明物体 alpha=1，混合后等价覆盖；玻璃球 alpha<1，透出已画好的背景  颜色目标混合状态
        SDL_GPUColorTargetBlendState colorBlend{};
        colorBlend.enable_blend = true; // 启用混合
        colorBlend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA; // 源颜色混合因子    混合因子 源阿尔法
        colorBlend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorBlend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        // 颜色目标描述
        SDL_GPUColorTargetDescription colorTargetDesc{};
        colorTargetDesc.format = swapchainFormat;
        colorTargetDesc.blend_state = colorBlend;

        // 目标信息：颜色数组 + 深度格式 + 启用深度
        SDL_GPUGraphicsPipelineTargetInfo targetInfo{};
        targetInfo.color_target_descriptions = &colorTargetDesc;
        targetInfo.num_color_targets = 1;
        targetInfo.depth_stencil_format = depthFormat;
        targetInfo.has_depth_stencil_target = true;

        SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.vertex_shader = vs;
        pipelineInfo.fragment_shader = ps;
        pipelineInfo.vertex_input_state = vertexInput;
        pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pipelineInfo.rasterizer_state = rasterizer;
        pipelineInfo.depth_stencil_state = depthState;
        pipelineInfo.target_info = targetInfo;

        // MSAA：管线光栅化按 g_msaaSamples 多重采样，颜色/深度目标须同采样数
        SDL_GPUMultisampleState msaa{};
        msaa.sample_count = g_msaaSamples;
        msaa.sample_mask = 0;
        msaa.enable_mask = false;
        msaa.enable_alpha_to_coverage = false;
        pipelineInfo.multisample_state = msaa;

        return SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
    }

    // 描边管线（反向外扩 / inverted hull）：
    //   cull FRONT —— 只画背面，正面不参与，所以不会盖住物体本身；
    //   深度测试 LESS、深度写入关 —— 已经被物体挡住的像素（背面在物体后面）自动被丢弃，
    //   只有轮廓外那一圈空白像素会留下墨线；不写深度，后面画玻璃也不会被它干扰
    inline SDL_GPUGraphicsPipeline* CreateOutlinePipeline
    (
        SDL_GPUDevice* device,
        SDL_GPUShader* vs,
        SDL_GPUShader* ps,
        SDL_GPUTextureFormat swapchainFormat,
        SDL_GPUTextureFormat depthFormat
    )
    {
        SDL_GPUVertexInputState vertexInput{};
        vertexInput.num_vertex_buffers = 1;
        vertexInput.vertex_buffer_descriptions = &VertexBufferDesc;
        vertexInput.num_vertex_attributes = 4;
        vertexInput.vertex_attributes = VertexAttributes;

        SDL_GPURasterizerState rasterizer{};
        rasterizer.fill_mode = SDL_GPU_FILLMODE_FILL;
        rasterizer.cull_mode = SDL_GPU_CULLMODE_NONE;     // 整片都画：墨线轮廓取"放大壳"的完整覆盖
        rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        rasterizer.enable_depth_bias = false;             // 不靠深度偏差（绘制顺序已经解决遮挡）
        rasterizer.depth_bias_constant_factor = 0.0f;
        rasterizer.depth_bias_slope_factor = 0.0f;
        rasterizer.depth_bias_clamp = 0.0f;
        rasterizer.enable_depth_clip = true;

        SDL_GPUDepthStencilState depthState{};
        depthState.enable_depth_test = true;
        depthState.enable_depth_write = false;           // 墨线不写深度
        depthState.enable_stencil_test = false;
        depthState.compare_op = SDL_GPU_COMPAREOP_LESS;

        // 墨色是纯不透明，关掉混合（因子仍按标准填，驱动要求齐全）
        SDL_GPUColorTargetBlendState colorBlend{};
        colorBlend.enable_blend = false;
        colorBlend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        colorBlend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorBlend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        colorBlend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUColorTargetDescription colorTargetDesc{};
        colorTargetDesc.format = swapchainFormat;
        colorTargetDesc.blend_state = colorBlend;

        SDL_GPUGraphicsPipelineTargetInfo targetInfo{};
        targetInfo.color_target_descriptions = &colorTargetDesc;
        targetInfo.num_color_targets = 1;
        targetInfo.depth_stencil_format = depthFormat;
        targetInfo.has_depth_stencil_target = true;

        SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.vertex_shader = vs;
        pipelineInfo.fragment_shader = ps;
        pipelineInfo.vertex_input_state = vertexInput;
        pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pipelineInfo.rasterizer_state = rasterizer;
        pipelineInfo.depth_stencil_state = depthState;
        pipelineInfo.target_info = targetInfo;

        SDL_GPUMultisampleState msaa{};
        msaa.sample_count = g_msaaSamples;
        msaa.sample_mask = 0;
        msaa.enable_mask = false;
        msaa.enable_alpha_to_coverage = false;
        pipelineInfo.multisample_state = msaa;

        return SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
    }

    // spa 高光叠加管线：几何和角色本体完全重合，所以深度比较用 LESS_EQUAL、深度写入关，
    // 混合走加法（ONE / ONE）——只把高光图里的亮条叠上去，不覆盖底色。
    inline SDL_GPUGraphicsPipeline* CreateSpaPipeline
    (
        SDL_GPUDevice* device,
        SDL_GPUShader* vs,
        SDL_GPUShader* ps,
        SDL_GPUTextureFormat swapchainFormat,
        SDL_GPUTextureFormat depthFormat
    )
    {
        SDL_GPUVertexInputState vertexInput{};
        vertexInput.num_vertex_buffers = 1;
        vertexInput.vertex_buffer_descriptions = &VertexBufferDesc;
        vertexInput.num_vertex_attributes = 4;
        vertexInput.vertex_attributes = VertexAttributes;

        SDL_GPURasterizerState rasterizer{};
        rasterizer.fill_mode = SDL_GPU_FILLMODE_FILL;
        rasterizer.cull_mode = SDL_GPU_CULLMODE_NONE;
        rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        rasterizer.enable_depth_bias = false;
        rasterizer.depth_bias_constant_factor = 0.0f;
        rasterizer.depth_bias_slope_factor = 0.0f;
        rasterizer.depth_bias_clamp = 0.0f;
        rasterizer.enable_depth_clip = true;

        SDL_GPUDepthStencilState depthState{};
        depthState.enable_depth_test = true;
        depthState.enable_depth_write = false;
        depthState.enable_stencil_test = false;
        depthState.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;   // 与角色本体同深度

        SDL_GPUColorTargetBlendState colorBlend{};
        colorBlend.enable_blend = true;
        colorBlend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorBlend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUColorTargetDescription colorTargetDesc{};
        colorTargetDesc.format = swapchainFormat;
        colorTargetDesc.blend_state = colorBlend;

        SDL_GPUGraphicsPipelineTargetInfo targetInfo{};
        targetInfo.color_target_descriptions = &colorTargetDesc;
        targetInfo.num_color_targets = 1;
        targetInfo.depth_stencil_format = depthFormat;
        targetInfo.has_depth_stencil_target = true;

        SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.vertex_shader = vs;
        pipelineInfo.fragment_shader = ps;
        pipelineInfo.vertex_input_state = vertexInput;
        pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pipelineInfo.rasterizer_state = rasterizer;
        pipelineInfo.depth_stencil_state = depthState;
        pipelineInfo.target_info = targetInfo;

        SDL_GPUMultisampleState msaa{};
        msaa.sample_count = g_msaaSamples;
        msaa.sample_mask = 0;
        msaa.enable_mask = false;
        msaa.enable_alpha_to_coverage = false;
        pipelineInfo.multisample_state = msaa;

        return SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
    }

    // 半透明管线（material 18 史莱姆专用）：
    //   混合 = 标准 alpha 混合（SRC_ALPHA / ONE_MINUS_SRC_ALPHA）；
    //   **深度写入关掉** —— 这是关键，否则第一个通过的片元就把深度写死，
    //      背面/另一半壳全被 LESS 剔掉，而且自己盖自己会把 alpha 叠成实心；
    //   只画正面（cull BACK）：一个像素只混一层壳，不会出现"前后两层叠色"的班上不均匀；
    //   深度测试照旧（LESS）—— 挡在史莱姆前面的角色/石头仍然能正确遮住它。
    inline SDL_GPUGraphicsPipeline* CreateTransparentPipeline
    (
        SDL_GPUDevice* device,
        SDL_GPUShader* vs,
        SDL_GPUShader* ps,
        SDL_GPUTextureFormat swapchainFormat,
        SDL_GPUTextureFormat depthFormat
    )
    {
        SDL_GPUVertexInputState vertexInput{};
        vertexInput.num_vertex_buffers = 1;
        vertexInput.vertex_buffer_descriptions = &VertexBufferDesc;
        vertexInput.num_vertex_attributes = 4;
        vertexInput.vertex_attributes = VertexAttributes;

        SDL_GPURasterizerState rasterizer{};
        rasterizer.fill_mode = SDL_GPU_FILLMODE_FILL;
        rasterizer.cull_mode = SDL_GPU_CULLMODE_BACK;            // 只留朝向相机的那半壳
        rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        rasterizer.enable_depth_bias = false;
        rasterizer.depth_bias_constant_factor = 0.0f;
        rasterizer.depth_bias_slope_factor = 0.0f;
        rasterizer.depth_bias_clamp = 0.0f;
        rasterizer.enable_depth_clip = true;

        SDL_GPUDepthStencilState depthState{};
        depthState.enable_depth_test = true;
        depthState.enable_depth_write = false;                   // 半透明不写深度
        depthState.enable_stencil_test = false;
        depthState.compare_op = SDL_GPU_COMPAREOP_LESS;

        SDL_GPUColorTargetBlendState colorBlend{};
        colorBlend.enable_blend = true;
        colorBlend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        colorBlend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorBlend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorBlend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUColorTargetDescription colorTargetDesc{};
        colorTargetDesc.format = swapchainFormat;
        colorTargetDesc.blend_state = colorBlend;

        SDL_GPUGraphicsPipelineTargetInfo targetInfo{};
        targetInfo.color_target_descriptions = &colorTargetDesc;
        targetInfo.num_color_targets = 1;
        targetInfo.depth_stencil_format = depthFormat;
        targetInfo.has_depth_stencil_target = true;

        SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.vertex_shader = vs;
        pipelineInfo.fragment_shader = ps;
        pipelineInfo.vertex_input_state = vertexInput;
        pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pipelineInfo.rasterizer_state = rasterizer;
        pipelineInfo.depth_stencil_state = depthState;
        pipelineInfo.target_info = targetInfo;

        SDL_GPUMultisampleState msaa{};
        msaa.sample_count = g_msaaSamples;
        msaa.sample_mask = 0;
        msaa.enable_mask = false;
        msaa.enable_alpha_to_coverage = false;
        pipelineInfo.multisample_state = msaa;

        return SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
    }

    // 阴影深度管线：无颜色目标、只写深度；开启深度偏差抑制阴影条纹（acne）
    inline SDL_GPUGraphicsPipeline* CreateShadowPipeline
    (
        SDL_GPUDevice* device,
        SDL_GPUShader* vs,
        SDL_GPUShader* ps,
        SDL_GPUTextureFormat depthFormat
    )
    {
        SDL_GPUVertexInputState vertexInput{};
        vertexInput.num_vertex_buffers = 1;
        vertexInput.vertex_buffer_descriptions = &VertexBufferDesc;
        vertexInput.num_vertex_attributes = 4;
        vertexInput.vertex_attributes = VertexAttributes;

        SDL_GPURasterizerState rasterizer{};
        rasterizer.fill_mode = SDL_GPU_FILLMODE_FILL;
        rasterizer.cull_mode = SDL_GPU_CULLMODE_NONE;
        rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        rasterizer.enable_depth_bias = true;
        rasterizer.depth_bias_constant_factor = 0.001f;
        rasterizer.depth_bias_slope_factor = 1.0f;
        rasterizer.depth_bias_clamp = 0.0f;
        rasterizer.enable_depth_clip = true;

        SDL_GPUDepthStencilState depthState{};
        depthState.enable_depth_test = true;
        depthState.enable_depth_write = true;
        depthState.enable_stencil_test = false;
        depthState.compare_op = SDL_GPU_COMPAREOP_LESS;

        SDL_GPUGraphicsPipelineTargetInfo targetInfo{};
        targetInfo.color_target_descriptions = EMPTYPOINTER;
        targetInfo.num_color_targets = 0;
        targetInfo.depth_stencil_format = depthFormat;
        targetInfo.has_depth_stencil_target = true;

        SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.vertex_shader = vs;
        pipelineInfo.fragment_shader = ps;
        pipelineInfo.vertex_input_state = vertexInput;
        pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pipelineInfo.rasterizer_state = rasterizer;
        pipelineInfo.depth_stencil_state = depthState;
        pipelineInfo.target_info = targetInfo;

        return SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
    }

    // ========== 深度纹理 ==========
    inline SDL_GPUTexture* g_depthTexture = EMPTYPOINTER;
    inline Uint32 g_depthWidth = 0;
    inline Uint32 g_depthHeight = 0;
    inline CONSTANT SDL_GPUTextureFormat g_depthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

    // 尺寸变化时释放旧纹理并重建；尺寸没变则复用
    inline void EnsureDepthTexture(SDL_GPUDevice* device, Uint32 width, Uint32 height)
    {
        if (g_depthTexture != EMPTYPOINTER &&
            g_depthWidth == width &&
            g_depthHeight == height)
        {
            return;
        }

        if (g_depthTexture != EMPTYPOINTER)
        {
            SDL_ReleaseGPUTexture(device, g_depthTexture);
            g_depthTexture = EMPTYPOINTER;
        }

        if (width == 0 || height == 0) return;  // 窗口最小化时跳过

        g_depthWidth = width;
        g_depthHeight = height;

        SDL_GPUTextureCreateInfo depthInfo{};
        depthInfo.type = SDL_GPU_TEXTURETYPE_2D;
        depthInfo.format = g_depthFormat;
        depthInfo.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
        depthInfo.width = width;
        depthInfo.height = height;
        depthInfo.layer_count_or_depth = 1;
        depthInfo.num_levels = 1;
        depthInfo.sample_count = g_msaaSamples;
        depthInfo.props = 0;

        g_depthTexture = SDL_CreateGPUTexture(device, &depthInfo);
    }

    // ========== MSAA 颜色纹理（多重采样颜色目标，pass 结束 resolve 到交换链） ==========
    inline SDL_GPUTexture* g_msaaColorTexture = EMPTYPOINTER;
    inline Uint32 g_msaaWidth = 0;
    inline Uint32 g_msaaHeight = 0;

    // 尺寸变化时释放旧纹理重建；格式跟随交换链；采样数与管线一致
    inline void EnsureMSAAColorTexture(SDL_GPUDevice* device, Uint32 width, Uint32 height, SDL_GPUTextureFormat format)
    {
        if (g_msaaColorTexture != EMPTYPOINTER &&
            g_msaaWidth == width && g_msaaHeight == height)
        {
            return;
        }

        if (g_msaaColorTexture != EMPTYPOINTER)
        {
            SDL_ReleaseGPUTexture(device, g_msaaColorTexture);
            g_msaaColorTexture = EMPTYPOINTER;
        }

        if (width == 0 || height == 0) return;

        g_msaaWidth = width;
        g_msaaHeight = height;

        SDL_GPUTextureCreateInfo msaaInfo{};
        msaaInfo.type = SDL_GPU_TEXTURETYPE_2D;
        msaaInfo.format = format;
        msaaInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        msaaInfo.width = width;
        msaaInfo.height = height;
        msaaInfo.layer_count_or_depth = 1;
        msaaInfo.num_levels = 1;
        msaaInfo.sample_count = g_msaaSamples;
        msaaInfo.props = 0;

        g_msaaColorTexture = SDL_CreateGPUTexture(device, &msaaInfo);
    }

    // ========== 阴影深度贴图 ==========
    inline SDL_GPUTexture* g_shadowTexture = EMPTYPOINTER;

    // 一次性创建阴影深度图（固定分辨率；既作深度渲染目标，又在主 pass 被采样）
    inline void EnsureShadowTexture(SDL_GPUDevice* device)
    {
        if (g_shadowTexture != EMPTYPOINTER) return;

        SDL_GPUTextureCreateInfo shadowInfo{};
        shadowInfo.type = SDL_GPU_TEXTURETYPE_2D;
        shadowInfo.format = g_depthFormat;
        shadowInfo.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        shadowInfo.width = SHADOW_MAP_SIZE;
        shadowInfo.height = SHADOW_MAP_SIZE;
        shadowInfo.layer_count_or_depth = 1;
        shadowInfo.num_levels = 1;
        shadowInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;
        shadowInfo.props = 0;

        g_shadowTexture = SDL_CreateGPUTexture(device, &shadowInfo);
    }

    // ========== 纹理 + 采样器 ==========
    // 采样器只有两个：g_albedoSampler（CLAMP，图集专用，见 CreateSampler）
    // 与 g_groundSampler（REPEAT，只给世界地面顶面那种走世界坐标 UV 的整张无缝贴图）。
    inline SDL_GPUSampler* g_albedoSampler = EMPTYPOINTER;
    inline SDL_GPUTexture* g_albedoTexture = EMPTYPOINTER;
    inline SDL_GPUTexture* g_floorTexture = EMPTYPOINTER; // 地板专用反照率（r.png）
    inline SDL_GPUTexture* g_normalTexture = EMPTYPOINTER;
    inline SDL_GPUTexture* g_heightTexture = EMPTYPOINTER;
    inline SDL_GPUTexture* g_roughnessTexture = EMPTYPOINTER;
    inline SDL_GPUTexture* g_metallicTexture = EMPTYPOINTER;
    inline SDL_GPUTexture* g_yaeRampTexture = EMPTYPOINTER;  // 八重 ramp 图集（256×8：横轴=阴影坐标，纵轴=分区行）
    inline SDL_GPUTexture* g_grassTexture = EMPTYPOINTER;    // 草方块图集（程序生成 64×64 四象限：草皮顶 / 侧面 / 泥土）
    inline SDL_GPUTexture* g_goldTexture = EMPTYPOINTER;          // 黄金方块（程序生成 64×64，金面 + 倒角亮边）
    inline SDL_GPUTexture* g_tallGrassTexture = EMPTYPOINTER;     // 高草丛（程序生成 64×128，带 alpha 的草叶）
    inline SDL_GPUTexture* g_flowerTexture = EMPTYPOINTER;        // 花（程序生成 64×64，红花瓣 + 绿茎，带 alpha）
    inline SDL_GPUTexture* g_terrorBodyTexture = EMPTYPOINTER;    // 骇鸟羽毛（程序生成 64×64，深褐近黑的横排羽毛）
    inline SDL_GPUTexture* g_terrorLegTexture = EMPTYPOINTER;     // 骇鸟腿（灰褐鳞片）
    inline SDL_GPUTexture* g_terrorBeakTexture = EMPTYPOINTER;    // 骇鸟喙 / 眼（橙黄）
    inline SDL_GPUTexture* g_cloudTexture = EMPTYPOINTER;         // 云方块（程序生成 64×64，白蓝色软团块）
    inline SDL_GPUTexture* g_grassTuftTexture = EMPTYPOINTER;     // 矮草丛（方块方舟风格的黄绿厚叶片）
    inline SDL_GPUTexture* g_groundTexture = EMPTYPOINTER;        // 世界地面顶面专用无缝草皮（256×256 四方连续，世界坐标 UV）
    inline SDL_GPUTexture* g_goldGroundTexture = EMPTYPOINTER;    // 金面（256×256 四方连续，无倒角边）：地面顶面网格里金区按等值线混进 t8
    inline SDL_GPUTexture* g_dirtGroundTexture = EMPTYPOINTER;    // 土面（256×256 四方连续）：地面顶面网格里草/泥交界处按等值线混进 t7
    inline SDL_GPUTexture* g_yaeTexture = EMPTYPOINTER;           // 八重神子模型图集（2048×2048，象限：颜 / 体 / 髪 / 肌）
    inline SDL_GPUTexture* g_yaeFlatTexture = EMPTYPOINTER;       // 调试用：同一套 UV 的纯色版（CUTEKALI_YAE_FLAT=1 才加载）
    inline SDL_GPUTexture* g_yaeSpaTexture = EMPTYPOINTER;        // 八重神子头发高光遮罩（MMD 的 spa 层，叠加用）
    inline SDL_GPUTexture* g_sdfCharTexture = EMPTYPOINTER;       // 色块角色的距离场图集（2304×2880，6×5 格；RGB=纯色，A=有符号距离）
    inline SDL_GPUSampler* g_groundSampler = EMPTYPOINTER;        // 地面专用采样器（REPEAT：UV 超出 0..1 时平铺）
    inline int g_texW = 0, g_texH = 0;

    // 全工程唯一的 CLAMP 采样器。三线性关掉（mipmap_mode = NEAREST、max_lod = 0），
    // 因为所有贴图都是单 mip 的图集/精灵，开 mip 反而会把相邻格子的像素混进来。
    inline SDL_GPUSampler* CreateSampler(SDL_GPUDevice* device)
    {
        SDL_GPUSamplerCreateInfo sampInfo{};
        sampInfo.min_filter = SDL_GPU_FILTER_LINEAR;
        sampInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
        sampInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        // 寻址模式必须 CLAMP：贴图都是图集 / 精灵，UV 就是 0..1 或某个子区域。
        // 用 REPEAT 的话，面片边缘 UV=0 会采样到贴图另一侧（高草丛的顶边就会拉出一排草叶短线）。
        sampInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampInfo.mip_lod_bias = 0.0f;
        sampInfo.min_lod = 0.0f;
        sampInfo.max_lod = 0.0f;
        sampInfo.max_anisotropy = 1;
        sampInfo.enable_anisotropy = false;
        sampInfo.enable_compare = false;
        sampInfo.compare_op = SDL_GPU_COMPAREOP_NEVER;
        sampInfo.padding1 = 0;
        sampInfo.padding2 = 0;
        sampInfo.props = 0;

        g_albedoSampler = SDL_CreateGPUSampler(device, &sampInfo);
        return g_albedoSampler;
    }

    // RGBA8 单 mip 纹理上传：建纹理 → 建 transfer buffer → memcpy → 一次 copy pass → 立即提交。
    // 用法是"启动时一次性灌完"，不是每帧调用的路径 —— 所以这里每次自建一个 command buffer，
    // 提交后立刻释放 transfer buffer，不做任何池化。
    // 注意：g_texW / g_texH 是全局，会被最后一次调用覆盖，别在别处依赖它取某张特定贴图的尺寸。
    inline SDL_GPUTexture* CreateAndUploadTexture(
        SDL_GPUDevice* device,
        const ImageData& img,
        SDL_GPUTexture*& outTex)
    {
        g_texW = img.width;
        g_texH = img.height;

        SDL_GPUTextureCreateInfo texInfo{};
        texInfo.type = SDL_GPU_TEXTURETYPE_2D;
        texInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        texInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        texInfo.width = img.width;
        texInfo.height = img.height;
        texInfo.layer_count_or_depth = 1;
        texInfo.num_levels = 1;
        texInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;

        SDL_GPUTexture* texture = SDL_CreateGPUTexture(device, &texInfo);

        const Uint32 pixelBytes = (Uint32)img.pixels.size();
        SDL_GPUTransferBufferCreateInfo tbufInfo{};
        tbufInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbufInfo.size = pixelBytes;
        SDL_GPUTransferBuffer* tbuf = SDL_CreateGPUTransferBuffer(device, &tbufInfo);

        void* mapped = SDL_MapGPUTransferBuffer(device, tbuf, false);
        std::memcpy(mapped, img.pixels.data(), pixelBytes);
        SDL_UnmapGPUTransferBuffer(device, tbuf);

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);

        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = tbuf;
        src.offset = 0;
        src.pixels_per_row = img.width;
        src.rows_per_layer = img.height;

        SDL_GPUTextureRegion dst{};
        dst.texture = texture;
        dst.mip_level = 0;
        dst.layer = 0;
        dst.x = 0; dst.y = 0; dst.z = 0;
        dst.w = img.width; dst.h = img.height; dst.d = 1;

        SDL_UploadToGPUTexture(copyPass, &src, &dst, false);

        SDL_EndGPUCopyPass(copyPass);
        SDL_SubmitGPUCommandBuffer(cmd);

        SDL_ReleaseGPUTransferBuffer(device, tbuf);
        outTex = texture;
        return texture;
    }

    // stb_image 读盘 + 强制 4 通道（RGBA8）：文件缺失/损坏时返回 pixels 为空的 ImageData，
    // 调用方（LoadIMAGE）一律据此走"程序化兜底"，所以这里不报错、只返回空。
    inline ImageData LoadImageRGBA(const char* path)
    {
        ImageData img;
        uint8_t* raw = stbi_load(path, &img.width, &img.height, &img.channels, 4);
        if (!raw) return img;

        size_t size = (size_t)img.width * img.height * 4;
        img.pixels.assign(raw, raw + size);
        stbi_image_free(raw);
        return img;
    }



    // ========== 贴图总装载（启动时调一次，Luce.cpp / Start_Game.cpp 都从这进）==========
    // 这个函数有 1000 行，但不是 1000 行"业务逻辑"，而是**十几段互相独立的程序化贴图生成**，
    // 每段都是 `{ 局部 ImageData → 双层 for 逐像素算颜色 → CreateAndUploadTexture }` 的同一个套路。
    // 读法：
    //   * 前 5 段（e.png / r.png / 1.png / height / roughness / metallic）是"有图就读、没图就兜底"，
    //     兜底图都能一眼看出是占位（棋盘 / 正弦波纹 / 纯色），正式运行时应该读得到真图。
    //   * 中间大段是**完全程序化、没有对应 png** 的贴图：草方块图集、地面无缝草皮、金块、泥土、
    //     高草丛（带 alpha 抠形）、花、骇鸟三件套、云、矮草丛、色块角色图集、帧图集。
    //     它们改了就等于改了美术，没有任何离线素材可以回退。
    //   * 所有程序化贴图共用一个确定性 hash 噪声 Noise(x,y,salt)（不用 rand，保证每次启动一致 + 四方连续）。
    //   * 带 alpha 的那几张（高草 / 花）末尾都有一段"叶缘抗黑边"：把透明像素的 RGB 用邻居填满，
    //     否则双线性采样会把边缘混成一圈灰黑描边 —— 这不是可选优化，删了立刻能看出来。
    // 末尾统一 CreateSampler()，所以本函数必须在所有纹理上传之后调用（顺序不能反）。
    inline void LoadIMAGE(SDL_GPUDevice* device)
    {
        // ---------- 反照率贴图 ----------
        ImageData img = LoadImageRGBA("textures/e.png");
        if (img.pixels.empty())
        {
            SDL_Log("[texture] textures/shark.png not found, using checkerboard fallback");
            // 图缺失时的占位：4x4 灰白棋盘，保证纹理/采样器非空，避免空绑定断言
            const int w = 4, h = 4;
            img.width = w;
            img.height = h;
            img.channels = 4;
            img.pixels.resize((size_t)w * h * 4);
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    Uint8 c = ((x + y) & 1) ? 200 : 120;
                    Uint8* px = &img.pixels[((size_t)y * w + x) * 4];
                    px[0] = c; px[1] = c; px[2] = c; px[3] = 255;
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded shark.png %dx%d", img.width, img.height);
        }
        CreateAndUploadTexture(device, img, g_albedoTexture);

        // ---------- 地板反照率贴图（r.png，仅地板实例使用） ----------
        ImageData floorImg = LoadImageRGBA("textures/r.png");
        if (floorImg.pixels.empty())
        {
            SDL_Log("[texture] textures/r.png not found, using checkerboard fallback");
            const int w = 4, h = 4;
            floorImg.width = w;
            floorImg.height = h;
            floorImg.channels = 4;
            floorImg.pixels.resize((size_t)w * h * 4);
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    Uint8 c = ((x + y) & 1) ? 180 : 100;
                    Uint8* px = &floorImg.pixels[((size_t)y * w + x) * 4];
                    px[0] = c; px[1] = c; px[2] = c; px[3] = 255;
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded r.png %dx%d", floorImg.width, floorImg.height);
        }
        CreateAndUploadTexture(device, floorImg, g_floorTexture);

        // ---------- 法线贴图 ----------
        ImageData nrm = LoadImageRGBA("textures/1.png");
        if (nrm.pixels.empty())
        {
            SDL_Log("[texture] textures/normal.png not found, using procedural wavy normal map");
            // 兜底：64x64 正弦波纹法线，基础朝 +Z（128,128,255），R/G 随波纹轻微偏转
            const int w = 64, h = 64;
            nrm.width = w;
            nrm.height = h;
            nrm.channels = 4;
            nrm.pixels.resize((size_t)w * h * 4);
            const float freq = 0.35f;
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    float dx = std::cos((float)x * freq) * std::sin((float)y * freq);
                    float dy = std::sin((float)x * freq) * std::cos((float)y * freq);
                    Uint8* px = &nrm.pixels[((size_t)y * w + x) * 4];
                    px[0] = (Uint8)std::clamp(128 + (int)(dx * 28.0f), 0, 255);
                    px[1] = (Uint8)std::clamp(128 + (int)(dy * 28.0f), 0, 255);
                    px[2] = 255;
                    px[3] = 255;
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded normal.png %dx%d", nrm.width, nrm.height);
        }
        CreateAndUploadTexture(device, nrm, g_normalTexture);

        // ---------- 高度贴图（视差映射用，灰度 R 通道存高度 0..1） ----------
        ImageData hgt = LoadImageRGBA("textures/height.png");
        if (hgt.pixels.empty())
        {
            SDL_Log("[texture] textures/height.png not found, using procedural wavy height map");
            const int w = 64, h = 64;
            hgt.width = w;
            hgt.height = h;
            hgt.channels = 4;
            hgt.pixels.resize((size_t)w * h * 4);
            const float freq = 0.16f;
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    // 低频、窄幅度波纹，高度集中在 0.3..0.7，避免高频跳变把 UV 扯碎
                    float wave = 0.5f + 0.2f * std::sin((float)x * freq) * std::sin((float)y * freq);
                    Uint8 hv = (Uint8)std::clamp((int)(wave * 255.0f), 0, 255);
                    Uint8* px = &hgt.pixels[((size_t)y * w + x) * 4];
                    px[0] = hv; px[1] = hv; px[2] = hv; px[3] = 255;
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded height.png %dx%d", hgt.width, hgt.height);
        }
        CreateAndUploadTexture(device, hgt, g_heightTexture);

        // ---------- 粗糙度贴图（R 通道存粗糙度 0..1，越亮越粗糙） ----------
        ImageData rgh = LoadImageRGBA("textures/roughness.png");
        if (rgh.pixels.empty())
        {
            SDL_Log("[texture] textures/roughness.png not found, using flat roughness 0.55 fallback");
            const int w = 64, h = 64;
            rgh.width = w;
            rgh.height = h;
            rgh.channels = 4;
            rgh.pixels.resize((size_t)w * h * 4);
            const Uint8 rv = 140; // ≈0.55 中等粗糙
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    Uint8* px = &rgh.pixels[((size_t)y * w + x) * 4];
                    px[0] = rv; px[1] = rv; px[2] = rv; px[3] = 255;
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded roughness.png %dx%d", rgh.width, rgh.height);
        }
        CreateAndUploadTexture(device, rgh, g_roughnessTexture);

        // ---------- 金属度贴图（R 通道存金属度 0..1，越亮越像金属） ----------
        ImageData mtl = LoadImageRGBA("textures/metallic.png");
        if (mtl.pixels.empty())
        {
            SDL_Log("[texture] textures/metallic.png not found, using flat metallic 0.0 fallback");
            const int w = 64, h = 64;
            mtl.width = w;
            mtl.height = h;
            mtl.channels = 4;
            mtl.pixels.resize((size_t)w * h * 4);
            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    Uint8* px = &mtl.pixels[((size_t)y * w + x) * 4];
                    px[0] = 0; px[1] = 0; px[2] = 0; px[3] = 255; // 非金属
                }
            }
        }
        else
        {
            SDL_Log("[texture] loaded metallic.png %dx%d", mtl.width, mtl.height);
        }
        CreateAndUploadTexture(device, mtl, g_metallicTexture);

        // 草方块图集：256×256 四象限（左上=草皮顶，内含 2×2 个 64px 小格 / 右上=侧面泥土+草皮垂边 / 右下=纯泥土）
        // 与 Model_GrassBlock.h 里使用的 UV 子矩形严格对应；每格带 2px 暗边，让方块之间出现缝
        {
            const int S = 256, Q = 128, P = 64;
            ImageData grassImg;
            grassImg.width = S;
            grassImg.height = S;
            grassImg.channels = 4;
            grassImg.pixels.resize((size_t)S * S * 4);

            auto Noise = [&](int x, int y, int salt) -> float
            {
                // 确定性的伪随机，0~1（不依赖 rand，保证每次启动一致）
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            // 64px 周期的无缝值噪声：4×4 个 16px 格子，格点索引按 4 回绕
            // → 纹理左右/上下边缘天然接上，平铺成地面时看不出接缝
            auto TileNoise = [&](int x, int y, int CELL) -> float
            {
                const int N = P / CELL;                 // 64 / CELL 格，格数取整且按模回绕
                const int cx = x / CELL, cy = y / CELL;
                const float fx = (float)(x % CELL) / (float)CELL;
                const float fy = (float)(y % CELL) / (float)CELL;
                const float sx = fx * fx * (3.0f - 2.0f * fx);
                const float sy = fy * fy * (3.0f - 2.0f * fy);

                auto H = [&](int ix, int iy)
                {
                    return Noise(((ix % N) + N) % N * CELL, ((iy % N) + N) % N * CELL, 1);
                };

                const float a  = H(cx, cy);
                const float bb = H(cx + 1, cy);
                const float c  = H(cx, cy + 1);
                const float d  = H(cx + 1, cy + 1);
                return (a * (1.0f - sx) + bb * sx) * (1.0f - sy)
                     + (c * (1.0f - sx) + d * sx) * sy;
            };

            for (int y = 0; y < S; ++y)
            {
                for (int x = 0; x < S; ++x)
                {
                    Uint8* px = &grassImg.pixels[((size_t)y * S + x) * 4];
                    const bool topQuad  = (x < Q && y < Q);    // 草皮顶面
                    const bool sideQuad = (x >= Q && y < Q);   // 侧面
                    const bool dirtQuad = (x >= Q && y >= Q);  // 纯泥土

                    const float n = Noise(x, y, topQuad ? 1 : (sideQuad ? 2 : 3));
                    int r = 0, g = 0, b = 0;

                    if (topQuad)
                    {
                        // 草皮顶：基色 (70,110,44) + 64px 周期噪声
                        // 四个 64px 小格内容完全相同且四方连续 → 每块草方块重复同一张皮，
                        // 平铺后连成一整片，没有原来"每格 2px 暗边"那种方块格子
                        const int lx = x % P, ly = y % P;
                        const float coarse = TileNoise(lx, ly, 16);   // 16px 格：大块明暗
                        const float fine   = TileNoise(lx, ly, 8);    //  8px 格：细碎草纹
                        const float grain  = Noise(lx, ly, 21);       //  逐像素：只占一成，边缘差看不出来
                        const float t = 0.60f * coarse + 0.30f * fine + 0.10f * grain;
                        r = (int)(56 + 26 * t);
                        g = (int)(92 + 38 * t);
                        b = (int)(28 + 16 * t);
                        if (fine > 0.86f) { r -= 10; g -= 14; b -= 8; }   // 零星深色草簇（周期噪声，平铺不露缝）
                    }
                    else if (sideQuad)
                    {
                        // 侧面：大部分是泥土，最下 18~24 行是草皮垂边（UV 里 v=1 → 象限底边 → 面的顶部）
                        const int sx = x - Q, sy = y;
                        const float edge = (float)(Q - 22) + 6.0f * Noise(sx, 0, 7);
                        if ((float)sy >= edge)
                        {
                            const float t = n;
                            r = (int)(52 + 24 * t);
                            g = (int)(88 + 36 * t);
                            b = (int)(26 + 14 * t);
                        }
                        else
                        {
                            const int d = (int)(-12.0f + 24.0f * n);
                            r = 110 + d; g = 78 + d; b = 54 + d;
                            // 草皮下面的一条更暗的过渡，模拟阴影
                            if ((float)sy >= edge - 3.0f) { r -= 16; g -= 18; b -= 14; }
                        }
                        if (sx < 2 || sx >= Q - 2 || sy >= Q - 2) { r -= 20; g -= 26; b -= 14; } // 侧面接缝
                    }
                    else if (dirtQuad)
                    {
                        const int d = (int)(-12.0f + 24.0f * n);
                        r = 110 + d; g = 78 + d; b = 54 + d;

                        const int lx = (x - Q) % P, ly = (y - Q) % P;
                        if (lx < 2 || ly < 2 || lx >= P - 2 || ly >= P - 2) { r -= 20; g -= 24; b -= 14; }
                    }
                    else
                    {
                        r = 100; g = 70; b = 48;
                    }

                    px[0] = (Uint8)std::clamp(r, 0, 255);
                    px[1] = (Uint8)std::clamp(g, 0, 255);
                    px[2] = (Uint8)std::clamp(b, 0, 255);
                    px[3] = 255;
                }
            }
            CreateAndUploadTexture(device, grassImg, g_grassTexture);
        }

        // ---------- 地面专用无缝草皮：256×256，整张四方连续 ----------
        // 和草方块图集分开是因为地面要走"世界坐标 UV + REPEAT 采样"：
        // 每 8 格重复一次，整片草地是一张连续纹理，不是每格复读同一小块。
        {
            const int S = 256;
            ImageData groundImg;
            groundImg.width = S;
            groundImg.height = S;
            groundImg.channels = 4;
            groundImg.pixels.resize((size_t)S * S * 4);

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            // 周期值噪声：格点索引按 (S / CELL) 回绕 → 整张图左右/上下天然接上
            auto Periodic = [&](int x, int y, int CELL, int salt) -> float
            {
                const int N = S / CELL;
                const int cx = x / CELL, cy = y / CELL;
                const float fx = (float)(x % CELL) / (float)CELL;
                const float fy = (float)(y % CELL) / (float)CELL;
                const float sx = fx * fx * (3.0f - 2.0f * fx);
                const float sy = fy * fy * (3.0f - 2.0f * fy);

                auto H = [&](int ix, int iy)
                {
                    return Noise(((ix % N) + N) % N * CELL, ((iy % N) + N) % N * CELL, salt);
                };

                const float a  = H(cx, cy);
                const float b  = H(cx + 1, cy);
                const float c  = H(cx, cy + 1);
                const float d  = H(cx + 1, cy + 1);
                return (a * (1.0f - sx) + b * sx) * (1.0f - sy)
                     + (c * (1.0f - sx) + d * sx) * sy;
            };

            for (int y = 0; y < S; ++y)
            {
                for (int x = 0; x < S; ++x)
                {
                    Uint8* px = &groundImg.pixels[((size_t)y * S + x) * 4];

                    // 三个八度：64px 定大片明暗 / 16px 定草丛块 / 4px 定细纹
                    const float big   = Periodic(x, y, 64, 1);
                    const float mid   = Periodic(x, y, 16, 2);
                    const float fine  = Periodic(x, y,  4, 3);
                    // 权重偏中高频：大块明暗只留给大气氛，纹理主体靠 16px / 4px 两档，
                    // 这样即使 8 格重复一次，读起来也是"连续噪声"而不是"同一块花斑复读"
                    const float t = 0.40f * big + 0.36f * mid + 0.24f * fine;

                    int r = (int)(58 + 34 * t);
                    int g = (int)(96 + 48 * t);
                    int b2 = (int)(30 + 22 * t);

                    if (mid > 0.94f) { r -= 7; g -= 9; b2 -= 4; }        // 深色草簇（低对比，避免看出重复）
                    if (fine < 0.10f) { r += 8;  g += 10; b2 += 4; }     // 亮草尖

                    px[0] = (Uint8)std::clamp(r, 0, 255);
                    px[1] = (Uint8)std::clamp(g, 0, 255);
                    px[2] = (Uint8)std::clamp(b2, 0, 255);
                    px[3] = 255;
                }
            }

            CreateAndUploadTexture(device, groundImg, g_groundTexture);

            // 地面专用采样器：REPEAT 才能让世界坐标 UV 铺出去
            if (!g_groundSampler)
            {
                SDL_GPUSamplerCreateInfo si{};
                si.min_filter = SDL_GPU_FILTER_LINEAR;
                si.mag_filter = SDL_GPU_FILTER_LINEAR;
                si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
                si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
                si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
                si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
                si.max_anisotropy = 1;
                si.compare_op = SDL_GPU_COMPAREOP_NEVER;
                g_groundSampler = SDL_CreateGPUSampler(device, &si);
            }

            SDL_Log("[texture] 地面无缝草皮 %dx%d（世界坐标 UV，每 8 格重复一次）", S, S);
        }

        // 黄金方块：64×64 的金面 + 倒角亮边
        // 结构照 MC 的金块贴图：外圈 5px 是暗边（两个面交界处形成分缝），
        // 内圈左上亮、右下暗，中间是带细微颗粒的金色，再撒少量高光小点。
        {
            const int S = 64;
            ImageData goldImg;
            goldImg.width = S;
            goldImg.height = S;
            goldImg.channels = 4;
            goldImg.pixels.resize((size_t)S * S * 4);

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            for (int y = 0; y < S; ++y)
            {
                for (int x = 0; x < S; ++x)
                {
                    Uint8* px = &goldImg.pixels[((size_t)y * S + x) * 4];
                    const float n = Noise(x, y, 13);

                    // 基色：金（线性空间 ≈(236,158,16)，输出 sRGB 后是 MC 金块那种 (247,206,66) 的暖金）
                    int r = (int)(232.0f + 10.0f * n);
                    int g = (int)(152.0f + 12.0f * n);
                    int b = (int)(14.0f + 6.0f * n);

                    // 4px 见方的细微明暗格，避免整面太平
                    const int cell = ((x / 4) * 3 + (y / 4) * 5) % 4;
                    if (cell == 0)      { r -= 12; g -= 10; b -= 3; }
                    else if (cell == 3) { r += 8;  g += 8;  b += 2; }

                    // 零星高光颗粒
                    if (Noise(x, y, 31) > 0.93f) { r += 18; g += 18; b += 6; }

                    // 倒角：外圈 7px 压暗（面与面之间形成深色分缝）
                    const int edge = std::min(std::min(x, y), std::min(S - 1 - x, S - 1 - y));
                    if (edge < 7)
                    {
                        const int d = (edge < 2) ? 84 : 48;
                        r -= d; g -= (d * 3 / 4); b -= (d / 4 + 2);
                    }
                    else if (edge < 12)
                    {
                        // 内圈斜面：左上亮、右下暗（光照从左上打下来的假倒角）
                        if (x + y < S) { r += 14; g += 12; b += 4; }
                        else           { r -= 22; g -= 18; b -= 4; }
                    }

                    px[0] = (Uint8)std::clamp(r, 0, 255);
                    px[1] = (Uint8)std::clamp(g, 0, 255);
                    px[2] = (Uint8)std::clamp(b, 0, 255);
                    px[3] = 255;
                }
            }
            CreateAndUploadTexture(device, goldImg, g_goldTexture);
        }

        // ---------- 金面（地面顶面网格里的金区）：256×256 四方连续 ----------
        // 单独的 64×64 金块贴图四周有 7px 暗倒角（单个方块好看），但一片金块拼起来就成了一张网格。
        // 这里给地面顶面另配一张**没有边**的连续金面，UV 取世界坐标 + REPEAT，整片金地没有缝。
        // 用法和土面一样：片元里场函数越过金阈值的那一侧按 t8 混进来，边界是等值线曲线而非格线。
        {
            const int S = 256;
            ImageData goldGround;
            goldGround.width = S;
            goldGround.height = S;
            goldGround.channels = 4;
            goldGround.pixels.resize((size_t)S * S * 4);

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            // 周期值噪声（格点索引回绕），保证整张图四方连续
            auto Periodic = [&](int x, int y, int CELL, int salt) -> float
            {
                const int N = S / CELL;
                const int cx = x / CELL, cy = y / CELL;
                const float fx = (float)(x % CELL) / (float)CELL;
                const float fy = (float)(y % CELL) / (float)CELL;
                const float sx = fx * fx * (3.0f - 2.0f * fx);
                const float sy = fy * fy * (3.0f - 2.0f * fy);

                auto H = [&](int ix, int iy)
                {
                    return Noise(((ix % N) + N) % N * CELL, ((iy % N) + N) % N * CELL, salt);
                };

                const float a = H(cx, cy),     b = H(cx + 1, cy);
                const float c = H(cx, cy + 1), d = H(cx + 1, cy + 1);
                return (a * (1.0f - sx) + b * sx) * (1.0f - sy)
                     + (c * (1.0f - sx) + d * sx) * sy;
            };

            for (int y = 0; y < S; ++y)
            {
                for (int x = 0; x < S; ++x)
                {
                    Uint8* px = &goldGround.pixels[((size_t)y * S + x) * 4];

                    const float big  = Periodic(x, y, 128, 11);  // 极缓的金面起伏（两格一大块，避免看出棋盘）
                    const float mid  = Periodic(x, y,   4, 12);  // 4px 颗粒块
                    const float grain = Noise(x, y, 13);         // 逐像素细颗粒
                    const float tG = 0.25f * big + 0.30f * mid + 0.45f * grain;

                    int r = (int)(224.0f + 18.0f * tG);
                    int g = (int)(148.0f + 16.0f * tG);
                    int b = (int)(12.0f + 8.0f * tG);

                    // 稀疏高光颗粒（周期噪声，四方连续）
                    if (grain > 0.97f) { r += 14; g += 13; b += 4; }

                    px[0] = (Uint8)std::clamp(r, 0, 255);
                    px[1] = (Uint8)std::clamp(g, 0, 255);
                    px[2] = (Uint8)std::clamp(b, 0, 255);
                    px[3] = 255;
                }
            }

            CreateAndUploadTexture(device, goldGround, g_goldGroundTexture);
            SDL_Log("[texture] 金块无缝金面 %dx%d（世界坐标 UV，无倒角边）", S, S);
        }

        // ---------- 泥土顶面：256×256 四方连续泥土 ----------
        // 图集里的泥土象限四周有 2px 暗边（方块之间的分缝），一片泥土拼起来就成网格。
        // 这里给世界里的泥土顶面另配一张**没有边**的连续泥土，UV 取世界坐标 + REPEAT。
        {
            const int S = 256;
            ImageData dirtGround;
            dirtGround.width = S;
            dirtGround.height = S;
            dirtGround.channels = 4;
            dirtGround.pixels.resize((size_t)S * S * 4);

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            auto Periodic = [&](int x, int y, int CELL, int salt) -> float
            {
                const int N = S / CELL;
                const int cx = x / CELL, cy = y / CELL;
                const float fx = (float)(x % CELL) / (float)CELL;
                const float fy = (float)(y % CELL) / (float)CELL;
                const float sx = fx * fx * (3.0f - 2.0f * fx);
                const float sy = fy * fy * (3.0f - 2.0f * fy);

                auto H = [&](int ix, int iy)
                {
                    return Noise(((ix % N) + N) % N * CELL, ((iy % N) + N) % N * CELL, salt);
                };

                const float a = H(cx, cy),     b = H(cx + 1, cy);
                const float c = H(cx, cy + 1), d = H(cx + 1, cy + 1);
                return (a * (1.0f - sx) + b * sx) * (1.0f - sy)
                     + (c * (1.0f - sx) + d * sx) * sy;
            };

            for (int y = 0; y < S; ++y)
            {
                for (int x = 0; x < S; ++x)
                {
                    Uint8* px = &dirtGround.pixels[((size_t)y * S + x) * 4];

                    const float big   = Periodic(x, y, 64, 21);   // 大块土色深浅
                    const float mid   = Periodic(x, y, 16, 22);   // 土块 / 石子
                    const float fine  = Periodic(x, y,  4, 23);   // 4px 砂土颗粒
                    const float grain = Noise(x, y, 24);          // 逐像素

                    // 基色 (110,78,54)（和图集泥土象限同一套配色），±12 的老式抖动
                    // 主体交给逐像素颗粒，大块只留很淡的起伏 —— 石子改由 4px 粒级散布，
                    // 否则每 8 格重复一次时，那块"石子"的形状会被一眼认出来
                    float spread = -12.0f + 24.0f * (0.35f * big + 0.30f * mid + 0.35f * grain);

                    int r = (int)(110.0f + spread);
                    int g = (int)(78.0f + spread);
                    int b = (int)(54.0f + spread);

                    if (fine > 0.93f) { r -= 12; g -= 11; b -= 9; }     // 深色小石子 / 土粒
                    if (fine < 0.06f) { r += 8;  g += 7;  b += 5; }     // 亮砂粒

                    px[0] = (Uint8)std::clamp(r, 0, 255);
                    px[1] = (Uint8)std::clamp(g, 0, 255);
                    px[2] = (Uint8)std::clamp(b, 0, 255);
                    px[3] = 255;
                }
            }

            CreateAndUploadTexture(device, dirtGround, g_dirtGroundTexture);
            SDL_Log("[texture] 泥土无缝土面 %dx%d（世界坐标 UV，无接缝暗边）", S, S);
        }

        // 高草丛：64×128 一整张，背景全透明，靠 alpha 抠出草叶（片元着色器按 material==4 做 alpha 裁剪）
        // 一丛草画两遍：先铺一层矮草（填满下半部，看起来有厚度），再叠一层高草（叶尖一直伸到顶上），
        // 高度按 n^1.6 分布 → 短的居多、长的是少数，才有 MC 高草丛那种参差感。
        {
            const int S = 64, H = 128;
            ImageData tgImg;
            tgImg.width = S;
            tgImg.height = H;
            tgImg.channels = 4;
            tgImg.pixels.assign((size_t)S * H * 4, 0);   // 全透明打底

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };

            // 画一根草叶：x0 左脚位置，wPx 宽度，hPx 像素高（从图底往上），lean 每行水平漂移量
            auto Blade = [&](int x0, int wPx, int hPx, float lean, int salt)
            {
                const int top = H - hPx;
                for (int yy = top; yy < H; ++yy)
                {
                    const int shift = (int)std::lround((float)(H - 1 - yy) * lean);
                    const float t = (float)(yy - top) / (float)std::max(1, H - top);  // 0=叶尖 1=根部
                    const float lit = 1.0f - t;                                        // 越靠叶尖越亮
                    const int jit = (int)(-5.0f + 10.0f * Noise(x0, yy, salt));

                    // 基色和草方块顶面的草绿同一色系，但整体压暗一档（MC 的植物本来就比草皮深）：
                    // 线性 ≈(26,56,16) 根部 → (48,96,30) 叶尖
                    int r = (int)(26.0f + 22.0f * lit) + jit;
                    int g = (int)(56.0f + 40.0f * lit) + jit;
                    int b = (int)(16.0f + 14.0f * lit) + (jit / 2);

                    // 叶尖 3 行逐行收窄，收出尖头（不然像一排平顶的板子）
                    const int trim = (yy - top < 3) ? (3 - (yy - top)) : 0;
                    const int wNow = std::max(1, wPx - trim);

                    for (int dx = 0; dx < wNow; ++dx)
                    {
                        if (wPx > 1)
                        {
                            if (dx == wNow - 1) { r -= 9; g -= 12; b -= 4; }  // 右缘压暗
                            else if (dx == 0)   { r -= 5;  g -= 7;  b -= 2; }  // 左缘也压一点，宽叶才有厚度
                        }
                        const int x = x0 + dx + shift;
                        if (x < 0 || x >= S) continue;

                        Uint8* px = &tgImg.pixels[((size_t)yy * S + x) * 4];
                        px[0] = (Uint8)std::clamp(r, 0, 255);
                        px[1] = (Uint8)std::clamp(g, 0, 255);
                        px[2] = (Uint8)std::clamp(b, 0, 255);
                        px[3] = 255;
                    }
                }
            };

            // 第一层：矮草，铺满下半部（图的下半 = 世界坐标的下半格）
            for (int c = 0; c < S / 2; ++c)
            {
                const float n1 = Noise(c, 0, 101);
                const float n2 = Noise(c, 0, 202);
                const float n3 = Noise(c, 0, 303);
                if (n1 < 0.12f) continue;
                const int wPx = (n2 > 0.45f) ? 3 : 2;
                const int hPx = (int)((0.15f + 0.45f * n2) * (float)H);   // 19 ~ 77 px，高低拉开
                Blade(c * 2, wPx, hPx, (n3 - 0.5f) * 0.12f, 404);
            }

            // 第二层：高草，少数叶尖一直伸到顶上
            for (int c = 0; c < S / 3; ++c)
            {
                const float n1 = Noise(c, 1, 111);
                const float n2 = Noise(c, 1, 212);
                const float n3 = Noise(c, 1, 313);
                if (n1 < 0.16f) continue;
                const int wPx = (n2 > 0.5f) ? 3 : 2;
                // 草尖最高只到 117/128（≈1.8 格），像 MC 原版那样在贴图顶端留几个像素的余量：
                // 顶到最上面几行的话，双线性过滤会把 1px 的叶尖糊成沿面片顶端的一条半透明虚线。
                const float k = std::pow(n2, 1.8f);                        // 偏矮：多数中等，少数很高
                const int hPx = (int)((0.58f + 0.34f * k) * (float)H);     // 74 ~ 117 px
                Blade(c * 3 + 1, wPx, hPx, (n3 - 0.5f) * 0.16f, 414);
            }

            // 叶缘抗黑边：把透明像素的 RGB 用邻近草叶的颜色填满（alpha 仍保持 0）。
            // 双线性放大会把透明像素的 RGB 混进叶缘；透明像素若是纯黑，草叶四周就会现出一圈灰黑描边。
            for (int pass = 0; pass < 8; ++pass)
            {
                for (int y = 0; y < H; ++y)
                {
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &tgImg.pixels[((size_t)y * S + x) * 4];
                        if (px[3] != 0) continue;               // 草叶像素不动
                        if (px[0] || px[1] || px[2]) continue;  // 已经填过色

                        int r = 0, g = 0, b = 0, cnt = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                        {
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                const int nx = x + dx, ny = y + dy;
                                if (nx < 0 || nx >= S || ny < 0 || ny >= H) continue;
                                const Uint8* nb = &tgImg.pixels[((size_t)ny * S + nx) * 4];
                                if (!(nb[0] || nb[1] || nb[2])) continue;
                                r += nb[0]; g += nb[1]; b += nb[2]; ++cnt;
                            }
                        }
                        if (cnt > 0)
                        {
                            px[0] = (Uint8)(r / cnt);
                            px[1] = (Uint8)(g / cnt);
                            px[2] = (Uint8)(b / cnt);
                        }
                    }
                }
            }

            CreateAndUploadTexture(device, tgImg, g_tallGrassTexture);
        }

        // ---------- 花（红花 / 罂粟）：64×64 程序生成，alpha 抠形 ----------
        // 结构和高草一样是"竖直面片 + 贴图抠形"，区别是只有一格高：
        // 图底 = 花的根部（模型 v=1 在 y=0 处），茎从图底往上，花瓣团占上半张图。
        {
            const int S = 64, H = 64;
            ImageData flImg;
            flImg.width  = S;
            flImg.height = H;
            flImg.channels = 4;
            flImg.pixels.assign((size_t)S * H * 4, 0);   // 全透明打底

            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };
            auto Put = [&](int x, int y, int r, int g, int b)
            {
                if (x < 0 || x >= S || y < 0 || y >= H) return;
                Uint8* px = &flImg.pixels[((size_t)y * S + x) * 4];
                px[0] = (Uint8)std::clamp(r, 0, 255);
                px[1] = (Uint8)std::clamp(g, 0, 255);
                px[2] = (Uint8)std::clamp(b, 0, 255);
                px[3] = 255;
            };

            // 茎：中轴 3px，从 y=24 一直画到图底；右缘亮、左缘暗，看着有点圆柱感
            for (int y = 24; y < H; ++y)
            {
                const int jit = (int)(-4.0f + 8.0f * Noise(32, y, 11));
                Put(31, y, 30 + jit, 66 + jit, 22 + jit / 2);
                Put(32, y, 36 + jit, 78 + jit, 26 + jit / 2);
                Put(33, y, 30 + jit, 62 + jit, 20 + jit / 2);
            }

            // 两片叶子：斜着伸出去的小椭圆
            auto Leaf = [&](int cx, int cy, float rx, float ry, int salt)
            {
                for (int y = cy - (int)ry - 1; y <= cy + (int)ry + 1; ++y)
                    for (int x = cx - (int)rx - 1; x <= cx + (int)rx + 1; ++x)
                    {
                        const float dx = (float)(x - cx) / rx;
                        const float dy = (float)(y - cy) / ry;
                        if (dx * dx + dy * dy > 1.0f) continue;
                        const int jit = (int)(-6.0f + 12.0f * Noise(x, y, salt));
                        Put(x, y, 30 + jit, 70 + jit, 24 + jit / 2);
                    }
            };
            Leaf(24, 44, 5.0f, 3.0f, 21);
            Leaf(41, 36, 5.0f, 3.0f, 31);

            // 花瓣：MC 罂粟不是一整块圆饼，而是 4~5 片向外翻的圆瓣围着一颗黑心。
            // 做法：把 5 个椭圆瓣并成一个"距离场"（取每个像素到最近的瓣的归一化距离），
            // 再压暗边缘当描边，这样花瓣之间有凹陷、轮廓有起伏
            struct Petal { float cx, cy, rx, ry; };
            const Petal lobes[5] = {
                { 32.0f,  9.0f, 11.0f,  8.0f },   // 上瓣
                { 32.0f, 25.0f, 10.0f,  7.0f },   // 下瓣
                { 22.0f, 16.0f,  7.5f,  9.0f },   // 左瓣
                { 42.0f, 16.0f,  7.5f,  9.0f },   // 右瓣
                { 27.0f, 23.0f,  6.5f,  6.0f },   // 左下补一小瓣，让轮廓不对称
            };
            for (int y = 1; y <= 32; ++y)
                for (int x = 14; x <= 50; ++x)
                {
                    float best = 1e9f, bdx = 0.0f, bdy = 0.0f;
                    for (const Petal& p : lobes)
                    {
                        const float dx = (float)(x - p.cx) / p.rx;
                        const float dy = (float)(y - p.cy) / p.ry;
                        const float d2 = dx * dx + dy * dy;
                        if (d2 < best) { best = d2; bdx = dx; bdy = dy; }
                    }
                    const float wob = 0.05f * (Noise(x, y, 41) - 0.5f);
                    if (best > 1.0f + wob) continue;   // 到最近那片瓣的边缘之外 → 透明

                    const int jit = (int)(-8.0f + 16.0f * Noise(x, y, 51));
                    int r = 194 + jit, g = 32 + jit / 2, b = 26 + jit / 3;
                    if (best > 0.72f) { r -= 50; g -= 12; b -= 8; }               // 瓣缘压暗，像描边
                    if (bdx < -0.2f && bdy < -0.25f && best < 0.5f) { r += 28; g += 10; b += 6; } // 左上高光
                    Put(x, y, r, g, b);
                }

            // 花心：深红近黑的圆盘（MC 罂粟的黑心），上面撒几颗不对称的黄色花粉，
            // 注意别摆成左右对称的两点 —— 那会看成一张笑脸
            for (int y = 10; y <= 22; ++y)
                for (int x = 26; x <= 38; ++x)
                {
                    const float dx = (float)(x - 32) / 6.0f, dy = (float)(y - 16) / 6.0f;
                    if (dx * dx + dy * dy > 1.0f) continue;
                    const int jit = (int)(-6.0f + 12.0f * Noise(x, y, 71));
                    Put(x, y, 46 + jit, 18 + jit / 2, 16 + jit / 2);
                }
            for (int y = 12; y <= 20; ++y)
                for (int x = 28; x <= 36; ++x)
                {
                    const float dx = (float)(x - 32) / 4.0f, dy = (float)(y - 16) / 4.0f;
                    if (dx * dx + dy * dy > 1.0f) continue;
                    const float n = Noise(x, y, 83);
                    if (n < 0.42f) continue;                       // 大部分还是黑心，只零星几颗花粉
                    const int jit = (int)(-14.0f + 28.0f * n);
                    Put(x, y, 186 + jit, 148 + jit, 34 + jit / 2);
                }

            // 叶缘抗黑边（和高草同一套）：透明像素的 RGB 用邻居颜色填满，alpha 仍为 0，
            // 否则双线性放大时花瓣四周会出现一圈灰黑描边
            for (int pass = 0; pass < 8; ++pass)
            {
                for (int y = 0; y < H; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &flImg.pixels[((size_t)y * S + x) * 4];
                        if (px[3] != 0) continue;
                        if (px[0] || px[1] || px[2]) continue;
                        int r = 0, g = 0, b = 0, cnt = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                const int nx = x + dx, ny = y + dy;
                                if (nx < 0 || nx >= S || ny < 0 || ny >= H) continue;
                                const Uint8* nb = &flImg.pixels[((size_t)ny * S + nx) * 4];
                                if (!(nb[0] || nb[1] || nb[2])) continue;
                                r += nb[0]; g += nb[1]; b += nb[2]; ++cnt;
                            }
                        if (cnt > 0)
                        {
                            px[0] = (Uint8)(r / cnt);
                            px[1] = (Uint8)(g / cnt);
                            px[2] = (Uint8)(b / cnt);
                        }
                    }
            }

            CreateAndUploadTexture(device, flImg, g_flowerTexture);
        }

        // ---------- 骇鸟：羽毛 / 腿 / 喙三张贴图，全是 64×64 的程序化噪点色块 ----------
        // 方块方舟的动物都是"大色块 + 硬边"：羽毛按一排一排分块，腿是鳞片格子，喙是橙黄带竖纹。
        {
            const int S = 64;
            auto Noise = [&](int x, int y, int salt) -> float
            {
                uint32_t v = (uint32_t)(x * 374761393u + y * 668265263u + salt * 2246822519u);
                v = (v ^ (v >> 13)) * 1274126177u;
                return (float)((v ^ (v >> 16)) % 1000u) / 999.0f;
            };
            auto Init = [&](ImageData& img)
            {
                img.width = S; img.height = S; img.channels = 4;
                img.pixels.assign((size_t)S * S * 4, 0);
            };

            // ---- 羽毛：暖深褐，每 8 行一排羽毛，排下缘压暗、上缘提亮；每 4 列一道羽枝 ----
            {
                ImageData img;
                Init(img);
                for (int y = 0; y < S; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &img.pixels[((size_t)y * S + x) * 4];
                        int r = 46, g = 40, b = 36;     // 近黑的深褐羽毛（光照会抬亮 1.5~1.8 倍）
                        const int row = y % 8;
                        if (row == 7)      { r -= 26; g -= 22; b -= 18; }   // 羽尖的暗边
                        else if (row == 0) { r += 22; g += 18; b += 14; }   // 羽根的高光
                        if ((x % 4) == 0)  { r -= 8;  g -= 7;  b -= 6;  }   // 羽枝
                        // 16px 见方的羽毛团块明暗，让整张脸不至于一块死色
                        const int cell = ((x / 16) * 3 + (y / 16) * 5) % 3;
                        if (cell == 0)      { r -= 14; g -= 12; b -= 10; }
                        else if (cell == 2) { r += 12; g += 10; b += 8;  }
                        const int n = (int)(-11.0f + 22.0f * Noise(x, y, 111));
                        px[0] = (Uint8)std::clamp(r + n, 0, 255);
                        px[1] = (Uint8)std::clamp(g + n, 0, 255);
                        px[2] = (Uint8)std::clamp(b + n, 0, 255);
                        px[3] = 255;
                    }
                CreateAndUploadTexture(device, img, g_terrorBodyTexture);
            }

            // ---- 腿：灰褐鳞片，4px 一格，格子边框压暗、里面带噪点 ----
            {
                ImageData img;
                Init(img);
                for (int y = 0; y < S; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &img.pixels[((size_t)y * S + x) * 4];
                        int r = 88, g = 76, b = 62;
                        // 只做横向的鳞片分节（原来 4px 网格会看成编筐），再补一点纵向明暗起伏
                        if ((y % 6) == 0) { r -= 30; g -= 26; b -= 20; }
                        else if ((y % 6) == 1) { r += 12; g += 10; b += 8; }
                        if (((x / 3) % 2) == 0) { r -= 5; g -= 4; b -= 3; }
                        const int n = (int)(-11.0f + 22.0f * Noise(x, y, 131));
                        px[0] = (Uint8)std::clamp(r + n, 0, 255);
                        px[1] = (Uint8)std::clamp(g + n, 0, 255);
                        px[2] = (Uint8)std::clamp(b + n, 0, 255);
                        px[3] = 255;
                    }
                CreateAndUploadTexture(device, img, g_terrorLegTexture);
            }

            // ---- 喙 / 眼：橙黄，竖直的角质纹 + 上亮下暗 ----
            {
                ImageData img;
                Init(img);
                for (int y = 0; y < S; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &img.pixels[((size_t)y * S + x) * 4];
                        int r = 186, g = 92, b = 22;
                        if ((x % 5) == 0) { r -= 30; g -= 22; b -= 14; }        // 角质竖纹
                        if (y < 6)        { r += 12; g += 14; b += 10; }        // 上喙脊的高光
                        if (y > S - 10)   { r -= 34; g -= 26; b -= 18; }        // 喙根压暗
                        const int n = (int)(-11.0f + 22.0f * Noise(x, y, 151));
                        px[0] = (Uint8)std::clamp(r + n, 0, 255);
                        px[1] = (Uint8)std::clamp(g + n, 0, 255);
                        px[2] = (Uint8)std::clamp(b + n, 0, 255);
                        px[3] = 255;
                    }
                CreateAndUploadTexture(device, img, g_terrorBeakTexture);
            }

            // ---- 云：白蓝色软团块。方块云没有细节纹理，只有大块的明暗，靠"低频噪声"做出体积感 ----
            // 注意：立方体六个面共用同一张 0~1 的贴图，四边会互相接缝，所以噪声的对比度必须压得很低。
            {
                ImageData img;
                Init(img);
                for (int y = 0; y < S; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &img.pixels[((size_t)y * S + x) * 4];
                        // 基色是偏蓝的灰白（光照会把它抬到接近纯白，别一上来就给 255 会糊成一片）
                        int r = 206, g = 216, b = 232;
                        const float lump = Noise(x / 8, y / 8, 211);     // 8px 团块：云的鼓包
                        const float fine = Noise(x, y, 223);              // 细噪点：避免一片死白
                        const int d = (int)(-26.0f * (1.0f - lump)) + (int)(-5.0f * (1.0f - fine));
                        r += d; g += d; b += (int)(d * 0.75f);            // 暗处偏蓝，亮处偏白
                        px[0] = (Uint8)std::clamp(r, 0, 255);
                        px[1] = (Uint8)std::clamp(g, 0, 255);
                        px[2] = (Uint8)std::clamp(b, 0, 255);
                        px[3] = 255;
                    }
                CreateAndUploadTexture(device, img, g_cloudTexture);
            }

            // ---- 矮草丛：方块方舟的草是"黄绿、粗、硬边"的厚叶片 ----
            // 竖向渐变：叶尖（v=0 / 贴图上半）明显更亮更黄，叶根更暗更绿 —— 每片叶子的侧面都吃这一列渐变
            {
                ImageData img;
                Init(img);
                for (int y = 0; y < S; ++y)
                    for (int x = 0; x < S; ++x)
                    {
                        Uint8* px = &img.pixels[((size_t)y * S + x) * 4];
                        // 基色：深一点的草绿 —— 实时光照会把基色抬亮 1.5~1.8 倍，
                        // 给 (104,148,56) 出来是发白的黄绿，和草地糊成一片；压到 66/108/36 才是"深绿草叶"
                        int r = 66, g = 108, b = 36;
                        // 上亮下暗：叶尖（y 小）提亮、叶根（y 大）压暗
                        const int up = (int)((S - 1 - y) / (float)(S - 1) * 34.0f) - 22;
                        r += up; g += up + 4; b += (int)(up * 0.55f);
                        // 每 9 列一道纵向叶脉，暗一点，让叶片不是一块死色
                        if ((x % 9) == 4) { r -= 16; g -= 14; b -= 8; }
                        // 16px 大块的明暗（同一丛里几片叶子不会一个色）
                        const int cell = ((x / 16) * 3 + (y / 16) * 5) % 3;
                        if (cell == 0)      { r -= 12; g -= 11; b -= 6; }
                        else if (cell == 2) { r += 10; g += 9;  b += 5; }
                        const int n = (int)(-12.0f + 24.0f * Noise(x, y, 241));
                        px[0] = (Uint8)std::clamp(r + n, 0, 255);
                        px[1] = (Uint8)std::clamp(g + n, 0, 255);
                        px[2] = (Uint8)std::clamp(b + n, 0, 255);
                        px[3] = 255;
                    }
                CreateAndUploadTexture(device, img, g_grassTuftTexture);
            }

            // ---- 八重神子模型图集：MMD .pmx 里的 4 张贴图（颜 / 体 / 髪 / 肌），2×2 拼成 2048²，线性空间
            {
                ImageData img = LoadImageRGBA("textures/yae_atlas.png");
                if (img.pixels.empty())
                {
                    SDL_Log("[texture] textures/yae_atlas.png not found, using flat fallback");
                    const int w = 4, h = 4;
                    img.width = w;
                    img.height = h;
                    img.channels = 4;
                    img.pixels.resize((size_t)w * h * 4);
                    for (int y = 0; y < h; ++y)
                        for (int x = 0; x < w; ++x)
                        {
                            Uint8* px = &img.pixels[((size_t)y * w + x) * 4];
                            px[0] = 160; px[1] = 130; px[2] = 150; px[3] = 255;
                        }
                }
                else
                {
                    SDL_Log("[texture] loaded yae_atlas.png %dx%d", img.width, img.height);
                }
                CreateAndUploadTexture(device, img, g_yaeTexture);
            }

            // ramp 图集（material 9 的 NPR）：只有 CUTEKALI_NPR_RAMP=1/2 才加载，默认不设 → 空 → 走解析式。
            // 128×8 都不到 4KB，但保持"不设 env 不加载"的一致规则。
            if (NprRampMode() > 0.5f)
            {
                ImageData rimg = LoadImageRGBA("textures/yae_ramp.png");
                if (!rimg.pixels.empty())
                {
                    CreateAndUploadTexture(device, rimg, g_yaeRampTexture);
                    SDL_Log("[texture] ramp atlas ON: yae_ramp.png %dx%d (mode %d)",
                            rimg.width, rimg.height, (int)NprRampMode());
                }
                else
                {
                    SDL_Log("[texture] yae_ramp.png 缺失，NPR 退回解析式");
                }
            }

            // 调试：纯色 albedo（把烘死的明暗去掉，明暗只由 shader 给）。CUTEKALI_YAE_FLAT=1 才加载，
            // 默认不设 → g_yaeFlatTexture 为空 → 走原来的明暗贴图，默认路径零影响。
            if (const char* flatEnv = std::getenv("CUTEKALI_YAE_FLAT"); flatEnv && flatEnv[0] != '0')
            {
                ImageData fimg = LoadImageRGBA("textures/yae_atlas_flat.png");
                if (!fimg.pixels.empty())
                {
                    CreateAndUploadTexture(device, fimg, g_yaeFlatTexture);
                    SDL_Log("[texture] flat albedo ON: yae_atlas_flat.png %dx%d", fimg.width, fimg.height);
                }
                else
                {
                    SDL_Log("[texture] yae_atlas_flat.png 缺失，继续用明暗版");
                }
            }

            // 八重神子的 spa 高光贴图（头发高光遮罩，白底 + 粉白笔触，和发 UV 同一套坐标）
            ImageData spaImg = LoadImageRGBA("textures/yae_spa.png");
            if (spaImg.pixels.empty())
            {
                SDL_Log("[texture] yae_spa.png 缺失，spa 高光层关闭");
            }
            else
            {
                SDL_Log("[texture] loaded yae_spa.png %dx%d", spaImg.width, spaImg.height);
                CreateAndUploadTexture(device, spaImg, g_yaeSpaTexture);
            }

            // ---- 色块角色的距离场图集：离线烘好的一张 RGBA（RGB=每层纯色，A=有符号距离）----
            // 6 列 5 行、每格 384×576、band 5 px，一次上传，色块角色只靠这一张贴图
            {
                // CUTEKALI_SDFHAND=1：改用离线烘的"手已位移"图集（sdf_char_final_hand.png），
                // 用来量静态位移的破洞——只有 view2 那一格被改过，其余格原样。
                static const bool handTest = [] { const char* e = std::getenv("CUTEKALI_SDFHAND"); return e && e[0] != '0'; }();
                const char* sdfPath = PdParts() ? "textures/paperdoll_atlas.png"
                                   : (handTest ? "textures/sdf_char_final_hand.png"
                                   : (SdfFinalMode() ? "textures/sdf_char_final.png" : "textures/sdf_char.png"));
                ImageData sdfImg = LoadImageRGBA(sdfPath);
                if (sdfImg.pixels.empty())
                {
                    SDL_Log("[texture] 色块角色图集缺失（%s），不绘制", sdfPath);
                }
                else
                {
                    SDL_Log("[texture] loaded sdf atlas %s %dx%d (%s)", sdfPath, sdfImg.width, sdfImg.height,
                            PdParts() ? "paperdoll parts 3-layer" : (handTest ? "hand-shift test" : (SdfFinalMode() ? "final 1-sample" : "layered")));
                    CreateAndUploadTexture(device, sdfImg, g_sdfCharTexture);
                }
            }

            // ---- CuteKali 帧图集：frames 0..102.png 离线拼成的 8 列 × 13 行、每格 392×588 ----
            // 只上传这一张；换帧只换采样格，不动显存。图集缺失时退回原来的纸片人，不影响进游戏。
            // 文件名跟着主角走：先找 cuteKali_frames.png，旧名 luce_frames.png 也认（兜底）。
            {
                std::string atlasPath = "textures/cuteKali_frames.png";
                ImageData frImg = LoadImageRGBA(atlasPath.c_str());
                if (frImg.pixels.empty())
                {
                    atlasPath = "textures/luce_frames.png";          // 旧主角名的图集，兼容用
                    frImg = LoadImageRGBA(atlasPath.c_str());
                }
                if (frImg.pixels.empty())
                {
                    SDL_Log("[texture] 帧图集缺失（textures/cuteKali_frames.png），CuteKali 仍按纸片人绘制");
                }
                else
                {
                    SDL_Log("[texture] loaded CuteKali 帧图集 %dx%d（%d 列 × %d 行，共 %d 帧）",
                            frImg.width, frImg.height, CUTEKALI_FRAME_COLS, CUTEKALI_FRAME_ROWS, CUTEKALI_FRAME_COUNT);
                    CreateAndUploadTexture(device, frImg, g_cuteKaliFrameTexture);
                }
            }


        }

        CreateSampler(device);
    }

    // ========== 窗口尺寸记录 ==========
    inline Uint32 g_windowW = 1280;
    inline Uint32 g_windowH = 720;

    inline void HandleWindowEvent(const SDL_Event& e)
    {
        if (e.type == SDL_EVENT_WINDOW_RESIZED)
        {
            g_windowW = (Uint32)e.window.data1;
            g_windowH = (Uint32)e.window.data2;
        }
    }
}

// ========== 几何模型生成器（每个模型一个独立头文件，位于 Models/） ==========
#include "Models/Model_GrassBlock.h"   // 草方块地面（替换原平面地板）
#include "Models/Model_DirtBlock.h"    // 泥土方块（六面共用草方块图集里的泥土象限）
#include "Models/Model_TallGrass.h"   // 高草丛（两块高的交叉面片，alpha 抠形）
#include "Models/Model_Flower.h"      // 花（一格高的交叉面片，红罂粟贴图 + alpha 抠形）
#include "Models/Model_SkyDome.h"     // 天空穹顶（巨大球壳内壁，按视线方向做竖直渐变）
#include "Models/Model_BoxUtil.h"    // 共用方块拼装工具（AppendBox），骇鸟 / 云层还在用
#include "Models/Model_TerrorBird.h"   // 骇鸟（方块方舟风格的方块化恐鸟：长腿 + 大喙 + 羽冠）
#include "Models/Model_GrassTuft.h"    // 矮草丛（方块方舟风格的厚叶片草：4 片外叶 + 1 片中心叶）
#include "Models/Model_TextQuad.h"     // UI 文字方片（屏幕空间，material 6 专用）
#include "Models/Model_PaperDoll.h" // 纸片人（单位方片，形状在片元里用 SDF 现画）
#include "Models/Model_TriProbe.h"  // 控制点探针（1×1 方片，material 11：控制点做真透视投影）
#include "Models/Model_GltfImport.h"   // 外部 GLB 模型导入（雷电将军：下载 → 解析 → 顶点写进 .Model）
#include "Models/Model_Rock.h"         // 石头：GLB → 逐三角形拆开的硬边顶点（material 15）
#include "Models/Model_Tree.h"         // 树：树干 / 叶团两套程序化硬边网格（material 15 的 vr=1 / vr=4）
#include "Models/Model_DeadTree.h"     // 枯树：单网格（主干 + 断枝），断口用 uv.x=1 打标（material 15 的 vr=5）

// ========== 世界区块流式加载（放到所有模型之后，才能用到 AppendBoxAtlasUV 这些生成器） ==========
#include "World_Stream.h"

// ========== 网格二进制缓存（读/写/上传），依赖上面的 Vertex 与上传函数 ==========
#include "Mesh_Bin.h"


// ========== 主渲染帧（原 Luce.cpp 的 RenderFrame 与它专用的屏显资源，搬到这里）==========
// 只给 Luce.cpp 这一份 TU 用；写成 inline，将来别的翻译单元再 include 本头也不会重定义。
// 依赖：EnGine:: 下的相机 / 光照 / 上传函数 / 纹理全局，以及 GeometrySet 和世界区块数据。

// UI 文字贴图：启动时由 SDL3_ttf 把字体里的 "Hello world" 烘成一张带 alpha 的位图，
// 之后每帧只用一块屏幕空间方片（material 6）贴上去，不再碰字体库
inline SDL_GPUTexture* g_uiTextTexture = EMPTYPOINTER;
inline int g_uiTextW = 0;
inline int g_uiTextH = 0;

// 左下角的占用小字（CPU 型号 / 显存 / 内存）：Window 每秒用 SDL3_ttf 重画一张小位图再传上来，
// 走的还是 material 6 的屏幕空间方片，只是摆到屏幕左下角
inline SDL_GPUTexture* g_hudTexture = EMPTYPOINTER;
inline int g_hudW = 0;
inline int g_hudH = 0;

// 左上角头像右边那三条圆角状态条：Window 烘一张位图（粉 / 渐青 / 棕，黑边 + 倒角）传上来，
// RenderFrame 按头像右边缘定位、按 swapH/1080 等比贴，同样走 material 6
inline SDL_GPUTexture* g_topBarsTexture = EMPTYPOINTER;
inline int g_topBarsW = 0;
inline int g_topBarsH = 0;

// CuteKali 的生命值：血条（最上面那条粉）的填充长度和悬浮提示的「生命值 XX」都读这两个值。
// 改 g_cuteKaliHp 就会同时改血条长度和提示文字 —— Window 那边每帧比对一次比例，变了才重烘位图。
inline float g_cuteKaliHp = 75.0f;
inline float g_cuteKaliHpMax = 100.0f;

// 悬浮提示（鼠标压在头像上 / 压在最上面那条血条上时，头像下方出现一行字）：
// 文字位图由 Window 烘好传上来，位置也由 Window 算（左上角像素），这里只负责按 material 6 画出去。
// g_tipShow 为 false 就不画 —— 鼠标一移开，字立刻消失。
inline SDL_GPUTexture* g_tipTexture = EMPTYPOINTER;
inline int   g_tipW = 0;
inline int   g_tipH = 0;
inline bool  g_tipShow = false;
inline float g_tipLeftPx = 0.0f;   // 方片左上角，窗口物理像素
inline float g_tipTopPx = 0.0f;

// 世界时钟（游戏内 HUD）：齿轮按钮左边一小块，显示「第 N 天 HH:MM」，暂停时后面挂「（暂停）」。
// 和悬浮提示同一条路：文字位图由 Window 烘好传上来，位置也由 Window 按齿轮矩形算出（左上角像素）。
inline SDL_GPUTexture* g_clockTexture = EMPTYPOINTER;
inline int   g_clockW = 0;
inline int   g_clockH = 0;
inline bool  g_clockShow = false;
inline float g_clockLeftPx = 0.0f;
inline float g_clockTopPx = 0.0f;

// 桌面图标贴图：OutPut/resources/Desktop 里的 CuteKali.png（屏幕左上角那一张；旧名 Luce.png 也认）
// 和 UI 文字同一条路 —— 屏幕空间单位方片（material 6），只是采样的是这张 PNG。
// 以前这里并排画三张（1.png / 2.png / 3.png，爱心 / 胃 / 脑），现在只留一张：
// 张数就是数组长度，改动要同时改 Window.cpp 的载入循环（文件名表在那里）。
inline const int kDesktopImageCount = 1;
inline SDL_GPUTexture* g_desktopTexture[kDesktopImageCount] = { EMPTYPOINTER };
inline int g_desktopW[kDesktopImageCount] = { 0 };
inline int g_desktopH[kDesktopImageCount] = { 0 };

inline const short Game_main_menu_image = 82;
inline SDL_GPUTexture* menuTexture[Game_main_menu_image] = { EMPTYPOINTER };
inline int menuWidth[Game_main_menu_image] = { 0, 0, 0 };
inline int menuHeight[Game_main_menu_image] = { 0, 0, 0 };

// 一套几何的顶点/索引缓冲与索引计数（三种几何各一份）
struct GeometrySet
{
    SDL_GPUBuffer* vbuf = EMPTYPOINTER;
    SDL_GPUBuffer* ibuf = EMPTYPOINTER;
    Uint32 indexCount = 0;
};

// 八重神子的走路循环：24 帧姿势 + 1 帧静止，离线烘在一个大顶点缓冲里，帧间靠 vertexOffset 切换
inline const int kYaeFrameVerts = 22409;     // 本体每帧顶点数
inline const int kYaeSpaFrameVerts = 2870;   // spa 高光层每帧顶点数
inline const int kYaeCycleFrames = 24;       // 循环帧数（1 秒走完一个来回步）
inline const int kYaeRestFrame = 24;         // 最后一帧是静止姿势（W/S 松开时用）

// ========== 一帧的全部 GPU 工作都在这里 ==========
// 顺序（改任何一步的位置之前先读完这段，顺序不是随意的）：
//
//   1. Acquire 交换链（非阻塞）—— 拿不到就直接作废本帧，见函数尾的 else 分支
//   2. shadow pass        只写聚光灯视角的深度图，不写颜色；一批 shape 明确跳过（地面/薄面片/天空/云）
//   3. 主 pass 开始       MSAA 颜色目标 + 深度目标，store_op = RESOLVE 到交换链
//   4. 绑公共采样器        normal / height / shadow / roughness / metallic / ramp 六张，只有 albedo 逐实例绑
//   5. 第一批：非描边实例  含天空穹顶、地面、世界区块这类"大网格"，必须先画完
//   6. 第二批：要描边的实例 每件都是「外扩壳 → 本体」，壳必须在本体之前、
//                        而且必须在背景之后（否则天空会把轮廓盖回去）
//   7. 第三批：material 1  玻璃单独最后画（要透出已画好的背景，混合才正确）
//   8. UI 层（material 6）  面板 → 桌面图 → 三条状态条 → 两枚按钮 → HUD 小字，全是屏幕空间方片，深度 0
//
// 实例顺序就是绘制顺序：这个引擎没有排序，靠调用方（Window.cpp 的 drawList）排好。
inline void RenderFrame
(
    SDL_GPUDevice* device,
    SDL_Window* window,
    SDL_GPUGraphicsPipeline* pipeline,
    SDL_GPUGraphicsPipeline* shadowPipeline,
    SDL_GPUGraphicsPipeline* outlinePipeline,
    SDL_GPUGraphicsPipeline* outlineBrightPipeline,
    SDL_GPUGraphicsPipeline* spaPipeline,
    // 可选：半透明管线（material 18 的史莱姆）。传空指针就整批跳过，其余照常运行
    SDL_GPUGraphicsPipeline* transparentPipeline,
    SDL_GPUTextureFormat swapchainFormat,
    const GeometrySet* geom,
    const std::vector<ModelInstance>& instances,
    const DirectX::XMFLOAT3* geomCenter,
    // 可选：游戏内的屏幕按钮（material 6 的方片），传空纹理就不画
    SDL_GPUTexture* uiButtonTex = EMPTYPOINTER,
    const SDL_FRect& uiButtonRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f },
    // 可选：第二枚屏幕按钮（右下角的设置）
    SDL_GPUTexture* uiButton2Tex = EMPTYPOINTER,
    const SDL_FRect& uiButton2Rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f },
    // 可选：整块 UI 面板（存档信息 / 输入框），带自己的 alpha
    SDL_GPUTexture* uiOverlayTex = EMPTYPOINTER,
    const SDL_FRect& uiOverlayRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })
{
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);

    // 走路帧：靠 W/S 驱动（EnGine::UpdateModelMove 在按住 W/S 时推进 g_walkPhase），
    // 松开后权重归零 → 回到最后一帧的静止姿势
    const int cycleFrame = ((int)(EnGine::g_walkPhase / 6.28318548f * (float)kYaeCycleFrames)) % kYaeCycleFrames;
    const int yaeFrame = (EnGine::g_walkAmount > 0.02f) ? cycleFrame : kYaeRestFrame;
    const int yaeVOff = yaeFrame * kYaeFrameVerts;
    const int yaeSpaVOff = yaeFrame * kYaeSpaFrameVerts;

    SDL_GPUTexture* swapchainTex = EMPTYPOINTER;
    Uint32 swapW = 0, swapH = 0;
    // `swapW` / `swapH` 是 `SDL_WaitAndAcquireGPUSwapchainTexture` 的**输出参数**：这次拿到的交换链贴图有多少像素宽、多少高

    // 用**非阻塞**的 Acquire 取代 WaitAndAcquire：
    // 窗口最小化 / 被别的窗口完全遮住 / 拖到屏幕外时，D3D12 后端可能一直等不到可用的交换链图像，
    // 主线程就卡死在这个函数里 —— 消息泵不跑 → Windows 给窗口挂上"未响应"。
    // 非阻塞版本拿不到就作废这一帧，主循环照常呼吸。
    SDL_AcquireGPUSwapchainTexture(cmd, window, &swapchainTex, &swapW, &swapH);

    if (swapchainTex)
    {
        // 阴影深度图（固定分辨率，一次性创建）
        EnGine::EnsureShadowTexture(device);

        // ===== pass 1：聚光灯视角深度 pass，渲染阴影深度图（不写颜色） =====
        if (shadowPipeline && EnGine::g_shadowTexture)
        {
            SDL_GPUDepthStencilTargetInfo shadowDepthTarget{};
            shadowDepthTarget.texture = EnGine::g_shadowTexture;
            shadowDepthTarget.clear_depth = 1.0f;
            shadowDepthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
            shadowDepthTarget.store_op = SDL_GPU_STOREOP_STORE; // 主 pass 要采样，必须保留
            shadowDepthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
            shadowDepthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
            shadowDepthTarget.cycle = false;

            SDL_GPURenderPass* shadowPass = SDL_BeginGPURenderPass(cmd, EMPTYPOINTER, 0, &shadowDepthTarget);

            SDL_BindGPUGraphicsPipeline(shadowPass, shadowPipeline);

            // 视口 / 裁剪框：显式钉成阴影图分辨率（1024×1024），不依赖后端默认值
            SDL_GPUViewport shadowVp{};
            shadowVp.x = 0.0f;
            shadowVp.y = 0.0f;
            shadowVp.w = (float)EnGine::SHADOW_MAP_SIZE;
            shadowVp.h = (float)EnGine::SHADOW_MAP_SIZE;
            shadowVp.min_depth = 0.0f;
            shadowVp.max_depth = 1.0f;
            SDL_SetGPUViewport(shadowPass, &shadowVp);

            SDL_Rect shadowSc{ 0, 0,(int)EnGine::SHADOW_MAP_SIZE, (int)EnGine::SHADOW_MAP_SIZE };
            SDL_SetGPUScissor(shadowPass, &shadowSc);

            for (const ModelInstance& inst : instances)
            {
                if (inst.shape == 0) continue; // 草方块地面只接收阴影，不投射
                if (inst.shape == 8) continue; // 高草丛是 alpha 抠的薄面片，阴影 pass 不做裁剪，投出来会是一整块矩形
                if (inst.shape == 9) continue; // 天空穹顶不参与阴影（它包住整个场景，否则会把全场糊死）
                if (inst.shape == 10) continue; // 区块里的黄金方块是地面层，和草方块一样只接收阴影
                if (inst.shape == 12) continue; // 区块里的高草丛是 alpha 抠的薄面片，阴影 pass 不裁剪
                if (inst.shape == 13) continue; // 花也是 alpha 抠的薄面片
                if (inst.shape == 14) continue; // 区块里的花同理
                if (inst.shape == 18) continue; // 云不投影（它在天上，否则整个场景会被压上一层假阴影）
                if (inst.shape == 19) continue; // 随机云层同理
                if (inst.shape == 22) continue; // 世界里的矮草丛：几千丛薄叶片，投影收益远小于开销
                if (inst.shape == 30) continue; // 纸片人是永远正对相机的薄方片，投影只会是一整块矩形
                if (inst.shape == 31) continue; // 控制点探针同理：只是调试用的公告板
                if (inst.shape < 0 || inst.shape > 31) continue;
                const GeometrySet& g = geom[inst.shape];
                // 网格可能没建出来（缺 .Model / 该类方块本帧为空）：绑 NULL 缓冲会让
                // D3D12_BindVertexBuffers 直接空指针崩溃，这里必须跳过
                if (!g.vbuf || !g.ibuf || g.indexCount == 0) continue;

                SDL_GPUBufferBinding vbBind{ g.vbuf, 0 };
                SDL_BindGPUVertexBuffers(shadowPass, 0, &vbBind, 1);

                SDL_GPUBufferBinding ibBind{ g.ibuf, 0 };
                SDL_BindGPUIndexBuffer(shadowPass, &ibBind,
                    SDL_GPU_INDEXELEMENTSIZE_32BIT);

                EnGine::PushShadowVertexConstants(cmd, 0, inst);

                // 八重神子在走路循环里：阴影也用同一帧的顶点，不然影子会对不上
                int shadowVOff = (inst.shape == 28) ? yaeVOff : 0;
                SDL_DrawGPUIndexedPrimitives(
                    shadowPass, g.indexCount, 1, 0, shadowVOff, 0);
            }

            SDL_EndGPURenderPass(shadowPass);
        }

        // ===== pass 2：主场景渲染 =====
        // 深度纹理重建/复用
        EnGine::EnsureDepthTexture(device, swapW, swapH);
        // MSAA 颜色纹理重建/复用，pass 结束 resolve 到交换链
        EnGine::EnsureMSAAColorTexture(device, swapW, swapH, swapchainFormat);

        // 颜色目标：先渲染到多重采样 MSAA 纹理，结束时 resolve 到交换链
        SDL_GPUColorTargetInfo colorTarget{};
        colorTarget.texture = EnGine::g_msaaColorTexture;
        colorTarget.clear_color = { 0.1f, 0.1f, 0.1f, 1.0f };
        colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
        colorTarget.store_op = SDL_GPU_STOREOP_RESOLVE;
        colorTarget.resolve_texture = swapchainTex;
        colorTarget.resolve_mip_level = 0;
        colorTarget.resolve_layer = 0;
        colorTarget.cycle = false;
        colorTarget.cycle_resolve_texture = false;

        // 深度目标
        SDL_GPUDepthStencilTargetInfo depthTarget{};
        depthTarget.texture = EnGine::g_depthTexture;
        depthTarget.clear_depth = 1.0f;
        depthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
        depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
        depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        depthTarget.cycle = false;

        SDL_GPURenderPass* renderPass = SDL_BeginGPURenderPass(cmd, &colorTarget, 1, &depthTarget);

        // 绑定管线
        SDL_BindGPUGraphicsPipeline(renderPass, pipeline);

        // 视口 / 裁剪框：物理像素尺寸（swapW/swapH），与 aspect 保持同一套数值
        SDL_GPUViewport mainVp{};
        mainVp.x = 0.0f;
        mainVp.y = 0.0f;
        mainVp.w = (float)swapW;
        mainVp.h = (float)swapH;
        mainVp.min_depth = 0.0f;
        mainVp.max_depth = 1.0f;
        SDL_SetGPUViewport(renderPass, &mainVp);

        SDL_Rect mainSc{ 0, 0, (int)swapW, (int)swapH };
        SDL_SetGPUScissor(renderPass, &mainSc);

        // 纹理 + 采样器绑定（slot 1 ↔ t1/s1），法线贴图复用同一个采样器
        // 抽成 lambda：描边 pass 切过管线之后要重新绑一遍（D3D12 换管线不保证描述符表还在）
        auto bindAuxSamplers = [&]()
            {
                if (EnGine::g_normalTexture && EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding normalBinding{};
                    normalBinding.texture = EnGine::g_normalTexture;
                    normalBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 1, &normalBinding, 1);
                }

                // 高度贴图绑定（slot 2 ↔ t2/s2），视差映射用，复用同一个采样器
                if (EnGine::g_heightTexture && EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding heightBinding{};
                    heightBinding.texture = EnGine::g_heightTexture;
                    heightBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 2, &heightBinding, 1);
                }

                // 阴影深度图绑定（slot 3 ↔ t3/s3），主 pass 采样判定遮挡
                if (EnGine::g_shadowTexture && EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding shadowBinding{};
                    shadowBinding.texture = EnGine::g_shadowTexture;
                    shadowBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 3, &shadowBinding, 1);
                }

                // 粗糙度贴图绑定（slot 4 ↔ t4/s4），PBR 微表面宽度
                if (EnGine::g_roughnessTexture && EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding roughBinding{};
                    roughBinding.texture = EnGine::g_roughnessTexture;
                    roughBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 4, &roughBinding, 1);
                }

                // 金属度贴图绑定（slot 5 ↔ t5/s5），PBR 反射/漫反射占比
                if (EnGine::g_metallicTexture && EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding metalBinding{};
                    metalBinding.texture = EnGine::g_metallicTexture;
                    metalBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 5, &metalBinding, 1);
                }

                // ramp 图集绑定（slot 6 ↔ t6/s6）：只有 material 9 的 NPR 档位会采；
                // 没加载时退回 albedo，避免给 D3D12 绑空描述符（此时 cNpr2.x=0，不会被采样）。
                if (EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding rampBinding{};
                    rampBinding.texture = EnGine::g_yaeRampTexture ? EnGine::g_yaeRampTexture : EnGine::g_yaeTexture;
                    rampBinding.sampler = EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 6, &rampBinding, 1);
                }

                // 土面绑定（slot 7 ↔ t7/s7）：只有 material 8 的"地面顶面"实例（shape 23）会采。
                // 草格 / 泥格 / 金格的顶面共用一套网格，边界由片元按世界等值线切，
                // 落在泥那一侧的像素就从这里混进土面贴图。必须用 REPEAT（g_groundSampler），
                // 因为它的 UV 是世界坐标、会超出 0..1。
                if (EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding dirtBinding{};
                    dirtBinding.texture = EnGine::g_dirtGroundTexture ? EnGine::g_dirtGroundTexture : EnGine::g_groundTexture;
                    dirtBinding.sampler = EnGine::g_groundSampler ? EnGine::g_groundSampler : EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 7, &dirtBinding, 1);
                }

                // 金面绑定（slot 8 ↔ t8/s8）：同一套"地面顶面"网格，场函数越过金阈值的那一侧采这里。
                // 金面是 256×256 四方连续、无倒角边，同样按世界坐标 UV + REPEAT 平铺。
                if (EnGine::g_albedoSampler)
                {
                    SDL_GPUTextureSamplerBinding goldBinding{};
                    goldBinding.texture = EnGine::g_goldGroundTexture ? EnGine::g_goldGroundTexture : EnGine::g_groundTexture;
                    goldBinding.sampler = EnGine::g_groundSampler ? EnGine::g_groundSampler : EnGine::g_albedoSampler;
                    SDL_BindGPUFragmentSamplers(renderPass, 8, &goldBinding, 1);
                }
            };

        bindAuxSamplers();

        // 描边（反向外扩 / inverted hull）：先画一个"朝 8 个方向各偏 widthPx 像素"的膨胀壳，
        // 本体随后整片盖在壳上，只有比本体轮廓多出来的那一圈留在外面 → 一圈等宽墨线。
        // 必须在背景（地面、天空穹顶）之后画，否则天空会把轮廓重新盖掉。
        // 「黑体 + 亮边」：先画宽的深色墨线，再叠一层窄的冷白亮边，本体再盖住中心
        // ⇒ 黑体外面依次是「亮边（窄）→ 墨线（宽）」，两层都靠描边管线实现。
        // 纸片人方向扇区：角色朝向 vs 相机方位 -> 0 正 / 1 侧 / 2 背 / 3 侧镜像。
        // 只换片元里那张画，不动几何（公告板永远正对相机，见 vs_main 的 xExtra.w 分支）。
        // 每帧每个实例都要算一次（画本体之前），算完 PushFragmentConstants 会把它塞进 pbr.z。
        // 注意：yaw = 0 时模型正面朝 +Z（和八重神子一致），所以正面 f = (sin(yaw), cos(yaw))。
        auto updatePaperSector = [&](const ModelInstance& inst)
            {
                EnGine::g_paperSector = 0.0f;
                if (inst.material != 10) return;

                const float fx = -std::sin(inst.yaw), fz = -std::cos(inst.yaw);   // 角色正面朝向
                float vx = EnGine::g_camPos.x - inst.position.x;
                float vz = EnGine::g_camPos.z - inst.position.z;
                const float len = std::sqrt(vx * vx + vz * vz);
                if (len > 1e-4f) { vx /= len; vz /= len; }
                const float front = fx * vx + fz * vz;          // 1 = 相机正对门面，-1 = 正对后脑
                const float sideD = fx * vz - fz * vx;          // 叉积 Y 分量：分左右
                const int   q = (int)std::lround(std::atan2(sideD, front) / 1.5707963f);   // -2..2，90 度一档

                int sec = 0;
                if (q >= 2 || q <= -2) sec = 2;    // 背面
                else if (q == 1)       sec = 1;    // 侧面
                else if (q == -1)      sec = 3;    // 侧面镜像

                if (EnGine::g_paperSectorOverride >= 0.0f) sec = (int)EnGine::g_paperSectorOverride;
                EnGine::g_paperSector = (float)sec;
            };

        auto drawOutlineShell = [&](const ModelInstance& inst, SDL_GPUGraphicsPipeline* pipe, float widthPx)
            {
                const GeometrySet& g = geom[inst.shape];
                if (!g.vbuf || !g.ibuf || g.indexCount == 0) return;
                updatePaperSector(inst);

                SDL_BindGPUGraphicsPipeline(renderPass, pipe);
                SDL_GPUBufferBinding vbBind{ g.vbuf, 0 };
                SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);

                SDL_GPUBufferBinding ibBind{ g.ibuf, 0 };
                SDL_BindGPUIndexBuffer(renderPass, &ibBind, SDL_GPU_INDEXELEMENTSIZE_32BIT);

                EnGine::PushOutlineVertexConstants(cmd, swapW, swapH, 0, inst, widthPx);
                // 同一套几何画 8 个实例（SV_InstanceID 决定方向），一次 draw call
                int vOff = (inst.shape == 28) ? yaeVOff : 0;
                SDL_DrawGPUIndexedPrimitives(renderPass, g.indexCount, 8, 0, vOff, 0);
            };

        auto drawOutline = [&](const ModelInstance& inst)
            {
                // 角色描边宽度可缩放：CUTEKALI_NPR_OUTLINE=0 就整圈不画（参考作品的角色是无描边的，
                // 它靠明度差读轮廓；Luce 原来靠墨线，两者观感差别很大，留个开关好对照）
                const float kOutlineK = (inst.material == 9) ? EnGine::NprOutline()
                                      : (inst.material == 15
                                            ? (inst.variant == 2 ? 0.85f : 1.0f)   // 陶器体积小，墨线收一档
                                            : 1.0f);
                if (kOutlineK <= 0.01f) return;
                // 石头只要一圈墨线：它的亮边壳（1.8px 那层）会套在石头亮面外圈把墨线冲淡，
                // 石头的"石头感"靠硬面 + 单道粗墨线，不靠双层轮廓
                if (inst.material == 15)
                {
                    if (outlinePipeline) drawOutlineShell(inst, outlinePipeline, 3.4f * kOutlineK);
                    return;
                }
                if (outlinePipeline)       drawOutlineShell(inst, outlinePipeline, 3.4f * kOutlineK);        // 宽：墨线
                if (outlineBrightPipeline) drawOutlineShell(inst, outlineBrightPipeline, 1.8f * kOutlineK);  // 窄：亮边
            };

        // spa 高光叠加：MMD 的「髪+ / 前髪+」那层和头发完全重合，单独一套网格 + 加法混合管线再画一遍
        auto drawSpa = [&](const ModelInstance& inst)
            {
                const GeometrySet& g = geom[29];
                if (!g.vbuf || !g.ibuf || g.indexCount == 0) return;
                if (!spaPipeline || !EnGine::g_yaeSpaTexture) return;

                SDL_BindGPUGraphicsPipeline(renderPass, spaPipeline);
                SDL_GPUTextureSamplerBinding spaBinding{};
                spaBinding.texture = EnGine::g_yaeSpaTexture;
                spaBinding.sampler = EnGine::g_albedoSampler;
                SDL_BindGPUFragmentSamplers(renderPass, 0, &spaBinding, 1);

                SDL_GPUBufferBinding vbBind{ g.vbuf, 0 };
                SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);
                SDL_GPUBufferBinding ibBind{ g.ibuf, 0 };
                SDL_BindGPUIndexBuffer(renderPass, &ibBind, SDL_GPU_INDEXELEMENTSIZE_32BIT);

                EnGine::PushVertexConstants(cmd, swapW, swapH, 0, inst);
                EnGine::PushFragmentConstants(cmd, 0, inst);
                SDL_DrawGPUIndexedPrimitives(renderPass, g.indexCount, 1, 0, yaeSpaVOff, 0);
            };

        // 逐实例绘制：按实例几何类型切换对应的顶点/索引缓冲，再各画一次
        auto drawInstance = [&](const ModelInstance& inst)
            {
                const GeometrySet& g = geom[inst.shape];
                // 区块网格是动态的：某一类方块（比如开场一块金子都没有）可能没有缓冲，绑空指针会直接崩
                if (!g.vbuf || !g.ibuf || g.indexCount == 0) return;

                // 反照率贴图按实例切换：草方块(shape 0)用草方块图集，末影人各部件(1~5)用身体图，眼睛(6)用纯紫图
                SDL_GPUTexture* albedo = EnGine::g_albedoTexture;
                if (inst.shape == 0 && EnGine::g_grassTexture)
                    albedo = EnGine::g_grassTexture;
                if (inst.shape == 7 && EnGine::g_goldTexture)
                    albedo = EnGine::g_goldTexture;
                if (inst.shape == 8 && EnGine::g_tallGrassTexture)
                    albedo = EnGine::g_tallGrassTexture;
                if (inst.shape == 10 && EnGine::g_goldTexture)   // 区块里随机生成的黄金方块
                    albedo = EnGine::g_goldTexture;
                if (inst.shape == 11 && EnGine::g_grassTexture)  // 泥土方块：贴图就在草方块图集的泥土象限里
                    albedo = EnGine::g_grassTexture;
                if (inst.shape == 12 && EnGine::g_tallGrassTexture)  // 世界里的高草丛：和静态那几丛同一张 64×128
                    albedo = EnGine::g_tallGrassTexture;
                if (inst.shape == 30 && EnGine::g_sdfCharTexture)   // 色块角色：整张距离场图集（material 12 自己按格位采样）
                    albedo = EnGine::g_sdfCharTexture;
                if ((inst.shape == 13 || inst.shape == 14) && EnGine::g_flowerTexture)  // 花：静态模型 / 世界生成共用同一张 64×64
                    albedo = EnGine::g_flowerTexture;
                if (inst.shape == 19 && EnGine::g_cloudTexture)  // 随机云层
                    albedo = EnGine::g_cloudTexture;
                if ((inst.shape == 21 || inst.shape == 22) && EnGine::g_grassTuftTexture)  // 矮草丛：静态 / 世界合批共用一张
                    albedo = EnGine::g_grassTuftTexture;
                if (inst.shape == 23 && EnGine::g_groundTexture)  // 世界地面顶面：整张无缝草皮（土面在 t7、金面在 t8 混）
                    albedo = EnGine::g_groundTexture;
                if (inst.shape == 28 && EnGine::g_yaeTexture)     // 八重神子：外部 .pmx(MMD) → 顶点 → 自建 .Model 缓存
                    albedo = EnGine::g_yaeFlatTexture ? EnGine::g_yaeFlatTexture : EnGine::g_yaeTexture;
                if (inst.material == 14 && EnGine::g_cuteKaliFrameTexture)   // CuteKali 帧图：整张 8×13 帧图集（material 14 按格位取样）
                    albedo = EnGine::g_cuteKaliFrameTexture;

                // 这两类走世界坐标 UV（会超出 0..1），必须用 REPEAT 采样器；其余贴图都是图集，仍用 CLAMP
                SDL_GPUSampler* samp = EnGine::g_albedoSampler;
                if (inst.shape == 23 && EnGine::g_groundSampler)
                    samp = EnGine::g_groundSampler;

                if (albedo && samp)
                {
                    SDL_GPUTextureSamplerBinding albedoBinding{};
                    albedoBinding.texture = albedo;
                    albedoBinding.sampler = samp;
                    SDL_BindGPUFragmentSamplers(renderPass, 0, &albedoBinding, 1);
                }

                SDL_GPUBufferBinding vbBind{ g.vbuf, 0 };
                SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);

                SDL_GPUBufferBinding ibBind{ g.ibuf, 0 };
                SDL_BindGPUIndexBuffer(renderPass, &ibBind,
                    SDL_GPU_INDEXELEMENTSIZE_32BIT);

                EnGine::PushVertexConstants(cmd, swapW, swapH, 0, inst);
                // 片元常量按实例下发：光源/相机/高光/阴影矩阵 + 材质标志（玻璃走菲涅尔反射）
                updatePaperSector(inst);   // 先定扇区，再下发片元常量（pbr.z）
                EnGine::PushFragmentConstants(cmd, 0, inst);

                int vOff = (inst.shape == 28) ? yaeVOff : 0;
                SDL_DrawGPUIndexedPrimitives(
                    renderPass, g.indexCount, 1, 0, vOff, 0);
            };

        // 哪些实例要描边（反向外扩壳）：
        //   material 7（卡通角色）→ 宽墨线 3.4px + 窄亮边 1.8px 两层
        //   material 8 的实心方块只描"外轮廓"：反向外扩壳只膨胀整块网格的剪影，
        //   地面那种几万块合并的大网格描出来只能看到地平线，反而白画 9 遍几何 → 只给近处的泥土方块描
        //   草叶这类 alpha 抠形面片不描边：壳是整块方片，会在草叶外套出方框（叶缘墨线在像素着色器里做）
        auto wantsOutline = [](const ModelInstance& inst)
            {
                if (inst.material == 7) return true;
                if (inst.material == 9) return true;   // 角色赛璐璐：墨线 + 亮边两层
                if (inst.material == 15) return true;  // 石头 / 树：闭合硬边网格，外扩壳最适合（屏幕空间偏移，锐角不会裂）
                if (inst.material == 8 && inst.shape == 11) return true;
                return false;
            };

        // 分两批：先把所有非卡通实例（含天空穹顶）画完，再画卡通实例
        // —— 卡通实例要"先画放大壳、再画本体"，而壳必须在背景之后（否则天空会把轮廓盖掉）
        for (const ModelInstance& inst : instances)
        {
            // 没有角色贴图（新工程没搬美术素材）：shape 30 的纸片板只会是一块白板，
            // 直接不画 —— 缺的是美术，不是功能，别给屏幕正中挡一块灰板
            if (inst.shape == 30 && !EnGine::g_sdfCharTexture && !EnGine::g_cuteKaliFrameTexture) continue;
            // material 18（史莱姆）不在这里画：它要走半透明管线、留在最后一批（见下面第 4 个循环）
            if (inst.material == 1 || inst.material == 18 || wantsOutline(inst)) continue;
            drawInstance(inst);
        }
        for (const ModelInstance& inst : instances)
        {
            if (inst.shape == 30 && !EnGine::g_sdfCharTexture && !EnGine::g_cuteKaliFrameTexture) continue;
            if (!wantsOutline(inst)) continue;
            if (outlinePipeline || outlineBrightPipeline)
            {
                if (inst.material == 7 || inst.material == 9 || inst.material == 15)
                {
                    drawOutline(inst);                     // 墨线 + 亮边两层（内部自己切管线）
                }
                else if (outlinePipeline)
                {
                    drawOutlineShell(inst, outlinePipeline, 2.0f);   // 草方块：细墨线一层
                }
                SDL_BindGPUGraphicsPipeline(renderPass, pipeline);
                bindAuxSamplers();
            }
            drawInstance(inst);
            if (inst.shape == 28)   // 八重神子：本体画完再把 spa 高光叠加层贴上去
            {
                drawSpa(inst);
                SDL_BindGPUGraphicsPipeline(renderPass, pipeline);
                bindAuxSamplers();
            }
        }
        for (const ModelInstance& inst : instances)
            if (inst.material == 1) drawInstance(inst);

        // ===== 半透明体（material 18 史莱姆）：全部排在最后一批 =====
        // 三个理由：① 半透明必须等背后的东西都画完才混；② 它不写深度，晚画不会破坏别人；
        // ③ 只画前半壳 + 深度写关 ⇒ 一个像素只混一层，不会自己把自己叠成实心。
        if (transparentPipeline)
        {
            bool boundTransparent = false;
            for (const ModelInstance& inst : instances)
            {
                if (inst.material != 18) continue;
                if (!boundTransparent)
                {
                    SDL_BindGPUGraphicsPipeline(renderPass, transparentPipeline);
                    bindAuxSamplers();
                    boundTransparent = true;
                }
                drawInstance(inst);
            }
            // 关键：半透明 pass 结束后必须把主管线绑回来。
            // 后面的 HUD（头像 / 三条状态条 / 屏幕按钮）都是"默认沿用当前管线"直接画方片的，
            // 留着 transparentPipeline 会让它们被 cull BACK 剔掉、而且深度写关掉 → 整块 HUD 消失。
            if (boundTransparent)
            {
                SDL_BindGPUGraphicsPipeline(renderPass, pipeline);
                bindAuxSamplers();
            }
        }

        // ===== 描边 pass（material 7 的卡通角色）=====
        // 已经在上面的第二批循环里随实例一起画（壳 → 本体），这里不再单独跑一遍

        // ===== 游戏内的屏幕按钮（material 6）：撤销 / 设置两枚，进游戏后才出现 =====
        // 和 UI 文字 / 桌面图片同一条屏幕空间路径：纹理已经烘好（底板 + 剪影 + alpha），
        // 这里只是把一张方片摆到 uiButtonRect（像素坐标，左上原点）上。
        auto drawScreenButton = [&](SDL_GPUTexture* tex, const SDL_FRect& rect, float zNdc = 0.0f)
        {
            if (!tex || rect.w <= 0.0f || rect.h <= 0.0f) return;

            SDL_GPUTextureSamplerBinding btnBinding{};
            btnBinding.texture = tex;
            btnBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &btnBinding, 1);

            SDL_GPUBufferBinding btnVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &btnVb, 1);
            SDL_GPUBufferBinding btnIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &btnIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            // 像素矩形（左上原点）→ NDC（中心原点，y 轴朝上）
            const float cx = rect.x + rect.w * 0.5f;
            const float cy = rect.y + rect.h * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = rect.w / (float)swapW;
            const float halfY = rect.h / (float)swapH;

            ConstantBuffer btnCb{};
            const DirectX::XMMATRIX
                btnModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, zNdc);
            DirectX::XMStoreFloat4x4(&btnCb.model, btnModel);
            DirectX::XMStoreFloat4x4(&btnCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&btnCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&btnCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &btnCb, (Uint32)sizeof(btnCb));

            ModelInstance btnInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, btnInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        };

        // ===== 整块 UI 面板（存档信息 / 输入框）：在字幕之前画 =====
        // 面板写深度 0，后面字幕的相同深度被 LESS 直接挡掉 —— 面板盖住"Hello world"，
        // 而面板和桌面图片 / 两枚按钮位置不重叠，它们照常可见。
        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
            drawScreenButton(uiOverlayTex, uiOverlayRect);

        // ===== 控制点探针（material 11）的屏幕方片 =====
        // 已按要求移除：它在屏幕右侧 (0.72W, 0.42H) 画一块 380×380 的粉色脸方片 + 两只眼三角，
        // 是当初验证「仰视反解」用的调试底片，正式画面里不该出现。
        // 几何（geom[31] / Model_TriProbe.h）与 shader 的 material==11 分支都留着，
        // 要重新打开调试就恢复下面这段。

        // ===== 桌面图片：CuteKali.png 一张贴屏幕左上角（material 6，和文字同一条屏幕空间路径）=====
        // 高取屏高 10%，宽度按原图宽高比换算；左上角起排，顶边离屏幕上沿 2%（避开顶上的占用小字）
        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            SDL_GPUBufferBinding imgVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &imgVb, 1);

            SDL_GPUBufferBinding imgIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &imgIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            const float imgH = (float)swapH * 0.10f;        // 每张图的目标高度（像素）
            const float halfY = imgH / (float)swapH;        // 方片 y∈[-1,1]，缩放系数就是半个 NDC 高
            const float centerY =  1.0f - halfY - 0.02f;    // 顶边离屏幕上沿 2%（避开底部字幕）

            float cursorX = -0.96f;                         // 首张图的左边缘（NDC）

            for (int i = 0; i < kDesktopImageCount; ++i)
            {
                if (!g_desktopTexture[i] || g_desktopW[i] <= 0 || g_desktopH[i] <= 0)
                    continue;

                const float imgW = imgH * ((float)g_desktopW[i] / (float)g_desktopH[i]);
                const float halfX = imgW / (float)swapW;
                const float centerX = cursorX + halfX;

                SDL_GPUTextureSamplerBinding imgBinding{};
                imgBinding.texture = g_desktopTexture[i];
                imgBinding.sampler = EnGine::g_albedoSampler;
                SDL_BindGPUFragmentSamplers(renderPass, 0, &imgBinding, 1);

                ConstantBuffer imgCb{};
                const DirectX::XMMATRIX
                    imgModel
                    = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                    * DirectX::XMMatrixTranslation(centerX, centerY, 0.0f);
                DirectX::XMStoreFloat4x4(&imgCb.model, imgModel);
                DirectX::XMStoreFloat4x4(&imgCb.view, DirectX::XMMatrixIdentity());
                DirectX::XMStoreFloat4x4(&imgCb.proj, DirectX::XMMatrixIdentity());
                DirectX::XMStoreFloat4x4(&imgCb.modelInvTrans, DirectX::XMMatrixIdentity());
                SDL_PushGPUVertexUniformData(cmd, 0, &imgCb, (Uint32)sizeof(imgCb));

                ModelInstance imgInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
                EnGine::PushFragmentConstants(cmd, 0, imgInst);

                SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);

                cursorX = centerX + halfX + 0.02f;          // 下一张的左边缘
            }
        }

        // ===== 头像右边的三条圆角状态条（粉 / 渐青 / 棕，黑边 + 倒角）=====
        // 位置全跟着头像走：左边 = 头像左边缘(屏宽 2%) + 头像宽 + 屏宽 1.2% 的空隙；
        // 竖直和头像居中。位图按 1080p 烘，这里按 swapH/1080 等比缩放，换分辨率不会错位。
        // 头像贴图缺失（本仓不带 Desktop/CuteKali.png）时也照画：位置退回屏幕左上角 2% 处，
        // 不再跟着头像右边缘走 —— 三条状态条单独也能看见，不用等美术素材到位。
        const bool hasHead = g_desktopTexture[0] && g_desktopW[0] > 0 && g_desktopH[0] > 0;
        if (g_topBarsTexture && g_topBarsW > 0 && g_topBarsH > 0 &&
            geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            SDL_GPUTextureSamplerBinding barBinding{};
            barBinding.texture = g_topBarsTexture;
            barBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &barBinding, 1);

            SDL_GPUBufferBinding barVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &barVb, 1);
            SDL_GPUBufferBinding barIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &barIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            const float barScale = (float)swapH / 1080.0f;              // 位图是 1080p 的像素
            const float headH = hasHead ? (float)swapH * 0.10f : 0.0f;  // 和桌面头像同一套尺寸
            const float headW = hasHead ? headH * ((float)g_desktopW[0] / (float)g_desktopH[0]) : 0.0f;
            const float barsW = (float)g_topBarsW * barScale;
            const float barsH = (float)g_topBarsH * barScale;
            const float leftPx = hasHead
                ? (float)swapW * 0.02f + headW + (float)swapW * 0.012f  // 正常：贴头像右边缘
                : (float)swapW * 0.02f;                                 // 没头像：直接靠左上角 2%
            // 竖直不再和头像居中，改成顶端贴着头像上沿往下让 10%（1080p 下 ≈10.8px），
            // 也就是整组比原来的居中位置上移了约 (headH - barsH)*0.5 - headH*0.1 ≈ 11.7px。
            // 想让三条条更靠上 / 更靠下，就调 kBarTopInset：0 = 与头像上沿齐平，0.5 = 回到居中。
            const float kBarTopInset = 0.10f;
            const float topPx = (float)swapH * 0.02f + headH * kBarTopInset;
            const float cx = leftPx + barsW * 0.5f;
            const float cy = topPx + barsH * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = barsW / (float)swapW;
            const float halfY = barsH / (float)swapH;

            ConstantBuffer barCb{};
            const DirectX::XMMATRIX
                barModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&barCb.model, barModel);
            DirectX::XMStoreFloat4x4(&barCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&barCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&barCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &barCb, (Uint32)sizeof(barCb));

            ModelInstance barInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, barInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        // ===== 屏幕空间文字方片（material 6）：悬浮提示与世界时钟共用这一段 =====
        // 位图按 1080p 烘（26px 字），换分辨率按屏高等比缩放，贴到 (leftPx, topPx)。
        auto drawScreenText = [&](SDL_GPUTexture* tex, int texW, int texH, float leftPx, float topPx)
        {
            if (!tex || texW <= 0 || texH <= 0 ||
                !geom[20].vbuf || !geom[20].ibuf || !geom[20].indexCount || !EnGine::g_albedoSampler)
                return;

            SDL_GPUTextureSamplerBinding binding{};
            binding.texture = tex;
            binding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &binding, 1);

            SDL_GPUBufferBinding vb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &vb, 1);
            SDL_GPUBufferBinding ib{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            const float textScale = (float)swapH / 1080.0f;
            const float boxW = (float)texW * textScale;
            const float boxH = (float)texH * textScale;
            const float cx = leftPx + boxW * 0.5f;
            const float cy = topPx + boxH * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = boxW / (float)swapW;
            const float halfY = boxH / (float)swapH;

            ConstantBuffer textCb{};
            const DirectX::XMMATRIX
                textModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&textCb.model, textModel);
            DirectX::XMStoreFloat4x4(&textCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&textCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&textCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &textCb, (Uint32)sizeof(textCb));

            ModelInstance textInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, textInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        };

        // 悬浮提示：头像 / 血条被悬停时，头像下方那行字
        if (g_tipShow) drawScreenText(g_tipTexture, g_tipW, g_tipH, g_tipLeftPx, g_tipTopPx);

        // 世界时钟：齿轮左边那块「第 N 天 HH:MM」
        if (g_clockShow) drawScreenText(g_clockTexture, g_clockW, g_clockH, g_clockLeftPx, g_clockTopPx);

        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置
        }

        // ===== 占用小字（左下角）：CPU 型号 + 显存 + 内存 =====
        // 和上面几条同一条屏幕空间路径（material 6）；位图由 Window 每秒重烘一次，宽高按位图原样贴
        if (g_hudTexture && g_hudW > 0 && g_hudH > 0 &&
            geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            SDL_GPUTextureSamplerBinding hudBinding{};
            hudBinding.texture = g_hudTexture;
            hudBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &hudBinding, 1);

            SDL_GPUBufferBinding hudVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &hudVb, 1);
            SDL_GPUBufferBinding hudIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &hudIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            // 位图是按 1080p 的像素烘的，这里 1:1 贴（1080p 上就是原像素），换分辨率按屏高等比缩放
            const float hudScale = (float)swapH / 1080.0f;
            const float hudH = (float)g_hudH * hudScale;
            const float hudW = (float)g_hudW * hudScale;
            const float left = (float)swapW * 0.012f;                  // 左边缘：屏宽 1.2%
            const float bottom = (float)swapH * 0.014f;                // 底边：离下沿 1.4%
            const float cx = left + hudW * 0.5f;
            const float cy = (float)swapH - bottom - hudH * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = hudW / (float)swapW;
            const float halfY = hudH / (float)swapH;

            ConstantBuffer hudCb{};
            const DirectX::XMMATRIX
                hudModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&hudCb.model, hudModel);
            DirectX::XMStoreFloat4x4(&hudCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&hudCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&hudCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &hudCb, (Uint32)sizeof(hudCb));

            ModelInstance hudInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, hudInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        SDL_EndGPURenderPass(renderPass);
    }
    else
    {
        // 这一帧没拿到交换链图像（窗口最小化 / 被遮挡 / 正在拖动）：作废整条命令缓冲，
        // 千万别提交 —— 没绑交换链的 pass 提交上去会触发后端错误，也可能把设备拖死。
        SDL_CancelGPUCommandBuffer(cmd);
        SDL_Delay(6);      // 别在这儿空转吃满一个核
        return;
    }

    SDL_SubmitGPUCommandBuffer(cmd);

}






