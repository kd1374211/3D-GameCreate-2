#pragma once

enum class EffectType
{
	HitImpact,
	HitParticle,
	LandingAndWallHit,
	Smoke,
	SpeedParticle,
	Number
};

// データ
struct EffectData
{
	std::shared_ptr<KdSquarePolygon> m_polygon = nullptr;	// 画像（スクエアポリゴン）
	float m_scale = 1.0f;									// サイズ
	float m_animSpeed = 1.0f;								// アニメーション速度（毎秒）
	float m_animMax = 1.0f;									// アニメーション最大
	bool m_isLoop = false;									// ループするか
};

class EffectBase;

class EffectManager
{
public:

	static EffectManager& Instance()
	{
		static EffectManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	EffectManager(const EffectManager&) = delete;
	EffectManager& operator=(const EffectManager&) = delete;
	EffectManager(EffectManager&&) = delete;
	EffectManager& operator=(EffectManager&&) = delete;

	// --- 初期化・更新 ---
	void Init();
	void PreUpdate();	// 消滅確認

	// --- エフェクト ---
	std::shared_ptr<EffectBase> SpawnEffect(const Math::Vector3& pos, const Math::Vector3& rot, float scaleMulti, EffectType type);	// エフェクト召喚
	void ClearActiveEffect();																											// エフェクト全削除

	// エフェクトデータ取得
	const EffectData& GetEffectData(EffectType type) const { return m_effectData[static_cast<size_t>(type)]; }

private:

	// クラス内定数
	struct EffectManagerConsts
	{
		static constexpr const char* EffectDataPath = "Asset/Data/Effect/EffectData.json";
	};

	EffectManager() = default;
	~EffectManager() = default;

	// データ読み込み
	void LoadData();

	// リストの削除チェック
	void CleanActiveList();

	// --- メンバ変数 ---

	// データ
	EffectData m_effectData[static_cast<size_t>(EffectType::Number)];

	// データが無い種類のログを、出したか（毎回出さないため）
	bool m_isMissingDataLogged[static_cast<size_t>(EffectType::Number)] = {};

	// エフェクトリスト
	std::list<std::weak_ptr<EffectBase>> m_wpEffectList;
};

#define EFFECTMGR EffectManager::Instance()