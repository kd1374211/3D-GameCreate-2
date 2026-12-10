#include "RotatingTerrain.h"

// 定数
#include "../../../../Const/Function.h"

// ステージ
#include "../../../../StageManager/StageManager.h"

RotatingTerrain::RotatingTerrain(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& sca, const RotatingParams& param, int poolIndex)
{
	// モデルと物理ボディ（固定の BodyID）を作り、カメラ（見下ろしカメラ含む）に登録する
	SetupKinematicTerrain(param.m_modelPath, pos, ConvertEulerVec3ToQuat(rot), sca,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kGimmickBeginIndex + poolIndex), param.m_rotPivotPosOfs);

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Gimmick" + std::to_string(poolIndex));

	// 回転を加える
	m_cPhysics->SetAngularVelocity(JPH::Vec3(0, DirectX::XMConvertToRadians(param.m_rotateSpeed), 0));

	// 回転軸のワールド座標（座標 + モデルの中心 + 回転軸のオフセット）と、エディター用の回転軸ドット
	m_rotatePivotPos = pos + GetModelCenterPos() + param.m_rotPivotPosOfs;
	m_rotatePivotDotModel = KdAssets::Instance().m_modeldatas.GetData(TerrainBaseConsts::WayPointDotModelPath);

	// 回転モードを取得
	m_isBounceMode = param.m_rotateMode == RotatingParams::RotateMode::Bounce;

	// バウンスなら追加情報を取得
	if (m_isBounceMode)
	{
		if (std::fabs(param.m_bounceDeg) < RotatingTerrainConsts::MinBounceDeg)
		{
			// バウンド角度が0度なら、動かさない（0除算を避ける）
			m_isBounceMode = false;
			m_cPhysics->SetAngularVelocity(JPH::Vec3::sZero());
		}
		else
		{
			// バウンド角度取得
			m_bounceDeg = param.m_bounceDeg;

			// プログレスの進行スピードを計算
			m_progSpeed = param.m_rotateSpeed / m_bounceDeg;

			// rotateSpeedが-なら反転
			if (param.m_rotateSpeed < 0.0f)
			{
				m_bounceDeg *= -1.0f;
				m_progSpeed *= -1.0f;
			}
		}
	}
}

// ============================================================
// 基本サイクル
// ============================================================

void RotatingTerrain::JoltUpdate(float fixedDeltaTime)
{
	// 円モードならスキップ
	if (!m_isBounceMode) return;

	// 進行前のプログレスを保持
	const float prevProg = m_bounceProg;

	// プログレス進行
	m_bounceProg += fixedDeltaTime * m_progSpeed * m_progSpeedMulti;

	// 1.0を超えている・0.0を下回っている分プログレスを折り返す
	while (m_bounceProg > 1.0f || m_bounceProg < 0.0f)
	{
		// 超過分を確認
		const float overRotate = IsReverse() ? std::fabs(m_bounceProg) : (m_bounceProg - 1.0f);

		// プログレス進行を反転
		ProgReverse();

		// 超過分を折り返し
		m_bounceProg += overRotate * m_progSpeedMulti;
	}

	// 現在の回転との差を確認して回転速度を設定
	m_cPhysics->SetAngularVelocity(JPH::Vec3(0, DirectX::XMConvertToRadians((m_bounceDeg * (m_bounceProg - prevProg)) / fixedDeltaTime), 0));
}

void RotatingTerrain::PostJoltUpdate()
{
	// エディターの停止中ならリターン（裏シミュレーション用は、停止の影響を受けずに同期する）
	if (!IsSimulation() && STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) return;

	// Step直後の確定座標・回転と、補間に使う角速度を保存
	SyncFromPhysics();
}

void RotatingTerrain::PostUpdate()
{
	// 裏シミュレーション用なら描画行列を作らない
	if (IsSimulation()) return;

	// 停止中ならリターン
	if (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) return;

	// 端数時間ぶん、回転軸まわりに補間した描画用のワールド行列を作る
	UpdateDrawMatrix(m_rotatePivotPos);
}

void RotatingTerrain::DrawUnLit()
{
	// デバッグ中でないなら描画しない
	if (!STAGEMGR.IsEditMode()) return;

	// 裏シミュレーション用や、モデル未生成なら描画しない
	if (IsSimulation() || !m_rotatePivotDotModel) return;

	// 回転軸に点オブジェクトを配置
	const Math::Matrix pivotDotWorld = Math::Matrix::CreateTranslation(m_rotatePivotPos);
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_rotatePivotDotModel, pivotDotWorld);
}

// ============================================================
// 裏シミュレーション
// ============================================================

std::shared_ptr<TerrainBase> RotatingTerrain::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<RotatingTerrain>(new RotatingTerrain());
	clone->CopyBaseSimulationData(*this, simWorld);

	// 回転挙動に関係するパラメータ・現在進捗をすべてコピー
	// （通常円回転の角速度は InitCopyFromMainWorld 内で AngularVelocity として引き継がれる）
	clone->m_isBounceMode = m_isBounceMode;
	clone->m_bounceProg = m_bounceProg;
	clone->m_progSpeed = m_progSpeed;
	clone->m_progSpeedMulti = m_progSpeedMulti;
	clone->m_bounceDeg = m_bounceDeg;

	return clone;
}