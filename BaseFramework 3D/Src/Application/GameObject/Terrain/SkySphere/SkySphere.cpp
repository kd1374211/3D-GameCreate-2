#include "SkySphere.h"

// シーン
#include "../../../Scene/SceneManager.h"

SkySphere::SkySphere(const std::string& modelPath)
{
	m_model = KdAssets::Instance().m_modeldatas.GetData(modelPath);
}

void SkySphere::Update()
{
	// 回転し続ける（ゲームdtで進める）
	m_angleDeg += SkySphereConsts::RotationSpeed * SCENEMGR.GetDeltaGameTime();

	if (m_angleDeg >= 360.0f)
	{
		m_angleDeg -= 360.0f;
	}

	// 行列更新
	m_mWorld = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(m_angleDeg));
}

void SkySphere::DrawUnLit()
{
	// モデルが読めなかった場合は描画しない
	if (!m_model) return;

	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}