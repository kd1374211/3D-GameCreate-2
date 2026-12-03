#include "ScoreHandler.h"

namespace
{
	bool IsValidFrameNo(int frameNo)
	{
		return frameNo >= 0 && frameNo < static_cast<int>(BowlingSystemConsts::FrameCount);
	}

	bool IsValidThrowNo(int throwNo)
	{
		return throwNo >= 0 && throwNo < static_cast<int>(BowlingSystemConsts::MaxThrowCount);
	}
}

// ============================================================
// 初期化・リセット
// ============================================================

void ScoreHandler::Init()
{
	Reset();
}

void ScoreHandler::Reset()
{
	// フレームデータ初期化
	for (auto& frameData : m_frameData)
	{
		frameData.Clear();
	}

	// 投球記録削除
	m_throwRecord.clear();
	m_lastThrowRecID = ScoreHandlerConsts::EmptyDataID;

	// 投球数とフレーム番号初期化
	m_currentFrame = 0;
	m_currentThrow = 0;
	m_currentPinFallen = 0;

	// ボーナスリセット
	m_isBonusThrow = false;

	// 次のアクションも初期化
	m_nextAction = NextActions::None;
}

// ============================================================
// 投球の記録・進行制御
// ============================================================

FrameMark ScoreHandler::RecordThrow(int fallenPins)
{
	// ゲーム終了後は記録しない
	if (m_currentFrame > BowlingSystemConsts::LastFrame || m_currentThrow >= static_cast<int>(BowlingSystemConsts::MaxThrowCount))
	{
		return FrameMark::None;
	}

	FrameData& frameData = m_frameData[m_currentFrame];

	// 1. ピン数の記録（記録登録前のサイズをIDとして使う）
	const int recordID = static_cast<int>(m_throwRecord.size());
	m_throwRecord.push_back(fallenPins);

	frameData.m_recordID[m_currentThrow] = recordID;	// IDをデータに追加
	frameData.m_lastThrowID = recordID;					// このフレーム最後のIDを更新
	m_lastThrowRecID = recordID;						// 全体の最後のIDを更新

	m_currentPinFallen += fallenPins;

	// 2. マークの判定
	const FrameMark mark = JudgeMark(frameData, fallenPins);
	if (mark != FrameMark::None)
	{
		frameData.m_mark = mark;
	}

	// 3. 次のアクション確認＆状態更新
	CheckNextAction();

	// 4. 得点計算の更新
	UpdateScore();

	// 5. この投球結果で得られたマークを返す
	return mark;
}

FrameMark ScoreHandler::JudgeMark(const FrameData& frameData, int fallenPins) const
{
	if (m_currentThrow == ScoreHandlerConsts::FirstThrow)
	{
		// 1投目で10本倒したら無条件でストライク
		if (fallenPins >= BowlingSystemConsts::PinCount)
		{
			return FrameMark::Strike;
		}
	}
	else if (m_currentThrow == ScoreHandlerConsts::SecondThrow)
	{
		// 2投目は「1投目でストライクを取っていない」かつ「2投目までの合計が10本」ならスペア
		if (frameData.m_mark != FrameMark::Strike && m_currentPinFallen >= BowlingSystemConsts::PinCount)
		{
			return FrameMark::Spare;
		}
	}

	return FrameMark::None;
}

void ScoreHandler::UpdateScore()
{
	// 終了したフレームまで
	for (int checkFrame = BowlingSystemConsts::StartFrame; checkFrame < m_currentFrame; checkFrame++)
	{
		FrameData& currentData = m_frameData[checkFrame];

		// 計算済みならスキップ
		if (currentData.m_isCalcEnd) continue;

		// ここまでの点数
		// 最初のフレームでないなら、1つ前のフレームの得点計算が終わっているか確認する。
		// 終わっていなければ、これ以降も計算できないので打ち切る
		int totalScore = 0;
		if (checkFrame > BowlingSystemConsts::StartFrame)
		{
			const FrameData& pastData = m_frameData[checkFrame - 1];
			if (!pastData.m_isCalcEnd) return;

			totalScore += pastData.m_frameTotalScore;
		}

		// このフレームのピン数を追加（未投球のIDが出たら、これより後は投げていない）
		for (const int recordID : currentData.m_recordID)
		{
			if (recordID == ScoreHandlerConsts::EmptyDataID) break;

			totalScore += m_throwRecord[recordID];
		}

		// 最後のフレームは、ボーナス加算なしで計算終了
		if (checkFrame == BowlingSystemConsts::LastFrame)
		{
			currentData.m_frameTotalScore = totalScore;
			currentData.m_isCalcEnd = true;
			return;
		}

		// マークに応じて、何投先までの得点を加えるか
		int bonusCount = 0;
		switch (currentData.m_mark)
		{
		case FrameMark::Strike:
			bonusCount = ScoreHandlerConsts::NextScoreAdd_Strike;
			break;
		case FrameMark::Spare:
			bonusCount = ScoreHandlerConsts::NextScoreAdd_Spare;
			break;
		default:
			break;
		}

		// データが足りない場合は、これ以降も計算できないので打ち切る
		if (bonusCount > 0 && currentData.m_lastThrowID + bonusCount > m_lastThrowRecID) return;

		// このフレーム最後の投球の、次の投球から加算
		for (int offset = 1; offset <= bonusCount; offset++)
		{
			totalScore += m_throwRecord[currentData.m_lastThrowID + offset];
		}

		// 計算後の得点を格納し、計算完了フラグオン
		currentData.m_frameTotalScore = totalScore;
		currentData.m_isCalcEnd = true;
	}
}

void ScoreHandler::CheckNextAction()
{
	// ストライクorスペアか（この後の状態遷移で現在フレームが変わるので、先に確認しておく）
	const bool hasMark = (m_frameData[m_currentFrame].m_mark != FrameMark::None);

	// ストライクorスペア、かつ現在がボーナスでないとき
	if (hasMark && !m_isBonusThrow)
	{
		if (m_currentFrame == BowlingSystemConsts::LastFrame)
		{
			// 最終フレームならボーナス投球
			BonusThrow();
			m_isBonusThrow = true;
		}
		else
		{
			// でないなら次のフレームに移行
			NextFrame();
		}
		return;
	}

	// 現在の投球番号で分岐
	switch (m_currentThrow)
	{
	case ScoreHandlerConsts::FirstThrow:
		// 1投目は次の投球に進む
		NextThrow();
		break;

	case ScoreHandlerConsts::SecondThrow:
		// 2投目：最終フレームでなければ次のフレーム、最終フレームならボーナスの有無で分岐
		if (m_currentFrame != BowlingSystemConsts::LastFrame)
		{
			NextFrame();
		}
		else if (m_isBonusThrow)
		{
			BonusThrow();
		}
		else
		{
			GameEnd();
		}
		break;

	case ScoreHandlerConsts::BonusThrow:
		// 3投目はゲーム終了確定
		GameEnd();
		break;
	}
}

// ============================================================
// 進行状態の遷移
// ============================================================

void ScoreHandler::NextThrow()
{
	m_nextAction = NextActions::NextThrow;
	m_currentThrow++;
}

void ScoreHandler::NextFrame()
{
	m_nextAction = NextActions::NextFrame;
	m_currentFrame++;
	m_currentThrow = 0;
	m_currentPinFallen = 0;
}

void ScoreHandler::BonusThrow()
{
	m_nextAction = NextActions::BonusThrow;
	m_currentThrow++;
	m_currentPinFallen = 0;
}

void ScoreHandler::GameEnd()
{
	// 現在フレームを進めることで、最終フレームも得点計算の対象になる
	m_nextAction = NextActions::GameEnd;
	m_currentFrame++;
}

// ============================================================
// スコアの取得
// ============================================================

int ScoreHandler::GetScoreInt(int frameNo, int throwNo) const
{
	if (!IsValidFrameNo(frameNo) || !IsValidThrowNo(throwNo)) return ScoreHandlerConsts::EmptyDataID;

	// データが空なら無効値、あるなら本数を返す
	const int ID = m_frameData[frameNo].m_recordID[throwNo];
	return (ID != ScoreHandlerConsts::EmptyDataID) ? m_throwRecord[ID] : ScoreHandlerConsts::EmptyDataID;
}

int ScoreHandler::GetTotalScoreInt(int frameNo) const
{
	if (!IsValidFrameNo(frameNo)) return ScoreHandlerConsts::EmptyDataID;

	// 計算済みなら計算結果、でなければ無効値
	const FrameData& data = m_frameData[frameNo];
	return data.m_isCalcEnd ? data.m_frameTotalScore : ScoreHandlerConsts::EmptyDataID;
}

void ScoreHandler::CreateGameResult(ScoreDatas::GameResult& result) const
{
	// 各フレーム
	for (int i = 0; i < static_cast<int>(BowlingSystemConsts::FrameCount); i++)
	{
		result.m_frameResult[i] = CreateFrameScoreData(i);
	}

	// 最後のフレームの合計点が、最終的な合計点
	result.m_totalScore = GetTotalScoreInt(BowlingSystemConsts::LastFrame);
}

ScoreDatas::FrameScoreData ScoreHandler::CreateFrameScoreData(int frameNo) const
{
	ScoreDatas::FrameScoreData data = {};

	// フレーム番号
	data.m_frameNumber = frameNo;

	// このフレームの投球数
	const int throwCount = (frameNo == BowlingSystemConsts::LastFrame)
		? BowlingSystemConsts::MaxThrowCount_LastFrame
		: BowlingSystemConsts::MaxThrowCount_NotLastFrame;

	int totalFallenPin = 0;		// スペア確認用の合計本数
	bool isStrike = true;		// 10本倒した投球が、ストライク（"X"）か、スペア（"/"）か

	for (int throwNo = 0; throwNo < throwCount; throwNo++)
	{
		// フレームの throwNo 番目の記録を取得
		const int fallenPin = GetScoreInt(frameNo, throwNo);

		// 無効値なら - を入力
		if (fallenPin == ScoreHandlerConsts::EmptyDataID)
		{
			data.m_throwRecord.push_back("-");
			continue;
		}

		if (fallenPin == BowlingSystemConsts::PinCount)
		{
			// 10本倒した
			data.m_throwRecord.push_back(isStrike ? "X" : "/");

			totalFallenPin = 0;
			isStrike = true;
		}
		else
		{
			// 合計本数を追加（ストライクではない）
			totalFallenPin += fallenPin;
			isStrike = false;

			if (totalFallenPin >= BowlingSystemConsts::PinCount)
			{
				// 合計本数が10本に達したらスペア
				data.m_throwRecord.push_back("/");

				totalFallenPin = 0;
				isStrike = true;
			}
			else
			{
				// でないなら倒した本数そのまま
				data.m_throwRecord.push_back(std::to_string(fallenPin));
			}
		}
	}

	// 合計得点（未計算なら - ）
	const int totalScore = GetTotalScoreInt(frameNo);
	data.m_totalScore = (totalScore != ScoreHandlerConsts::EmptyDataID) ? std::to_string(totalScore) : "-";

	return data;
}

// ============================================================
// デバッグ用
// ============================================================

std::string ScoreHandler::GetScore(int frameNo, int throwNo) const
{
	if (!IsValidFrameNo(frameNo) || !IsValidThrowNo(throwNo)) return "-";

	const FrameData& data = m_frameData[frameNo];
	const int ID = data.m_recordID[throwNo];

	// データが空なら - を返す
	if (ID == ScoreHandlerConsts::EmptyDataID) return "-";

	// 1投目のストライク、2投目のスペアは記号で表す
	if (throwNo == ScoreHandlerConsts::FirstThrow && data.m_mark == FrameMark::Strike) return "X";
	if (throwNo == ScoreHandlerConsts::SecondThrow && data.m_mark == FrameMark::Spare) return "/";

	return std::to_string(m_throwRecord[ID]);
}

std::string ScoreHandler::GetTotalScore(int frameNo) const
{
	// 計算済みなら計算結果、でなければ -
	const int totalScore = GetTotalScoreInt(frameNo);
	return (totalScore != ScoreHandlerConsts::EmptyDataID) ? std::to_string(totalScore) : "-";
}

void ScoreHandler::EndCurrentFrame(bool isRandom)
{
	// このフレームが終わるまでスコアを送信
	while (true)
	{
		RecordAutoThrow(isRandom);

		if (m_nextAction != NextActions::NextThrow && m_nextAction != NextActions::BonusThrow)
		{
			return;
		}
	}
}

void ScoreHandler::EndCurrentGame(bool isRandom)
{
	// このゲームが終わるまでスコアを送信
	while (true)
	{
		RecordAutoThrow(isRandom);

		if (m_nextAction == NextActions::GameEnd)
		{
			return;
		}
	}
}

void ScoreHandler::RecordAutoThrow(bool isRandom)
{
	// ランダムスコアフラグ
	RecordThrow(isRandom ? KdRandom::GetInt(0, BowlingSystemConsts::PinCount - m_currentPinFallen) : 0);
}

void ScoreHandler::SetCurrentFrame(int frameNo)
{
	// 有効かの確認
	if (frameNo > BowlingSystemConsts::LastFrame || frameNo < BowlingSystemConsts::StartFrame) return;

	// 現在のフレーム番号を変更
	m_currentFrame = frameNo;

	// これ以降のフレームのデータを削除する。
	// 投球記録は投げた順に並んでいるので、削除対象のフレームの最小の記録番号より後ろは、全て削除対象になる
	int firstRemovedID = static_cast<int>(m_throwRecord.size());
	for (int i = frameNo; i <= BowlingSystemConsts::LastFrame; i++)
	{
		for (const int recordID : m_frameData[i].m_recordID)
		{
			if (recordID != ScoreHandlerConsts::EmptyDataID)
			{
				firstRemovedID = std::min(firstRemovedID, recordID);
			}
		}

		m_frameData[i].Clear();
	}

	// 投球記録を切り詰め、全体の最終番号をデータサイズ-1に
	m_throwRecord.resize(static_cast<size_t>(firstRemovedID));
	m_lastThrowRecID = static_cast<int>(m_throwRecord.size()) - 1;

	// 投球番号・ピン数・ボーナスをリセット
	m_currentThrow = 0;
	m_currentPinFallen = 0;
	m_isBonusThrow = false;
}