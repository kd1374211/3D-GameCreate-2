#pragma once

class CameraBase;

enum class CameraType
{
	Game_Normal,
	Game_LookingDown,
	Game_FreeCam,
	Debug,
	Number
};

class CameraManager
{
public:

	static CameraManager& Instance()
	{
		static CameraManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	CameraManager(const CameraManager&) = delete;
	CameraManager& operator=(const CameraManager&) = delete;
	CameraManager(CameraManager&&) = delete;
	CameraManager& operator=(CameraManager&&) = delete;

	// --- 初期化 ---
	void Init();

	// --- カメラの登録 ---
	void SetCamera(CameraType type, const std::shared_ptr<CameraBase>& camera);	// カメラセット（既にあれば破壊する）
	void SetDefaultCamera(CameraType type);										// 描画用のカメラセット

	// --- カメラの取得 ---
	std::weak_ptr<CameraBase> GetCamera(CameraType type) const;						// 無効な種類なら通常カメラを返す
	std::weak_ptr<CameraBase> GetActiveCamera() const { return GetCamera(m_activeCamera); }

private:

	CameraManager() = default;
	~CameraManager() = default;

	// カメラ破壊
	void DeleteCamera(CameraType type);

	// インデックス有効確認
	static bool CheckValidIndex(CameraType type)
	{
		return static_cast<size_t>(type) < static_cast<size_t>(CameraType::Number);
	}

	// --- メンバ変数 ---

	// 各カメラ
	std::weak_ptr<CameraBase> m_wpCamera[static_cast<size_t>(CameraType::Number)];

	// 現在アクティブなカメラ
	CameraType m_activeCamera = CameraType::Game_Normal;
};

#define CAMERAMGR CameraManager::Instance()