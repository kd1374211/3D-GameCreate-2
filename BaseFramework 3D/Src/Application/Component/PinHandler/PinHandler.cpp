#include "PinHandler.h"

// ゲームオブジェクト
#include "../../GameObject/BowlingPin/NormalPin/NormalPin.h"

// マネージャー
#include "../../Scene/SceneManager.h"
#include "../../StageManager/StageManager.h"
#include "../../Physics/PhysicsReplay/PhysicsReplayController.h"

// ============================================================
// 内部ヘルパー
// ============================================================
namespace
{
	using PinList = std::vector<std::shared_ptr<PinBase>>;

	// 生きているピンそれぞれに func を実行する
	template<typename Func>
	void ForEachPin(const PinList& pins, Func&& func)
	{
		for (const auto& spPin : pins)
		{
			if (spPin)
			{
				func(*spPin);
			}
		}
	}

	// 条件を満たす生きているピンが1つでもあるか
	template<typename Pred>
	bool AnyPin(const PinList& pins, Pred&& pred)
	{
		for (const auto& spPin : pins)
		{
			if (spPin && pred(*spPin))
			{
				return true;
			}
		}
		return false;
	}

	// ピンの種類からピンを生成する。無効なタイプなら nullptr
	std::shared_ptr<PinBase> CreatePin(PinType type, int poolIndex)
	{
		switch (type)
		{
		case PinType::NormalPin:
			return std::make_shared<NormalPin>(Math::Vector3::Zero, Math::Quaternion::Identity, poolIndex);
		default:
			return nullptr;
		}
	}
}

// ============================================================
// 初期化・ピンプール
// ============================================================

void PinHandler::Init()
{
	// 各種リストのクリア
	for (auto& pool : m_pinPool)
	{
		pool.clear();
	}
	m_activePins.clear();
	ResetConfirmedResult();
}

void PinHandler::CreatePinPool(PinType type, size_t amount)
{
	// 全ての種類を通した、ピンの通し番号
	int poolIndex = 0;
	for (const auto& pool : m_pinPool) poolIndex += static_cast<int>(pool.size());

	for (size_t i = 0; i < amount; i++)
	{
		const std::shared_ptr<PinBase> pin = CreatePin(type, poolIndex++);
		if (!pin) return;	// 無効なタイプ

		m_pinPool[static_cast<size_t>(type)].push_back(pin);
		SCENEMGR.AddObject(pin);
	}
}

// ============================================================
// ピンの召喚・非活性化
// ============================================================

void PinHandler::SpawnPinsForThisFrame(const std::vector<LanePinData>& pinsToSpawn)
{
	// まず全てのピンを非活性化
	DespawnAllPins();

	// 確定結果をリセット
	ResetConfirmedResult();

	// 今回のフレームで必要なピンを召喚
	for (const auto& pinData : pinsToSpawn)
	{
		SpawnPin(pinData.m_type, pinData.m_data.m_position, pinData.m_index);
	}
}

void PinHandler::CheckAndResetRemainingPins(const std::vector<LanePinData>& pinsToSpawn)
{
	// 倒れていないピンの番号を取得
	std::vector<int> remainingPinIndex;
	ForEachPin(m_activePins, [&](PinBase& pin)
		{
			if (!pin.GetIsActive()) return;

			const int pinIndex = pin.GetPinIndex();
			const bool isFallen = (m_hasConfirmedResult && pinIndex >= 0 && pinIndex < BowlingSystemConsts::PinCount)
				? m_confirmedFallenPins[pinIndex]
				: pin.GetIsFallen();

			if (!isFallen)
			{
				remainingPinIndex.push_back(pinIndex);
			}
		});

	// 一度ピンを全消去
	DespawnAllPins();

	// 確定結果をリセット
	ResetConfirmedResult();

	// 残ったピン番号からデータを取得して再生成
	for (const int index : remainingPinIndex)
	{
		// 範囲外の番号は無視
		if (index < 0 || index >= static_cast<int>(pinsToSpawn.size())) continue;

		const auto& pinData = pinsToSpawn[index];
		SpawnPin(pinData.m_type, pinData.m_data.m_position, pinData.m_index);
	}
}

void PinHandler::DespawnAllPins()
{
	// 全てのアクティブなピンをデスポーン
	ForEachPin(m_activePins, [](PinBase& pin)
		{
			pin.Despawn();
		});

	// 現在アクティブなピンのリストもクリア
	m_activePins.clear();
}

// ============================================================
// リプレイからの結果確定
// ============================================================

void PinHandler::CaptureResultFromReplay(int playStep)
{
	m_confirmedFallenPins.fill(false);

	for (int i = 0; i < BowlingSystemConsts::PinCount; i++)
	{
		m_confirmedFallenPins[i] = REPLAYCONTROL.GetIsPinFallen(playStep, i);
	}

	m_hasConfirmedResult = true;
}

void PinHandler::ResetConfirmedResult()
{
	m_confirmedFallenPins.fill(false);
	m_hasConfirmedResult = false;
}

// ============================================================
// ピンの状態確認
// ============================================================

int PinHandler::GetFallenPinCount() const
{
	// 有効で、倒れているピンを数える
	int fallenPinCnt = 0;
	ForEachPin(m_activePins, [&](PinBase& pin)
		{
			if (!pin.GetIsActive()) return;

			const int pinIndex = pin.GetPinIndex();
			const bool isFallen = (m_hasConfirmedResult && pinIndex >= 0 && pinIndex < BowlingSystemConsts::PinCount)
				? m_confirmedFallenPins[pinIndex]
				: pin.GetIsFallen();

			if (isFallen)
			{
				fallenPinCnt++;
			}
		});

	return fallenPinCnt;
}

bool PinHandler::CheckIsAllPinsFallen() const
{
	// デバッグ
	KdDebugGUI::Instance().Watch(LogSheet::General, "PinCount", "%d", static_cast<int>(m_activePins.size()));

	// 有効で、まだ倒れていない（立っている）ピンが1つでもあれば false
	return !AnyPin(m_activePins, [this](PinBase& pin)
		{
			if (!pin.GetIsActive()) return false;

			const int pinIndex = pin.GetPinIndex();
			const bool isFallen = (m_hasConfirmedResult && pinIndex >= 0 && pinIndex < BowlingSystemConsts::PinCount)
				? m_confirmedFallenPins[pinIndex]
				: pin.GetIsFallen();

			return !isFallen;
		});
}

bool PinHandler::CheckIsAnyPinMoving() const
{
	// 有効で、動いているピンが1つでもあれば true
	return AnyPin(m_activePins, [](PinBase& pin)
		{
			return pin.GetIsActive() && pin.GetIsMoving();
		});
}

// ============================================================
// ピンの操作
// ============================================================

//void PinHandler::ActivateBody()
//{
//	// 全てのアクティブなピンの物理をオンに
//	ForEachPin(m_activePins, [](PinBase& pin)
//		{
//			pin.ActivateBody();
//		});
//}

void PinHandler::SetIsCheckFallen(bool flg)
{
	// 各ピンに倒れ判定を行うかどうかのフラグを通知
	ForEachPin(m_activePins, [flg](PinBase& pin)
		{
			pin.SetIsCheckFallen(flg);
		});
}

// ============================================================
// 取得
// ============================================================

const JPH::BodyID& PinHandler::GetBodyID(int index) const
{
	// 見つからなかった場合に返す、無効な BodyID（デフォルト構築）
	static const JPH::BodyID invalidBodyID;

	if (index < 0 || index >= static_cast<int>(m_activePins.size())) return invalidBodyID;

	if (const auto& spPin = m_activePins[index])
	{
		return spPin->GetBodyID();
	}

	return invalidBodyID;
}

// ============================================================
// 内部処理
// ============================================================

void PinHandler::Release()
{
	// 全てのアクティブなピンをデスポーン
	DespawnAllPins();
	// ピンプールの全ピンを削除
	for (auto& pool : m_pinPool)
	{
		for (auto& pin : pool)
		{
			if (pin)
			{
				pin->SetExpire();
				pin->ReleasePhysics();
			}
		}
		pool.clear();
	}
}

void PinHandler::SpawnPin(PinType type, Math::Vector3 startPos, int pinIndex)
{
	// 未使用のピンが足りない場合は召喚しない（プールの追加が必要なら、ここで CreatePinPool を呼ぶ）
	const std::shared_ptr<PinBase> pin = GetUnusedPin(type);
	if (!pin) return;

	// 見つかったピンを召喚し、アクティブなピンのリストに追加
	pin->Spawn(startPos, Math::Quaternion::Identity, pinIndex);
	m_activePins.push_back(pin);
}

std::shared_ptr<PinBase> PinHandler::GetUnusedPin(PinType type)
{
	const size_t index = static_cast<size_t>(type);
	if (index >= m_pinPool.size()) return nullptr;

	// 最初に見つかった未使用のピンを返す
	for (const auto& pin : m_pinPool[index])
	{
		if (pin && !pin->GetIsActive())
		{
			return pin;
		}
	}

	return nullptr;
}