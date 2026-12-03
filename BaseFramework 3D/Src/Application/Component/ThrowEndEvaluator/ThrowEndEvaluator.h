#pragma once
#include "../../Const/BowlingSystemConst.h"

namespace ThrowEndConsts
{
	// 秒数
	inline constexpr float StopConfirmSeconds = 1.0f;	// ボールとピンが静止してから終了とみなすまでの時間
	inline constexpr float MaxThrowSeconds = 20.0f;		// 無限ループ防止用の強制終了までの時間

	// ステップ数
	inline constexpr int StopConfirmSteps = static_cast<int>(StopConfirmSeconds * PhysicsConsts::StepPerSecond);	// 1.0秒 = 60ステップ
	inline constexpr int MaxThrowSteps = static_cast<int>(MaxThrowSeconds * PhysicsConsts::StepPerSecond);			// 20.0秒 = 1200ステップ
}

// 1物理ステップ分の状態スナップショット
struct ThrowStepState
{
	bool isAllPinsFallen = false;	// 全ピンが倒れたか
	bool isBallRolling = false;		// ボールがまだ動いているか
	bool isAnyPinMoving = false;	// いずれかのピンがまだ動いているか
};

// 投球終了判定コア（整数ステップ数管理）。ゲームの他のシステムに依存しないので、シミュレーションでも単独で使える
class ThrowEndEvaluator
{
public:

	void Reset();

	// 毎物理ステップ（Step直後）に呼び出す。終了条件を満たしたら true を返す
	bool Step(const ThrowStepState& state);

	// 外部（プレイヤー操作やエラー時）からの強制終了
	void ForceFinish();

	// 状態取得
	bool IsFinished() const { return m_isFinished; }
	bool IsStrikeFinish() const { return m_isStrikeFinish; }
	int GetTotalThrowSteps() const { return m_totalThrowSteps; }

private:

	// 終了を確定する
	void Finish(bool isStrike);

	int m_stopCheckSteps = 0;		// 連続静止ステップ数
	int m_totalThrowSteps = 0;		// 投球後の総経過ステップ数
	bool m_isFinished = false;		// 投球終了フラグ
	bool m_isStrikeFinish = false;	// 全ピン倒壊による終了フラグ
};