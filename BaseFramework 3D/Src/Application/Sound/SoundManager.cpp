#include "SoundManager.h"

// デバッグ
#include "../Const/DebugKeyEnable.h"

// 定数
#include "../Const/DeviceAndKey.h"

// ============================================================
// 初期化・更新
// ============================================================

void SoundManager::Init()
{
	LoadSounds();
}

void SoundManager::Update()
{
	// 音の再生が終了したインスタンスを削除する
	std::erase_if(m_storedSoundInstances, [](const auto& pair)
		{
			return pair.second.expired();
		});

	// DEBUG
	// ミュートチェック
	// デバッグキー有効確認
	if (DebugKey::IsEnabled())
	{
		if (KdInputManager::Instance().IsPress(GetKeyRegistName('M')))
		{
			ToggleMute();
		}
	}

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "IsMute", "%d", m_isMute);
}

// ============================================================
// 再生
// ============================================================

std::weak_ptr<KdSoundInstance> SoundManager::PlayAndGetInst(SoundType type, float volumeMulti)
{
	// 音データ取得（無ければ再生しない）
	const SoundData* data = FindSoundData(type);
	if (!data) return {};

	// 再生
	const std::shared_ptr<KdSoundInstance> soundInstance = KdAudioManager::Instance().Play(data->m_path, data->m_isLoop);
	if (!soundInstance) return {};

	// 音量設定（ミュート中は 0）
	soundInstance->SetVolume(m_isMute ? 0.0f : data->m_defaultVolume * volumeMulti);

	// 停止・ミュート用に保持
	m_storedSoundInstances.emplace(type, soundInstance);

	return soundInstance;
}

void SoundManager::Play(SoundType type, float volumeMulti)
{
	PlayAndGetInst(type, volumeMulti);
}

// ============================================================
// 停止
// ============================================================

void SoundManager::Stop(SoundType type)
{
	// 保持しているインスタンスから、該当するタイプの音を全て停止
	const auto range = m_storedSoundInstances.equal_range(type);
	for (auto it = range.first; it != range.second; ++it)
	{
		if (const auto soundInstance = it->second.lock())
		{
			soundInstance->Stop();
		}
	}
}

void SoundManager::StopAll()
{
	// 全ての音を停止
	KdAudioManager::Instance().StopAllSound();
}

// ============================================================
// 内部処理
// ============================================================

void SoundManager::LoadSounds()
{
	// ファイルが開けない場合は何もしない
	std::ifstream file(SoundManagerConsts::SoundDataPath);
	if (!file.is_open()) return;

	// JSONの構文エラー等の場合も何もしない
	const nlohmann::json rootJson = nlohmann::json::parse(file, nullptr, false);
	if (rootJson.is_discarded()) return;

	// 既存データをクリア
	m_soundData.clear();

	// 配列でなければ読み込むものがない
	const auto soundDataIt = rootJson.find("soundData");
	if (soundDataIt == rootJson.end() || !soundDataIt->is_array()) return;

	// 配列要素を1つずつ走査して構造体に格納
	m_soundData.reserve(soundDataIt->size());
	for (const auto& item : *soundDataIt)
	{
		SoundData data;

		// 各値を取得（無い項目は SoundData の初期値）
		data.m_path = item.value("filePath", data.m_path);
		data.m_defaultVolume = item.value("defaultVolume", data.m_defaultVolume);
		data.m_isLoop = item.value("loop", data.m_isLoop);

		// 音データをベクターに追加
		m_soundData.push_back(data);
	}
}

const SoundData* SoundManager::FindSoundData(SoundType type) const
{
	const size_t index = static_cast<size_t>(type);
	return (index < m_soundData.size()) ? &m_soundData[index] : nullptr;
}

void SoundManager::ToggleMute()
{
	m_isMute = !m_isMute;

	// 既存の音を停止
	for (const auto& [type, wpSound] : m_storedSoundInstances)
	{
		if (const auto sound = wpSound.lock())
		{
			sound->Stop();
		}
	}
}