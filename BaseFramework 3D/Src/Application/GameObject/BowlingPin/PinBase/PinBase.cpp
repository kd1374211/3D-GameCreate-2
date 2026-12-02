#include "PinBase.h"
#include "../../../Scene/SceneManager.h"
#include "../../../StageManager/StageManager.h"
#include "../../Effect/EffectManager.h"
#include "../../../Sound/SoundManager.h"

void PinBase::JoltUpdate(float fixedDeltaTime)
{
	// 非活性状態ならリターン
	if (!m_isActive) return;

	if (STAGEMGR.IsEditMode())
	{
		// エディット中は物理ボディの位置を動かさず、
		// STAGEMGR からもらった Position / Rotation をそのまま維持する
		return;
	}

	// 吹っ飛び待機があるなら実行
	if (m_isHitPending)
	{
		// 待機力を強くして加える
		m_cPhysics->AddImpulse(m_pendingVelocity);

		// 次呼ばれないように
		m_isHitPending = false;
	}
}

void PinBase::PostJoltUpdate()
{
	// 非活性状態ならリターン
	if (!m_isActive) return;
	// エディットモード中もリターン
	if (STAGEMGR.IsEditMode())return;
	// 物理コンポーネントおよび BodyID の生存確認
	if (!m_cPhysics || m_cPhysics->GetBodyID().IsInvalid()) return;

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
}

void PinBase::PostUpdate()
{
	// DEBUG 
	KdDebugGUI::Instance().Watch(LogSheet::General, "PinID,IsFallen,IsMoving", "%d,%d,%d", m_pinIndex, m_isFallen, m_isMoving);
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "PinID,IsPhysicsActive", "%d,%d", m_pinIndex, PHYSICSMGR.GetBodyInterface().IsActive(m_cPhysics->GetBodyID()));

	// 非活性状態ならリターン
	if (!m_isActive) return;

	// 物理コンポーネントおよび BodyID の生存確認
	if (!m_cPhysics || m_cPhysics->GetBodyID().IsInvalid()) return;

	// 描画用の基準座標・回転（m_pos / m_rot は PostJoltUpdate() の確定値のまま保持）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;

	// Accumulate（端数時間）を使った未来の予想位置・回転の算出
	// ※エディットモード中や、Jolt上でボディがスリープ（静止）している場合は予測しない
	if (!STAGEMGR.IsEditMode() && PHYSICSMGR.GetBodyInterface().IsActive(m_cPhysics->GetBodyID()))
	{
		float remainTime = SCENEMGR.GetAccumulateTime();

		if (remainTime > 0.0f)
		{
			// --- 位置の予測 ---
			JPH::Vec3 joltVel = m_cPhysics->GetLinearVelocity();
			Math::Vector3 vel(joltVel.GetX(), joltVel.GetY(), joltVel.GetZ());

			if (vel.LengthSquared() > 1e-6f)
			{
				drawPos += vel * remainTime;
			}

			// 吹っ飛んで空中に浮いている場合などのために重力を加算
			if (std::abs(vel.y) > 0.01f)
			{
				JPH::Vec3 gravity = PHYSICSMGR.GetSystem().GetGravity();
				Math::Vector3 gravVec(gravity.GetX(), gravity.GetY(), gravity.GetZ());
				drawPos += 0.5f * gravVec * (remainTime * remainTime);
			}

			// --- 回転の予測（ピンが倒れる・弾け飛ぶ回転を滑らかにする） ---
			JPH::Vec3 joltAngVel = m_cPhysics->GetAngularVelocity();
			Math::Vector3 angVel(joltAngVel.GetX(), joltAngVel.GetY(), joltAngVel.GetZ());
			float angSpeed = angVel.Length();

			if (angSpeed > 1e-5f)
			{
				Math::Vector3 axis = angVel / angSpeed;
				float angle = angSpeed * remainTime;
				Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(axis, angle);
				drawRot = m_rot * deltaRot;
				drawRot.Normalize();
			}
		}
	}

	// Matrix更新（描画用の drawPos / drawRot のみを使用）
	Math::Matrix trans = Math::Matrix::CreateTranslation(drawPos);
	Math::Matrix rotMat = Math::Matrix::CreateFromQuaternion(drawRot);
	m_mWorld = rotMat * trans;
}

void PinBase::DrawLit()
{
	// 非活性状態ならリターン
	if (!m_isActive) return;
	// 描画しないならリターン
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

void PinBase::GenerateDepthMapFromLight()
{
	// 非活性状態ならリターン
	if (!m_isActive) return;
	// 描画しないならリターン
	if (!m_isDraw) return;

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

void PinBase::ActivateBody()
{
	if (!m_cPhysics || m_cPhysics->GetBodyID().IsInvalid()||m_cPhysics->IsActive()) return;
	m_cPhysics->ActivateBody();
}

void PinBase::DeactivateBody()
{
	if (!m_cPhysics || m_cPhysics->GetBodyID().IsInvalid() || !m_cPhysics->IsActive()) return;
	m_cPhysics->DeactivateBody();
}

void PinBase::Reset()
{
	// 物理コンポーネントのリセット
	if (m_cPhysics)
	{
		m_cPhysics->SetLinearVelocity(JPH::Vec3::sZero());
		m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());
	}

	// 状態のリセット
	m_isFallen = false;
	m_isHit = false;
	m_isHitPending = false;
	m_pendingVelocity = JPH::Vec3::sZero();
	m_isMoving = false;
	m_prevPos = Math::Vector3::Zero;
}

void PinBase::Spawn(Math::Vector3 pos, Math::Quaternion rot, int index)
{
	// 既に活性化状態ならリターン
	if (m_isActive) return;

	// 1. 状態・速度のリセット
	Reset();

	// 2. 位置と回転の設定
	SetPos(pos);
	SetRot(rot);
	m_spawnPos = pos;
	m_prevPos = pos;

	// 3. 物理ボディを非活性化
	DeactivateBody();

	// 4. 使用状態・判定・管理番号の設定
	m_isActive = true;
	m_isDraw = true;
	m_isCheckFallen = true;
	m_pinIndex = index;
}

void PinBase::Despawn()
{
	// もし非活性状態ならリターン
	if (!m_isActive)return;

	// 0.一応当たらない位置に飛ばす
	SetPos(PinBaseConsts::InactivePinPos);

	// 1.念のためリセット
	Reset();

	// 2.使用状態を非活性にする
	m_isActive = false;
	m_isDraw = false;
	DeactivateBody();

	// 3.倒れ確認判定を一応オフに
	m_isCheckFallen = false;

	// 4.ピンの管理番号を無効値に
	m_pinIndex = -1;
}

void PinBase::SetPos(const Math::Vector3 pos)
{
	// ゲーム内の変数を変更
	m_pos = pos;

	// Joltに反映
	m_cPhysics->SetPosition(JPH::Vec3(pos.x, pos.y, pos.z));
}

void PinBase::SetRot(const Math::Quaternion rot)
{
	// ゲーム内の変数を変更
	m_rot = rot;

	// Joltに反映
	m_cPhysics->SetRotation(JPH::Quat(rot.x, rot.y, rot.z, rot.w));
}

void PinBase::OnHit(JPH::Vec3 vel)
{
	// もう当たっているならリターン
	if (m_isHit)return;

	// 吹っ飛び待機
	m_isHitPending = true;
	m_isHit = true;
	m_pendingVelocity = vel * PinBaseConsts::OnHitVelocityMulti;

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
	const Math::Vector3 randRot(
		KdRandom::GetFloat(-0.6f, 0.6f),
		KdRandom::GetFloat(-0.6f, 0.6f),
		KdRandom::GetFloat(-0.6f, 0.6f)
	);

	EFFECTMGR.SpawnEffect(effectSpawnPos, randRot, PinBaseConsts::PinHitEffectScaleMulti[randIdx], EffectType::HitImpact);
	SOUNDMGR.Play(SoundType::SE_HitPin);
}

void PinBase::Init()
{
	// 最初は非活性
	m_isActive = false;
	DeactivateBody();
}

bool PinBase::CheckIsFallen()const
{
	// 既に倒れていると判定済みなら更新しない
	if (m_isFallen) return true;

	// 非アクティブ（画面上に存在しない等）なら判定しない
	if (!m_isActive) return false;

	// 倒れ確認を行わない場合もスキップ(現在の値を返す)
	if (!m_isCheckFallen) return m_isFallen;

	// 1. ピンの現在の回転（Quaternion）からワールドでの「上方向ベクトル」を取得
	// ※お使いの Math クラス（DirectXMath等）に合わせてベクトル変換を行ってください
	Math::Vector3 pinUp = Math::Vector3::Transform(Math::Vector3(0.0f, 1.0f, 0.0f), m_rot);
	pinUp.Normalize();

	// ワールドの垂直上方向
	Math::Vector3 worldUp(0.0f, 1.0f, 0.0f);

	// 2. ピンの上方向とワールドの上方向の内積を計算
	float dot = pinUp.Dot(worldUp);

	// 3. 傾き角度が約45度以上（cos(45°) ≒ 0.707）傾いたら倒れたと判定
	const float fallenThreshold = 0.707f;

	if (dot < fallenThreshold)
	{
		return true;
	}

	// 落下チェック
	if (m_pos.y < STAGEMGR.GetStageInfo()->m_fallOutLine)
	{
		return true;
	}

	// 一定距離以上離れたら倒れた扱いにする
	if (Math::Vector3::Distance(m_pos, m_spawnPos) > PinBaseConsts::DistanceCountAsFallen)
	{
		return true;
	}

	// 4. 上の条件を満たさなければ倒れていない
	return false;
}

bool PinBase::CheckIsMoving()const
{
	// 非アクティブ（画面上に存在しない等）なら判定しない
	if (!m_isActive) return false;

	// ボーダーを超えていたら動いていないと判定する
	if (m_pos.y > PinBaseConsts::InactivePosUpY || m_pos.y < PinBaseConsts::InactivePosDownY)
	{
		return false;
	}

	// 1物理ステップ前の確定位置との差分を固定ステップ時間で割る（FPS非依存）
	Math::Vector3 deltaPos = m_pos - m_prevPos;
	float distancePerSecond = deltaPos.Length() / PhysicsConsts::PhysicsStepRate;

	if (distancePerSecond > PinBaseConsts::MovingDistanceBorder)
	{
		return true;
	}

	return false;
}
