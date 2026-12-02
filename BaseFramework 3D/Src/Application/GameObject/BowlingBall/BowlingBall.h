#pragma once
#include "../../Component/PhysicsComponent/PhysicsComponent.h"

class TPSCamera;
class ShotCursor;
class ShotPowerBar;
class GameUIObjects;

class BowlingBall :public KdGameObject
{
public:

	BowlingBall();
	~BowlingBall()override {}

	// 基本サイクル
	void Init(float a_radius);
	void Update()override;
	void JoltUpdate(float fixedDeltaTime)override;
	void PostJoltUpdate()override;
	void PostUpdate()override;
	void DrawUnLit()override;
	void DrawLit()override;
	void GenerateDepthMapFromLight()override;

	// 投球・リセット・状態制御
	void Throw(const Math::Vector3& direction, float power);
	void EndThrow();
	void Reset();
	void Respawn(const Math::Vector3& pos, const Math::Vector3& rot);
	bool IsThrown() const { return m_isThrown; }		
	bool IsRolling() const { return m_isRolling; }

	// 物理・衝突関連
	void OnContactAdded(JPH::ObjectLayer layer, const std::string& matName, JPH::Vec3 velocity, JPH::Vec3 pos, JPH::Vec3 normal);
	void OnContactPersisted(JPH::ObjectLayer layer, const std::string& matName);

	void OnHitPin() { m_isHitPin = true; }
	bool GetIsHitPin()const { return m_isHitPin; }

	void UpdateRollingResistance(float resistPower);
	const JPH::BodyID& GetBodyID()const { return m_cPhysics->GetBodyID(); }

	// カメラ・UI・操作
	void SetIsInputEnabled(bool flg) { m_isInputEnabled = flg; }
	void SetCamera(const std::shared_ptr<TPSCamera>& camera) { m_wpCamera = camera; }
	void SetGameUI(const std::shared_ptr<GameUIObjects>& gameUI) { m_wpGameUI = gameUI; }

private:

	// このクラス内の定数
	struct BowlingBallConsts
	{
		// 物理・質量
		static constexpr float BallMass = 7.0f;
		static constexpr float StopCheckBorder = 0.01f;
		static constexpr float RollEndTime = 1.5f;
		static constexpr float DisappearPosY = -20.0f;

		// 投球・チャージ入力
		static constexpr float ThrowPowerMulti = 10.0f;
		static constexpr float ThrowSpeedDiv = 7500.0f;
		static constexpr float ThrowSpeedMax = 1.0f;
		static constexpr float ThrowSpeedMin = 0.1f;
		static constexpr float AverageCalcTime = 0.1f;
		static constexpr float ShootMinSpeed = 0.1f;
		static constexpr float CameraUnlockTimeAfterThrow = 1.0f;

		// 矢印UIスケール
		static constexpr float ShotArrowScale = 0.25f;
		static constexpr float CursorPowerDiv = 3750.0f;
		static constexpr float CursorPowerMax = 2.0f;

		// 加速床
		static constexpr float SpeedUpAreaMulti = 5.0f;
		static constexpr float SpeedUpAreaMaxSpeed = 20.0f;

		// エフェクト・サウンド演出
		static constexpr float CountAsNotGroundedTime = 0.1f;
		static constexpr float SpawnSmokeDist = 0.1f;
		static constexpr int SmokeSizeNum = 3;
		static constexpr float SmokeSize[SmokeSizeNum] = { 1.0f, 1.5f, 2.0f };

		static constexpr float LandingEffectSpawnPowerMin = -25.0f;
		static constexpr float LandingEffectScaleMulti = -0.005f;
		static constexpr float LandingEffectScaleMin = 0.5f;
		static constexpr float LandingEffectScaleMax = 1.5f;

		static constexpr float WallHitEffectSpawnPowerMin = 25.0f;
		static constexpr float WallHitEffectScaleMulti = 0.0025f;
		static constexpr float WallHitEffectScaleMin = 0.25f;
		static constexpr float WallHitEffectScaleMax = 1.0f;
	};

	// 物理制御・物理更新
	void ActivateBody();
	void DeactivateBody();

	void ExecuteThrow();
	void CheckIsRolling();
	void CheckRollingResistance(float deltaTime);
	void CheckSpeedUpArea(float deltaTime);

	// 接触通知
	void HitFinishArea();
	void HitSpeedUpArea();
	void HitGround(const std::string& matName, float velocityY, JPH::Vec3 pos, JPH::Vec3 normal);
	void HitWall(const std::string& matName, float velocity, JPH::Vec3 pos, JPH::Vec3 normal);
	void OnGround() { m_isOnGroundThisFrame = true; }

	// カメラ・UI・操作
	void UpdatePreThrowInput(const float gameDt);
	void UpdateCursorAndCamera(const float gameDt);
	void ToggleFreeCamMode();
	float CalcAvgMoveSpeed()const;

	// サウンド・エフェクト
	void StartRollingSound();
	void UpdateRollingSound();
	void SpawnImpactEffectAndSound(const JPH::Vec3& pos, const JPH::Vec3& normal, float scaleMulti, bool playSound);

	// ユーティリティ
	
	// Quaternion から facingAngle（度数法: Deg）を求める
	float GetFacingAngleFromQuaternion(const Math::Quaternion& rot)
	{
		// 1. Z+ 方向の単位ベクトルをクォータニオンで回転させる
		Math::Vector3 forward = Math::Vector3::Transform(Math::Vector3::UnitZ, rot);

		// 2. atan2(x, z) を使って Z+ 基準の Y軸回転角（ラジアン）を算出
		float angleRad = std::atan2(forward.x, forward.z);

		// 3. ラジアン から 度数法（Deg）に変換
		constexpr float RadToDeg = 180.0f / M_PI;
		float facingAngleDeg = angleRad * RadToDeg;

		// 4.もしマイナスだった場合360を足してプラスにする
		if (facingAngleDeg < 0.0f)
		{
			facingAngleDeg += 360.0f;
		}

		return facingAngleDeg;
	}

	// facingAngle (0〜360度, deg) から 単位方向ベクトル (Math::Vector3) を計算
	Math::Vector3 GetForwardVectorFromFacingAngle(float facingAngleDeg)
	{
		// 1. 度数法（Deg）からラジアン（Rad）に変換
		constexpr float DegToRad = M_PI / 180.0f;
		float angleRad = facingAngleDeg * DegToRad;

		// 2. sin / cos で XZ 平面上の単位ベクトルを算出
		Math::Vector3 dir;
		dir.x = std::sin(angleRad);
		dir.y = 0.0f;
		dir.z = std::cos(angleRad);

		return dir; // 長さ 1 の単位ベクトル
	}
	
	// モデル・行列・描画
	std::shared_ptr<KdModelData> m_model;
	std::shared_ptr<KdModelData> m_arrowModel = nullptr;

	Math::Vector3 m_pos;
	Math::Vector3 m_prevDrawPos = Math::Vector3::Zero;
	Math::Quaternion m_rot;
	Math::Matrix m_arrowMat;
	bool m_isDraw = true;

	// 物理・投球ステート
	std::shared_ptr<PhysicsComponent> m_cPhysics;

	bool m_isThrown = false;
	bool m_isRolling = false;
	bool m_isCheckRolling = false;
	bool m_canRoll = false;
	bool m_isHitPin = false;
	
	// 投球リクエスト
	bool m_isThrowPending = false;
	Math::Vector3 m_pendingThrowDir = Math::Vector3::Backward;
	float m_pendingThrowPower = 0.0f;

	// 接地・ギミック接触
	bool m_isOnGroundThisFrame = false;
	float m_notGroundedTime = 0.0f;
	float  m_rollingResistance = 0.0f;
	bool m_isHitSpeedUpAreaLastFrame = false;
	bool m_isHitSpeedUpAreaThisStep = false;

	// カメラ・UI・操作
	bool m_isInputEnabled = false;
	bool m_isFreeCamMode = false;
	bool m_isShootStart = false;

	// 速度平均管理用
	struct SpeedStoreData
	{
		float m_gameDt = 0.0f;
		float m_moveDist = 0.0f;
	};
	std::vector<SpeedStoreData> m_speedStoreData = {};
	float m_totalStoredTime = 0.0f;

	float m_camUnlockTime = 0.0f;
	bool m_isCamUnlockWait = false;

	std::weak_ptr<TPSCamera> m_wpCamera;
	std::weak_ptr<ShotCursor> m_wpCursor;
	std::weak_ptr<ShotPowerBar> m_wpPowerBar;
	std::weak_ptr<GameUIObjects> m_wpGameUI;

	// サウンド・エフェクト
	enum class RollingSoundState { None, Throw, Roll };
	RollingSoundState m_soundState = RollingSoundState::None;
	std::weak_ptr<KdSoundInstance> m_wpStoredSound;
	
	bool m_isSmokeSpawn = false;
	float m_distToSpawnSmoke = 0.0f;
};