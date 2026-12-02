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

void BowlingBall::JoltUpdate(float fixedDeltaTime)
{
	// 1.投球待ちがあれば投球
	if (m_isThrowPending)
	{
		ExecuteThrow();
	}

	if (STAGEMGR.IsEditMode() || !m_cPhysics || !m_cPhysics->IsActive()) return;

	// 2. 回転抵抗の適用
	CheckRollingResistance(fixedDeltaTime);

	// 3. 加速床の適用
	CheckSpeedUpArea(fixedDeltaTime);

	// 4. 角速度の進行方向補正（スピン速度を維持しつつ進行軸へ合わせる）
	const JPH::Vec3 linearVel = m_cPhysics->GetLinearVelocity();
	const JPH::Vec3 planarVel(linearVel.GetX(), 0.0f, linearVel.GetZ());
	const float moveSpeed = planarVel.Length();

	const JPH::Vec3 currentAngVel = m_cPhysics->GetAngularVelocity();
	const float currentAngSpeed = currentAngVel.Length();

	if (moveSpeed > 0.001f && currentAngSpeed > 0.001f)
	{
		const JPH::Vec3 moveDir = planarVel / moveSpeed;
		const JPH::Vec3 forwardSpinAxis = JPH::Vec3::sAxisY().Cross(moveDir).Normalized();
		m_cPhysics->SetAngularVelocity(forwardSpinAxis * currentAngSpeed);
	}
}

void BowlingBall::PostJoltUpdate()
{
	// エディットモード中は処理しない
	if (STAGEMGR.IsEditMode()) return;

	// 1. Step直後の最新の「確定」座標・回転をメンバに反映
	m_cPhysics->Sync(m_pos, m_rot);

	// 2. 投げられた後の確定状態判定
	if (m_isThrown)
	{
		// 転がり・停止チェック
		CheckIsRolling();

		// 落下チェック（物理確定位置で判定）
		if (m_pos.y < STAGEMGR.GetStageInfo()->m_fallOutLine)
		{
			m_isRolling = false;
			m_isCheckRolling = false;
		}

		// 消滅チェック（物理確定位置で判定）
		if (m_pos.y < BowlingBallConsts::DisappearPosY)
		{
			DeactivateBody();
			m_isDraw = false;
			m_isRolling = false;
			m_isCheckRolling = false;
		}
	}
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

	// 投げられていないとき
	if (!m_isThrown)
	{
		// 投球前操作
		UpdatePreThrowInput(gameDt);
	}

	// カメラとカーソルの更新
	UpdateCursorAndCamera(gameDt);
}

void BowlingBall::PostUpdate()
{
	// DEBUG 
	KdDebugGUI::Instance().Watch(LogSheet::General, "Player:IsThrown,IsRolling", "%d,%d", m_isThrown, m_isRolling);
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Player:IsPhysicsActive", "%d", m_cPhysics->IsActive());

	// 描画用の基準座標・回転（m_pos / m_rot は物理確定値のまま書き換えない）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;

	// エディットモード中は物理補間・エフェクトを停止
	if (!STAGEMGR.IsEditMode())
	{
		// 1. Accumulate（端数時間）を使った描画用の補間位置・回転の算出
		if (m_isThrown && m_cPhysics || m_cPhysics->IsActive())
		{
			const float remainTime = SCENEMGR.GetAccumulateTime();
			if (remainTime > 0.0f)
			{
				// --- 位置の補間 ---
				const JPH::Vec3 joltVel = m_cPhysics->GetLinearVelocity();
				const Math::Vector3 vel(joltVel.GetX(), joltVel.GetY(), joltVel.GetZ());

				if (vel.LengthSquared() > 1e-6f)
				{
					drawPos += vel * remainTime;
				}

				if (!m_isOnGroundThisFrame)
				{
					const JPH::Vec3 gravity = PHYSICSMGR.GetSystem().GetGravity();
					const Math::Vector3 gravVec(gravity.GetX(), gravity.GetY(), gravity.GetZ());
					drawPos += 0.5f * gravVec * (remainTime * remainTime);
				}

				// --- 回転の補間 ---
				const JPH::Vec3 joltAngVel = m_cPhysics->GetAngularVelocity();
				const Math::Vector3 angVel(joltAngVel.GetX(), joltAngVel.GetY(), joltAngVel.GetZ());
				float angSpeed = angVel.Length();

				if (angSpeed > 1e-5f)
				{
					const Math::Vector3 axis = angVel / angSpeed;
					const float angle = angSpeed * remainTime;
					const Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(axis, angle);
					drawRot = m_rot * deltaRot;
					drawRot.Normalize();
				}
			}
		}

		// 2. 空中時間・煙エフェクト更新（補間後の描画位置ベース）
		if (!m_isOnGroundThisFrame)
		{
			m_notGroundedTime += SCENEMGR.GetDeltaGameTime();
		}
		else
		{
			m_notGroundedTime = 0.0f;
			m_distToSpawnSmoke -= Math::Vector3::Distance(m_prevDrawPos, drawPos);

			if (m_isSmokeSpawn)
			{
				while (m_distToSpawnSmoke < 0.0f)
				{
					const JPH::Vec3 linearVel = m_cPhysics->GetLinearVelocity();
					if (linearVel.LengthSq() > 1e-6f)
					{
						const JPH::Vec3 moveDir = linearVel.Normalized();
						const Math::Vector3 moveDirVec3(moveDir.GetX(), moveDir.GetY(), moveDir.GetZ());
						const int randIdx = KdRandom::GetInt(1, BowlingBallConsts::SmokeSizeNum) - 1;
						EFFECTMGR.SpawnEffect(drawPos - moveDirVec3 * m_distToSpawnSmoke, Math::Vector3::Zero, BowlingBallConsts::SmokeSize[randIdx], EffectType::Smoke);
					}
					m_distToSpawnSmoke += BowlingBallConsts::SpawnSmokeDist;
				}
			}
		}
	}

	// 煙の移動距離計算用に今回の描画位置を保存
	m_prevDrawPos = drawPos;

	// 3. ワールド行列の合成（描画用 drawRot / drawPos を使用）
	const Math::Matrix rotat = Math::Matrix::CreateFromQuaternion(drawRot);
	const Math::Matrix trans = Math::Matrix::CreateTranslation(drawPos);
	m_mWorld = rotat * trans;

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Linear Velocity", "%.2f,%.2f,%.2f", m_cPhysics->GetLinearVelocity().GetX(), m_cPhysics->GetLinearVelocity().GetY(), m_cPhysics->GetLinearVelocity().GetZ());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Angular Velocity", "%.2f,%.2f,%.2f", m_cPhysics->GetAngularVelocity().GetX(), m_cPhysics->GetAngularVelocity().GetY(), m_cPhysics->GetAngularVelocity().GetZ());

	// 4. 矢印配置（描画位置 drawPos に追従）
	if (m_isInputEnabled)
	{
		Math::Vector3 scaleMulti = Math::Vector3::One;
		if (m_isShootStart)
		{
			const float throwPower = std::min(CalcAvgMoveSpeed() / BowlingBallConsts::CursorPowerDiv, BowlingBallConsts::CursorPowerMax);
			scaleMulti.y += throwPower;
		}

		const Math::Matrix arrowLocalPos = Math::Matrix::CreateTranslation(0, 0, 0.25f);
		const Math::Matrix arrowScale = Math::Matrix::CreateScale(BowlingBallConsts::ShotArrowScale * scaleMulti);
		const Math::Matrix arrowRotX = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(90.0f));
		Math::Matrix rotY = Math::Matrix::Identity;
		if (auto gameCam = m_wpCamera.lock())
		{
			rotY = gameCam->GetRotationYMatrix();
		}
		const Math::Matrix matTrans = Math::Matrix::CreateTranslation(drawPos);
		m_arrowMat = (arrowScale * arrowRotX * arrowLocalPos) * rotY * matTrans;
	}

	// 5. パワーバーの表示制御
	bool isUIDraw = true;
	if (auto spGameUI = m_wpGameUI.lock())
	{
		isUIDraw = !spGameUI->GetIsNoUIMode();
	}

	if (!m_isFreeCamMode)
	{
		if (auto pBar = m_wpPowerBar.lock())
		{
			pBar->SetIsDraw(isUIDraw);
		}
	}
}

void BowlingBall::DrawUnLit()
{
	// 描画しないならスキップ
	if (!m_isDraw)return;
	if (auto spGameUI = m_wpGameUI.lock())
	{
		if (spGameUI->GetIsNoUIMode())return;
	}

	// 描画チェック
	if (m_isInputEnabled)
	{
		// 矢印
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_arrowModel, m_arrowMat);
	}
}

void BowlingBall::DrawLit()
{
	// 描画しないならスキップ
	if (!m_isDraw)return;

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
	if (!m_isDraw)return;

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

void BowlingBall::Throw(const Math::Vector3& direction, float power)
{
	if (m_isThrown || m_isThrowPending) return;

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
	// 物理のリセット
	if (m_cPhysics)
	{
		m_cPhysics->SetLinearVelocity(JPH::Vec3::sZero());
		m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());
	}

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

	if (auto gameCam = m_wpCamera.lock())
	{
		gameCam->SetIsCamLocked(false);
	}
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

	// 物理ボディを一旦非活性化してから座標と回転を設定
	DeactivateBody();

	m_cPhysics->SetPosition(JPH::Vec3(pos.x, pos.y, pos.z));
	m_cPhysics->SetRotation(JPH::Quat(quat.x, quat.y, quat.z, quat.w));

	// 物理ボディを再度活性化
	ActivateBody();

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

void BowlingBall::HitFinishArea()
{
	// もしピンに当たっていなければ止まったことにする
	if (!m_isHitPin)
	{
		m_isRolling = false;
		m_isCheckRolling = false;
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

void BowlingBall::ToggleFreeCamMode()
{
	// フラグ反転
	m_isFreeCamMode = !m_isFreeCamMode;

	// これによりオンになったならフリーカメラの再設定
	if (m_isFreeCamMode)
	{
		// 再設定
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
	if (auto spGameUI = m_wpGameUI.lock())
	{
		spGameUI->ChangeGuideMode(m_isFreeCamMode ? MouseGuideMode::FreeCam : MouseGuideMode::Default);
	}

	// ショットバーの表示・非表示
	if (auto spPowerBar = m_wpPowerBar.lock())
	{
		spPowerBar->SetIsDraw(!m_isFreeCamMode);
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

void BowlingBall::OnContactAdded(JPH::ObjectLayer layer, const std::string& matName, JPH::Vec3 velocity, JPH::Vec3 pos, JPH::Vec3 normal)
{
	// 速度の更新等はコンタクトリスナー側でやっている

	// レイヤーごとの処理
	switch (layer)
	{
	case Layers::TERRAIN:
		// 地面と壁を分ける
		if (MaterialNameCheck::IsGround(matName))
		{
			// Y方向の速度を取得
			float velY = velocity.GetY();

			// 接地処理
			HitGround(matName, velY, pos, normal);
		}
		else if(MaterialNameCheck::IsWall(matName))
		{
			// 壁に当たった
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
	// 速度等はやっている

	// レイヤー分け
	switch (layer)
	{
	case Layers::TERRAIN:
		// マテリアルを確認
		if (MaterialNameCheck::IsGround(matName))
		{
			// 乗っていることを通知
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

void BowlingBall::ActivateBody()
{
	// 有効ならリターン
	if (!m_cPhysics || m_cPhysics->IsActive())return;

	m_cPhysics->ActivateBody();
}

void BowlingBall::DeactivateBody()
{
	// 無効ならリターン
	if (!m_cPhysics || !m_cPhysics->IsActive())return;

	m_cPhysics->DeactivateBody();
}

void BowlingBall::CheckIsRolling()
{
	// チェック無しならスキップ
	if (!m_isCheckRolling)
	{
		m_isRolling = false;
		return;
	}

	// 速度チェック
	const JPH::Vec3 linearVelocity = PHYSICSMGR.GetBodyInterface().GetLinearVelocity(m_cPhysics->GetBodyID());

	// 速度の２乗が一定値以下かを確認
	m_isRolling = (linearVelocity.LengthSq() >= BowlingBallConsts::StopCheckBorder);
}

void BowlingBall::CheckRollingResistance(float deltaTime)
{
	// 0以上なら適応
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
	// 1. 前ステップで加速エリアに触れていたかを確認
	const bool isHit = m_isHitSpeedUpAreaThisStep;
	m_isHitSpeedUpAreaLastFrame = isHit;
	m_isHitSpeedUpAreaThisStep = false;

	// 触れていなければ終了
	if (!isHit) return;

	// 2. 線形速度の加速（return を使わず条件を満たすときだけ実行）
	const JPH::Vec3 linearVel = m_cPhysics->GetLinearVelocity();
	const float speed = linearVel.Length();
	if (speed >= 0.001f && speed <= BowlingBallConsts::SpeedUpAreaMaxSpeed)
	{
		const float nextSpeed = std::min(speed * std::pow(BowlingBallConsts::SpeedUpAreaMulti, deltaTime), BowlingBallConsts::SpeedUpAreaMaxSpeed);
		m_cPhysics->SetLinearVelocity(linearVel.Normalized() * nextSpeed);
	}

	// 3. 角速度の加速（こちらも return を使わず条件を満たすときだけ実行）
	const JPH::Vec3 angVel = m_cPhysics->GetAngularVelocity();
	const float angSpeed = angVel.Length();
	if (angSpeed >= 0.001f && angSpeed <= BowlingBallConsts::SpeedUpAreaMaxSpeed)
	{
		const float nextAngSpeed = std::min(angSpeed * std::pow(BowlingBallConsts::SpeedUpAreaMulti, deltaTime), BowlingBallConsts::SpeedUpAreaMaxSpeed);
		m_cPhysics->SetAngularVelocity(angVel.Normalized() * nextAngSpeed);
	}
}

void BowlingBall::StartRollingSound()
{
	// もし残っていたら削除
	if (auto spSound = m_wpStoredSound.lock())
	{
		spSound->Stop();
	}

	// 新しく格納
	m_wpStoredSound = SOUNDMGR.PlayAndGetInst(SoundType::SE_Throw);
	// ステート更新
	m_soundState = RollingSoundState::Throw;
}

void BowlingBall::UpdateRollingSound()
{
	// 音が無いならリターン
	if (m_soundState == RollingSoundState::None)return;

	// 最初の音の停止確認
	if (m_soundState == RollingSoundState::Throw)
	{
		// 終わっていたら次の再生
		if (m_wpStoredSound.expired())
		{
			m_wpStoredSound = SOUNDMGR.PlayAndGetInst(SoundType::SE_Rolling);
			m_soundState = RollingSoundState::Roll;
		}
	}
	// 転がり更新(前フレーム接地していなかったら一時停止)
	else
	{
		auto sound = m_wpStoredSound.lock();
		if (!sound)return;

		if (m_isOnGroundThisFrame)
		{
			// 接地したので再生
			if (sound->IsPause())sound->Resume();
		}
		else
		{
			// 接地しなかったので一時停止
			if (sound->IsPlaying())sound->Pause();
		}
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

	const Math::Quaternion quat = ConvertEulerVec3ToQuat(m_pendingThrowDir);
	const JPH::Quat joltQuat(quat.x, quat.y, quat.z, quat.w);

	// 2. 投球位置・回転を再設定
	const JPH::Vec3& joltPos = m_cPhysics->GetPosition();
	m_pos = Math::Vector3(joltPos.GetX(), joltPos.GetY(), joltPos.GetZ());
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

void BowlingBall::UpdatePreThrowInput(const float gameDt)
{
	if (!m_canRoll) return;

	// フリーカメラモード切り替え
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_RBUTTON)))
	{
		ToggleFreeCamMode();
	}

	if (m_isFreeCamMode || !m_isInputEnabled) return;

	const Math::Vector2 cursorPos = CURSOR.GetFixedCursorPosVec2();

	// 左クリック押下中：パワーチャージ
	if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
	{
		if (!m_isShootStart)
		{
			m_isShootStart = true;
			m_speedStoreData.clear();
			m_totalStoredTime = 0.0f;

			if (auto spUI = m_wpGameUI.lock())
			{
				spUI->ChangeGuideMode(MouseGuideMode::ReadyThrow);
			}
			if (auto gameCam = m_wpCamera.lock())
			{
				gameCam->SetIsCamLocked(true);
			}
		}

		m_speedStoreData.emplace_back(gameDt, std::max(cursorPos.y, 0.0f));
		m_totalStoredTime += gameDt;

		while (!m_speedStoreData.empty() &&
			(m_totalStoredTime - m_speedStoreData.front().m_gameDt > BowlingBallConsts::AverageCalcTime))
		{
			m_totalStoredTime -= m_speedStoreData.front().m_gameDt;
			m_speedStoreData.erase(m_speedStoreData.begin());
		}

		if (auto powerBar = m_wpPowerBar.lock())
		{
			const float powerRatio = std::clamp(CalcAvgMoveSpeed() / BowlingBallConsts::ThrowSpeedDiv, 0.0f, BowlingBallConsts::ThrowSpeedMax);
			powerBar->SetPower(powerRatio);
		}
		return;
	}

	// 左クリックを離した瞬間：投球またはキャンセル
	if (!m_isShootStart) return;

	m_speedStoreData.emplace_back(gameDt, std::max(cursorPos.y, 0.0f));
	m_totalStoredTime += gameDt;

	const float throwPower = std::min(CalcAvgMoveSpeed() / BowlingBallConsts::ThrowSpeedDiv, BowlingBallConsts::ThrowSpeedMax);

	if (throwPower > BowlingBallConsts::ThrowSpeedMin)
	{
		Math::Vector3 direction = Math::Vector3::Backward;
		if (auto gameCam = m_wpCamera.lock())
		{
			direction = gameCam->GetRotationYMatrix().Backward();
		}

		// ※デバッグ固定値（本番に戻すときは direction, throwPower を使用）
		const Math::Matrix rotatY = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(5.0f));
		Throw(rotatY.Backward(), 1.0f);
		// Throw(direction, throwPower);

		m_camUnlockTime = BowlingBallConsts::CameraUnlockTimeAfterThrow;
		m_isCamUnlockWait = true;
		m_isInputEnabled = false;

		if (auto spUI = m_wpGameUI.lock())
		{
			spUI->ChangeGuideMode(MouseGuideMode::AfterThrow);
		}
	}
	else
	{
		if (auto gameCam = m_wpCamera.lock())
		{
			gameCam->SetIsCamLocked(false);
		}
		if (auto spUI = m_wpGameUI.lock())
		{
			spUI->ChangeGuideMode(MouseGuideMode::Default);
		}
	}

	m_isShootStart = false;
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

	if (m_isCamUnlockWait)
	{
		m_camUnlockTime -= gameDt;
		if (m_camUnlockTime <= 0.0f)
		{
			m_isCamUnlockWait = false;
			if (auto gameCam = m_wpCamera.lock())
			{
				gameCam->SetIsCamLocked(false);
			}
		}
	}
}

void BowlingBall::SpawnImpactEffectAndSound(const JPH::Vec3& pos, const JPH::Vec3& normal, float scaleMulti, bool playSound)
{
	const Math::Vector3 hitPos(pos.GetX(), pos.GetY(), pos.GetZ());
	Math::Vector3 hitNormal(normal.GetX(), normal.GetY(), normal.GetZ());
	hitNormal.Normalize();

	const Math::Quaternion rot = Math::Quaternion::FromToRotation(Math::Vector3(0, 0, 1), hitNormal);
	EFFECTMGR.SpawnEffect(hitPos + hitNormal * 0.015f, rot.ToEuler(), scaleMulti, EffectType::LandingAndWallHit);

	if (playSound)
	{
		SOUNDMGR.Play(SoundType::SE_WallHitAndLanding, scaleMulti);
	}
}
