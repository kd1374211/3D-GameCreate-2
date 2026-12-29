#include "BowlingBall.h"

// コンポーネント
#include "../../Component/BowlingBallInput/BowlingBallInput.h"

// 定数
#include "../../Const/PhysicsMaterialConsts.h"
#include "../../Const/Function.h"
#include "../../Const/ThrowDebugLog.h"

// 物理・シーン・サウンド・ステージ
#include "../../Physics/PhysicsManager.h"
#include "../../Scene/SceneManager.h"
#include "../../Sound/SoundManager.h"
#include "../../StageManager/StageManager.h"

// エフェクト・UI・背景
#include "../Effect/EffectManager.h"
#include "../UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../BackGround/SpeedBack/SpeedBack.h"

namespace
{
	constexpr float kMinSpeed = 0.001f;				// これ未満の速度は「静止」とみなす
	constexpr float kEpsilonSq = 1e-6f;				// 速度の2乗の判定用
	constexpr float kAngEpsilon = 1e-5f;			// 角速度の判定用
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
		const auto ui = wpUI.lock();
		return ui && ui->GetIsNoUIMode();
	}
}

// ============================================================
// 基本サイクル
// ============================================================

BowlingBall::BowlingBall()
{
	// モデル
	m_model = KdAssets::Instance().m_modeldatas.GetData(BowlingBallConsts::BallModelPath);

	// 矢印
	m_arrowModel = KdAssets::Instance().m_modeldatas.GetData(BowlingBallConsts::ArrowModelPath);
}

void BowlingBall::Init(float radius)
{
	// 物理Initに投げるパラメータ設定
	PhysicsInitData initData = {};
	initData.pos = Math::Vector3::Zero;
	initData.rot = Math::Quaternion::Identity;
	initData.motionType = JPH::EMotionType::Dynamic;
	initData.motionQuality = JPH::EMotionQuality::LinearCast;
	initData.isStatic = false;
	initData.layer = Layers::BOWLINGBALL;
	initData.mass = BowlingBallConsts::BallMass;
	initData.friction = BowlingBallConsts::BallFriction;
	initData.restitution = BowlingBallConsts::BallRestitution;
	initData.linearDamping = BowlingBallConsts::BallLinearDamping;
	initData.angularDamping = BowlingBallConsts::BallAngularDamping;
	initData.userData = reinterpret_cast<JPH::uint64>(this);	// 自分自身のポインタを登録
	initData.bodyID = PhysicsBodyIDs::Make(PhysicsBodyIDs::PlayerIndex);

	// 物理Init
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->Init(radius, initData);

	// 入力・カメラ・UI制御を入力コンポーネントへ委譲
	m_cInput = std::make_shared<BowlingBallInput>();
	m_cInput->Init();

	// 加速用背景
	const std::shared_ptr<SpeedBack> speedBack = std::make_shared<SpeedBack>();
	SCENEMGR.AddObject(speedBack);
	m_wpSpeedBack = speedBack;

	// DEBUG
	// 召喚したボディのIDをログに追加
	m_cPhysics->AddLogBodyID("Player");
}

void BowlingBall::Update()
{
	// エディットモード中はプレイヤーの操作を停止
	if (STAGEMGR.IsEditMode()) return;

	// ゲームタイム
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 入力コンポーネントを持っている場合のみ操作・カメラ・UIを更新
	if (m_cInput)
	{
		m_cInput->Update(*this, gameDt, m_isThrown, m_canRoll);
	}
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

	// 4. 物理コンポーネントを経由し現在の情報を登録
	m_cPhysics->RecordSnapshot();
}

void BowlingBall::PostUpdate()
{
	WatchDebugInfo();

	// 描画の基準にする確定値（記録モード中は再生ステップのスナップショット、オフなら現在を参照）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;
	Math::Vector3 linearVel = m_cachedLinearVel;
	Math::Vector3 angularVel = m_cachedAngularVel;

	// 記録モード中または開始予約中はスナップショットから取得し参照
	if ((REPLAYCONTROL.IsRecordingMode() || REPLAYCONTROL.IsStartRequested()) && m_cPhysics)
	{
		if (const BodySnapshot* snap = REPLAYCONTROL.GetSnapshotByBodyID(m_cPhysics->GetBodyID()))
		{
			drawPos = ToVec3(snap->m_pos);
			drawRot = Math::Quaternion(snap->m_rot.GetX(), snap->m_rot.GetY(), snap->m_rot.GetZ(), snap->m_rot.GetW());
			linearVel = ToVec3(snap->m_linearVel);
			angularVel = ToVec3(snap->m_angularVel);
		}
		else
		{
			// 記録開始直後（m_playStep == -1 など）や開始予約中でスナップショットがまだ無いフレームは、
			// 先行物理の m_pos へ飛ばさないよう直前の描画位置を維持し、補間も止める
			drawPos = m_prevDrawPos;
			linearVel = Math::Vector3::Zero;
			angularVel = Math::Vector3::Zero;
		}
	}

	// エディットモード中は物理補間・エフェクトを停止
	if (!STAGEMGR.IsEditMode())
	{
		InterpolateTransform(drawPos, drawRot, linearVel, angularVel);
		UpdateAirTimeAndSmoke(drawPos, linearVel);

		// ステップ中に溜まった衝突エフェクト・音を出す（記録モードオフ時のみ中身が入っている）
		FlushPendingImpacts();

		// 接地フラグリセット前に音の更新
		UpdateRollingSound();

		// 加速を確認して演出
		UpdateSpeedUpAreaInteraction();
	}

	// 1ステップ以上進んでいれば、フラグを更新
	if (SCENEMGR.IsPlayStepThisFrame())
	{
		m_isOnGroundThisFrame = false;
		m_wasHitSpeedUpAreaLastFrame = m_isHitSpeedUpAreaThisFrame;
		m_isHitSpeedUpAreaThisFrame = false;
	}

	// 煙の移動距離計算用・カメラの追従用に、今回の描画位置を保存
	m_prevDrawPos = drawPos;

	// ワールド行列の合成（描画用 drawRot / drawPos を使用）
	m_mWorld = Math::Matrix::CreateFromQuaternion(drawRot) * Math::Matrix::CreateTranslation(drawPos);

	// 矢印・パワーバーの更新を入力コンポーネントへ委譲
	if (m_cInput)
	{
		m_cInput->UpdateVisuals(drawPos);
	}

	// DEBUG
	// 描画座標
	KdDebugGUI::Instance().Watch(LogSheet::Simulation, "DrawPos", "%.2f,%.2f,%.2f", drawPos.x, drawPos.y, drawPos.z);
}

void BowlingBall::DrawUnLit()
{
	// 描画しない、またはUI非表示モードならスキップ
	if (!m_isDraw || IsNoUIMode(m_wpGameUI)) return;

	// 矢印：入力コンポーネントの描画判定・行列を使用
	if (m_cInput && m_cInput->ShouldDrawArrow())
	{
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_arrowModel, m_cInput->GetArrowMatrix());
	}
}

void BowlingBall::DrawLit()
{
	// 描画しないならスキップ
	if (!m_isDraw) return;

	auto& shader = KdShaderManager::Instance().m_StandardShader;

	// トゥーンを有効にして描画
	shader.SetToonEnable(true);
	shader.DrawModel(*m_model, m_mWorld);

	// アウトラインに切り替えて再度描画
	shader.SetOutLineEnable(true);
	shader.SetToonEnable(false);
	shader.DrawModel(*m_model, m_mWorld);

	// 描画状態を元に戻す（他のオブジェクトの描画に影響させない）
	shader.SetOutLineEnable(false);
	shader.SetToonEnable(false);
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
	if (const auto sound = m_wpStoredSound.lock())
	{
		sound->Stop();
	}

	// サウンドステートのリセット（まだ鳴らしていない投球音の依頼も取り消す）
	m_soundState = RollingSoundState::None;
	m_isThrowSoundPending = false;
}

void BowlingBall::Reset()
{
	// 物理（速度のゼロ化）は JoltUpdate で行う。未実行の投球リクエストも取り消す
	m_isPhysicsResetPending = true;
	m_isThrowPending = false;
	m_cachedLinearVel = Math::Vector3::Zero;
	m_cachedAngularVel = Math::Vector3::Zero;

	// 演出の依頼も取り消す
	m_isThrowSoundPending = false;
	m_pendingImpacts.clear();

	// 状態のリセット
	m_isThrown = false;
	m_isRolling = false;
	m_isCheckRolling = false;
	m_isHitPin = false;
	m_isHitPinThisStep = false;
	m_canRoll = true;
	m_isDraw = true;
	m_isHitSpeedUpAreaThisStep = false;
	m_isHitSpeedUpAreaThisFrame = false;
	m_wasHitSpeedUpAreaLastFrame = false;
	m_rollingResistance = -1.0f;
	m_camDistMulti = 1.0f;
	m_prevDrawPos = m_pos;
	m_isSmokeSpawn = false;

	// 入力・カメラ・UIのリセットを入力コンポーネントへ委譲
	if (m_cInput)
	{
		m_cInput->OnReset();
	}

	// 加速背景もリセット
	if (const auto spSpeedBack = m_wpSpeedBack.lock())
	{
		spSpeedBack->Reset();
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

	// カメラの向きも合わせる（カメラ同期を入力コンポーネントへ委譲）
	if (m_cInput)
	{
		m_cInput->OnRespawn(quat, rot);
	}
}

// ============================================================
// 接触・ギミックからの通知
// ============================================================

void BowlingBall::OnContactAdded(JPH::ObjectLayer layer, const std::string& matName, const JPH::Vec3& velocity, const JPH::Vec3& pos, const JPH::Vec3& normal)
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
	default:
		// その他のレイヤーは無視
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
			// 接地フラグをオン
			// 記録モード中ならイベントを渡す
			if (REPLAYCONTROL.IsRecordingMode())
			{
				const auto wpSelf = MakeWeakSelf();
				REPLAYCONTROL.PushEvent([wpSelf]()
					{
						if (const auto self = wpSelf.lock()) self->OnGround();
					});
			}
			// でなければすぐに呼ぶ
			else
			{
				OnGround();
			}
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
// カメラ・UI・操作の設定（入力コンポーネントへ委譲）
// ============================================================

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

	// 投球実行直前の通知（ログ開始・READYスナップショット出力など）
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

	// 5. 煙を開始し、投球音を鳴らす依頼を出す（実際に鳴らすのは PostUpdate）
	m_isSmokeSpawn = true;
	m_isThrowSoundPending = true;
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

	// 落下チェック（物理確定位置で判定。ステージ情報が無ければ判定しない）
	const StageInfo* stageInfo = STAGEMGR.GetStageInfo();
	if (stageInfo && m_pos.y < stageInfo->m_fallOutLine)
	{
		StopRolling();
	}

	// 消滅チェック（物理確定位置で判定）
	if (m_pos.y < BowlingBallConsts::DisappearPosY)
	{
		DeactivateBody();

		// 記録モード中ならイベントを渡す
		if (REPLAYCONTROL.IsRecordingMode())
		{
			const auto wpSelf = MakeWeakSelf();
			REPLAYCONTROL.PushEvent([wpSelf]()
				{
					if (const auto self = wpSelf.lock()) self->Falling();
				});
		}
		// でなければすぐに呼ぶ
		else
		{
			Falling();
		}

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
// 接触通知（ステップ中に呼ばれる。状態の更新と、演出の依頼だけを行う）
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
	// このステップで加速エリアに触れたことを通知
	m_isHitSpeedUpAreaThisStep = true;

	// 記録モード中ならイベントを渡す
	if (REPLAYCONTROL.IsRecordingMode())
	{
		const auto wpSelf = MakeWeakSelf();
		REPLAYCONTROL.PushEvent([wpSelf]()
			{
				if (const auto self = wpSelf.lock()) self->InSpeedUpArea();
			});
	}
	// でなければすぐに呼ぶ
	else
	{
		InSpeedUpArea();
	}
}

void BowlingBall::HitGround(const std::string& matName, float velocityY, const JPH::Vec3& pos, const JPH::Vec3& normal)
{
	// 接地フラグをオン
	// 記録モード中ならイベントを渡す
	if (REPLAYCONTROL.IsRecordingMode())
	{
		const auto wpSelf = MakeWeakSelf();
		REPLAYCONTROL.PushEvent([wpSelf]()
			{
				if (const auto self = wpSelf.lock()) self->OnGround();
			});
	}
	// でなければすぐに呼ぶ
	else
	{
		OnGround();
	}

	// velocityYが一定以下なら着地エフェクトと音を依頼
	if (velocityY <= BowlingBallConsts::LandingEffectSpawnPowerMin)
	{
		float scaleMulti = (velocityY - BowlingBallConsts::LandingEffectSpawnPowerMin) * BowlingBallConsts::LandingEffectScaleMulti + BowlingBallConsts::LandingEffectScaleMin;
		scaleMulti = std::min(scaleMulti, BowlingBallConsts::LandingEffectScaleMax);

		const bool playSound = MaterialNameCheck::IsImpactSound(matName) && (m_notGroundedTime >= BowlingBallConsts::CountAsNotGroundedTime);
		QueueImpact(pos, normal, scaleMulti, playSound);
	}
}

void BowlingBall::HitWall(const std::string& matName, float velocity, const JPH::Vec3& pos, const JPH::Vec3& normal)
{
	// velocityが一定以上なら壁衝突エフェクトと音を依頼
	if (velocity >= BowlingBallConsts::WallHitEffectSpawnPowerMin)
	{
		float scaleMulti = (velocity - BowlingBallConsts::WallHitEffectSpawnPowerMin) * BowlingBallConsts::WallHitEffectScaleMulti + BowlingBallConsts::WallHitEffectScaleMin;
		scaleMulti = std::min(scaleMulti, BowlingBallConsts::WallHitEffectScaleMax);

		const bool playSound = MaterialNameCheck::IsImpactSound(matName);
		QueueImpact(pos, normal, scaleMulti, playSound);
	}
}

void BowlingBall::QueueImpact(const JPH::Vec3& pos, const JPH::Vec3& normal, float scaleMulti, bool playSound)
{
	// 衝撃をまとめたstruct
	PendingImpact impact;
	impact.m_pos = ToVec3(pos);
	impact.m_normal = ToVec3(normal);
	impact.m_scaleMulti = scaleMulti;
	impact.m_playSound = playSound;

	// 記録モードなら記録
	if (REPLAYCONTROL.IsRecordingMode())
	{
		REPLAYCONTROL.PushEvent([impact]()
			{
				Math::Vector3 hitNormal = impact.m_normal;
				hitNormal.Normalize();

				const Math::Quaternion rot = Math::Quaternion::FromToRotation(Math::Vector3(0, 0, 1), hitNormal);
				EFFECTMGR.SpawnEffect(impact.m_pos + hitNormal * kImpactEffectOffset, rot.ToEuler(), impact.m_scaleMulti, EffectType::LandingAndWallHit);

				if (impact.m_playSound)
				{
					SOUNDMGR.Play(SoundType::SE_WallHitAndLanding, impact.m_scaleMulti);
				}
			});
	}
	// でないならpendingに格納しPostUpdateで実行する
	else
	{
		m_pendingImpacts.push_back(impact);
	}
}

std::weak_ptr<BowlingBall> BowlingBall::MakeWeakSelf()
{
	return std::static_pointer_cast<BowlingBall>(weak_from_this().lock());
}

// ============================================================
// 描画・演出の更新（PostUpdate から呼ぶ）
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

void BowlingBall::InterpolateTransform(Math::Vector3& drawPos, Math::Quaternion& drawRot, const Math::Vector3& linearVel, const Math::Vector3& angularVel) const
{
	// 投げられた後の、物理が有効なときだけ補間する
	if (!m_isThrown || !m_isPhysicsActive) return;

	// Accumulate（端数時間）を使って描画用の位置・回転を補間
	const float remainTime = SCENEMGR.GetPlayAccumulateTime();
	if (remainTime <= 0.0f) return;

	// --- 位置の補間 ---
	if (linearVel.LengthSquared() > kEpsilonSq)
	{
		drawPos += linearVel * remainTime;
	}

	// 空中なら重力による落下分も加える
	if (!m_isOnGroundThisFrame)
	{
		const Math::Vector3 gravity = ToVec3(PHYSICSMGR.GetSystem().GetGravity());
		drawPos += 0.5f * gravity * (remainTime * remainTime);
	}

	// --- 回転の補間 ---
	const float angSpeed = angularVel.Length();
	if (angSpeed > kAngEpsilon)
	{
		const Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(angularVel / angSpeed, angSpeed * remainTime);
		drawRot = drawRot * deltaRot;
		drawRot.Normalize();
	}
}

void BowlingBall::UpdateAirTimeAndSmoke(const Math::Vector3& drawPos, const Math::Vector3& linearVel)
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
	if (linearVel.LengthSquared() <= kEpsilonSq) return;

	Math::Vector3 moveDir = linearVel;
	moveDir.Normalize();

	while (m_distToSpawnSmoke < 0.0f)
	{
		const int randIdx = KdRandom::GetInt(1, BowlingBallConsts::SmokeSizeNum) - 1;
		EFFECTMGR.SpawnEffect(drawPos - moveDir * m_distToSpawnSmoke, Math::Vector3::Zero, BowlingBallConsts::SmokeSize[randIdx], EffectType::Smoke);
		m_distToSpawnSmoke += BowlingBallConsts::SpawnSmokeDist;
	}
}

void BowlingBall::FlushPendingImpacts()
{
	// ステップ中に溜まった衝突エフェクト・音を、まとめて出す
	for (const PendingImpact& impact : m_pendingImpacts)
	{
		SpawnImpactEffectAndSound(impact);
	}

	m_pendingImpacts.clear();
}

void BowlingBall::UpdateRollingSound()
{
	// 投球音の開始依頼（ExecuteThrow から）があれば、ここで鳴らす
	if (m_isThrowSoundPending)
	{
		m_isThrowSoundPending = false;
		StartRollingSound();
	}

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
	const auto sound = m_wpStoredSound.lock();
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

void BowlingBall::UpdateSpeedUpAreaInteraction()
{
	// このフレームで加速エリアに触れていて
	// 前のフレームで加速エリアに触れていなければ音を鳴らす
	if (m_isHitSpeedUpAreaThisFrame && !m_wasHitSpeedUpAreaLastFrame)
	{
		SOUNDMGR.Play(SoundType::SE_SpeedUp);
	}

	// 加速背景に通知
	if (const auto spSpeedBack = m_wpSpeedBack.lock())
	{
		spSpeedBack->SetIsHitSpeedArea(m_isHitSpeedUpAreaThisFrame);
	}

	// カメラのズーム処理
	m_camDistMulti -= BowlingBallConsts::CamDistMultiChangeSpeed * SCENEMGR.GetDeltaGameTime() * (m_isHitSpeedUpAreaThisFrame ? 1.0f : -1.0f);
	m_camDistMulti = std::clamp(m_camDistMulti, BowlingBallConsts::CamDistMultiMin, BowlingBallConsts::CamDistMultiMax);
	if (m_cInput)
	{
		m_cInput->SetCamDistMulti(m_camDistMulti);
	}
}

void BowlingBall::StartRollingSound()
{
	// もし残っていたら削除
	if (const auto spSound = m_wpStoredSound.lock())
	{
		spSound->Stop();
	}

	// 新しく格納してステート更新
	m_wpStoredSound = SOUNDMGR.PlayAndGetInst(SoundType::SE_Throw);
	m_soundState = RollingSoundState::Throw;
}

void BowlingBall::SpawnImpactEffectAndSound(const PendingImpact& impact)
{
	Math::Vector3 hitNormal = impact.m_normal;
	hitNormal.Normalize();

	const Math::Quaternion rot = Math::Quaternion::FromToRotation(Math::Vector3(0, 0, 1), hitNormal);
	EFFECTMGR.SpawnEffect(impact.m_pos + hitNormal * kImpactEffectOffset, rot.ToEuler(), impact.m_scaleMulti, EffectType::LandingAndWallHit);

	if (impact.m_playSound)
	{
		SOUNDMGR.Play(SoundType::SE_WallHitAndLanding, impact.m_scaleMulti);
	}
}
