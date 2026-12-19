#include "ConfettiSpawner.h"

ConfettiSpawner::ConfettiSpawner()
{
	m_squareTex = SceneUIHelper::LoadTex(ConfettiSpawnerConsts::SquareTexPath);
}

// ============================================================
// 基本サイクル
// ============================================================

void ConfettiSpawner::Update(float dt)
{
	// 召喚中なら、確率で召喚（フレームごとの確率）
	if (m_isSpawning && KdRandom::GetInt(1, ConfettiSpawnerConsts::ConfettiSpawnChance) == 1)
	{
		SpawnConfetti();
	}

	// 各紙吹雪の更新
	for (Confetti& confetti : m_confettiList)
	{
		// 移動
		confetti.m_pos += confetti.m_moveDir * confetti.m_fallSpeed * dt;

		// 回転
		confetti.m_angleDeg += confetti.m_rotateSpeed * dt;
		if (confetti.m_angleDeg >= 360.0f) confetti.m_angleDeg -= 360.0f;
	}

	// 画面外に出たものは消去
	std::erase_if(m_confettiList, [](const Confetti& confetti)
		{
			return std::fabs(confetti.m_pos.x) >= ConfettiSpawnerConsts::ExpirePosX
				|| std::fabs(confetti.m_pos.y) >= ConfettiSpawnerConsts::ExpirePosY;
		});

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "ConfettiCnt", "%d", static_cast<int>(m_confettiList.size()));
}

void ConfettiSpawner::DrawSprite()
{
	// 紙吹雪が無いなら描画しない
	if (m_confettiList.empty()) return;

	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// キャンバスに、各紙吹雪を描画
	m_canvas.Begin();
	{
		for (const Confetti& confetti : m_confettiList)
		{
			const Math::Matrix scale = Math::Matrix::CreateScale(confetti.m_scale);
			const Math::Matrix rotat = Math::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(confetti.m_angleDeg));
			const Math::Matrix trans = Math::Matrix::CreateTranslation(confetti.m_pos);
			Math::Color color = confetti.m_color;

			spriteShader.SetMatrix(scale * rotat * trans);
			spriteShader.DrawTex(m_squareTex, 0, 0, nullptr, &color);
		}

		spriteShader.SetMatrix(Math::Matrix::Identity);
	}
	m_canvas.End();

	// キャンバスを画面に描画
	spriteShader.DrawTex(m_canvas.GetTex(), 0, 0);
}

// ============================================================
// 操作
// ============================================================

void ConfettiSpawner::StartSpawn()
{
	m_isSpawning = true;
}

void ConfettiSpawner::StopAndClear()
{
	m_isSpawning = false;
	m_confettiList.clear();
}

// ============================================================
// 召喚
// ============================================================

void ConfettiSpawner::SpawnConfetti()
{
	Confetti confetti = {};

	// ランダムにサイズ、初期位置(X)、落下速度、落下方向、回転速度をセット
	confetti.m_scale = KdRandom::GetFloat(ConfettiSpawnerConsts::ScaleMin, ConfettiSpawnerConsts::ScaleMax);
	confetti.m_pos.x = KdRandom::GetFloat(ConfettiSpawnerConsts::PosXMin, ConfettiSpawnerConsts::PosXMax);
	confetti.m_pos.y = ConfettiSpawnerConsts::StartPosY;
	confetti.m_fallSpeed = KdRandom::GetFloat(ConfettiSpawnerConsts::MoveSpeedMin, ConfettiSpawnerConsts::MoveSpeedMax);
	const float fallDir = KdRandom::GetFloat(ConfettiSpawnerConsts::MoveDirMin, ConfettiSpawnerConsts::MoveDirMax);
	confetti.m_rotateSpeed = KdRandom::GetFloat(ConfettiSpawnerConsts::RotateSpeedMin, ConfettiSpawnerConsts::RotateSpeedMax);

	// 落下方向（0度を真下として、Z軸まわりに回した向き）
	const Math::Matrix rot = Math::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(fallDir));
	confetti.m_moveDir = Math::Vector3::TransformNormal(Math::Vector3(0.0f, -1.0f, 0.0f), rot);
	confetti.m_moveDir.Normalize();

	// 色は合計値が少なくとも１を超えるように
	float r = KdRandom::GetFloat(0.0f, 1.0f);
	float g = KdRandom::GetFloat(0.0f, 1.0f);
	float b = KdRandom::GetFloat(0.0f, 1.0f);
	const float colorValueTotal = r + g + b;

	// 足りなかったら
	if (colorValueTotal <= ConfettiSpawnerConsts::ColorTotalValueMin)
	{
		// 足りない量を、RGBのどれかに分配
		const float needVal = ConfettiSpawnerConsts::ColorTotalValueMin - colorValueTotal;

		switch (KdRandom::GetInt(1, 3))
		{
		case 1:
			r += needVal;
			break;
		case 2:
			g += needVal;
			break;
		case 3:
			b += needVal;
			break;
		}
	}

	// 色に格納
	confetti.m_color = Math::Color(r, g, b, 1.0f);

	// リストに追加
	m_confettiList.push_back(confetti);
}