#pragma once

class BowlingBall;
class TPSCamera;
class ShotCursor;
class ShotPowerBar;
class GameUIObjects;

// ボーリングボールのプレイヤー入力・カメラ・UI制御を担当するコンポーネント
class BowlingBallInput
{
public:

	BowlingBallInput() = default;
	~BowlingBallInput() = default;

	// --- 初期化 ---
	// 初期化（カーソル・パワーバーの生成）
	void Init();

	// --- 更新 ---
	// 毎フレームの入力・カメラ・UI更新
	void Update(BowlingBall& owner, float gameDt, bool isThrown, bool canRoll);

	// 描画用の矢印・パワーバー更新
	void UpdateVisuals(const Math::Vector3& drawPos);

	// --- 矢印 ---
	// 矢印を描画すべきか・行列の取得
	bool ShouldDrawArrow() const { return m_isInputEnabled; }
	const Math::Matrix& GetArrowMatrix() const { return m_arrowMat; }

	// --- リセット・リスポーン ---
	// リセット・リスポーン時のカメラ/UI状態同期
	void OnReset();
	void OnRespawn(const Math::Quaternion& quat, const Math::Vector3& eulerRot);

	// --- 設定 ---
	void SetIsInputEnabled(bool flg) { m_isInputEnabled = flg; }
	void SetCamera(const std::shared_ptr<TPSCamera>& camera) { m_wpCamera = camera; }
	void SetGameUI(const std::shared_ptr<GameUIObjects>& gameUI) { m_wpGameUI = gameUI; }
	void SetCamDistMulti(float multi);

private:

	struct InputConsts
	{
		// 投球・チャージ入力
		static constexpr float ThrowSpeedDiv = 7500.0f;
		static constexpr float ThrowSpeedMax = 1.0f;
		static constexpr float ThrowSpeedMin = 0.1f;
		static constexpr float AverageCalcTime = 0.1f;
		static constexpr float MinSampleTime = 1e-6f;	// 平均速度を求めるときに、合計時間がこれ以下なら0とする
		static constexpr float CameraUnlockTimeAfterThrow = 1.0f;

		// 矢印UIスケール
		static constexpr float ShotArrowScale = 0.25f;
		static constexpr float CursorPowerDiv = 3750.0f;
		static constexpr float CursorPowerMax = 2.0f;
		static constexpr float ArrowForwardOffset = 0.25f;
		static constexpr float ArrowPitchDeg = 90.0f;
	};

	// 速度平均管理用
	struct SpeedStoreData
	{
		float m_gameDt = 0.0f;
		float m_moveDist = 0.0f;
	};

	// --- 投球入力 ---
	void UpdatePreThrowInput(BowlingBall& owner, float gameDt, bool canRoll);
	void BeginCharge();
	void PushSpeedSample(float gameDt, float moveDist);
	void TrimSpeedSamples();
	void UpdateCharge(float gameDt, float cursorY);
	void ReleaseCharge(BowlingBall& owner, float gameDt, float cursorY);
	float CalcAvgMoveSpeed() const;

	// --- カメラ・UI ---
	void UpdateCursorAndCamera(const Math::Vector3& ballPos, float gameDt);
	void ToggleFreeCamMode();
	void UpdateArrow(const Math::Vector3& drawPos);
	void UpdatePowerBarVisibility();

	// --- メンバ変数 ---

	bool m_isInputEnabled = false;
	bool m_isFreeCamMode = false;
	bool m_isShootStart = false;

	Math::Matrix m_arrowMat = Math::Matrix::Identity;

	std::deque<SpeedStoreData> m_speedStoreData;
	float m_totalStoredTime = 0.0f;

	float m_camUnlockTime = 0.0f;
	bool m_isCamUnlockWait = false;

	std::weak_ptr<TPSCamera> m_wpCamera;
	std::weak_ptr<ShotCursor> m_wpCursor;
	std::weak_ptr<ShotPowerBar> m_wpPowerBar;
	std::weak_ptr<GameUIObjects> m_wpGameUI;
};