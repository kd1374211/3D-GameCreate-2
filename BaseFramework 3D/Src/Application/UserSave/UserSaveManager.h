#pragma once
#include "../Const/BowlingSystemConst.h"

// ステージごとのセーブデータ
struct StageSaveData
{
	int m_stageNo = 0;		// ステージ番号
	int m_bestScore = 0;	// 最高得点
};

// ユーザーのセーブデータ（ステージごとのベストスコア）を管理するシングルトン
class UserSaveManager
{
public:

	static UserSaveManager& Instance()
	{
		static UserSaveManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	UserSaveManager(const UserSaveManager&) = delete;
	UserSaveManager& operator=(const UserSaveManager&) = delete;
	UserSaveManager(UserSaveManager&&) = delete;
	UserSaveManager& operator=(UserSaveManager&&) = delete;

	// --- 初期化 ---
	void Init();	// データロード

	// --- セーブデータの更新 ---
	// 現在のステージのベストスコアを更新して保存する（更新したら true）
	bool UpdateSave(int score);

	// --- セーブデータの取得 ---
	// ステージ番号からセーブ情報を取得（存在しない場合は nullptr）
	const StageSaveData* GetUserSave(int stageNo) const;
	const StageSaveData* GetUserSave() const;	// 現在のステージ

	// セーブデータ更新用（現在のステージしか呼ばないので引数無し。存在しない場合は nullptr）
	StageSaveData* WorkUserSave();

private:

	UserSaveManager() = default;
	~UserSaveManager() = default;

	// セーブデータ読み込み
	bool LoadUserSaveData();

	// セーブデータ保存
	bool SaveUserSaveData();

	// stageNo をキーにしたセーブデータ保持用マップ（ステージ番号順）
	std::map<int, StageSaveData> m_stageSave;
};

#define SAVEMGR UserSaveManager::Instance()