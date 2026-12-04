#pragma once

// 音データ
struct SoundData
{
	std::string m_path = "Error";
	bool m_isLoop = false;
	float m_defaultVolume = 0.1f;
};

// 音の種類（音データ JSON の並び順と一致させる）
enum class SoundType
{
	BGM_Title,
	BGM_Select,
	BGM_Ingame,
	BGM_Result,
	SE_Cursor,
	SE_Decide,
	SE_Throw,
	SE_Rolling,
	SE_SpeedUp,
	SE_HitPin,
	SE_WallHitAndLanding,
	SE_Throw_Normal,
	SE_Throw_Miss,
	SE_Throw_AllPinFallen,
	SE_Finish,
	Number
};

// 音の再生・停止・ミュートを管理するシングルトン
class SoundManager
{
public:

	struct SoundManagerConsts
	{
		// デフォルト値(音量倍率)
		static constexpr float DefValue = 1.0f;

		// 音データjsonのパス
		static constexpr const char* SoundDataPath = "Asset/Data/Sound/SoundData.json";
	};

	static SoundManager& Instance()
	{
		static SoundManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator=(const SoundManager&) = delete;
	SoundManager(SoundManager&&) = delete;
	SoundManager& operator=(SoundManager&&) = delete;

	// --- 初期化・更新 ---
	void Init();
	void Update();

	// --- 再生 ---
	// 音再生＆インスタンス保持
	std::weak_ptr<KdSoundInstance> PlayAndGetInst(SoundType type, float volumeMulti = SoundManagerConsts::DefValue);

	// 音再生
	void Play(SoundType type, float volumeMulti = SoundManagerConsts::DefValue);

	// --- 停止 ---
	void Stop(SoundType type);	// タイプを指定して該当する音を全て停止
	void StopAll();				// 全ての音停止

private:

	SoundManager() = default;
	~SoundManager() = default;

	// 音データ読み込み
	void LoadSounds();

	// 音データ取得（無ければ nullptr）
	const SoundData* FindSoundData(SoundType type) const;

	// ミュート切り替え（既存の音は停止する）
	void ToggleMute();

	// 音データ保持（SoundType の並び順）
	std::vector<SoundData> m_soundData;

	// 音インスタンス保持（同じ種類の音を複数保持する）
	std::multimap<SoundType, std::weak_ptr<KdSoundInstance>> m_storedSoundInstances;

	// ミュート
	bool m_isMute = false;
};

#define SOUNDMGR SoundManager::Instance()