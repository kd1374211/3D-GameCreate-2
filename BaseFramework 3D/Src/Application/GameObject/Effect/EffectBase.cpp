#include "EffectBase.h"

// シーン・カメラ
#include "../../Scene/SceneManager.h"
#include "../Camera/CameraManager.h"
#include "../Camera/CameraBase.h"

EffectBase::EffectBase(EffectType type)
	: m_data(EFFECTMGR.GetEffectData(type))
{}

// ============================================================
// 基本サイクル
// ============================================================

void EffectBase::Update()
{
	// GameDt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// アニメーションを進める
	m_animCnt += m_data.m_animSpeed * gameDt;

	// ループ確認
	if (m_animCnt >= m_data.m_animMax)
	{
		if (m_data.m_isLoop)
		{
			m_animCnt -= m_data.m_animMax;
		}
		else
		{
			// ループしないなら消滅
			SetExpire();
		}
	}
}

void EffectBase::PreDraw()
{
	// 消滅済みならストップ
	if (m_isExpired) return;

	// マトリックス設定（カメラを向く場合は、カメラの向きを足す）
	const Math::Vector3 rot = m_isBillboard ? GetAllRotationToCamera() + m_rot : m_rot;
	const Math::Matrix scale = Math::Matrix::CreateScale(m_data.m_scale * m_scaleMulti);
	const Math::Matrix rotat = Math::Matrix::CreateFromYawPitchRoll(rot);
	const Math::Matrix trans = Math::Matrix::CreateTranslation(m_pos);
	m_mWorld = scale * rotat * trans;
}

void EffectBase::DrawEffect()
{
	// 消滅済みならストップ
	if (m_isExpired) return;

	// Rect合わせ
	SetUVRect();

	// 描画
	DrawPolygonEffect(kWhiteColor, false);
}

// ============================================================
// 派生クラス向け
// ============================================================

void EffectBase::SetUVRect()
{
	// Rectを合わせる
	m_data.m_polygon->SetUVRect(static_cast<int>(m_animCnt));
}

Math::Vector3 EffectBase::GetAllRotationToCamera() const
{
	Math::Vector3 rot = Math::Vector3(0.0f, 0.0f, 1.0f);

	// 現在アクティブなカメラを取得
	if (const auto camera = CAMERAMGR.GetActiveCamera().lock())
	{
		// カメラの方向に向くようにする
		rot = camera->GetRotationMatrix().ToEuler();
	}

	return rot;
}

void EffectBase::DrawPolygonEffect(const Math::Color& color, bool isZWriteOff)
{
	// Z描画計算無効化
	if (isZWriteOff)
	{
		KdShaderManager::Instance().ChangeDepthStencilState(KdDepthStencilState::ZWriteDisable);
	}

	KdShaderManager::Instance().m_StandardShader.DrawPolygon(*m_data.m_polygon, m_mWorld, color);

	// 切り替えていたら戻す
	if (isZWriteOff)
	{
		KdShaderManager::Instance().UndoDepthStencilState();
	}
}