#include "BowlingBall.h"
#include "../../Component/BowlingBallInput/BowlingBallInput.h"
#include "../Effect/EffectManager.h"
#include "../UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../../Const/PhysicsMaterialConsts.h"
#include "../../Const/Function.h"
#include "../../Physics/PhysicsManager.h"
#include "../../Scene/SceneManager.h"
#include "../../Sound/SoundManager.h"
#include "../../StageManager/StageManager.h"

#include "../../Const/ThrowDebugLog.h"

namespace
{
	constexpr float kMinSpeed = 0.001f;			// これ未満の速度は「静止」とみなす
	constexpr float kEpsilonSq = 1e-6f;			// 速度の2乗の判定用
	constexpr float kAngEpsilon = 1e-5f;		// 角速度の判定用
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
	initData.bodyID = PhysicsBodyIDs::Make(PhysicsBodyIDs::kPlayerIndex);

	//物理Init
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->Init(a_radius, initData);

	// 入力・カメラ・UI制御を入力コンポーネントへ委譲
	m_cInput = std::make_shared<BowlingBallInput>();
	m_cInput->Init();

	// DEBUG
	// 召喚したボディのIDをログに追加
	m_cPhysics->AddLogBodyID("Player");
}

// 裏シミュレーション用のクローン初期化
void BowlingBall::InitAsSimulationClone(const BowlingBall& srcBall, PhysicsWorld* simWorld)
{
	// 状態・座標・回転をメインボールから引き継ぐ（m_cInput は生成しない）
	m_pos = srcBall.m_pos;
	m_rot = srcBall.m_rot;
	m_prevDrawPos = srcBall.m_prevDrawPos;
	m_isThrown = srcBall.m_isThrown;
	m_isRolling = srcBall.m_isRolling;
	m_isCheckRolling = srcBall.m_isCheckRolling;
	m_canRoll = srcBall.m_canRoll;
	m_isHitPin = srcBall.m_isHitPin;
	m_isHitPinThisStep = false;
	m_rollingResistance = srcBall.m_rollingResistance;
	m_isHitSpeedUpAreaLastFrame = srcBall.m_isHitSpeedUpAreaLastFrame;
	m_isHitSpeedUpAreaThisStep = srcBall.m_isHitSpeedUpAreaThisStep;

	// BodyID を維持したまま裏ワールドに複製（userData はこのクローン自身のポインタを登録）
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->InitCopyFromMainWorld(
		srcBall.GetBodyID(),
		simWorld,
		reinterpret_cast<JPH::uint64>(this),
		false
	);
}

void BowlingBall::Update()
{
	// エディットモード中はプレイヤーの操作を停止
	if (STAGEMGR.IsEditMode()) { return; }

	// シミュレーション用ボディの場合は通常Updateを行わない
	if (m_cPhysics && m_cPhysics->IsSimulation()) { return; }

	// ゲームタイム
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 接地フラグリセット前に音の更新
	UpdateRollingSound();
	m_isOnGroundThisFrame = false;

	// 入力コンポーネントを持っている場合のみ操作・カメラ・UIを更新
	if (m_cInput)
	{
		m_cInput->Update(*this, gameDt, m_isThrown, m_canRoll);
	}
}

void BowlingBall::PreJoltUpdate()
{
	// シミュレーションの場合はスキップ
	if (m_cPhysics && m_cPhysics->IsSimulation()) return;

	StartSimulation();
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

	// 矢印・パワーバーの更新を入力コンポーネントへ委譲
	if (m_cInput)
	{
		m_cInput->UpdateVisuals(drawPos);
	}
}

void BowlingBall::DrawUnLit()
{
	// 描画しない、またはUI非表示モードならスキップ
	if (!m_isDraw || IsNoUIMode(m_wpGameUI)) return;

	// 矢印
	// 入力コンポーネントの描画判定・行列を使用
	if (m_cInput && m_cInput->ShouldDrawArrow())
	{
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_arrowModel, m_cInput->GetArrowMatrix());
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
	m_isHitPinThisStep = false;
	m_canRoll = true;
	m_isDraw = true;
	m_isHitSpeedUpAreaLastFrame = false;
	m_isHitSpeedUpAreaThisStep = false;
	m_rollingResistance = -1.0f;
	m_prevDrawPos = m_pos;
	m_isSmokeSpawn = false;

	// 入力・カメラ・UIのリセットを入力コンポーネントへ委譲
	if (m_cInput)
	{
		m_cInput->OnReset();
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
	// カメラ同期を入力コンポーネントへ委譲
	if (m_cInput)
	{
		m_cInput->OnRespawn(quat, rot);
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

// カメラ・UI・操作の設定（入力コンポーネントへ委譲）
void BowlingBall::SetIsInputEnabled(bool flg)
{
	if (m_cInput) m_cInput->SetIsInputEnabled(flg);
}

void BowlingBall::SetCamera(const std::shared_ptr<TPSCamera>& camera)
{
	if (m_cInput) m_cInput->SetCamera(camera);
}

void BowlingBall::SetGameUI(const std::shared_ptr<GameUIObjects>& gameUI)
{
	m_wpGameUI = gameUI;
	if (m_cInput) m_cInput->SetGameUI(gameUI);
}

void BowlingBall::StartSimulation()
{
	// 念のため2回目のチェック
	// シミュレーション用ボディの場合は再帰呼びで無限ループするためスキップ
	if (m_cPhysics && m_cPhysics->IsSimulation()) return;
	// 投球待ち状態の確認
	if (!m_isThrowPending) return;

	// DEBUG
	// シミュレーションして結果を確認する
	STAGEMGR.RunSimulationWorld(m_pos, m_pendingThrowDir, m_pendingThrowPower);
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
		m_cPhysics->SetPositionAndRotation(
			JPH::Vec3(m_pendingRespawnPos.x, m_pendingRespawnPos.y, m_pendingRespawnPos.z),
			JPH::Quat(m_pendingRespawnRot.x, m_pendingRespawnRot.y, m_pendingRespawnRot.z, m_pendingRespawnRot.w));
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
	m_cPhysics->SetPositionAndRotation(joltPos, joltQuat);

	// 3. 物理ボディを再アクティブ化
	ActivateBody();

	// 投球実行直前の通知（ログ開始・READYスナップショット出力など：本番・Sim共通）
	if (m_onThrowExecuted)
	{ 
		m_onThrowExecuted();
	}

	// 4. 指定された方向と強さでインパルス（初速）を付与
	const JPH::Vec3 impulse = JPH::Vec3(m_pendingThrowDir.x, m_pendingThrowDir.y, m_pendingThrowDir.z).Normalized()
		* m_pendingThrowPower * BowlingBallConsts::ThrowPowerMulti * BowlingBallConsts::BallMass;
	m_cPhysics->AddImpulse(impulse);

#ifdef THROW_DEBUG_LOG
	// 投球の瞬間のボールの状態（速度は、インパルスを加えたあと）
	const JPH::Vec3 pos = m_cPhysics->GetPosition();
	const JPH::Quat rot = m_cPhysics->GetRotation();
	const JPH::Vec3 lin = m_cPhysics->GetLinearVelocity();
	const JPH::Vec3 ang = m_cPhysics->GetAngularVelocity();
	THROW_LOG("BALL_START dir=%.9g,%.9g,%.9g power=%.9g pos=%.9g,%.9g,%.9g rot=%.9g,%.9g,%.9g,%.9g lin=%.9g,%.9g,%.9g ang=%.9g,%.9g,%.9g",
		m_pendingThrowDir.x, m_pendingThrowDir.y, m_pendingThrowDir.z, m_pendingThrowPower,
		pos.GetX(), pos.GetY(), pos.GetZ(),
		rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW(),
		lin.GetX(), lin.GetY(), lin.GetZ(),
		ang.GetX(), ang.GetY(), ang.GetZ());
#endif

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
	// シミュレーション中は音を鳴らさない
	const bool isSim = (m_cPhysics && m_cPhysics->IsSimulation());
	if (!m_isHitSpeedUpAreaLastFrame && !isSim)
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

// ============================================================
// サウンド・エフェクト
// ============================================================

void BowlingBall::StartRollingSound()
{
	// シミュレーション中は音を鳴らさない
	if (m_cPhysics && m_cPhysics->IsSimulation()) return;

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
	// シミュレーション中はエフェクト・音を召喚しない
	if (m_cPhysics && m_cPhysics->IsSimulation()) return;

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