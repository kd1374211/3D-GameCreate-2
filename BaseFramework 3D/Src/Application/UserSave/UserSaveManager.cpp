#include "UserSaveManager.h"

// マネージャー
#include "../Scene/SceneManager.h"

namespace
{
	// セーブデータのパス
	constexpr const char* kSaveDataPath = "Asset/Data/StageData/StageSaveData.json";
}

// ============================================================
// 初期化
// ============================================================

void UserSaveManager::Init()
{
	// ロードに失敗した場合は、セーブデータ無しとして扱う
	LoadUserSaveData();
}

// ============================================================
// セーブデータの更新
// ============================================================

bool UserSaveManager::UpdateSave(int score)
{
	// 有効なステージ番号でなければ保存しない（読み込み時と同じ条件）
	const int stageNo = SCENEMGR.GetStageNo();
	if (stageNo <= 0) return false;

	// スコアが増えていなければ更新しない（セーブデータが無いステージは、0点からの更新として扱う）
	const StageSaveData* current = GetUserSave(stageNo);
	const int bestScore = current ? current->m_bestScore : 0;
	if (score <= bestScore) return false;

	// スコア更新（セーブデータが無ければ新規作成）
	StageSaveData& data = m_stageSave[stageNo];
	data.m_stageNo = stageNo;
	data.m_bestScore = score;

	// セーブ
	SaveUserSaveData();

	// 更新した
	return true;
}

// ============================================================
// セーブデータの取得
// ============================================================

const StageSaveData* UserSaveManager::GetUserSave(int stageNo) const
{
	const auto it = m_stageSave.find(stageNo);
	return (it != m_stageSave.end()) ? &it->second : nullptr;
}

const StageSaveData* UserSaveManager::GetUserSave() const
{
	// 現在のステージ番号を見る
	return GetUserSave(SCENEMGR.GetStageNo());
}

StageSaveData* UserSaveManager::WorkUserSave()
{
	const auto it = m_stageSave.find(SCENEMGR.GetStageNo());
	return (it != m_stageSave.end()) ? &it->second : nullptr;
}

// ============================================================
// 読み込み・保存
// ============================================================

bool UserSaveManager::LoadUserSaveData()
{
	// ファイルが開けない場合
	std::ifstream file(kSaveDataPath);
	if (!file.is_open()) return false;

	// JSONの構文エラー等、または配列でない場合
	const nlohmann::json rootJson = nlohmann::json::parse(file, nullptr, false);
	if (rootJson.is_discarded() || !rootJson.is_array()) return false;

	// 既存データをクリア
	m_stageSave.clear();

	// 配列要素を1つずつ走査して構造体に格納
	for (const auto& item : rootJson)
	{
		if (!item.is_object()) continue;

		StageSaveData data;

		// .value("キー名", デフォルト値) を使うことで、キーが存在しなくても安全に取得可能
		data.m_stageNo = item.value("stageNo", 0);
		data.m_bestScore = item.value("bestScore", 0);

		// stageNo をキーとしてマップに格納
		if (data.m_stageNo > 0)
		{
			m_stageSave[data.m_stageNo] = data;
		}
	}

	return true;
}

bool UserSaveManager::SaveUserSaveData()
{
	// ステージ番号順にセーブデータを並べる
	nlohmann::json rootJson = nlohmann::json::array();
	for (const auto& pair : m_stageSave)
	{
		nlohmann::json jObj;
		jObj["stageNo"] = pair.second.m_stageNo;
		jObj["bestScore"] = pair.second.m_bestScore;

		rootJson.push_back(jObj);
	}

	std::ofstream outFile(kSaveDataPath);
	if (!outFile.is_open()) return false;

	outFile << rootJson.dump(4);
	outFile.close();

	// 書き込みに失敗していないか
	return !outFile.fail();
}