#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <string>
#include <cstdint>

#include "../../../Kernel/FrameWork/SDL3/SDL.h"
#include "../../../Kernel/FrameWork/SDL3_mixer/SDL_mixer.h"

namespace SDL5
{
	// -------------------------------------------------------------------------
	// Music —— 一段音乐的播放器（SDL3_mixer 封装）
	//
	//  所有 Music 实例共用一个 mixer（静态、懒创建），各自持有一条 track，
	//  所以背景音乐和音效可以同时播，互不打断。
	//
	//  loops 语义（与 MIX_SetTrackLoops 一致）：
	//      0  = 只播一次
	//      n  = 再循环 n 次（总共 n+1 遍）
	//      -1 = 无限循环
	//
	//  不用自己 SDL_Init(SDL_INIT_AUDIO)：MIX_CreateMixerDevice 内部会初始化音频子系统。
	//
	//  典型用法：
	//      SDL5::Music bgm;
	//      bgm.Play("D:/Evil Paper Man/OutPut/resources/Music/MAIN.wav", -1, 0.6f);  // 循环播放
	//      bgm.Pause();
	//      bgm.Resume();
	//      bgm.Stop(0.5f);                                                  // 0.5 秒淡出后停
	// -------------------------------------------------------------------------
	class Music
	{
	public:
		Music() = default;
		~Music() { Release(); }

		Music(const Music&) = delete;
		Music& operator=(const Music&) = delete;

		// 只加载文件、不播放；已经在播同一个文件时直接返回 true。
		// predecode=false 是流式解码，30MB 的大 wav 也不会一次性吃满内存。
		bool Load(const std::string& path, bool predecode = false)
		{
			if (!EnsureInit())
				return false;

			if (M_audio && M_path == path)
				return true;

			MIX_Audio* audio = MIX_LoadAudio(SharedMixer(), path.c_str(), predecode);
			if (!audio)
			{
				SDL_Log("[music] 加载失败 %s: %s", path.c_str(), SDL_GetError());
				return false;
			}

			DropAudio();
			M_audio = audio;
			M_path = path;
			return true;
		}

		// 播放。path 传空就用上一次 Load 好的那个文件。
		bool Play(const std::string& path = std::string(), int loops = 0, float gain = 1.0f)
		{
			if (!path.empty() && !Load(path))
				return false;

			if (!M_audio)
			{
				SDL_Log("[music] 还没有可播放的音频，先 Load 或者给 Play 传路径");
				return false;
			}

			if (!EnsureInit())
				return false;

			MIX_StopTrack(M_track, 0);          // 清掉上一遍没播完的状态
			if (!MIX_SetTrackAudio(M_track, M_audio))
			{
				SDL_Log("[music] 绑定音频失败: %s", SDL_GetError());
				return false;
			}
			MIX_SetTrackLoops(M_track, loops);
			MIX_SetTrackGain(M_track, gain < 0.0f ? 0.0f : gain);

			if (!MIX_PlayTrack(M_track, 0))
			{
				SDL_Log("[music] 开始播放失败: %s", SDL_GetError());
				return false;
			}

			SDL_Log("[music] 播放 %s（loops=%d，gain=%.2f）", M_path.c_str(), loops, gain);
			return true;
		}

		// 停止。fadeSeconds > 0 时按采样帧淡出，0 表示立刻停。
		void Stop(float fadeSeconds = 0.0f)
		{
			if (!M_track)
				return;

			Sint64 fadeFrames = 0;
			if (fadeSeconds > 0.0f)
			{
				SDL_AudioSpec spec{};
				if (MIX_GetMixerFormat(SharedMixer(), &spec) && spec.freq > 0)
					fadeFrames = static_cast<Sint64>(fadeSeconds * static_cast<float>(spec.freq));
			}

			if (!MIX_StopTrack(M_track, fadeFrames))
			{
				SDL_Log("[music] 停止失败: %s", SDL_GetError());
				return;
			}
			SDL_Log("[music] 停止 %s%s", M_path.c_str(), fadeFrames > 0 ? "（淡出）" : "");
		}

		// 暂停：保留播放位置，Resume 从原处接着播（Stop 则是丢掉位置）
		void Pause()
		{
			if (M_track)
				MIX_PauseTrack(M_track);
		}

		// 从暂停处继续
		void Resume()
		{
			if (M_track)
				MIX_ResumeTrack(M_track);
		}

		// 音量：0 静音，1 原始音量，可以大于 1 放大
		bool SetGain(float gain)
		{
			if (!M_track)
				return false;

			const float clamped = gain < 0.0f ? 0.0f : gain;
			if (!MIX_SetTrackGain(M_track, clamped))
			{
				SDL_Log("[music] 设置音量失败: %s", SDL_GetError());
				return false;
			}
			return true;
		}

		// 当前音量；track 还没建时返回 0
		float Gain() const
		{
			return M_track ? MIX_GetTrackGain(M_track) : 0.0f;
		}

		// 是否正在出声（暂停状态不算）
		bool IsPlaying() const
		{
			return M_track && MIX_TrackPlaying(M_track);
		}

		// 是否处于暂停
		bool IsPaused() const
		{
			return M_track && MIX_TrackPaused(M_track);
		}

		// 最近一次 Load 成功的文件路径（没加载过就是空串）
		const std::string& CurrentPath() const
		{
			return M_path;
		}

		// 当前播放位置（毫秒）；-1 表示没在播或取不到
		Sint64 PositionMs() const
		{
			if (!M_track)
				return -1;

			const Sint64 frames = MIX_GetTrackPlaybackPosition(M_track);
			if (frames < 0)
				return -1;

			return MIX_TrackFramesToMS(M_track, frames);
		}

		// 释放本实例的 track / 音频数据（共享 mixer 不销毁，交给进程退出时的 MIX_Quit）
		void Release()
		{
			DropTrack();
			DropAudio();
		}

		// 进程退出前统一收尾：销毁共享 mixer + MIX_Quit。
		// 必须排在 SDL_Quit() 前面 —— SDL 音频子系统一关，mixer 内部的 stream 指针就悬垂，
		// 之后 MIX_DestroyTrack 再去锁它就是 0x000000000000002C 的访问违例。
		static void Shutdown()
		{
			if (g_mixer)
			{
				MIX_DestroyMixer(g_mixer);
				g_mixer = nullptr;
			}
			if (g_inited)
			{
				MIX_Quit();
				g_inited = false;
			}
			SDL_Log("[music] mixer 已释放");
		}

	private:
		static inline MIX_Mixer* g_mixer = nullptr;   // 所有 Music 实例共用的 mixer
		static inline bool g_inited = false;          // MIX_Init 是否已经调过

		// 懒创建共享 mixer：第一次调用时才 MIX_Init + 打开默认播放设备，
		// 之后所有实例都复用这一个；失败返回 nullptr，调用方据此中止
		static MIX_Mixer* SharedMixer()
		{
			if (g_mixer)
				return g_mixer;

			if (!g_inited)
			{
				if (!MIX_Init())
				{
					SDL_Log("[music] MIX_Init 失败: %s", SDL_GetError());
					return nullptr;
				}
				g_inited = true;
			}

			g_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
			if (!g_mixer)
			{
				SDL_Log("[music] 打开默认播放设备失败: %s", SDL_GetError());
				return nullptr;
			}

			SDL_AudioSpec spec{};
			if (MIX_GetMixerFormat(g_mixer, &spec))
				SDL_Log("[music] mixer 就绪：%d Hz / %d 声道", spec.freq, spec.channels);

			return g_mixer;
		}

		// 保证 mixer 和本实例的 track 都已就绪（Load / Play 前都会先走这里）
		bool EnsureInit()
		{
			if (!SharedMixer())
				return false;

			if (!M_track)
			{
				M_track = MIX_CreateTrack(SharedMixer());
				if (!M_track)
				{
					SDL_Log("[music] 创建 track 失败: %s", SDL_GetError());
					return false;
				}
			}
			return true;
		}

		// 停掉并销毁本实例的 track（必须在 mixer 还活着的时候做）
		void DropTrack()
		{
			if (!M_track)
				return;

			MIX_StopTrack(M_track, 0);
			MIX_DestroyTrack(M_track);
			M_track = nullptr;
		}

		// 释放已解码/流式的音频数据，并清掉路径记录
		void DropAudio()
		{
			if (M_audio)
			{
				MIX_DestroyAudio(M_audio);
				M_audio = nullptr;
			}
			M_path.clear();
		}

		MIX_Audio* M_audio = nullptr;   // 本实例加载的音频数据
		MIX_Track* M_track = nullptr;   // 本实例独占的播放通道（音量 / 循环 / 暂停都作用在它上面）
		std::string M_path;             // 与 M_audio 对应的文件路径，用来判断「是不是同一个文件」
	};
}
