#include "SpeedParticle.h"
#include "../../../Scene/SceneManager.h"

void SpeedParticle::Update()
{
	// 本体のUpdateを呼ぶ
	EffectBase::Update();

	// gdt取得
	float gameDt = SCENEMGR.GetDeltaGameTime();

	// 上昇
	m_pos.y += SpeedParticleConsts::MoveSpeedY * gameDt;

	// アルファ減少
	m_alpha += gameDt * SpeedParticleConsts::AlphaChangeSpeed;
	// 完全に消えたら削除
	if (m_alpha < 0.0f)SetExpire();
}

void SpeedParticle::PreDraw()
{
	// マトリックス設定
	Math::Matrix trans = Math::Matrix::CreateTranslation(m_pos);
	Math::Matrix rotat = Math::Matrix::CreateFromYawPitchRoll(GetAllRotationToCamera() + m_rot);
	Math::Matrix scale = Math::Matrix::CreateScale(m_data.m_scale);
	m_mWorld = scale * rotat * trans;
}

void SpeedParticle::DrawEffect()
{
	// 消滅済みか
	if (m_isExpired)return;

	// Rect合わせ
	SetUVRect();

	// 深度情報が切り替えられたか
	bool isDSSChanged = false;

	// Z描画計算無効化
	if (m_alpha < 0.9f)
	{
		KdShaderManager::Instance().ChangeDepthStencilState(KdDepthStencilState::ZWriteDisable);
		isDSSChanged = true;
	}

	KdShaderManager::Instance().m_StandardShader.DrawPolygon(*m_data.m_polygon, m_mWorld, Math::Color(1.0f, 1.0f, 1.0f, m_alpha));

	// 切り替えられていたら戻す
	if (isDSSChanged)
	{
		KdShaderManager::Instance().UndoDepthStencilState();
	}
}

void SpeedParticle::Init()
{
	// マネージャー経由でデータ取得
	m_data = EFFECTMGR.GetEffectData(EffectType::SpeedParticle);

	// 本体のInitを呼ぶ
	EffectBase::Init();
}
