#pragma once
#include "../../../Component/PhysicsComponent/PhysicsComponent.h"
#include "../../../Physics/PhysicsManager.h"

// 前方宣言
class PhysicsWorld;

class PinBase : public KdGameObject
{
public:

	// ピンの物理パラメータ
	struct PinPhysicsParams
	{
		float mass = 1.0f;				// 質量
		float friction = 0.5f;			// 摩擦力
		float restitution = 0.5f;		// 反発力
		float linearDamping = 0.1f;		// 線形抵抗
		float angularDamping = 0.1f;	// 角度抵抗
	};

	PinBase() = default;
	~PinBase() override = default;

	// --- 基本サイクル ---
	void JoltUpdate(float fixedDeltaTime) override;
	void PostJoltUpdate() override;
	void PostUpdate() override;
	void DrawLit() override;
	void GenerateDepthMapFromLight() override;

	// --- 召喚・リセット ---
	void Spawn(const Math::Vector3& pos, const Math::Quaternion& rot, int index);	// 召喚
	void Despawn();																	// プールに返す（削除）
	void Reset();																	// 状態・速度のリセット

	// 裏シミュレーション用のクローン初期化（指定ワールドへ BodyID 維持で複製）
	void InitAsSimulationClone(const PinBase& srcPin, PhysicsWorld* simWorld);
	std::shared_ptr<PinBase> CreateSimulationClone(PhysicsWorld* simWorld) const
	{
		auto clone = std::make_shared<PinBase>();
		clone->InitAsSimulationClone(*this, simWorld);
		return clone;
	}

	// --- 物理ボディの活性・非活性 ---
	void ActivateBody();
	void DeactivateBody();
	void ReleasePhysics();

	// --- 位置・回転（物理にも即時反映する） ---
	void SetPos(const Math::Vector3& pos);
	void SetRot(const Math::Quaternion& rot);

	// --- 外部からの通知・設定 ---
	void OnHit(JPH::Vec3 vel);							// 当たられたとき
	void SetIsCheckFallen(bool flg) { m_isCheckFallen = flg; }	// 倒れ判定の確認をするか

	// --- 状態取得 ---
	bool GetIsActive() const { return m_isActive; }		// 使用状態か
	bool GetIsFallen() const { return m_isFallen; }		// 倒れているか
	bool GetIsHit() const { return m_isHit; }			// 当てられたか
	bool GetIsMoving() const { return m_isMoving; }		// 動いているか
	int GetPinIndex() const { return m_pinIndex; }		// ピン番号
	const JPH::BodyID& GetBodyID() const { return m_cPhysics->GetBodyID(); }

	// DEBUG
	// 生成したピンのBodyIDをログに追加
	void AddLogBodyID(const std::string& name) const
	{
		if (m_cPhysics) m_cPhysics->AddLogBodyID(name);
	}

protected:

	// モデルの読み込みと物理ボディの生成（派生クラスのコンストラクタから呼ぶ）
	void SetupPin(const std::string& modelPath, const PinPhysicsParams& params, const JPH::BodyID& bodyID, 
		const Math::Vector3& startPos, const Math::Quaternion& startRot);

	void Init() override;

private:

	struct PinBaseConsts
	{
		static constexpr float OnHitVelocityMulti = 3.0f;

		// 倒れた扱いにする距離
		static constexpr float DistanceCountAsFallen = 1.0f;

		// 倒れた扱いにする傾き（ピンの上方向とワールドの上方向の内積。cos(45°) ≒ 0.707）
		static constexpr float FallenDotBorder = 0.707f;

		// デスポーン時に遠くに配置しておく
		static constexpr Math::Vector3 InactivePinPos = Math::Vector3(0.0f, 100.0f, 0.0f);

		// 非活性状態にする座標
		static constexpr float InactivePosUpY = 12.0f;
		static constexpr float InactivePosDownY = -8.0f;

		// エフェクト
		static constexpr int PinHitEffectScaleRandNum = 3;
		static constexpr float PinHitEffectScaleMulti[PinHitEffectScaleRandNum] = { 1.0f, 1.25f, 1.5f };
		static constexpr float PinHitEffectRandRot = 0.6f;

		// 動いていると判別する移動距離(１秒換算)
		static constexpr float MovingDistanceBorder = 2.0f;

		// 描画の予測位置の計算用
		static constexpr float VelocityEpsilonSq = 1e-6f;		// これ以下の速度は予測しない
		static constexpr float AirVelocityBorder = 0.01f;		// 上下に動いているとみなす速度（重力を加算する）
		static constexpr float AngularEpsilon = 1e-5f;			// これ以下の角速度は予測しない
	};

	// --- 物理（JoltUpdate / PostJoltUpdate から呼ぶ） ---
	void ApplyPhysicsRequests();	// 溜まっている物理リクエストを実行
	void CachePhysicsState();		// 描画の予測に使う物理状態を保存
	bool HasValidBody() const;		// 物理ボディを持っているか

	// --- 状態判定 ---
	bool CheckIsFallen() const;		// 倒れたかを確認
	bool CheckIsMoving() const;		// 移動中かを確認

	// --- 描画用の更新（PostUpdate から呼ぶ） ---
	void WatchDebugInfo() const;
	void InterpolateTransform(Math::Vector3& drawPos, Math::Quaternion& drawRot) const;

	// --- メンバ変数 ---

	// モデル・物理
	std::shared_ptr<KdModelData> m_model;
	std::shared_ptr<PhysicsComponent> m_cPhysics;

	// 座標
	Math::Vector3 m_pos = Math::Vector3::Zero;
	Math::Quaternion m_rot = Math::Quaternion::Identity;
	Math::Vector3 m_spawnPos = Math::Vector3::Zero;	// 召喚時の座標
	Math::Vector3 m_prevPos = Math::Vector3::Zero;	// 1物理ステップ前の座標

	// 状態
	bool m_isActive = false;		// 使用状態か
	bool m_isDraw = true;			// 描画をするか
	bool m_isHit = false;			// 当たられたか
	bool m_isFallen = false;		// 倒れているか
	bool m_isCheckFallen = true;	// 倒れ判定の確認をするか
	bool m_isMoving = false;		// 動いているか
	int m_pinIndex = -1;			// ピンの管理番号

	// 吹っ飛び待ち
	bool m_isHitPending = false;
	JPH::Vec3 m_pendingVelocity = JPH::Vec3::sZero();

	// 物理リクエスト（Update 側で受け付け、JoltUpdate で実行する）
	bool m_isVelocityResetPending = false;	// 速度のゼロ化
	bool m_isPlacementPending = false;		// 位置・回転の反映と、ボディの非活性化

	// PostJoltUpdate で保存する物理状態（PostUpdate の予測位置の計算で使用）
	Math::Vector3 m_cachedLinearVel = Math::Vector3::Zero;
	Math::Vector3 m_cachedAngularVel = Math::Vector3::Zero;
	bool m_isPhysicsActive = false;
};