#pragma once
#include "../../Component/PhysicsComponent/PhysicsComponent.h"

// 前方宣言
class BowlingBallInput;
class TPSCamera;
class GameUIObjects;
class SpeedBack;

class BowlingBall : public KdGameObject
{
public:

	BowlingBall();
	~BowlingBall() override = default;

	// --- 基本サイクル ---
	void Init(float radius);
	void Update() override;
	void JoltUpdate(float fixedDeltaTime) override;
	void PostJoltUpdate() override;
	void PostUpdate() override;
	void DrawUnLit() override;
	void DrawLit() override;
	void GenerateDepthMapFromLight() override;

	// --- 投球・リセット・状態制御 ---
	void Throw(const Math::Vector3& direction, float power);
	void EndThrow();
	void Reset();
	void Respawn(const Math::Vector3& pos, const Math::Vector3& rot);
	void ReleasePhysics() { if (m_cPhysics) m_cPhysics->RemoveBody(); }

	// --- 状態取得 ---
	bool IsThrown() const { return m_isThrown; }
	bool IsRolling() const { return m_isRolling; }
	bool GetIsHitPin() const { return m_isHitPin; }
	Math::Vector3 GetPos() const override { return m_pos; }				// 物理の確定座標
	Math::Vector3 GetPrevDrawPos() const { return m_prevDrawPos; }		// 補間済みの描画座標（PostUpdate で更新）
	const JPH::BodyID& GetBodyID() const { return m_cPhysics->GetBodyID(); }

	// --- 接触・ギミックからの通知 ---
	void OnContactAdded(JPH::ObjectLayer layer, const std::string& matName, const JPH::Vec3& velocity, const JPH::Vec3& pos, const JPH::Vec3& normal);
	void OnContactPersisted(JPH::ObjectLayer layer, const std::string& matName);
	void OnHitPin() { m_isHitPin = true; m_isHitPinThisStep = true; }
	bool ConsumeIsHitPinThisStep() { const bool hit = m_isHitPinThisStep; m_isHitPinThisStep = false; return hit; }
	void UpdateRollingResistance(float resistPower);

	// --- カメラ・UI・操作の設定（入力コンポーネントへ委譲） ---
	void SetIsInputEnabled(bool flg);
	void SetCamera(const std::shared_ptr<TPSCamera>& camera);
	void SetGameUI(const std::shared_ptr<GameUIObjects>& gameUI);

	// --- 投球実行直前の通知コールバック登録 ---
	void SetOnThrowExecuted(const std::function<void()>& callback) { m_onThrowExecuted = callback; }

private:

	// このクラス内の定数
	struct BowlingBallConsts
	{
		// モデル
		static constexpr const char* BallModelPath = "Asset/Models/Chara/PlayerBall/bowling_ball.gltf";
		static constexpr const char* ArrowModelPath = "Asset/Models/PowerArrow/PowerArrow.gltf";

		// 物理・質量
		static constexpr float BallMass = 7.0f;
		static constexpr float BallFriction = 0.15f;
		static constexpr float BallRestitution = 0.0f;
		static constexpr float BallLinearDamping = 0.1f;
		static constexpr float BallAngularDamping = 0.1f;
		static constexpr float StopCheckBorder = 0.01f;
		static constexpr float DisappearPosY = -20.0f;

		// 投球
		static constexpr float ThrowPowerMulti = 10.0f;

		// 加速床
		static constexpr float SpeedUpAreaMulti = 5.0f;
		static constexpr float SpeedUpAreaMaxSpeed = 20.0f;
		static constexpr float CamDistMultiMax = 1.0f;
		static constexpr float CamDistMultiMin = 0.75f;
		static constexpr float CamDistMultiChangeSpeed = 0.6f;

		// エフェクト・サウンド演出
		static constexpr float CountAsNotGroundedTime = 0.1f;
		static constexpr float SpawnSmokeDist = 0.1f;
		static constexpr int SmokeSizeNum = 3;
		static constexpr float SmokeSize[SmokeSizeNum] = { 1.0f, 1.5f, 2.0f };

		static constexpr float LandingEffectSpawnPowerMin = -0.4167f;
		static constexpr float LandingEffectScaleMulti = -0.3f;
		static constexpr float LandingEffectScaleMin = 0.5f;
		static constexpr float LandingEffectScaleMax = 1.5f;

		static constexpr float WallHitEffectSpawnPowerMin = 0.4167f;
		static constexpr float WallHitEffectScaleMulti = 0.15f;
		static constexpr float WallHitEffectScaleMin = 0.25f;
		static constexpr float WallHitEffectScaleMax = 1.0f;
	};

	// 衝突エフェクト・音の依頼（接触はステップ中に起きるので、溜めておいて PostUpdate で出す）
	struct PendingImpact
	{
		Math::Vector3 m_pos = Math::Vector3::Zero;		// 接触位置
		Math::Vector3 m_normal = Math::Vector3::Zero;	// 接触面の法線
		float m_scaleMulti = 1.0f;						// エフェクト・音量の倍率
		bool m_playSound = false;						// 音を鳴らすか
	};

	// --- Jolt 関連（JoltUpdate / PostJoltUpdate から呼ぶ。音・エフェクトは出さず、依頼を溜めるだけ） ---
	void ApplyPhysicsRequests();
	void ExecuteThrow();
	void CheckRollingResistance(float deltaTime);
	void CheckSpeedUpArea(float deltaTime);
	void AlignAngularVelocityToMoveDir();
	void UpdateThrownState();
	void CheckIsRolling();
	void StopRolling();
	void CachePhysicsState();
	void ActivateBody();
	void DeactivateBody();

	// --- 接触通知（ステップ中に呼ばれる。状態の更新と、演出の依頼だけを行う） ---
	void HitFinishArea();
	void HitSpeedUpArea();
	void HitGround(const std::string& matName, float velocityY, const JPH::Vec3& pos, const JPH::Vec3& normal);
	void HitWall(const std::string& matName, float velocity, const JPH::Vec3& pos, const JPH::Vec3& normal);
	void OnGround() { m_isOnGroundThisFrame = true; }
	void InSpeedUpArea() { m_isHitSpeedUpAreaThisFrame = true; }
	void Falling() { m_isDraw = false; }
	void QueueImpact(const JPH::Vec3& pos, const JPH::Vec3& normal, float scaleMulti, bool playSound);	// 衝突演出の依頼を溜める

	// --- イベント実行の安全確認用に自身のweak_ptrを用意する ---
	std::weak_ptr<BowlingBall> MakeWeakSelf();

	// --- 描画・演出の更新（PostUpdate から呼ぶ） ---
	void WatchDebugInfo() const;
	void InterpolateTransform(Math::Vector3& drawPos, Math::Quaternion& drawRot, const Math::Vector3& linearVel, const Math::Vector3& angularVel) const;
	void UpdateAirTimeAndSmoke(const Math::Vector3& drawPos, const Math::Vector3& linearVel);
	void FlushPendingImpacts();				// 溜めた衝突演出を出す
	void UpdateRollingSound();				// 投球音の開始依頼の処理と、転がり音の更新
	void UpdateSpeedUpAreaInteraction();	// 加速エリアの音・背景・カメラズーム
	void StartRollingSound();
	void SpawnImpactEffectAndSound(const PendingImpact& impact);

	// --- メンバ変数 ---

	// モデル・行列・描画
	std::shared_ptr<KdModelData> m_model;
	std::shared_ptr<KdModelData> m_arrowModel = nullptr;

	Math::Vector3 m_pos;						// 物理の確定座標
	Math::Vector3 m_prevDrawPos = Math::Vector3::Zero;	// 補間済みの描画座標
	Math::Quaternion m_rot;						// 物理の確定回転
	bool m_isDraw = true;

	// 物理・投球ステート
	std::shared_ptr<PhysicsComponent> m_cPhysics;

	// 入力・カメラ・UIコンポーネント
	std::shared_ptr<BowlingBallInput> m_cInput;

	// カメラズームイン処理用
	float m_camDistMulti = 1.0f;

	bool m_isThrown = false;
	bool m_isRolling = false;
	bool m_isCheckRolling = false;
	bool m_canRoll = false;
	bool m_isHitPin = false;
	bool m_isHitPinThisStep = false;

	// 物理リクエスト（Update 側で受け付け、JoltUpdate で実行する）
	bool m_isThrowPending = false;
	Math::Vector3 m_pendingThrowDir = Math::Vector3::Backward;
	float m_pendingThrowPower = 0.0f;

	bool m_isPhysicsResetPending = false;	// 速度のゼロ化
	bool m_isRespawnPending = false;		// 位置・回転の再設定
	Math::Vector3 m_pendingRespawnPos = Math::Vector3::Zero;
	Math::Quaternion m_pendingRespawnRot = Math::Quaternion::Identity;

	// 演出の依頼（Jolt 関連の関数で立てて、PostUpdate で処理する）
	bool m_isThrowSoundPending = false;				// 投球音を鳴らす依頼
	std::vector<PendingImpact> m_pendingImpacts;	// 衝突エフェクト・音の依頼

	// PostJoltUpdate で保存する物理状態（PostUpdate の補間・煙で使用）
	Math::Vector3 m_cachedLinearVel = Math::Vector3::Zero;
	Math::Vector3 m_cachedAngularVel = Math::Vector3::Zero;
	bool m_isPhysicsActive = false;

	// 接地・ギミック接触
	bool m_isOnGroundThisFrame = false;
	float m_notGroundedTime = 0.0f;
	float m_rollingResistance = 0.0f;
	bool m_isHitSpeedUpAreaThisStep = false;
	bool m_isHitSpeedUpAreaThisFrame = false;
	bool m_wasHitSpeedUpAreaLastFrame = false;

	// UI非表示モード判定用の弱参照
	std::weak_ptr<GameUIObjects> m_wpGameUI;

	// 加速時背景
	std::weak_ptr<SpeedBack> m_wpSpeedBack;

	// 投球実行直前コールバック
	std::function<void()> m_onThrowExecuted = nullptr;

	// サウンド・エフェクト
	enum class RollingSoundState { None, Throw, Roll };
	RollingSoundState m_soundState = RollingSoundState::None;
	std::weak_ptr<KdSoundInstance> m_wpStoredSound;

	bool m_isSmokeSpawn = false;
	float m_distToSpawnSmoke = 0.0f;
};