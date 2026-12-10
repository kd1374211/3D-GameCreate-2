#pragma once
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <system_error>

// 投球の再現性の調査用ログ。調査が終わったら、次の行をコメントアウトする（全てのログ出力が無効になる）
#define THROW_DEBUG_LOG

#ifdef THROW_DEBUG_LOG

namespace ThrowDebugLog
{
	// クラス内定数
	struct ThrowDebugLogConsts
	{
		static constexpr int StepInterval = 30;				// このステップ数の倍数のときだけ出力する
		static constexpr const char* RootDir = "ThrowLog";	// ログを置くフォルダ
	};

	// ============================================================
	// 状態
	// ============================================================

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

	// スコープの間だけ、ログ出力を止める
	struct ScopedMute
	{
		ScopedMute() : m_prev(MuteFlag()) { MuteFlag() = true; }
		~ScopedMute() { MuteFlag() = m_prev; }
		bool m_prev;
	};

	// ============================================================
	// 出力の制御
	// ============================================================

	// 現在のステップ数を通知し、StepInterval の倍数ステップのみ出力を許可する
	inline void SetStep(int step)
	{
		StepAllowedFlag() = (step % ThrowDebugLogConsts::StepInterval == 0);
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

		// ThrowLog/ThrowLog000 フォルダを生成（失敗しても例外は出さない。ファイルが開けなければ出力されないだけ）
		char dirPath[64];
		snprintf(dirPath, sizeof(dirPath), "%s/ThrowLog%03d", ThrowDebugLogConsts::RootDir, index);
		std::error_code errorCode;
		std::filesystem::create_directories(dirPath, errorCode);

		// 本投球なら ThrowLog_000.txt、シミュレーションなら ThrowLog_000Sim.txt
		char path[128];
		snprintf(path, sizeof(path), "%s/ThrowLog_%03d%s.txt", dirPath, index, isSimulation ? "Sim" : "");

		fopen_s(&GetFile(), path, "w");
		IsSimLogFlag() = isSimulation;
		StepAllowedFlag() = true;		// READY などの開始時ログを許可
	}

	// ============================================================
	// 出力
	// ============================================================

	// 1行出力する共通処理（改行を付けて、すぐに書き出す）
	inline void WriteLine(FILE* file, const char* format, va_list args)
	{
		vfprintf(file, format, args);
		fputc('\n', file);
		fflush(file);
	}

	// 1行出力する（出力中でない、または対象ステップでなければ何もしない）
	inline void Write(const char* format, ...)
	{
		if (!IsActive()) return;

		va_list args;
		va_start(args, format);
		WriteLine(GetFile(), format, args);
		va_end(args);
	}

	// ステップ数に関係なく1行出力する（FINISHED / FORCE_FINISH など終了時用）
	inline void WriteAlways(const char* format, ...)
	{
		if (MuteFlag()) return;

		FILE* file = GetFile();
		if (!file) return;

		va_list args;
		va_start(args, format);
		WriteLine(file, format, args);
		va_end(args);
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