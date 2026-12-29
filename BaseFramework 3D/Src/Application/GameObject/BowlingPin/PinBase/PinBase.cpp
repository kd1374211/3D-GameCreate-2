#include "PinBase.h"

// ゲームオブジェクト
#include "../../Effect/EffectManager.h"

// 定数
#include "../../../Const/BowlingSystemConst.h"

// マネージャー
#include "../../../Scene/SceneManager.h"
#include "../../../Sound/SoundManager.h"
#include "../../../StageManager/StageManager.h"

#include "../../../Const/ThrowDebugLog.h"

namespace
{
	// JPH::Vec3 → Math::Vector3
	Math::Vector3 ToVec3(const JPH::Vec3& v)
	{
		return Math::Vector3(v.GetX(), v.GetY(), v.GetZ());
	}
}

// ============================================================
// 基本サイクル
// ============================================================

void PinBase::JoltUpdate(float fixedDeltaTime)
{
	// 溜まっている物理リクエストを実行（非活性に戻す処理もあるので、活性状態に関わらず先に行う）
	ApplyPhysicsRequests();

	// 非活性、またはエディットモード中は処理しない
	// （エディット中は物理ボディの位置を動かさず、STAGEMGR からもらった Position / Rotation をそのまま維持する）
	if (!m_isActive || STAGEMGR.IsEditMode()) return;

	// 吹っ飛び待機があるなら実行
	if (m_isHitPending)
	{
		m_cPhysics->AddImpulse(m_pendingVelocity);

		// 次呼ばれないように
		m_isHitPending = false;
	}
}

void PinBase::PostJoltUpdate()
{
	// 非活性、エディットモード中、物理ボディが無いときは処理しない
	if (!m_isActive || STAGEMGR.IsEditMode() || !HasValidBody() || !m_cPhysics) return;

	// 1. 1ステップ前の確定座標を保持（ステップ単位の移動量計算用）
	m_prevPos = m_pos;

	// 2. Step直後の最新の「確定」座標・回転をメンバに反映
	m_cPhysics->Sync(m_pos, m_rot);

	// 3. 倒れチェック（角度判定 + 落下・移動距離判定をStep直後の確定値で一括実行）
	if (!m_isFallen)
	{
		m_isFallen = CheckIsFallen();
	}

	// 4. 移動中かの判定（固定ステップ時間基準で判定）
	m_isMoving = CheckIsMoving();

	// 5. PostUpdate の予測位置の計算で使う物理状態を保存
	CachePhysicsState();

	// 6. 物理コンポーネントを経由し記録を登録
	m_cPhysics->RecordSnapshot();

	// 7. 強制終了時の倒れ判定用に現在倒れているかを追加で登録
	REPLAYCONTROL.RecordIsPinFallen(GetPinIndex(), m_isFallen);
}

void PinBase::PostUpdate()
{
	WatchDebugInfo();

	// 非活性、または物理ボディが無いときは処理しない
	if (!m_isActive || !HasValidBody()) return;

	// 描画の基準にする確定値（記録モード中は再生ステップのスナップショット、オフなら現在を参照）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;
	Math::Vector3 linearVel = m_cachedLinearVel;
	Math::Vector3 angularVel = m_cachedAngularVel;

	// 記録モード中はスナップショットを使う
	if (REPLAYCONTROL.IsRecordingMode() && m_cPhysics)
	{
		if (const BodySnapshot* snap = REPLAYCONTROL.GetSnapshotByBodyID(m_cPhysics->GetBodyID()))
		{
			drawPos = ToVec3(snap->m_pos);
			drawRot = Math::Quaternion(snap->m_rot.GetX(), snap->m_rot.GetY(), snap->m_rot.GetZ(), snap->m_rot.GetW());
			linearVel = ToVec3(snap->m_linearVel);
			angularVel = ToVec3(snap->m_angularVel);
		}
	}

	// Accumulate（端数時間）を使った未来の予想位置・回転の算出
	InterpolateTransform(drawPos, drawRot, linearVel, angularVel);

	// Matrix更新（描画用の drawPos / drawRot のみを使用）
	m_mWorld = Math::Matrix::CreateFromQuaternion(drawRot) * Math::Matrix::CreateTranslation(drawPos);
}

void PinBase::DrawLit()
{
	// 非活性状態、描画しない、またはモデルが無いならリターン
	if (!m_isActive || !m_isDraw || !m_model) return;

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

void PinBase::GenerateDepthMapFromLight()
{
	// 非活性状態、描画しない、またはモデルが無いならリターン
	if (!m_isActive || !m_isDraw || !m_model) return;

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

// ============================================================
// 召喚・リセット
// ============================================================

void PinBase::Spawn(const Math::Vector3& pos, const Math::Quaternion& rot, int index)
{
	// 既に活性化状態ならリターン
	if (m_isActive) return;

	// 1. 状態・速度のリセット
	Reset();

	// 2. 位置と回転の設定（物理への反映と非活性化は、JoltUpdate で行う）
	m_pos = pos;
	m_rot = rot;
	m_spawnPos = pos;
	m_prevPos = pos;
	m_isPlacementPending = true;
	m_isPhysicsActive = false;	// 反映されるまでは、予測位置の計算をしない

	// 3. 使用状態・判定・管理番号の設定
	m_isActive = true;
	m_isDraw = true;
	m_isCheckFallen = true;
	m_pinIndex = index;
}

void PinBase::Despawn()
{
	// もし非活性状態ならリターン
	if (!m_isActive) return;

	// 0. 一応当たらない位置に飛ばす（物理への反映と非活性化は、JoltUpdate で行う）
	m_pos = PinBaseConsts::InactivePinPos;
	m_isPlacementPending = true;
	m_isPhysicsActive = false;

	// 1. 念のためリセット
	Reset();

	// 2. 使用状態を非活性にする
	m_isActive = false;
	m_isDraw = false;

	// 3. 倒れ確認判定を一応オフに
	m_isCheckFallen = false;

	// 4. ピンの管理番号を無効値に
	m_pinIndex = -1;
}

void PinBase::Reset()
{
	// 物理（速度のゼロ化）は JoltUpdate で行う
	m_isVelocityResetPending = true;
	m_cachedLinearVel = Math::Vector3::Zero;
	m_cachedAngularVel = Math::Vector3::Zero;

	// 状態のリセット
	m_isFallen = false;
	m_isHit = false;
	m_isHitPending = false;
	m_pendingVelocity = JPH::Vec3::sZero();
	m_isMoving = false;
	m_prevPos = Math::Vector3::Zero;
}

// ============================================================
// 物理ボディの活性・非活性
// ============================================================

void PinBase::ActivateBody()
{
	if (!HasValidBody() || m_cPhysics->IsActive()) return;

	m_cPhysics->ActivateBody();
}

void PinBase::DeactivateBody()
{
	if (!HasValidBody() || !m_cPhysics->IsActive()) return;

	m_cPhysics->DeactivateBody();
}

void PinBase::ReleasePhysics()
{
	if (m_cPhysics)
	{
		m_cPhysics->DestroyBody();
	}
}
// ============================================================
// 位置・回転
// ============================================================

void PinBase::SetPos(const Math::Vector3& pos)
{
	// ゲーム内の変数を変更
	m_pos = pos;

	// Joltに反映
	if (m_cPhysics)
	{
		m_cPhysics->SetPosition(JPH::Vec3(pos.x, pos.y, pos.z));
	}
}

void PinBase::SetRot(const Math::Quaternion& rot)
{
	// ゲーム内の変数を変更
	m_rot = rot;

	// Joltに反映
	if (m_cPhysics)
	{
		m_cPhysics->SetRotation(JPH::Quat(rot.x, rot.y, rot.z, rot.w));
	}
}

// ============================================================
// 外部からの通知
// ============================================================

void PinBase::OnHit(JPH::Vec3 vel)
{
	// もう当たっているならリターン
	if (m_isHit) return;

	// 吹っ飛び待機
	m_isHitPending = true;
	m_isHit = true;
	m_pendingVelocity = vel * PinBaseConsts::OnHitVelocityMulti;

	THROW_LOG("  ONHIT pin=%d in=%.9g,%.9g,%.9g pending=%.9g,%.9g,%.9g", m_pinIndex,
		vel.GetX(), vel.GetY(), vel.GetZ(),
		m_pendingVelocity.GetX(), m_pendingVelocity.GetY(), m_pendingVelocity.GetZ());

	// エフェクト召喚位置の算出
	Math::Vector3 effectSpawnPos = m_pos;
	if (m_model)
	{
		if (const auto& node = m_model->FindNode("EffectSpawnPos"))
		{
			effectSpawnPos += node->m_worldTransform.Translation();
		}
	}

	const int randIdx = KdRandom::GetInt(1, PinBaseConsts::PinHitEffectScaleRandNum) - 1;
	const float effectScale = PinBaseConsts::PinHitEffectScaleMulti[randIdx];
	const float randRange = PinBaseConsts::PinHitEffectRandRot;
	const Math::Vector3 randRot(
		KdRandom::GetFloat(-randRange, randRange),
		KdRandom::GetFloat(-randRange, randRange),
		KdRandom::GetFloat(-randRange, randRange)
	);

	if (REPLAYCONTROL.IsRecordingMode())
	{
		REPLAYCONTROL.PushEvent([effectSpawnPos, randRot, effectScale]()
			{
				EFFECTMGR.SpawnEffect(effectSpawnPos, randRot, effectScale, EffectType::HitImpact);
				SOUNDMGR.Play(SoundType::SE_HitPin);
			});
	}
	else
	{
		EFFECTMGR.SpawnEffect(effectSpawnPos, randRot, effectScale, EffectType::HitImpact);
		SOUNDMGR.Play(SoundType::SE_HitPin);
	}
}

// ============================================================
// 初期化（派生クラス向け）
// ============================================================

void PinBase::SetupPin(const std::string& modelPath, const PinPhysicsParams& params, const JPH::BodyID& bodyID, const Math::Vector3& startPos, const Math::Quaternion& startRot)
{
	// モデル
	m_model = KdAssets::Instance().m_modeldatas.GetData(modelPath);

	// 物理Initに投げるパラメータ設定
	PhysicsInitData initData = {};
	initData.pos = startPos;
	initData.rot = startRot;
	initData.motionType = JPH::EMotionType::Dynamic;
	initData.motionQuality = JPH::EMotionQuality::LinearCast;
	initData.isStatic = false;
	initData.layer = Layers::BOWLINGPIN;
	initData.mass = params.mass;
	initData.friction = params.friction;
	initData.restitution = params.restitution;
	initData.linearDamping = params.linearDamping;
	initData.angularDamping = params.angularDamping;
	initData.userData = reinterpret_cast<JPH::uint64>(this);
	initData.bodyID = bodyID;

	// 物理ボディの生成（失敗した場合はボディが無効のまま。以降の処理は、ボディの有無を確認して弾く）
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->Init(modelPath, initData);

	// 最初は非活性
	PinBase::Init();
}

void PinBase::Init()
{
	// 最初は非活性
	m_isActive = false;
	DeactivateBody();
}

// ============================================================
// 物理（JoltUpdate / PostJoltUpdate から呼ぶ）
// ============================================================

void PinBase::ApplyPhysicsRequests()
{
	if (!m_cPhysics) return;

	// 1. 速度のゼロ化
	if (m_isVelocityResetPending)
	{
		m_isVelocityResetPending = false;
		m_cPhysics->SetLinearVelocity(JPH::Vec3::sZero());
		m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());
	}

	// 2. 位置・回転の反映と、ボディの非活性化
	if (m_isPlacementPending)
	{
		m_isPlacementPending = false;
		m_cPhysics->SetPositionAndRotation(JPH::Vec3(m_pos.x, m_pos.y, m_pos.z), JPH::Quat(m_rot.x, m_rot.y, m_rot.z, m_rot.w));
		DeactivateBody();
	}
}

void PinBase::CachePhysicsState()
{
	m_cachedLinearVel = ToVec3(m_cPhysics->GetLinearVelocity());
	m_cachedAngularVel = ToVec3(m_cPhysics->GetAngularVelocity());
	m_isPhysicsActive = m_cPhysics->IsActive();
}

bool PinBase::HasValidBody() const
{
	return m_cPhysics && !m_cPhysics->GetBodyID().IsInvalid();
}

// ============================================================
// 状態判定
// ============================================================

bool PinBase::CheckIsFallen() const
{
	// 既に倒れていると判定済みなら更新しない
	if (m_isFallen) return true;

	// 非アクティブ（画面上に存在しない等）なら判定しない
	if (!m_isActive) return false;

	// 倒れ確認を行わない場合もスキップ（現在の値を返す）
	if (!m_isCheckFallen) return m_isFallen;

	// 1. ピンの現在の回転から、ワールドでの「上方向ベクトル」を取得
	Math::Vector3 pinUp = Math::Vector3::Transform(Math::Vector3::Up, m_rot);
	pinUp.Normalize();

	// 2. ワールドの上方向との内積を計算し、一定以上傾いたら倒れたと判定
	if (pinUp.Dot(Math::Vector3::Up) < PinBaseConsts::FallenDotBorder)
	{
		return true;
	}

	// 3. 落下チェック
	if (m_pos.y < STAGEMGR.GetStageInfo()->m_fallOutLine)
	{
		return true;
	}

	// 4. 一定距離以上離れたら倒れた扱いにする
	if (Math::Vector3::Distance(m_pos, m_spawnPos) > PinBaseConsts::DistanceCountAsFallen)
	{
		return true;
	}

	// 上の条件を満たさなければ倒れていない
	return false;
}

bool PinBase::CheckIsMoving() const
{
	// 非アクティブ（画面上に存在しない等）なら判定しない
	if (!m_isActive) return false;

	// ボーダーを超えていたら動いていないと判定する
	if (m_pos.y > PinBaseConsts::InactivePosUpY || m_pos.y < PinBaseConsts::InactivePosDownY)
	{
		return false;
	}

	// 1物理ステップ前の確定位置との差分を固定ステップ時間で割る（FPS非依存）
	const float distancePerSecond = (m_pos - m_prevPos).Length() / PhysicsConsts::PhysicsStepRate;

	return distancePerSecond > PinBaseConsts::MovingDistanceBorder;
}

// ============================================================
// 描画用の更新（PostUpdate から呼ぶ）
// ============================================================

void PinBase::WatchDebugInfo() const
{
	KdDebugGUI::Instance().Watch(LogSheet::General, "PinID,IsFallen,IsMoving", "%d,%d,%d", m_pinIndex, m_isFallen, m_isMoving);

	if (!m_cPhysics) return;

	KdDebugGUI::Instance().Watch(LogSheet::Physics, "PinID,IsPhysicsActive", "%d,%d", m_pinIndex, m_cPhysics->IsActive());
}

void PinBase::InterpolateTransform(Math::Vector3& drawPos, Math::Quaternion& drawRot, const Math::Vector3& linearVel, const Math::Vector3& angularVel) const
{
	// エディットモード中や、Jolt上でボディがスリープ（静止）している場合は予測しない
	if (STAGEMGR.IsEditMode() || !m_isPhysicsActive) return;

	const float remainTime = SCENEMGR.GetPlayAccumulateTime();
	if (remainTime <= 0.0f) return;

	// --- 位置の予測 ---
	if (linearVel.LengthSquared() > PinBaseConsts::VelocityEpsilonSq)
	{
		drawPos += linearVel * remainTime;
	}

	// 吹っ飛んで空中に浮いている場合などのために重力を加算
	if (std::abs(linearVel.y) > PinBaseConsts::AirVelocityBorder)
	{
		const Math::Vector3 gravity = ToVec3(PHYSICSMGR.GetSystem().GetGravity());
		drawPos += 0.5f * gravity * (remainTime * remainTime);
	}

	// --- 回転の予測（ピンが倒れる・弾け飛ぶ回転を滑らかにする） ---
	const float angSpeed = angularVel.Length();
	if (angSpeed > PinBaseConsts::AngularEpsilon)
	{
		const Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(angularVel / angSpeed, angSpeed * remainTime);
		drawRot = drawRot * deltaRot;
		drawRot.Normalize();
	}
}