#include "EffectManager.h"
#include "EffectsInclude.h"

// シーン
#include "../../Scene/SceneManager.h"

// ============================================================
// 初期化・更新
// ============================================================

void EffectManager::Init()
{
	// データの読み込み
	LoadData();
}

void EffectManager::PreUpdate()
{
	// 消去チェック
	CleanActiveList();

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "EffectListSize", "%d", static_cast<int>(m_wpEffectList.size()));
}

// ============================================================
// エフェクト
// ============================================================

std::shared_ptr<EffectBase> EffectManager::SpawnEffect(const Math::Vector3& pos, const Math::Vector3& rot, float scaleMulti, EffectType type)
{
	// 範囲外の種類は召喚しない
	if (type >= EffectType::Number) return nullptr;

	// データが読み込めていない種類は召喚しない（ポリゴンが無いと描画できない）
	const size_t typeIndex = static_cast<size_t>(type);
	if (!m_effectData[typeIndex].m_polygon)
	{
		if (!m_isMissingDataLogged[typeIndex])
		{
			m_isMissingDataLogged[typeIndex] = true;
			KdDebugGUI::Instance().AddLog(LogSheet::System, "EffectManager: Effect data is missing (effectID %d).\n", static_cast<int>(typeIndex));
		}
		return nullptr;
	}

	std::shared_ptr<EffectBase> effectObj;
	switch (type)
	{
	case EffectType::HitImpact:
		effectObj = std::make_shared<PinHit>();
		break;
	case EffectType::HitParticle:
		effectObj = std::make_shared<PinHitParticle>();
		break;
	case EffectType::LandingAndWallHit:
		effectObj = std::make_shared<Landing>();
		break;
	case EffectType::Smoke:
		effectObj = std::make_shared<Smoke>();
		break;
	case EffectType::SpeedParticle:
		effectObj = std::make_shared<SpeedParticle>();
		break;
	default:
		break;
	}

	if (!effectObj) return nullptr;

	// パラメータを設定して召喚
	effectObj->SetPos(pos);
	effectObj->SetRot(rot);
	effectObj->SetScaleMulti(scaleMulti);

	// セット後Init
	effectObj->PostSetInit();

	SCENEMGR.AddObject(effectObj);

	// リストに追加
	m_wpEffectList.push_back(effectObj);

	// 生成したオブジェクトをリターン
	return effectObj;
}

void EffectManager::ClearActiveEffect()
{
	// 念のため先にアクティブなエフェクトを更新
	CleanActiveList();

	// 順番に見て残っていたらexpireセット
	for (const auto& wpEffect : m_wpEffectList)
	{
		if (const auto spEffect = wpEffect.lock())
		{
			spEffect->SetExpire();
		}
	}
}

// ============================================================
// 内部処理
// ============================================================

void EffectManager::LoadData()
{
	// ファイルが開けない場合は何もしない
	std::ifstream file(EffectManagerConsts::EffectDataPath);
	if (!file.is_open()) return;

	// JSONの構文エラー等の場合も何もしない
	const nlohmann::json rootJson = nlohmann::json::parse(file, nullptr, false);
	if (rootJson.is_discarded() || !rootJson.contains("Effects")) return;

	try
	{
		// 配列要素を1つずつ走査して構造体に格納
		for (const auto& item : rootJson["Effects"])
		{
			if (!item.is_object()) continue;

			// .value("キー名", デフォルト値) を使うことで、キーが存在しなくても安全に取得可能
			const int effectID = item.value("effectID", -1);
			const std::string texPath = item.value("texPath", "Error");
			const KdSquarePolygon::PivotType pivot = item.value("pivotType", KdSquarePolygon::PivotType::Center_Middle);
			const int splitX = item.value("splitX", 1);
			const int splitY = item.value("splitY", 1);

			EffectData data;
			data.m_scale = item.value("scale", 1.0f);
			data.m_animSpeed = item.value("animSpeed", 1.0f);
			data.m_isLoop = item.value("isLoop", false);

			// animMaxは X * Y
			data.m_animMax = static_cast<float>(splitX * splitY);

			// 画像をロード
			data.m_polygon = std::make_shared<KdSquarePolygon>();
			data.m_polygon->SetMaterial(texPath);

			// ピボット変更
			data.m_polygon->SetPivot(pivot);

			// 画像を縦横分割
			data.m_polygon->SetSplit(splitX, splitY);

			// 有効なIDならデータに追加
			if (effectID >= 0 && effectID < static_cast<int>(EffectType::Number))
			{
				m_effectData[effectID] = data;
			}
		}
	}
	catch (const nlohmann::json::exception&)
	{
		// 値の型の違いなどで読み込めなかった場合は、そこまでに読み込んだデータだけを使う
	}
}

void EffectManager::CleanActiveList()
{
	// 消滅したオブジェクトをリストから削除
	m_wpEffectList.remove_if([](const std::weak_ptr<EffectBase>& wpEffect)
		{
			return wpEffect.expired();
		});
}