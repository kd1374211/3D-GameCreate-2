#include "FinishArea.h"

// 定数
#include "../../../../Const/Function.h"

// ステージ・シーン
#include "../../../../StageManager/StageManager.h"
#include "../../../../Scene/SceneManager.h"

FinishArea::FinishArea(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& size, int poolIndex)
{
	// センサーの箱ボディ（固定の BodyID）を作り、座標・スケール・ワールド行列を設定する
	SetupSensorArea(pos, ConvertEulerVec3ToQuat(rot), size, Layers::FINISHAREA,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kGimmickBeginIndex + poolIndex));

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Gimmick" + std::to_string(poolIndex));

	// トレイルの用意
	SetupTrail();
}

// ============================================================
// 基本サイクル
// ============================================================

void FinishArea::Update()
{
	// 裏シミュレーション用なら動かさない
	if (IsSimulation()) return;

	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 移動進捗追加
	m_moveProgress += FinishAreaConsts::TrailMoveSpeed * gameDt / m_lineLength;

	// ループ用
	if (m_moveProgress >= 1.0f) m_moveProgress -= 1.0f;
}

void FinishArea::DrawUnLit()
{
	// デバッグ中でないなら描画しない
	if (!STAGEMGR.IsEditMode()) return;

	// 裏シミュレーション用や、ポリゴン未生成なら描画しない
	if (IsSimulation() || !m_polygon) return;

	// 初期位置
	const float trailStart = CalcTrailStart();

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "FinAreaTrailStart", "%.2f", trailStart);

	// 画像UV縦
	Math::Vector2 totalTexSize = Math::Vector2(m_lineLength, m_scale.y) / FinishAreaConsts::TexLoopSize;
	totalTexSize *= FinishAreaConsts::GoalLineTexSize;

	// rectスタート地点
	Math::Vector2 uvRect = Math::Vector2(totalTexSize.x * (1.0f - trailStart), 0.0f);

	// 4面を順に描画
	for (int i = 0; i < FinishAreaConsts::TrailCPCount; i++)
	{
		// ループ用（整数部をテクスチャサイズで折り返し、小数部は残す）
		const float fraction = uvRect.x - static_cast<int>(uvRect.x);
		uvRect.x = static_cast<float>(static_cast<int>(uvRect.x) % static_cast<int>(FinishAreaConsts::GoalLineTexSize));
		uvRect.x += fraction;

		// 画像Rect
		const Math::Rectangle rec = Math::Rectangle(uvRect.x, uvRect.y, static_cast<long>(totalTexSize.x * m_trailFaceProgress[i]), totalTexSize.y);
		m_polygon->SetUVRect(rec);

		// 描画(Wrapバージョン使用)
		KdShaderManager::Instance().m_StandardShader.DrawWrapPolygon(*m_polygon, m_trailFaceMat[i]);

		// rectスタートを進める
		uvRect += Math::Vector2(totalTexSize.x * m_trailFaceProgress[i], 0.0f);
	}
}

// ============================================================
// 初期化
// ============================================================

void FinishArea::SetupTrail()
{
	// トレイルポリゴン
	m_polygon = std::make_shared<KdSquarePolygon>();
	m_polygon->SetMaterial(FinishAreaConsts::GoalLineTexPath);

	// 移動チェックポイント設定（四隅）
	const float halfX = m_scale.x / 2.0f;
	const float halfZ = m_scale.z / 2.0f;
	m_trailCheckPoint[0] = Math::Vector3(m_pos.x + halfX, m_pos.y, m_pos.z + halfZ);
	m_trailCheckPoint[1] = Math::Vector3(m_pos.x - halfX, m_pos.y, m_pos.z + halfZ);
	m_trailCheckPoint[2] = Math::Vector3(m_pos.x - halfX, m_pos.y, m_pos.z - halfZ);
	m_trailCheckPoint[3] = Math::Vector3(m_pos.x + halfX, m_pos.y, m_pos.z - halfZ);
	m_lineLength = m_scale.x * 2 + m_scale.z * 2;

	// 各面の行列（面ごとに X と Z のスケールを入れ替える）
	Math::Vector3 faceScale = m_scale;
	for (int i = 0; i < FinishAreaConsts::TrailCPCount; i++)
	{
		const int nextIndex = (i + 1) % FinishAreaConsts::TrailCPCount;
		const float length = Math::Vector3::Distance(m_trailCheckPoint[i], m_trailCheckPoint[nextIndex]);

		const Math::Matrix trans = Math::Matrix::CreateTranslation((m_trailCheckPoint[i] + m_trailCheckPoint[nextIndex]) / 2.0f);
		const Math::Matrix rotat = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(i * -90.0f));
		const Math::Matrix scale = Math::Matrix::CreateScale(faceScale);
		m_trailFaceMat[i] = scale * rotat * trans;

		// 次の面のために X と Z を入れ替え
		std::swap(faceScale.x, faceScale.z);

		m_trailFaceProgress[i] = length / m_lineLength;
	}
}

// ============================================================
// トレイルの計算
// ============================================================

float FinishArea::CalcTrailStart() const
{
	// トレイルスタート位置生成
	const float totalMoveDist = m_moveProgress * m_lineLength;
	float currentMoveDist = 0.0f;
	float currentMoveProg = 0.0f;

	for (int i = 0; i < FinishAreaConsts::TrailCPCount; i++)
	{
		const Math::Vector3& lastPoint = m_trailCheckPoint[i];
		const Math::Vector3& nextPoint = m_trailCheckPoint[(i + 1) % FinishAreaConsts::TrailCPCount];

		// 次への移動距離を求める
		const float nextPointDist = (lastPoint - nextPoint).Length();

		// 総移動距離が次のCPとの間にあるか
		if (totalMoveDist < currentMoveDist + nextPointDist)
		{
			// あれば現在の点から総移動距離-この点までの移動距離の位置に基準点を作成
			const float moveDistLeft = totalMoveDist - currentMoveDist;
			return currentMoveProg + moveDistLeft / nextPointDist * m_trailFaceProgress[i];
		}

		// 無ければ次の点に
		currentMoveDist += nextPointDist;
		currentMoveProg += m_trailFaceProgress[i];
	}

	// 誤差でどの区間にも入らなかった場合は、1周したとみなして先頭に戻す
	return 0.0f;
}

// ============================================================
// 裏シミュレーション
// ============================================================

std::shared_ptr<TerrainBase> FinishArea::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<FinishArea>(new FinishArea());
	clone->CopyBaseSimulationData(*this, simWorld);
	return clone;
}