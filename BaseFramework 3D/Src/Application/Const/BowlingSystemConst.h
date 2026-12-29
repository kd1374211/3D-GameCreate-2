#pragma once

// 物理更新
struct PhysicsConsts
{
	static constexpr int StepPerSecond = 60;							// 1秒あたりのステップ数
	static constexpr float PhysicsStepRate = 1.0f / StepPerSecond;		// 物理更新の基準レート（60Hz）
	static constexpr int MaxStepPerFrame = 10;							// 1フレームで進める物理ステップ数の上限（大きな DT が来たときに固まらないようにする）

	static constexpr float PhysicsStop = 0.0f;							// 物理再生停止中
	static constexpr float BasePhysicSpeed = 1.0f;						// 通常の物理再生速度倍率
	static constexpr float QuickPhysicSpeed = 5.0f;						// 先行（加速）時の物理再生速度倍率
};

// ボウリングのルール
struct BowlingSystemConsts
{
	// ピン数
	static constexpr int PinCount = 10;

	// フレーム数
	static constexpr int FrameCount = 10;
	static constexpr int StartFrame = 0;
	static constexpr int LastFrame = FrameCount - 1;	// 最終フレームの番号（0始まり）

	// 投球数
	static constexpr int MaxThrowCount_NotLastFrame = 2;
	static constexpr int MaxThrowCount_LastFrame = 3;	// 最終フレームはボーナス投球がある
	static constexpr int MaxThrowCount = std::max(MaxThrowCount_LastFrame, MaxThrowCount_NotLastFrame);	// 1フレームの最大投球数
};

// フレームマーク（並びを変えると整数値が変わるので注意）
enum class FrameMark
{
	Strike,
	Spare,
	None
};

// スコア関連
struct ScoreDatas
{
	// 各フレームのデータ
	struct FrameScoreData
	{
		std::vector<std::string> m_throwRecord;		// 各投球データ
		std::string m_totalScore;					// このフレームまでの合計
		int m_frameNumber = 0;						// フレーム番号
	};

	// ゲーム全体のデータ
	struct GameResult
	{
		std::array<FrameScoreData, BowlingSystemConsts::FrameCount> m_frameResult;	// 各フレームのリザルト
		int m_totalScore = 0;														// ステージ全体の合計スコア
	};
};