#include "MovingTerrain.h"
#include "../../../../StageManager/StageManager.h"
#include "../../../../Const/Function.h"
#include "../../../../Scene/SceneManager.h"

MovingTerrain::MovingTerrain(Math::Vector3 pos, Math::Vector3 rot, Math::Vector3 sca, MovingParams param, int poolIndex)
{
	Math::Quaternion quat = ConvertEulerVec3ToQuat(rot);

	m_model = KdAssets::Instance().m_modeldatas.GetData(param.m_modelPath);
	m_wayPointDotModel = KdAssets::Instance().m_modeldatas.GetData("Asset/Models/Terrain/StageGimmicks/WayPoint/WayPointDot.gltf");

	m_cPhysics = std::make_shared<PhysicsComponent>();

	//物理Initに投げるパラメータ設定
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = quat;
	initData.scale = sca;
	initData.motionType = JPH::EMotionType::Kinematic;
	initData.isStatic = false;
	initData.layer = Layers::TERRAIN;
	initData.allowSleeping = false;
	initData.userData = reinterpret_cast<JPH::uint64>(this);
	initData.bodyID = PhysicsBodyIDs::Make(PhysicsBodyIDs::kGimmickBeginIndex + poolIndex);

	// 🚀 ファイルパスを渡すだけで、ロードから Jolt への地形登録まで完結！
	if (!m_cPhysics->InitTerrainModel(param.m_modelPath, initData)) {
		// エラー処理
	}

	// DEBUG
	// 召喚したボディのIDをログに追加
	m_cPhysics->AddLogBodyID("Gimmick" + std::to_string(poolIndex));
	
	// 情報設定
	m_pos = pos;
	m_rot = quat;
	m_scale = sca;
	m_param = param;

	// 中継地点の合成
	m_combinedWayPoints.push_back(param.m_startPos);
	for (const auto& point : param.m_waypoints)
	{
		m_combinedWayPoints.push_back(point);
	}
	m_combinedWayPoints.push_back(param.m_goalPos);

	// 中継点関連の値を設定
	m_totalStopPoint = m_combinedWayPoints.size();
	m_currentPointIndex = 0;
	m_distToNextPoint = CalcDistToNextPoint();

	// 全体の時間を計算
	CalcTotalCycleTime();

	// モデルの中心点を取得
	m_modelCenterPos = m_model->FindNode("ModelCenterPoint")->m_worldTransform.Translation();

	Math::Matrix trans = Math::Matrix::CreateTranslation(m_pos);
	Math::Matrix rotat = Math::Matrix::CreateFromQuaternion(m_rot);
	Math::Matrix scale = Math::Matrix::CreateScale(m_scale);
	m_mWorld = scale * rotat * trans;

	// カメラに登録(見下ろし除外にも登録)
	RegistToCamera(true);
}

void MovingTerrain::JoltUpdate(float fixedDeltaTime)
{
	// 合計サイクル時間が極端に短ければ実行しない
	if (m_totalCycleTime < 0.01f)
	{
		m_cPhysics->SetLinearVelocity(JPH::RVec3::sZero());
		return;
	}

	// 進行時間を保持
	float advanceTime = fixedDeltaTime;

	// 合計サイクル時間を超えている分は無駄なので破棄
	while (advanceTime > m_totalCycleTime) advanceTime -= m_totalCycleTime;

	// このフレームの最終目標地点（初期値は現在の物理位置）
	JPH::RVec3 currentPos = m_cPhysics->GetPosition();
	Math::Vector3 currentPosVec3(currentPos.GetX(), currentPos.GetY(), currentPos.GetZ());
	Math::Vector3 finalTargetPos = currentPosVec3;

	// 残り時間がある限りループ
	while (advanceTime > 1e-6f)
	{
		// -------------------------------------------------
		// 待機時間中の処理
		// -------------------------------------------------
		if (m_isWait)
		{
			float useTime = std::min(advanceTime, m_waitTime);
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

		// 移動処理
		// 距離が短すぎる場合は即座にゴールとする
		if (m_distToNextPoint <= 1e-5f)
		{
			m_progress = 0.0f;
			m_isWait = true;
			m_waitTime = m_param.m_stopTime;
			continue;
		}
	
		// 1. 次の点までの残り時間を計算
		float timeToNextPoint = (1.0f - m_progress) * m_distToNextPoint / m_param.m_speed;

		// 最大 advanceTime 分の時間を進める
		float useTime = std::min(advanceTime, timeToNextPoint);
		m_progress += (m_param.m_speed * useTime) / m_distToNextPoint;
		advanceTime -= useTime;

		// 誤差で 1.0f をわずかに超えた場合や、残り時間がほぼ0なら到達とみなす
		bool reachedGoal = (m_progress >= 1.0f - 1e-5f);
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
		finalTargetPos = m_combinedWayPoints[m_currentPointIndex] + (CalcVecToNextPoint() * fixedProgress);

		// 4. ゴール到達時の切り替え
		if (reachedGoal)
		{
			m_progress = 0.0f;
			m_isWait = true;
			m_waitTime = m_param.m_stopTime;
			// ここで advanceTime がまだ残っていれば、次のループで待機時間が消費される
		}
	}

	Math::Vector3 requiredVelocity = (finalTargetPos - currentPosVec3) / fixedDeltaTime;
	m_cPhysics->SetLinearVelocity(JPH::Vec3(requiredVelocity.x, requiredVelocity.y, requiredVelocity.z));
}

void MovingTerrain::PostUpdate()
{
	// 停止中ならリターン
	if (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop())return;

	//  物理座標の同期（Joltから最新座標を反映）
	m_cPhysics->Sync(m_pos, m_rot);

	Math::Matrix rotat = Math::Matrix::CreateFromQuaternion(m_rot);
	Math::Matrix trans = Math::Matrix::CreateTranslation(m_pos);
	Math::Matrix scale = Math::Matrix::CreateScale(m_scale);
	//  ワールド行列の合成（旋回 → 移動)
	m_mWorld = scale * rotat * trans;
}

void MovingTerrain::DrawUnLit()
{
	// デバッグ中でないなら消す
	if (!STAGEMGR.IsEditMode())return;

	// 各ウェイポイント(スタートゴール含む)に点オブジェクトを配置
	for (const auto& points : m_combinedWayPoints)
	{
		Math::Matrix trans = Math::Matrix::CreateTranslation(points + m_modelCenterPos);
		Math::Matrix wayPointWorld = trans;

		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_wayPointDotModel, wayPointWorld);
	}
}

float MovingTerrain::CalcDistToNextPoint()
{
	// 現在と次の番号を確認
	const int currentIndex = m_currentPointIndex;
	const int nextIndex = (m_currentPointIndex + 1) % m_totalStopPoint;

	return Math::Vector3::Distance(m_combinedWayPoints[currentIndex], m_combinedWayPoints[nextIndex]);
}

Math::Vector3 MovingTerrain::CalcVecToNextPoint()
{
	// 現在と次の番号を確認
	const int currentIndex = m_currentPointIndex;
	const int nextIndex = (m_currentPointIndex + 1) % m_totalStopPoint;

	return m_combinedWayPoints[nextIndex] - m_combinedWayPoints[currentIndex];
}

void MovingTerrain::UpdatePoints()
{
	// インデックス更新
	m_currentPointIndex++;
	m_currentPointIndex %= m_totalStopPoint; // ループした
	m_distToNextPoint = CalcDistToNextPoint();	// 距離の更新
}

void MovingTerrain::CalcTotalCycleTime()
{
	// 速度が極端に遅い場合は0とみなす
	if (m_param.m_speed <= 1e-5f)
	{
		m_totalCycleTime = 0.0f;
		return;
	}

	// 合計サイクル時間
	float totalCycleTime = 0.0f;
	// 合計距離
	float totalMoveDist = 0.0f;

	// 1周するまでの距離を合計
	int startPointIndex = m_currentPointIndex;
	do
	{
		// 次点までの距離を追加
		totalMoveDist += CalcDistToNextPoint();
		
		// 次点に移動
		m_currentPointIndex++;
		m_currentPointIndex %= m_totalStopPoint;
	} while (m_currentPointIndex != startPointIndex);

	// 合計距離/速度で合計移動時間を求める
	totalCycleTime += totalMoveDist / m_param.m_speed;

	// 途中点*待機時間を追加する
	totalCycleTime += m_param.m_stopTime * m_totalStopPoint;

	// 合計サイクル時間
	m_totalCycleTime = totalCycleTime;
}
	
// 裏シミュレーション用のクローン生成（移動パラメータ・現在進捗も複製）
std::shared_ptr<TerrainBase> MovingTerrain::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<MovingTerrain>(new MovingTerrain());
	clone->CopyBaseSimulationData(*this, simWorld);

	// 移動挙動に関係するパラメータ・現在進捗をすべてコピー
	clone->m_param = m_param;
	clone->m_isWait = m_isWait;
	clone->m_waitTime = m_waitTime;
	clone->m_totalStopPoint = m_totalStopPoint;
	clone->m_currentPointIndex = m_currentPointIndex;
	clone->m_combinedWayPoints = m_combinedWayPoints;
	clone->m_totalCycleTime = m_totalCycleTime;
	clone->m_progress = m_progress;
	clone->m_distToNextPoint = m_distToNextPoint;

	return clone;
}
