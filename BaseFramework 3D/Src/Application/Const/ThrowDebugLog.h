#pragma once

// 投球の再現性の調査用ログ。調査が終わったら、次の行をコメントアウトする（全てのログ出力が無効になる）
#define THROW_DEBUG_LOG

#ifdef THROW_DEBUG_LOG

namespace ThrowDebugLog
{
	// シミュレーション中などに、ログ出力を止める
	inline bool& MuteFlag()
	{
		static bool isMute = false;
		return isMute;
	}

	// 現在のステップが出力対象か（Begin直後や指定倍数ステップでtrue）
	inline bool& StepAllowedFlag()
	{
		static bool isAllowed = true;
		return isAllowed;
	}

	struct ScopedMute
	{
		ScopedMute() : m_prev(MuteFlag()) { MuteFlag() = true; }
		~ScopedMute() { MuteFlag() = m_prev; }
		bool m_prev;
	};

	inline FILE*& GetFile()
	{
		static FILE* file = nullptr;
		return file;
	}

	inline int& GetCounter()
	{
		static int counter = 0;
		return counter;
	}

	// 現在開いているログがシミュレーション用かどうか
	inline bool& IsSimLogFlag()
	{
		static bool isSimLog = false;
		return isSimLog;
	}

	// 現在のステップ数を通知し、30の倍数ステップのみ出力を許可する
	inline void SetStep(int step)
	{
		StepAllowedFlag() = (step % 30 == 0);
	}

	// ログ出力中か（ステップ判定も反映）
	inline bool IsActive()
	{
		return GetFile() != nullptr && !MuteFlag() && StepAllowedFlag();
	}

	// 出力を終える（本投球ログ終了時は次の投球番号へ進める）
	inline void End()
	{
		if (MuteFlag()) return;

		if (GetFile())
		{
			fclose(GetFile());
			GetFile() = nullptr;

			// 本投球ログを閉じたタイミングで投球番号を進める（Simと本番を同じフォルダに入れるため）
			if (!IsSimLogFlag())
			{
				GetCounter()++;
			}
		}
		IsSimLogFlag() = false;
		StepAllowedFlag() = true;
	}

	// 投球ごとにフォルダ（ThrowLog/ThrowLog000/）を作り、本投球またはシミュレーション用ファイルを開く
	inline void Begin(bool isSimulation = false)
	{
		if (MuteFlag()) return;

		End();

		const int index = GetCounter();

		// ThrowLog/ThrowLog000 フォルダを生成
		char dirPath[64];
		snprintf(dirPath, sizeof(dirPath), "ThrowLog/ThrowLog%03d", index);
		std::filesystem::create_directories(dirPath);

		// 本投球なら ThrowLog_000.txt、シミュレーションなら ThrowLog_000Sim.txt
		char path[128];
		if (isSimulation)
		{
			snprintf(path, sizeof(path), "%s/ThrowLog_%03dSim.txt", dirPath, index);
		}
		else
		{
			snprintf(path, sizeof(path), "%s/ThrowLog_%03d.txt", dirPath, index);
		}

		fopen_s(&GetFile(), path, "w");
		IsSimLogFlag() = isSimulation;
		StepAllowedFlag() = true;		// READY などの開始時ログを許可
	}

	// 1行出力する（出力中でない、または対象ステップでなければ何もしない）
	inline void Write(const char* format, ...)
	{
		if (!IsActive()) return;

		FILE* file = GetFile();

		va_list args;
		va_start(args, format);
		vfprintf(file, format, args);
		va_end(args);

		fputc('\n', file);
		fflush(file);
	}

	// ステップ数に関係なく1行出力する（FINISHED / FORCE_FINISH など終了時用）
	inline void WriteAlways(const char* format, ...)
	{
		if (MuteFlag()) return;

		FILE* file = GetFile();
		if (!file) return;

		va_list args;
		va_start(args, format);
		vfprintf(file, format, args);
		va_end(args);

		fputc('\n', file);
		fflush(file);
	}
}

#define THROW_LOG(...)			ThrowDebugLog::Write(__VA_ARGS__)
#define THROW_LOG_ALWAYS(...)	ThrowDebugLog::WriteAlways(__VA_ARGS__)
#define THROW_LOG_STEP(step)	ThrowDebugLog::SetStep(step)
#define THROW_LOG_BEGIN()		ThrowDebugLog::Begin(false)	
#define THROW_LOG_BEGIN_SIM()	ThrowDebugLog::Begin(true)	
#define THROW_LOG_END()			ThrowDebugLog::End()

#else

#define THROW_LOG(...)			((void)0)
#define THROW_LOG_ALWAYS(...)	((void)0)
#define THROW_LOG_STEP(step)	((void)0)
#define THROW_LOG_BEGIN()		((void)0)
#define THROW_LOG_BEGIN_SIM()	((void)0)	
#define THROW_LOG_END()			((void)0)

#endif