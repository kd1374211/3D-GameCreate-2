#include "MovingTerrain.h"

// 定数
#include "../../../../Const/Function.h"

// リプレイ
#include "../../../../Physics/PhysicsReplay/PhysicsReplayController.h"

// ステージ
#include "../../../../StageManager/StageManager.h"

MovingTerrain::MovingTerrain(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& sca, const MovingParams& param, int poolIndex)
{
	// モデルと物理ボディ（固定の BodyID）を作り、カメラ（見下ろしカメラ含む）に登録する
	SetupKinematicTerrain(param.m_modelPath, pos, ConvertEulerVec3ToQuat(rot), sca,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::GimmickBeginIndex + poolIndex));

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Gimmick" + std::to_string(poolIndex));

	// 強制終了時の復元用関数をリプレイコレクターに登録
	if (m_cPhysics && !m_cPhysics->GetBodyID().IsInvalid())
	{
		REPLAYCONTROL.RegisterRestoreCallback(m_cPhysics->GetBodyID(),
			[this](const BodySnapshot& snapshot)
			{
				RestoreFromSnapshot(snapshot);
			});
	}

	// 移動パラメータ
	m_param = param;

	// デバッグ用ウェイポイントドット
	m_wayPointDotModel = KdAssets::Instance().m_modeldatas.GetData(TerrainBaseConsts::WayPointDotModelPath);
	m_modelCenterPos = GetModelCenterPos();

	// 中継地点の合成（スタート → 中継点 → ゴール）
	m_combinedWayPoints.push_back(param.m_startPos);
	for (const auto& point : param.m_waypoints)
	{
		m_combinedWayPoints.push_back(point);
	}
	m_combinedWayPoints.push_back(param.m_goalPos);

	// 中継点関連の値を設定
	m_totalStopPoint = static_cast<int>(m_combinedWayPoints.size());
	m_currentPointIndex = 0;
	m_distToNextPoint = CalcDistToNextPoint(m_currentPointIndex);

	// 全体の時間を計算
	CalcTotalCycleTime();
}

// ============================================================
// 基本サイクル
// ============================================================

void MovingTerrain::JoltUpdate(float fixedDeltaTime)
{
	// 合計サイクル時間が極端に短ければ実行しない
	if (m_totalCycleTime < MovingTerrainConsts::MinCycleTime)
	{
		m_cPhysics->SetLinearVelocity(JPH::RVec3::sZero());
		return;
	}

	// 進行時間を保持
	float advanceTime = fixedDeltaTime;

	// 合計サイクル時間を超えている分は無駄なので破棄
	while (advanceTime > m_totalCycleTime) advanceTime -= m_totalCycleTime;

	// このフレームの最終目標地点（初期値は現在の物理位置）
	const JPH::RVec3 currentPos = m_cPhysics->GetPosition();
	const Math::Vector3 currentPosVec3(currentPos.GetX(), currentPos.GetY(), currentPos.GetZ());
	Math::Vector3 finalTargetPos = currentPosVec3;

	// 残り時間がある限りループ
	while (advanceTime > MovingTerrainConsts::TimeEpsilon)
	{
		// -------------------------------------------------
		// 待機時間中の処理
		// -------------------------------------------------
		if (m_isWait)
		{
			const float useTime = std::min(advanceTime, m_waitTime);
			advanceTime -= useTime;
			m_waitTime -= useTime;

			if (m_waitTime <= 0.0f)
			{
				// 待機終了：次の区間の準備をしてループ継続（残り時間で移動開始）
				UpdatePoints();
				m_isWait = false;
			}
			// 待機中は目標地点を変えない（現在の停止位置を維持）
			continue;
		}

		// -------------------------------------------------
		// 移動処理
		// -------------------------------------------------
		// 距離が短すぎる場合は即座にゴールとする
		if (m_distToNextPoint <= MovingTerrainConsts::DistEpsilon)
		{
			m_progress = 0.0f;
			m_isWait = true;
			m_waitTime = m_param.m_stopTime;
			continue;
		}

		// 1. 次の点までの残り時間を計算
		const float timeToNextPoint = (1.0f - m_progress) * m_distToNextPoint / m_param.m_speed;

		// 最大 advanceTime 分の時間を進める
		const float useTime = std::min(advanceTime, timeToNextPoint);
		m_progress += (m_param.m_speed * useTime) / m_distToNextPoint;
		advanceTime -= useTime;

		// 誤差で 1.0f をわずかに超えた場合や、残り時間がほぼ0なら到達とみなす
		const bool reachedGoal = (m_progress >= 1.0f - MovingTerrainConsts::ProgressEpsilon);
		if (reachedGoal)
		{
			m_progress = 1.0f;
		}

		// 2. イージング適用
		float fixedProgress = m_progress;
		if (m_param.m_movePattern == MovingParams::MovePattern::Easing)
		{
			fixedProgress = 0.5f * (1.0f - static_cast<float>(std::cos(m_progress * M_PI)));
		}

		// 3. この時点での目標位置を更新
		finalTargetPos = m_combinedWayPoints[m_currentPointIndex] + (CalcVecToNextPoint(m_currentPointIndex) * fixedProgress);

		// 4. ゴール到達時の切り替え
		if (reachedGoal)
		{
			m_progress = 0.0f;
			m_isWait = true;
			m_waitTime = m_param.m_stopTime;
			// ここで advanceTime がまだ残っていれば、次のループで待機時間が消費される
		}
	}

	const Math::Vector3 requiredVelocity = (finalTargetPos - currentPosVec3) / fixedDeltaTime;
	m_cPhysics->SetLinearVelocity(JPH::Vec3(requiredVelocity.x, requiredVelocity.y, requiredVelocity.z));
}

void MovingTerrain::PostJoltUpdate()
{
	// 停止中ならリターン
	if (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) return;

	// Step直後の確定座標・回転と、補間に使う速度を保存
	SyncFromPhysics();

	// コンポーネントを経由して情報を記録
	if (m_cPhysics)
	{
		MovingTerrainExtra extra;
		extra.m_isWait = m_isWait;
		extra.m_waitTime = m_waitTime;
		extra.m_progress = m_progress;
		extra.m_currentPointIndex = m_currentPointIndex;

		m_cPhysics->RecordSnapshot(extra);
	}
}

void MovingTerrain::PostUpdate()
{
	// 停止中ならリターン
	if (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) return;

	// 端数時間ぶん補間した描画用のワールド行列を作る
	UpdateDrawMatrix();
}

void MovingTerrain::DrawUnLit()
{
	// デバッグ中でないなら描画しない
	if (!STAGEMGR.IsEditMode()) return;

	// モデル未生成なら描画しない
	if (!m_wayPointDotModel) return;

	// 各ウェイポイント(スタートゴール含む)に点オブジェクトを配置
	for (const auto& point : m_combinedWayPoints)
	{
		const Math::Matrix wayPointWorld = Math::Matrix::CreateTranslation(point + m_modelCenterPos);
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_wayPointDotModel, wayPointWorld);
	}
}

// ============================================================
// 移動の計算
// ============================================================

float MovingTerrain::CalcDistToNextPoint(int fromIndex) const
{
	const int nextIndex = (fromIndex + 1) % m_totalStopPoint;
	return Math::Vector3::Distance(m_combinedWayPoints[fromIndex], m_combinedWayPoints[nextIndex]);
}

Math::Vector3 MovingTerrain::CalcVecToNextPoint(int fromIndex) const
{
	const int nextIndex = (fromIndex + 1) % m_totalStopPoint;
	return m_combinedWayPoints[nextIndex] - m_combinedWayPoints[fromIndex];
}

void MovingTerrain::UpdatePoints()
{
	// インデックス更新（最後の点まで来たら先頭に戻る）
	m_currentPointIndex = (m_currentPointIndex + 1) % m_totalStopPoint;

	// 距離の更新
	m_distToNextPoint = CalcDistToNextPoint(m_currentPointIndex);
}

void MovingTerrain::CalcTotalCycleTime()
{
	// 速度が極端に遅い場合は0とみなす
	if (m_param.m_speed <= MovingTerrainConsts::SpeedEpsilon)
	{
		m_totalCycleTime = 0.0f;
		return;
	}

	// 1周するまでの距離を合計
	float totalMoveDist = 0.0f;
	int index = m_currentPointIndex;
	do
	{
		// 次点までの距離を追加
		totalMoveDist += CalcDistToNextPoint(index);

		// 次点に移動
		index = (index + 1) % m_totalStopPoint;
	} while (index != m_currentPointIndex);

	// 合計距離/速度で合計移動時間を求め、停止点の数*待機時間を追加する
	m_totalCycleTime = totalMoveDist / m_param.m_speed;
	m_totalCycleTime += m_param.m_stopTime * m_totalStopPoint;
}

void MovingTerrain::RestoreFromSnapshot(const BodySnapshot& snapshot)
{
	// 1. 物理ボディの位置・回転・速度を復元
	if (m_cPhysics)
	{
		m_cPhysics->SetPositionAndRotation(snapshot.m_pos, snapshot.m_rot);
		m_cPhysics->SetLinearAndAngularVelocity(snapshot.m_linearVel, snapshot.m_angularVel);
	}

	// 2. ギミック固有データを復元
	if (const auto* extra = std::get_if<MovingTerrainExtra>(&snapshot.m_extra))
	{
		m_isWait = extra->m_isWait;
		m_waitTime = extra->m_waitTime;
		m_progress = extra->m_progress;
		m_currentPointIndex = extra->m_currentPointIndex;

		// 次点までの距離を再計算
		m_distToNextPoint = CalcDistToNextPoint(m_currentPointIndex);
	}
}
