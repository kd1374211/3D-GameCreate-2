#include "BowlingBall.h"
#include "../Camera/CameraManager.h"
#include "../Camera/TPSCamera/TPSCamera.h"
#include "../Camera/LookingDownCamera/LookingDownCamera.h"
#include "../Effect/EffectManager.h"
#include "../UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../UI/ShotUI/ShotCursor/ShotCursor.h"
#include "../UI/ShotUI/ShotPowerBar/ShotPowerBar.h"
#include "../../Const/DeviceAndKey.h"
#include "../../Const/PhysicsMaterialConsts.h"
#include "../../Const/Function.h"
#include "../../Cursor/CursorManager.h"
#include "../../Physics/PhysicsManager.h"
#include "../../Scene/SceneManager.h"
#include "../../Sound/SoundManager.h"
#include "../../StageManager/StageManager.h"

// 同じ方向・同じ強さで投げる再現性テスト用。
// 本番の投球（カメラ方向＋マウス速度）に戻すときは、この行をコメントアウトする。
#define BOWLING_DEBUG_FIXED_THROW

namespace
{
	constexpr float kMinSpeed = 0.001f;			// これ未満の速度は「静止」とみなす
	constexpr float kEpsilonSq = 1e-6f;			// 速度の2乗の判定用
	constexpr float kAngEpsilon = 1e-5f;		// 角速度の判定用
	constexpr float kArrowForwardOffset = 0.25f;	// 矢印のボール前方オフセット
	constexpr float kArrowPitchDeg = 90.0f;		// 矢印モデルの X 軸回転
	constexpr float kImpactEffectOffset = 0.015f;	// 衝突エフェクトを面から浮かせる量

	// JPH::Vec3 → Math::Vector3
	Math::Vector3 ToVec3(const JPH::Vec3& v)
	{
		return Math::Vector3(v.GetX(), v.GetY(), v.GetZ());
	}

	// 方向ベクトルから、その方向を向く Y 軸回転の Quaternion を作る。
	// 水平成分がほぼ0（真上・真下など）の場合は fallback を返す
	Math::Quaternion CreateYawFromDirection(const Math::Vector3& dir, const Math::Quaternion& fallback)
	{
		if (dir.x * dir.x + dir.z * dir.z < kEpsilonSq) return fallback;

		const float yaw = std::atan2(dir.x, dir.z);	// +Z（Backward）基準の Y 軸回転
		return Math::Quaternion::CreateFromAxisAngle(Math::Vector3::Up, yaw);
	}

	// 速度ベクトルを multi^dt 倍に加速する（上限 maxSpeed）。
	// 速度が kMinSpeed 未満、または maxSpeed を超えている場合は変更しない
	JPH::Vec3 Accelerate(const JPH::Vec3& v, float multi, float maxSpeed, float dt)
	{
		const float speed = v.Length();
		if (speed < kMinSpeed || speed > maxSpeed) return v;

		const float nextSpeed = std::min(speed * std::pow(multi, dt), maxSpeed);
		return v * (nextSpeed / speed);
	}

	// weak_ptr のロックを毎回書かずに済ませるヘルパー
	void SetCamLocked(const std::weak_ptr<TPSCamera>& wpCam, bool locked)
	{
		if (auto cam = wpCam.lock()) cam->SetIsCamLocked(locked);
	}

	void SetGuideMode(const std::weak_ptr<GameUIObjects>& wpUI, MouseGuideMode mode)
	{
		if (auto ui = wpUI.lock()) ui->ChangeGuideMode(mode);
	}

	bool IsNoUIMode(const std::weak_ptr<GameUIObjects>& wpUI)
	{
		auto ui = wpUI.lock();
		return ui && ui->GetIsNoUIMode();
	}
}

// ============================================================
// 基本サイクル
// ============================================================

BowlingBall::BowlingBall()
{
	//モデル
	m_model = std::make_shared<KdModelData>();
	m_model->Load("Asset/Models/Chara/PlayerBall/bowling_ball.gltf");

	// 矢印
	m_arrowModel = std::make_shared<KdModelData>();
	m_arrowModel->Load("Asset/Models/PowerArrow/PowerArrow.gltf");
}

void BowlingBall::Init(float a_radius)
{
	//物理Initに投げるパラメータ設定
	PhysicsInitData initData = {};
	initData.pos = Math::Vector3::Zero;
	initData.rot = Math::Quaternion::Identity;
	initData.motionType = JPH::EMotionType::Dynamic;
	initData.motionQuality = JPH::EMotionQuality::LinearCast;
	initData.isStatic = false;
	initData.layer = Layers::BOWLINGBALL;
	initData.mass = BowlingBallConsts::BallMass;
	initData.friction = 0.15f;
	initData.restitution = 0.0f;
	initData.linearDamping = 0.1f;
	initData.angularDamping = 0.1f;
	initData.userData = reinterpret_cast<JPH::uint64>(this);	//自分自身のポインタを登録

	//物理Init
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->Init(a_radius, initData);

	// カーソル生成
	std::shared_ptr<ShotCursor> cursor = std::make_shared<ShotCursor>();
	SCENEMGR.AddObject(cursor);
	m_wpCursor = cursor;

	// バー生成
	std::shared_ptr<ShotPowerBar> bar = std::make_shared<ShotPowerBar>();
	SCENEMGR.AddObject(bar);
	bar->SetIsDraw(true);
	bar->SetPower(0.0f);
	m_wpPowerBar = bar;
}

void BowlingBall::Update()
{
	// エディットモード中はプレイヤーの操作を停止
	if (STAGEMGR.IsEditMode()) { return; }

	// ゲームタイム
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 接地フラグリセット前に音の更新
	UpdateRollingSound();
	m_isOnGroundThisFrame = false;

	// 投げられていないときは投球前操作
	if (!m_isThrown)
	{
		UpdatePreThrowInput(gameDt);
	}

	// カメラとカーソルの更新
	UpdateCursorAndCamera(gameDt);
}

void BowlingBall::JoltUpdate(float fixedDeltaTime)
{
	// 1. 溜まっている物理リクエスト（リセット・リスポーン・投球）を実行
	ApplyPhysicsRequests();

	if (STAGEMGR.IsEditMode() || !m_cPhysics || !m_cPhysics->IsActive()) return;

	// 2. 回転抵抗の適用
	CheckRollingResistance(fixedDeltaTime);

	// 3. 加速床の適用
	CheckSpeedUpArea(fixedDeltaTime);

	// 4. 角速度の進行方向補正
	AlignAngularVelocityToMoveDir();
}

void BowlingBall::PostJoltUpdate()
{
	// エディットモード中は処理しない
	if (STAGEMGR.IsEditMode() || !m_cPhysics) return;

	// 1. Step直後の最新の「確定」座標・回転をメンバに反映
	m_cPhysics->Sync(m_pos, m_rot);

	// 2. 投げられた後の確定状態判定
	if (m_isThrown)
	{
		UpdateThrownState();
	}

	// 3. PostUpdate（補間・煙）で使う物理状態を保存
	CachePhysicsState();
}

void BowlingBall::PostUpdate()
{
	WatchDebugInfo();

	// 描画用の基準座標・回転（m_pos / m_rot は物理確定値のまま書き換えない）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;

	// エディットモード中は物理補間・エフェクトを停止
	if (!STAGEMGR.IsEditMode())
	{
		InterpolateTransform(drawPos, drawRot);
		UpdateAirTimeAndSmoke(drawPos);
	}

	// 煙の移動距離計算用に今回の描画位置を保存
	m_prevDrawPos = drawPos;

	// ワールド行列の合成（描画用 drawRot / drawPos を使用）
	m_mWorld = Math::Matrix::CreateFromQuaternion(drawRot) * Math::Matrix::CreateTranslation(drawPos);

	UpdateArrow(drawPos);
	UpdatePowerBarVisibility();
}

void BowlingBall::DrawUnLit()
{
	// 描画しない、またはUI非表示モードならスキップ
	if (!m_isDraw || IsNoUIMode(m_wpGameUI)) return;

	// 矢印
	if (m_isInputEnabled)
	{
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_arrowModel, m_arrowMat);
	}
}

void BowlingBall::DrawLit()
{
	// 描画しないならスキップ
	if (!m_isDraw) return;

	// トゥーン切り替え
	KdShaderManager::Instance().m_StandardShader.SetToonEnable(true);

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);

	// アウトラインを切り替えて再度描画
	KdShaderManager::Instance().m_StandardShader.SetOutLineEnable(true);
	KdShaderManager::Instance().m_StandardShader.SetToonEnable(false);

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

void BowlingBall::GenerateDepthMapFromLight()
{
	// 描画しないならスキップ
	if (!m_isDraw) return;

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

// ============================================================
// 投球・リセット・状態制御
// ============================================================

void BowlingBall::Throw(const Math::Vector3& direction, float power)
{
	if (m_isThrown || m_isThrowPending) return;

	// 実際の投球は JoltUpdate で行う
	m_isThrowPending = true;
	m_pendingThrowDir = direction;
	m_pendingThrowPower = power;
}

void BowlingBall::EndThrow()
{
	// アクティブな音の削除
	if (auto sound = m_wpStoredSound.lock())
	{
		sound->Stop();
	}

	// サウンドステートのリセット
	m_soundState = RollingSoundState::None;
}

void BowlingBall::Reset()
{
	// 物理（速度のゼロ化）は JoltUpdate で行う。未実行の投球リクエストも取り消す
	m_isPhysicsResetPending = true;
	m_isThrowPending = false;
	m_cachedLinearVel = Math::Vector3::Zero;
	m_cachedAngularVel = Math::Vector3::Zero;

	// 状態のリセット
	m_isThrown = false;
	m_isRolling = false;
	m_isCheckRolling = false;
	m_isHitPin = false;
	m_canRoll = true;
	m_isInputEnabled = false;
	m_isDraw = true;
	m_isFreeCamMode = false;
	m_isHitSpeedUpAreaLastFrame = false;
	m_isHitSpeedUpAreaThisStep = false;
	m_rollingResistance = -1.0f;
	m_prevDrawPos = m_pos;

	m_isShootStart = false;
	m_speedStoreData.clear();
	m_totalStoredTime = 0.0f;
	m_isCamUnlockWait = false;
	m_isSmokeSpawn = false;

	SetCamLocked(m_wpCamera, false);
	if (auto powerBar = m_wpPowerBar.lock())
	{
		powerBar->SetPower(0.0f);
	}
}

void BowlingBall::Respawn(const Math::Vector3& pos, const Math::Vector3& rot)
{
	// rotをQuatに変換
	const Math::Quaternion quat = ConvertEulerVec3ToQuat(rot);

	// 状態のリセット
	Reset();

	// 物理ボディの位置・回転の再設定は JoltUpdate で行う
	m_isRespawnPending = true;
	m_pendingRespawnPos = pos;
	m_pendingRespawnRot = quat;

	// 位置と向きを設定
	m_pos = pos;
	m_rot = quat;
	m_prevDrawPos = pos;
	m_mWorld = Math::Matrix::CreateFromQuaternion(quat) * Math::Matrix::CreateTranslation(pos);

	// カメラの向きも合わせる
	if (auto gameCam = m_wpCamera.lock())
	{
		gameCam->SetRotationMatrix(Math::Matrix::CreateFromQuaternion(quat));
		gameCam->SetDegAng(rot);
	}
}

// ============================================================
// 接触・ギミックからの通知
// ============================================================

void BowlingBall::OnContactAdded(JPH::ObjectLayer layer, const std::string& matName, JPH::Vec3 velocity, JPH::Vec3 pos, JPH::Vec3 normal)
{
	// 速度の更新等はコンタクトリスナー側でやっている

	switch (layer)
	{
	case Layers::TERRAIN:
		// 地面と壁を分ける
		if (MaterialNameCheck::IsGround(matName))
		{
			HitGround(matName, velocity.GetY(), pos, normal);
		}
		else if (MaterialNameCheck::IsWall(matName))
		{
			HitWall(matName, velocity.Length(), pos, normal);
		}
		break;
	case Layers::FINISHAREA:
		HitFinishArea();
		break;
	case Layers::SPEEDUPAREA:
		HitSpeedUpArea();
		break;
		// その他のレイヤーは無視
	default:
		break;
	}
}

void BowlingBall::OnContactPersisted(JPH::ObjectLayer layer, const std::string& matName)
{
	switch (layer)
	{
	case Layers::TERRAIN:
		// 地面に乗っていることを通知
		if (MaterialNameCheck::IsGround(matName))
		{
			OnGround();
		}
		break;
	case Layers::FINISHAREA:
		HitFinishArea();
		break;
	case Layers::SPEEDUPAREA:
		HitSpeedUpArea();
		break;
	default:
		break;
	}
}

void BowlingBall::UpdateRollingResistance(float resistPower)
{
	// 0以上かつこのフレームの最大を超えているなら更新
	if (resistPower > 0.0f && resistPower > m_rollingResistance)
	{
		m_rollingResistance = resistPower;
	}
}

// ============================================================
// Jolt 関連（JoltUpdate / PostJoltUpdate から呼ぶ）
// ============================================================

void BowlingBall::ApplyPhysicsRequests()
{
	if (!m_cPhysics) return;

	// 1. リセット：速度のゼロ化
	if (m_isPhysicsResetPending)
	{
		m_isPhysicsResetPending = false;
		m_cPhysics->SetLinearVelocity(JPH::Vec3::sZero());
		m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());
	}

	// 2. リスポーン：一旦非活性化してから位置・回転を設定し、再度活性化
	if (m_isRespawnPending)
	{
		m_isRespawnPending = false;

		DeactivateBody();
		m_cPhysics->SetPosition(JPH::Vec3(m_pendingRespawnPos.x, m_pendingRespawnPos.y, m_pendingRespawnPos.z));
		m_cPhysics->SetRotation(JPH::Quat(m_pendingRespawnRot.x, m_pendingRespawnRot.y, m_pendingRespawnRot.z, m_pendingRespawnRot.w));
		ActivateBody();
	}

	// 3. 投球
	if (m_isThrowPending)
	{
		ExecuteThrow();
	}
}

void BowlingBall::ExecuteThrow()
{
	m_isThrowPending = false;
	m_isThrown = true;
	m_isRolling = true;
	m_isCheckRolling = true;
	m_notGroundedTime = 0.0f;
	m_distToSpawnSmoke = BowlingBallConsts::SpawnSmokeDist;

	// 1. 物理を一度停止し、残留していた並進速度・角速度を完全にゼロリセット
	DeactivateBody();
	m_cPhysics->SetLinearVelocity(JPH::Vec3::sZero());
	m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());

	// 投球方向を向くボールの向き
	const Math::Quaternion quat = CreateYawFromDirection(m_pendingThrowDir, m_rot);
	const JPH::Quat joltQuat(quat.x, quat.y, quat.z, quat.w);

	// 2. 投球位置・回転を再設定
	const JPH::Vec3 joltPos = m_cPhysics->GetPosition();
	m_pos = ToVec3(joltPos);
	m_rot = quat;
	m_prevDrawPos = m_pos;
	m_cPhysics->SetPosition(joltPos);
	m_cPhysics->SetRotation(joltQuat);

	// 3. 物理ボディを再アクティブ化
	ActivateBody();

	// 4. 指定された方向と強さでインパルス（初速）を付与
	const JPH::Vec3 impulse = JPH::Vec3(m_pendingThrowDir.x, m_pendingThrowDir.y, m_pendingThrowDir.z).Normalized()
		* m_pendingThrowPower * BowlingBallConsts::ThrowPowerMulti * BowlingBallConsts::BallMass;
	m_cPhysics->AddImpulse(impulse);

	// 5. 音と煙を開始
	StartRollingSound();
	m_isSmokeSpawn = true;
}

void BowlingBall::CheckRollingResistance(float deltaTime)
{
	// 0より大きければ角速度を減衰
	if (m_rollingResistance > 0.0f)
	{
		const JPH::Vec3 angVel = m_cPhysics->GetAngularVelocity();
		const float dampingFactor = std::exp(-m_rollingResistance * deltaTime);
		m_cPhysics->SetAngularVelocity(angVel * dampingFactor);
	}

	// 回転抵抗リセット
	m_rollingResistance = -1.0f;
}

void BowlingBall::CheckSpeedUpArea(float deltaTime)
{
	// 前ステップで加速エリアに触れていたかを確認
	const bool isHit = m_isHitSpeedUpAreaThisStep;
	m_isHitSpeedUpAreaLastFrame = isHit;
	m_isHitSpeedUpAreaThisStep = false;

	if (!isHit) return;

	// 線形速度・角速度を同じ倍率で加速
	using Consts = BowlingBallConsts;
	m_cPhysics->SetLinearVelocity(Accelerate(m_cPhysics->GetLinearVelocity(), Consts::SpeedUpAreaMulti, Consts::SpeedUpAreaMaxSpeed, deltaTime));
	m_cPhysics->SetAngularVelocity(Accelerate(m_cPhysics->GetAngularVelocity(), Consts::SpeedUpAreaMulti, Consts::SpeedUpAreaMaxSpeed, deltaTime));
}

void BowlingBall::AlignAngularVelocityToMoveDir()
{
	// 角速度の進行方向補正（スピン速度を維持しつつ進行軸へ合わせる）
	const JPH::Vec3 linearVel = m_cPhysics->GetLinearVelocity();
	const JPH::Vec3 planarVel(linearVel.GetX(), 0.0f, linearVel.GetZ());
	const float moveSpeed = planarVel.Length();

	const float angSpeed = m_cPhysics->GetAngularVelocity().Length();

	if (moveSpeed > kMinSpeed && angSpeed > kMinSpeed)
	{
		const JPH::Vec3 moveDir = planarVel / moveSpeed;
		const JPH::Vec3 spinAxis = JPH::Vec3::sAxisY().Cross(moveDir).Normalized();
		m_cPhysics->SetAngularVelocity(spinAxis * angSpeed);
	}
}

void BowlingBall::UpdateThrownState()
{
	// 転がり・停止チェック
	CheckIsRolling();

	// 落下チェック（物理確定位置で判定）
	if (m_pos.y < STAGEMGR.GetStageInfo()->m_fallOutLine)
	{
		StopRolling();
	}

	// 消滅チェック（物理確定位置で判定）
	if (m_pos.y < BowlingBallConsts::DisappearPosY)
	{
		DeactivateBody();
		m_isDraw = false;
		StopRolling();
	}
}

void BowlingBall::CheckIsRolling()
{
	// チェック無しならスキップ
	if (!m_isCheckRolling)
	{
		m_isRolling = false;
		return;
	}

	// 速度の2乗が一定値以上なら転がっている
	// 変更後
	const JPH::Vec3 linearVelocity = m_cPhysics->GetLinearVelocity();
	m_isRolling = (linearVelocity.LengthSq() >= BowlingBallConsts::StopCheckBorder);
}

void BowlingBall::StopRolling()
{
	m_isRolling = false;
	m_isCheckRolling = false;
}

void BowlingBall::CachePhysicsState()
{
	m_cachedLinearVel = ToVec3(m_cPhysics->GetLinearVelocity());
	m_cachedAngularVel = ToVec3(m_cPhysics->GetAngularVelocity());
	m_isPhysicsActive = m_cPhysics->IsActive();
}

void BowlingBall::ActivateBody()
{
	// 有効ならリターン
	if (!m_cPhysics || m_cPhysics->IsActive()) return;

	m_cPhysics->ActivateBody();
}

void BowlingBall::DeactivateBody()
{
	// 無効ならリターン
	if (!m_cPhysics || !m_cPhysics->IsActive()) return;

	m_cPhysics->DeactivateBody();
}

// ============================================================
// 接触通知
// ============================================================

void BowlingBall::HitFinishArea()
{
	// もしピンに当たっていなければ止まったことにする
	if (!m_isHitPin)
	{
		StopRolling();
	}
}

void BowlingBall::HitSpeedUpArea()
{
	// 前のフレームで加速エリアに触れていなければ音を鳴らす
	if (!m_isHitSpeedUpAreaLastFrame)
	{
		SOUNDMGR.Play(SoundType::SE_SpeedUp);
	}

	// このフレームで加速エリアに触れたことを通知
	m_isHitSpeedUpAreaThisStep = true;
}

void BowlingBall::HitGround(const std::string& matName, float velocityY, JPH::Vec3 pos, JPH::Vec3 normal)
{
	// 接地フラグをオン
	OnGround();

	// velocityYが一定以下なら着地エフェクトと音を召喚
	if (velocityY <= BowlingBallConsts::LandingEffectSpawnPowerMin)
	{
		float scaleMulti = (velocityY - BowlingBallConsts::LandingEffectSpawnPowerMin) * BowlingBallConsts::LandingEffectScaleMulti + BowlingBallConsts::LandingEffectScaleMin;
		scaleMulti = std::min(scaleMulti, BowlingBallConsts::LandingEffectScaleMax);

		const bool playSound = MaterialNameCheck::IsImpactSound(matName) && (m_notGroundedTime >= BowlingBallConsts::CountAsNotGroundedTime);
		SpawnImpactEffectAndSound(pos, normal, scaleMulti, playSound);
	}
}

void BowlingBall::HitWall(const std::string& matName, float velocity, JPH::Vec3 pos, JPH::Vec3 normal)
{
	// velocityが一定以上なら壁衝突エフェクトと音を召喚
	if (velocity >= BowlingBallConsts::WallHitEffectSpawnPowerMin)
	{
		float scaleMulti = (velocity - BowlingBallConsts::WallHitEffectSpawnPowerMin) * BowlingBallConsts::WallHitEffectScaleMulti + BowlingBallConsts::WallHitEffectScaleMin;
		scaleMulti = std::min(scaleMulti, BowlingBallConsts::WallHitEffectScaleMax);

		const bool playSound = MaterialNameCheck::IsImpactSound(matName);
		SpawnImpactEffectAndSound(pos, normal, scaleMulti, playSound);
	}
}

// ============================================================
// 描画用の更新（PostUpdate から呼ぶ）
// ============================================================

void BowlingBall::WatchDebugInfo() const
{
	KdDebugGUI::Instance().Watch(LogSheet::General, "Player:IsThrown,IsRolling", "%d,%d", m_isThrown, m_isRolling);

	if (!m_cPhysics) return;

	const JPH::Vec3 linVel = m_cPhysics->GetLinearVelocity();
	const JPH::Vec3 angVel = m_cPhysics->GetAngularVelocity();
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Player:IsPhysicsActive", "%d", m_cPhysics->IsActive());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Linear Velocity", "%.2f,%.2f,%.2f", linVel.GetX(), linVel.GetY(), linVel.GetZ());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Angular Velocity", "%.2f,%.2f,%.2f", angVel.GetX(), angVel.GetY(), angVel.GetZ());
}

void BowlingBall::InterpolateTransform(Math::Vector3& drawPos, Math::Quaternion& drawRot) const
{
	// 投げられた後の、物理が有効なときだけ補間する（物理値は PostJoltUpdate で保存したもの）
	if (!m_isThrown || !m_isPhysicsActive) return;

	// Accumulate（端数時間）を使って描画用の位置・回転を補間
	const float remainTime = SCENEMGR.GetAccumulateTime();
	if (remainTime <= 0.0f) return;

	// --- 位置の補間 ---
	if (m_cachedLinearVel.LengthSquared() > kEpsilonSq)
	{
		drawPos += m_cachedLinearVel * remainTime;
	}

	// 空中なら重力による落下分も加える
	if (!m_isOnGroundThisFrame)
	{
		const Math::Vector3 gravity = ToVec3(PHYSICSMGR.GetSystem().GetGravity());
		drawPos += 0.5f * gravity * (remainTime * remainTime);
	}

	// --- 回転の補間 ---
	const float angSpeed = m_cachedAngularVel.Length();
	if (angSpeed > kAngEpsilon)
	{
		const Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(m_cachedAngularVel / angSpeed, angSpeed * remainTime);
		drawRot = m_rot * deltaRot;
		drawRot.Normalize();
	}
}

void BowlingBall::UpdateAirTimeAndSmoke(const Math::Vector3& drawPos)
{
	// 空中：空中時間を加算して終了
	if (!m_isOnGroundThisFrame)
	{
		m_notGroundedTime += SCENEMGR.GetDeltaGameTime();
		return;
	}

	// 接地中：空中時間をリセットし、煙用の距離カウンタを進める
	m_notGroundedTime = 0.0f;
	m_distToSpawnSmoke -= Math::Vector3::Distance(m_prevDrawPos, drawPos);

	if (!m_isSmokeSpawn) return;

	// 速度がほぼ0なら進行方向が決まらないので生成しない（whileの無限ループ防止）
	if (m_cachedLinearVel.LengthSquared() <= kEpsilonSq) return;

	Math::Vector3 moveDir = m_cachedLinearVel;
	moveDir.Normalize();

	while (m_distToSpawnSmoke < 0.0f)
	{
		const int randIdx = KdRandom::GetInt(1, BowlingBallConsts::SmokeSizeNum) - 1;
		EFFECTMGR.SpawnEffect(drawPos - moveDir * m_distToSpawnSmoke, Math::Vector3::Zero, BowlingBallConsts::SmokeSize[randIdx], EffectType::Smoke);
		m_distToSpawnSmoke += BowlingBallConsts::SpawnSmokeDist;
	}
}

void BowlingBall::UpdateArrow(const Math::Vector3& drawPos)
{
	if (!m_isInputEnabled) return;

	// チャージ中は矢印をパワーに応じて伸ばす
	float lengthMulti = 1.0f;
	if (m_isShootStart)
	{
		lengthMulti += std::min(CalcAvgMoveSpeed() / BowlingBallConsts::CursorPowerDiv, BowlingBallConsts::CursorPowerMax);
	}
	const Math::Vector3 scaleMulti(1.0f, lengthMulti, 1.0f);

	// カメラのY軸回転に合わせて、描画位置に追従させる
	Math::Matrix rotY = Math::Matrix::Identity;
	if (auto gameCam = m_wpCamera.lock())
	{
		rotY = gameCam->GetRotationYMatrix();
	}

	const Math::Matrix arrowScale = Math::Matrix::CreateScale(BowlingBallConsts::ShotArrowScale * scaleMulti);
	const Math::Matrix arrowRotX = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(kArrowPitchDeg));
	const Math::Matrix arrowLocalPos = Math::Matrix::CreateTranslation(0.0f, 0.0f, kArrowForwardOffset);
	m_arrowMat = (arrowScale * arrowRotX * arrowLocalPos) * rotY * Math::Matrix::CreateTranslation(drawPos);
}

void BowlingBall::UpdatePowerBarVisibility()
{
	// フリーカメラ中は ToggleFreeCamMode 側で制御している
	if (m_isFreeCamMode) return;

	if (auto pBar = m_wpPowerBar.lock())
	{
		pBar->SetIsDraw(!IsNoUIMode(m_wpGameUI));
	}
}

// ============================================================
// 投球入力
// ============================================================

void BowlingBall::UpdatePreThrowInput(const float gameDt)
{
	if (!m_canRoll) return;

	// フリーカメラモード切り替え
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_RBUTTON)))
	{
		ToggleFreeCamMode();
	}

	if (m_isFreeCamMode || !m_isInputEnabled) return;

	const float cursorY = std::max(CURSOR.GetFixedCursorPosVec2().y, 0.0f);

	if (KdInputManager::Instance().IsHold(GetKeyRegistName(VK_LBUTTON)))
	{
		// 左クリック押下中：パワーチャージ
		if (!m_isShootStart)
		{
			BeginCharge();
		}
		UpdateCharge(gameDt, cursorY);
	}
	else if (m_isShootStart)
	{
		// 左クリックを離した：投球またはキャンセル
		ReleaseCharge(gameDt, cursorY);
	}
}

void BowlingBall::BeginCharge()
{
	m_isShootStart = true;
	m_speedStoreData.clear();
	m_totalStoredTime = 0.0f;

	SetGuideMode(m_wpGameUI, MouseGuideMode::ReadyThrow);
	SetCamLocked(m_wpCamera, true);
}

void BowlingBall::PushSpeedSample(float gameDt, float moveDist)
{
	m_speedStoreData.emplace_back(gameDt, moveDist);
	m_totalStoredTime += gameDt;
}

void BowlingBall::TrimSpeedSamples()
{
	// 平均を取る時間幅(AverageCalcTime)を超えた古いサンプルを破棄
	while (!m_speedStoreData.empty() &&
		(m_totalStoredTime - m_speedStoreData.front().m_gameDt > BowlingBallConsts::AverageCalcTime))
	{
		m_totalStoredTime -= m_speedStoreData.front().m_gameDt;
		m_speedStoreData.erase(m_speedStoreData.begin());
	}
}

void BowlingBall::UpdateCharge(float gameDt, float cursorY)
{
	PushSpeedSample(gameDt, cursorY);
	TrimSpeedSamples();

	if (auto powerBar = m_wpPowerBar.lock())
	{
		const float powerRatio = std::clamp(CalcAvgMoveSpeed() / BowlingBallConsts::ThrowSpeedDiv, 0.0f, BowlingBallConsts::ThrowSpeedMax);
		powerBar->SetPower(powerRatio);
	}
}

void BowlingBall::ReleaseCharge(float gameDt, float cursorY)
{
	// 離した瞬間のサンプルを追加（元の挙動どおり、ここでは古いサンプルの破棄はしない）
	PushSpeedSample(gameDt, cursorY);
	m_isShootStart = false;

	const float throwPower = std::min(CalcAvgMoveSpeed() / BowlingBallConsts::ThrowSpeedDiv, BowlingBallConsts::ThrowSpeedMax);

	// パワーが足りなければキャンセル
	if (throwPower <= BowlingBallConsts::ThrowSpeedMin)
	{
		SetCamLocked(m_wpCamera, false);
		SetGuideMode(m_wpGameUI, MouseGuideMode::Default);
		return;
	}

#ifdef BOWLING_DEBUG_FIXED_THROW
	// デバッグ固定値（Y軸5度・パワー1.0）
	const Math::Matrix debugRotY = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(5.0f));
	Throw(debugRotY.Backward(), 1.0f);
#else
	Math::Vector3 direction = Math::Vector3::Backward;
	if (auto gameCam = m_wpCamera.lock())
	{
		direction = gameCam->GetRotationYMatrix().Backward();
	}
	Throw(direction, throwPower);
#endif

	m_camUnlockTime = BowlingBallConsts::CameraUnlockTimeAfterThrow;
	m_isCamUnlockWait = true;
	m_isInputEnabled = false;

	SetGuideMode(m_wpGameUI, MouseGuideMode::AfterThrow);
}

float BowlingBall::CalcAvgMoveSpeed()const
{
	float moveDist = 0.0f;
	float gdt = 0.0f;

	// 保持しているデータの合計gdtと移動距離を計算
	for (const auto& data : m_speedStoreData)
	{
		moveDist += data.m_moveDist;
		gdt += data.m_gameDt;
	}

	// gdtが0に近い場合は0を返す
	if (gdt <= 1e-6f) return 0.0f;

	// 平均移動速度を返す
	return moveDist / gdt;
}

// ============================================================
// カメラ・UI
// ============================================================

void BowlingBall::UpdateCursorAndCamera(const float gameDt)
{
	if (auto cursor = m_wpCursor.lock())
	{
		cursor->SetIsDraw(m_isShootStart);

		if (m_isShootStart)
		{
			if (auto activeCam = CAMERAMGR.GetActiveCamera().lock())
			{
				Math::Vector3 resultPos;
				activeCam->WorkCamera()->ConvertWorldToScreenDetail(m_pos, resultPos);
				cursor->SetDrawPos(Math::Vector2(resultPos.x, resultPos.y));
			}
		}
	}

	// 投球後、一定時間でカメラロックを解除
	if (m_isCamUnlockWait)
	{
		m_camUnlockTime -= gameDt;
		if (m_camUnlockTime <= 0.0f)
		{
			m_isCamUnlockWait = false;
			SetCamLocked(m_wpCamera, false);
		}
	}
}

void BowlingBall::ToggleFreeCamMode()
{
	// フラグ反転
	m_isFreeCamMode = !m_isFreeCamMode;

	// オンになったならフリーカメラを現在のカメラ位置・向きに合わせる
	if (m_isFreeCamMode)
	{
		if (auto spFreeCam = CAMERAMGR.GetCamera(CameraType::Game_FreeCam).lock())
		{
			if (auto activeCam = CAMERAMGR.GetActiveCamera().lock())
			{
				spFreeCam->SetPos(activeCam->GetPos());
				spFreeCam->SetDegAng(activeCam->GetDegAng());
			}
		}
	}

	// アクティブカメラ更新
	CAMERAMGR.SetDefaultCamera(m_isFreeCamMode ? CameraType::Game_FreeCam : CameraType::Game_Normal);

	// UIマウスガイド更新
	SetGuideMode(m_wpGameUI, m_isFreeCamMode ? MouseGuideMode::FreeCam : MouseGuideMode::Default);

	// ショットバーの表示・非表示
	if (auto spPowerBar = m_wpPowerBar.lock())
	{
		spPowerBar->SetIsDraw(!m_isFreeCamMode);
	}
}

// ============================================================
// サウンド・エフェクト
// ============================================================

void BowlingBall::StartRollingSound()
{
	// もし残っていたら削除
	if (auto spSound = m_wpStoredSound.lock())
	{
		spSound->Stop();
	}

	// 新しく格納してステート更新
	m_wpStoredSound = SOUNDMGR.PlayAndGetInst(SoundType::SE_Throw);
	m_soundState = RollingSoundState::Throw;
}

void BowlingBall::UpdateRollingSound()
{
	// 音が無いならリターン
	if (m_soundState == RollingSoundState::None) return;

	// 投球音：終わっていたら転がり音へ
	if (m_soundState == RollingSoundState::Throw)
	{
		if (m_wpStoredSound.expired())
		{
			m_wpStoredSound = SOUNDMGR.PlayAndGetInst(SoundType::SE_Rolling);
			m_soundState = RollingSoundState::Roll;
		}
		return;
	}

	// 転がり音：接地していなければ一時停止、接地したら再開
	auto sound = m_wpStoredSound.lock();
	if (!sound) return;

	if (m_isOnGroundThisFrame)
	{
		if (sound->IsPause()) sound->Resume();
	}
	else
	{
		if (sound->IsPlaying()) sound->Pause();
	}
}

void BowlingBall::SpawnImpactEffectAndSound(const JPH::Vec3& pos, const JPH::Vec3& normal, float scaleMulti, bool playSound)
{
	const Math::Vector3 hitPos = ToVec3(pos);
	Math::Vector3 hitNormal = ToVec3(normal);
	hitNormal.Normalize();

	const Math::Quaternion rot = Math::Quaternion::FromToRotation(Math::Vector3(0, 0, 1), hitNormal);
	EFFECTMGR.SpawnEffect(hitPos + hitNormal * kImpactEffectOffset, rot.ToEuler(), scaleMulti, EffectType::LandingAndWallHit);

	if (playSound)
	{
		SOUNDMGR.Play(SoundType::SE_WallHitAndLanding, scaleMulti);
	}
}