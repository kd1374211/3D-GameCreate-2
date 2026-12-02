#include "PinHandler.h"
#include "../../Scene/SceneManager.h"
#include "../../StageManager/StageManager.h"
#include "../../GameObject/BowlingPin/NormalPin/NormalPin.h"

void PinHandler::Init()
{
	// 各種リストのクリア
	for (size_t i = 0; i < (size_t)PinType::Number; i++)
	{
		m_pinPool[i].clear();
	}
	m_activePins.clear();
}

void PinHandler::CreatePinPool(PinType type, size_t amount)
{
	// ピンのプールへの追加とシーンへの追加
	for (size_t i = 0; i < amount; i++)
	{
		std::shared_ptr<PinBase> pin;

		switch (type)
		{
		case PinType::NormalPin:
			pin = std::make_shared<NormalPin>(Math::Vector3::Zero, Math::Quaternion::Identity);
			break;
		default:	// 無効なタイプ
			return;
		}
		m_pinPool[static_cast<size_t>(type)].push_back(pin);
		SCENEMGR.AddObject(pin);
	}
}

void PinHandler::DespawnAllPins()
{
	// 全てのアクティブなピンを見てデスポーン
	for (const auto& wpPin : m_activePins)
	{
		auto pin = wpPin.lock();
		if (pin)
		{
			pin->Despawn();
		}
	}

	// 現在アクティブなピンのリストもクリア
	m_activePins.clear();
}

void PinHandler::SpawnPinsForThisFrame(const std::vector<LanePinData>& pinsToSpawn)
{
	DespawnAllPins(); // まず全てのピンを非活性化

	// 今回のフレームで必要なピンを召喚
	for (const auto& pinData : pinsToSpawn)
	{
		SpawnPin(pinData.m_type, pinData.m_data.m_position, pinData.m_index);
	}
}

int PinHandler::GetFallenPinCount()
{
	// 倒れたピンの数をカウントする
	int fallenPinCnt = 0;

	// アクティブなピンのリストを走査
	for (const auto& wpPin : m_activePins)
	{
		auto pin = wpPin.lock();

		// あることを確認
		if (pin)
		{
			// もし倒れていたら
			if (pin->GetIsActive() && pin->GetIsFallen())
			{
				// 数える 
				fallenPinCnt++;
			}
		}
	}

	return fallenPinCnt;
}

void PinHandler::CheckAndResetRemainingPins(const std::vector<LanePinData>& pinsToSpawn)
{
	// ピンリストを回って倒れていないピンの番号を取得
	std::vector<int> remainingPinIndex;

	for (const auto& wpPin : m_activePins)
	{
		auto pin = wpPin.lock();

		if (pin)
		{
			if (!pin->GetIsFallen() && pin->GetIsActive())
			{
				remainingPinIndex.push_back(pin->GetPinIndex());
			}
		}
	}

	// 一度ピンを全消去
	DespawnAllPins();

	// 残ったピン番号からデータを取得する
	for (int index : remainingPinIndex)
	{
		const auto& pinData = pinsToSpawn[index];

		// 取得したピンを生成
		SpawnPin(pinData.m_type, pinData.m_data.m_position, pinData.m_index);
	}
}

bool PinHandler::CheckIsAllPinsFallen() const
{
	// デバッグ
	KdDebugGUI::Instance().Watch(LogSheet::General, "PinCount", "%d", m_activePins.size());

	// 現在のピンをめぐる
	for (const auto& pin : m_activePins)
	{
		// shared_ptr に変換
		if (auto spPin = pin.lock())
		{
			// 有効（アクティブ）で、かつ「まだ倒れていない（立っている）」ピンが見つかったら false
			if (spPin->GetIsActive() && !spPin->GetIsFallen()) // ★ !（否定）が必要
			{
				return false;
			}
		}
	}

	// 見つからずにループを抜けたらtrue
	return true;
}

bool PinHandler::CheckIsAnyPinMoving() const
{
	// 現在のピンをめぐる
	for (const auto& pin : m_activePins)
	{
		// shared_ptr に変換
		if (auto spPin = pin.lock())
		{
			// 有効かつ動いているピンが見つかったらtrue
			if (spPin->GetIsActive() && spPin->GetIsMoving()) 
			{
				return true;
			}
		}
	}

	// 見つからずにループを抜けたらfalse
	return false;
}

void PinHandler::ActivateBody()
{
	// 全てのアクティブなピンを見て物理をオンに
	for (const auto& wpPin : m_activePins)
	{
		auto pin = wpPin.lock();
		if (pin)
		{
			pin->ActivateBody();
		}
	}
}

void PinHandler::SetIsCheckFallen(bool flg)
{
	// 各ピンに倒れ判定を行うかどうかのフラグを通知
	for (const auto& wpPin : m_activePins)
	{
		auto pin = wpPin.lock();
		if (pin)
		{
			pin->SetIsCheckFallen(flg);
		}
	}
}

const JPH::BodyID& PinHandler::GetBodyID(int index)const
{
	// オブジェクト取得
	if (const auto& spPin = m_activePins[index].lock())
	{
		return spPin->GetBodyID();
	}

	// 見つからなかった
	return JPH::BodyID();
}

void PinHandler::SpawnPin(PinType type, Math::Vector3 startPos, int pinIndex)
{
	std::shared_ptr<PinBase> pin = GetUnusedPin(type);
	if (pin)
	{
		// 見つかったピンを召喚
		pin->Spawn(startPos, Math::Quaternion::Identity, pinIndex);

		// 召喚したピンをアクティブなピンのリストに追加
		m_activePins.push_back(pin);
	}
	else
	{
		// 未使用のピンが見つからなかった場合の処理（必要に応じてログ出力など）
		//CreatePinPool(type, 1);
	}
}

std::shared_ptr<PinBase> PinHandler::GetUnusedPin(PinType type)
{
	size_t index = static_cast<size_t>(type);

	for (const auto& pin : m_pinPool[index])
	{
		if (pin && !pin->GetIsActive())
		{
			return pin; // 見つかったら即座に返して終了
		}
	}

	return nullptr; // 見つからなければ nullptr
}
