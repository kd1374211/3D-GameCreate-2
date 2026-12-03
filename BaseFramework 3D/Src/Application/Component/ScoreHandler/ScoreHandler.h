#pragma once
#include "../../Const/BowlingSystemConst.h"

// 次に行う動作（ゲームフロー側が参照する）
enum class NextActions
{
	None,
	NextThrow,
	NextFrame,
	BonusThrow,
	GameEnd
};

// スコア管理と、ゲームフローへ「次に行う動作」を通知する役割を持つ
class ScoreHandler
{
public:

	ScoreHandler() = default;
	~ScoreHandler() = default;

	// --- 初期化・リセット ---
	void Init();
	void Reset();	// スコアリセット

	// --- 投球の記録・進行制御 ---
	// 倒れたピンから現在の残りピン状況を推測し、ゲームの進行を制御する（この投球の結果によるマークが戻り値）
	FrameMark RecordThrow(int fallenPins);

	// --- 進行状況の取得 ---
	NextActions GetNextAction() const { return m_nextAction; }	// 次に行う動作
	int GetCurrentFrame() const { return m_currentFrame; }		// 現在のフレーム数
	int GetCurrentThrow() const { return m_currentThrow; }		// 現在の投球数

	// --- スコアの取得 ---
	int GetScoreInt(int frameNo, int throwNo) const;			// スコア計算用
	int GetTotalScoreInt(int frameNo) const;
	void CreateGameResult(ScoreDatas::GameResult& result) const;	// リザルトやセーブ移行用のデータ作成

	// --- デバッグ用 ---
	std::string GetScore(int frameNo, int throwNo) const;
	std::string GetTotalScore(int frameNo) const;
	void EndCurrentFrame(bool isRandom = false);
	void EndCurrentGame(bool isRandom = false);
	void SetCurrentFrame(int frameNo);	// 操作側

private:

	// このクラス内の定数
	struct ScoreHandlerConsts
	{
		// 呼び方
		static constexpr int FirstThrow = 0;	// 1投目（ストライク）
		static constexpr int SecondThrow = 1;	// 2投目（スペア）
		static constexpr int BonusThrow = 2;	// 3投目（ボーナス）

		// データ
		static constexpr int EmptyDataID = -1;	// 投げてないデータに入れる値

		// スコア計算
		static constexpr int NextScoreAdd_Strike = 2;	// ストライクを取った時いくつ先までの得点を加えるか
		static constexpr int NextScoreAdd_Spare = 1;	// スペアを取った時いくつ先までの得点を加えるか
	};

	// 各フレームのデータ
	struct FrameData
	{
		FrameData() { Clear(); }

		// 未投球の状態に戻す
		void Clear()
		{
			m_recordID.fill(ScoreHandlerConsts::EmptyDataID);
			m_mark = FrameMark::None;
			m_lastThrowID = ScoreHandlerConsts::EmptyDataID;
			m_frameTotalScore = 0;
			m_isCalcEnd = false;
		}

		// 投球関連
		std::array<int, BowlingSystemConsts::MaxThrowCount> m_recordID;		// ピン数を記録している vector の番号（未投球は EmptyDataID）
		FrameMark m_mark = FrameMark::None;									// このフレームのマーク
		int m_lastThrowID = ScoreHandlerConsts::EmptyDataID;				// このフレーム最後の投球の記録番号

		// スコア関連
		int m_frameTotalScore = 0;											// このフレームまでの合計点数
		bool m_isCalcEnd = false;											// このフレームの得点計算が終わったか
	};

	// --- 投球の記録と判定 ---
	FrameMark JudgeMark(const FrameData& frameData, int fallenPins) const;
	void UpdateScore();			// 得点計算の更新
	void CheckNextAction();		// 次に行う動作を確認

	// --- 進行状態の遷移 ---
	void NextThrow();			// 次の投球
	void NextFrame();			// 次のフレーム
	void BonusThrow();			// ボーナス投球
	void GameEnd();				// ゲーム終了

	// --- リザルト・デバッグ ---
	ScoreDatas::FrameScoreData CreateFrameScoreData(int frameNo) const;
	void RecordAutoThrow(bool isRandom);	// 0本、またはランダムな本数を記録する

	// --- メンバ変数 ---

	// 各フレームのデータ
	std::array<FrameData, BowlingSystemConsts::FrameCount> m_frameData;

	// 投球記録
	std::vector<int> m_throwRecord;
	int m_lastThrowRecID = ScoreHandlerConsts::EmptyDataID;

	// 現在のフレーム・投球
	int m_currentFrame = 0;
	int m_currentThrow = 0;
	int m_currentPinFallen = 0;

	// ボーナス投球
	bool m_isBonusThrow = false;

	// 次のアクション
	NextActions m_nextAction = NextActions::None;
};