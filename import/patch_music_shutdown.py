import io

p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Music.hpp"
s = io.open(p, encoding="utf-8").read()
T = "\t"

# ---- 1. Release 之后插入 Shutdown（在 private 之前）----
anchor = T * 3 + "DropAudio();\n" + T * 2 + "}\n"
assert s.count(anchor) == 1, s.count(anchor)

shutdown = (
    "\n"
    + T * 2 + "// 进程退出前统一收尾：销毁共享 mixer + MIX_Quit。\n"
    + T * 2 + "// 必须排在 SDL_Quit() 前面 —— SDL 音频子系统一关，mixer 内部的 stream 指针就悬垂，\n"
    + T * 2 + "// 之后 MIX_DestroyTrack 再去锁它就是 0x000000000000002C 的访问违例。\n"
    + T * 2 + "static void Shutdown()\n"
    + T * 2 + "{\n"
    + T * 3 + "if (g_mixer)\n"
    + T * 3 + "{\n"
    + T * 4 + "MIX_DestroyMixer(g_mixer);\n"
    + T * 4 + "g_mixer = nullptr;\n"
    + T * 3 + "}\n"
    + T * 3 + "if (g_inited)\n"
    + T * 3 + "{\n"
    + T * 4 + "MIX_Quit();\n"
    + T * 4 + "g_inited = false;\n"
    + T * 3 + "}\n"
    + T * 3 + 'SDL_Log("[music] mixer 已释放");\n'
    + T * 2 + "}\n"
)
s = s.replace(anchor, anchor + shutdown, 1)

# ---- 2. 整个 SharedMixer() 重写成用类静态 g_mixer / g_inited ----
start = s.index(T * 2 + "static MIX_Mixer* SharedMixer()")
end = s.index("\n" + T * 2 + "}\n", start) + len("\n" + T * 2 + "}\n")

block = (
    T * 2 + "static inline MIX_Mixer* g_mixer = nullptr;   // 所有 Music 实例共用的 mixer\n"
    + T * 2 + "static inline bool g_inited = false;          // MIX_Init 是否已经调过\n"
    + "\n"
    + T * 2 + "static MIX_Mixer* SharedMixer()\n"
    + T * 2 + "{\n"
    + T * 3 + "if (g_mixer)\n"
    + T * 4 + "return g_mixer;\n"
    + "\n"
    + T * 3 + "if (!g_inited)\n"
    + T * 3 + "{\n"
    + T * 4 + "if (!MIX_Init())\n"
    + T * 4 + "{\n"
    + T * 5 + 'SDL_Log("[music] MIX_Init 失败: %s", SDL_GetError());\n'
    + T * 5 + "return nullptr;\n"
    + T * 4 + "}\n"
    + T * 4 + "g_inited = true;\n"
    + T * 3 + "}\n"
    + "\n"
    + T * 3 + "g_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);\n"
    + T * 3 + "if (!g_mixer)\n"
    + T * 3 + "{\n"
    + T * 4 + 'SDL_Log("[music] 打开默认播放设备失败: %s", SDL_GetError());\n'
    + T * 4 + "return nullptr;\n"
    + T * 3 + "}\n"
    + "\n"
    + T * 3 + "SDL_AudioSpec spec{};\n"
    + T * 3 + "if (MIX_GetMixerFormat(g_mixer, &spec))\n"
    + T * 4 + 'SDL_Log("[music] mixer 就绪：%d Hz / %d 声道", spec.freq, spec.channels);\n'
    + "\n"
    + T * 3 + "return g_mixer;\n"
    + T * 2 + "}\n"
)
s = s[:start] + block + s[end:]

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("music ok")
