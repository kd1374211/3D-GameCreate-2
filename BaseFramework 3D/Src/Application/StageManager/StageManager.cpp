#include "StageManager.h"
#include "../Scene/SceneManager.h"
#include "../Component/CharaHandler/CharaHandler.h"
#include "../GameObject/Camera/CameraBase.h"
#include "../Component/PinHandler/PinHandler.h"
#include "../Physics/PhysicsManager.h"
#include "../Const/Function.h"
#include "../GameObject/BowlingPin/PinBase/PinBase.h"
#include "../Component/ThrowEndEvaluator/ThrowEndEvaluator.h"
#include "../Component/ThrowFlowHandler/ThrowFlowHandler.h"
#include "../Const/ThrowDebugLog.h"

#include "../GameObject/BowlingBall/BowlingBall.h"

void StageManager::ResetTerrain()
{
	//地形削除
	if (const auto terrain = m_wpMainTerrain.lock())
	{
		terrain->SetExpire();
		terrain->ReleasePhysics();	// 同じ ID で次の地形を作るので、物理ボディを先に破棄する
	}
}

void StageManager::ResetGimmicks()
{
	//オブジェクトリセット
	for (auto& obj : m_wpStageGimmicks)
	{
		if (obj.expired())continue;

		//削除
		obj.lock()->SetExpire();
		obj.lock()->ReleasePhysics();
	}
	m_wpStageGimmicks.clear();
}

bool StageManager::SaveStage(int stageNo)
{
	return SaveStage(GetStagePath(stageNo));
}

bool StageManager::SaveStage(const std::string& filePath)
{
	nlohmann::json rootJson;

	// 1. 天球パス
	rootJson["skyPath"] = m_stageOverallData.m_skyPath;

	// 2. フレーム（レーン）配列
	nlohmann::json framesArray = nlohmann::json::array();

	int frameNo = 1;
	for (const auto& lane : m_stageOverallData.m_stageLaneData)
	{
		nlohmann::json frameJson;
		frameJson["frameNumber"] = frameNo;

		// 2-1. 島の情報
		frameJson["islandModelPath"] = lane.m_islandData.m_modelPath;
		frameJson["islandPos"] = { lane.m_islandData.m_islandPos.x,lane.m_islandData.m_islandPos.y,lane.m_islandData.m_islandPos.z };

		// 2-2. デコレーションの情報
		nlohmann::json decorationsArray = nlohmann::json::array();
		for (const auto& deco : lane.m_decorationData)
		{
			nlohmann::json decoJson;

			decoJson["modelPath"] = deco.m_modelPath;

			decoJson["position"] = { deco.m_srtData.m_position.x, deco.m_srtData.m_position.y, deco.m_srtData.m_position.z };
			decoJson["rotation"] = { deco.m_srtData.m_rotation.x, deco.m_srtData.m_rotation.y, deco.m_srtData.m_rotation.z };
			decoJson["scale"] = { deco.m_srtData.m_scale.x, deco.m_srtData.m_scale.y, deco.m_srtData.m_scale.z };

			decorationsArray.push_back(decoJson);
		}
		frameJson["decorations"] = decorationsArray;

		// 2-3. メイン地形のパス
		frameJson["terrainPath"] = lane.m_terrainPath;

		// 2-4. ギミックの情報
		nlohmann::json gimmickArray = nlohmann::json::array();
		for (const auto& gimmick : lane.m_laneGimmickData)
		{
			nlohmann::json gJson;
			gJson["type"] = gimmick.m_type;
			gJson["position"] = { gimmick.m_data.m_position.x, gimmick.m_data.m_position.y, gimmick.m_data.m_position.z };
			gJson["rotation"] = { gimmick.m_data.m_rotation.x, gimmick.m_data.m_rotation.y, gimmick.m_data.m_rotation.z };
			gJson["scale"] = { gimmick.m_data.m_scale.x, gimmick.m_data.m_scale.y, gimmick.m_data.m_scale.z };

			// 固有パラメータ
			switch (ConvertGimmickTypeStringToEnum(gimmick.m_type))
			{
			case GimmickType::FinishArea:
				if (auto* param = std::get_if<FinishAreaParams>(&gimmick.m_param))
				{

				}
				break;
			case GimmickType::SpeedUpArea:
				if (auto* param = std::get_if<SpeedUpAreaParams>(&gimmick.m_param))
				{

				}
				break;
			case GimmickType::RotatingTerrain:
				// データ確認
				if (auto* param = std::get_if<RotatingParams>(&gimmick.m_param))
				{
					gJson["modelPath"] = param->m_modelPath;
					gJson["rotateSpeed"] = param->m_rotateSpeed;
					gJson["rotatePivot"] = { param->m_rotPivotPosOfs.x,param->m_rotPivotPosOfs.y,param->m_rotPivotPosOfs.z };
					gJson["rotateMode"] = param->m_rotateMode;
					// バウンスなら追加情報
					if (param->m_rotateMode == RotatingParams::RotateMode::Bounce)
					{
						gJson["bounceDeg"] = param->m_bounceDeg;
					}
				}
				break;
			case GimmickType::MovingTerrain:
				// データ確認
				if (auto* param = std::get_if<MovingParams>(&gimmick.m_param))
				{
					gJson["modelPath"] = param->m_modelPath;
					gJson["moveSpeed"] = param->m_speed;
					gJson["movePattern"] = param->m_movePattern;
					gJson["startPos"] = { param->m_startPos.x,param->m_startPos.y,param->m_startPos.z };
					gJson["goalPos"] = { param->m_goalPos.x,param->m_goalPos.y,param->m_goalPos.z };
					gJson["stopTime"] = param->m_stopTime;

					// 中間地点s
					nlohmann::json wayPointsArray = nlohmann::json::array();
					for (const auto& wayPoints : param->m_waypoints)
					{
						nlohmann::json wayPointsJson;
						wayPointsJson["position"] = { wayPoints.x,wayPoints.y,wayPoints.z };
						wayPointsArray.push_back(wayPointsJson);
					}
					gJson["wayPoints"] = wayPointsArray;
				}
				break;
			default:
				break;
			}

			gimmickArray.push_back(gJson);
		}
		frameJson["gimmicks"] = gimmickArray;

		// 2-5 ピンの情報
		nlohmann::json pinArray = nlohmann::json::array();
		for (const auto& pin : lane.m_lanePinData)
		{
			nlohmann::json pinJson;
			pinJson["index"] = pin.m_index;
			pinJson["type"] = ConvertPinTypeToString(pin.m_type); // 例: "Normal" 等の文字列変換
			pinJson["position"] = { pin.m_data.m_position.x, pin.m_data.m_position.y, pin.m_data.m_position.z };
			pinJson["rotation"] = { pin.m_data.m_rotation.x, pin.m_data.m_rotation.y, pin.m_data.m_rotation.z };
			pinJson["scale"] = { pin.m_data.m_scale.x, pin.m_data.m_scale.y, pin.m_data.m_scale.z };
			pinArray.push_back(pinJson);
		}
		frameJson["pins"] = pinArray;

		// 2-6. プレイヤー情報
		frameJson["player"]["position"] = { lane.m_playerData.m_position.x, lane.m_playerData.m_position.y, lane.m_playerData.m_position.z };
		frameJson["player"]["rotation"] = { lane.m_playerData.m_rotation.x, lane.m_playerData.m_rotation.y, lane.m_playerData.m_rotation.z };

		framesArray.push_back(frameJson);

		// フレーム数追加
		frameNo++;
	}

	rootJson["frames"] = framesArray;

	// ファイルへ書き出し
	std::ofstream file(filePath);
	if (!file.is_open()) return false;

	file << rootJson.dump(4);
	return true;
}

bool StageManager::LoadStage(int stageNo)
{
	return LoadStage(GetStagePath(stageNo));
}

bool StageManager::LoadStage(const std::string& filePath)
{
	std::ifstream inFile(filePath);
	if (!inFile.is_open()) return false;

	nlohmann::json rootJson;
	inFile >> rootJson;

	// 0. 現在の情報をリセット
	m_stageOverallData.m_skyPath = "";
	m_stageOverallData.m_stageLaneData.clear();

	// 1. ステージ全体の天球を読み込む
	if (rootJson.contains("skyPath"))
	{
		m_stageOverallData.m_skyPath = rootJson.value("skyPath", "Asset/Models/Sky/SkySphere/SkySphere.gltf");
	}

	// 2. 各フレームのデータを見る
	if (rootJson.contains("frames"))
	{
		StageLaneData laneData;
		LaneGimmickData gimmickData;
		LanePinData pinData;
		PlayerPlacementData playerData;
		for (const auto& frame : rootJson["frames"])
		{
			// 情報クリア
			laneData = {};
			playerData = {};

			// 3-1. レーン番号を取得
			laneData.m_frameNumber = frame.value("frameNumber", -1);

			// 3-2. ステージ島を読み込む
			if (frame.contains("islandModelPath"))
			{
				laneData.m_islandData.m_modelPath = frame.value("islandModelPath", "Asset/Models/Terrain/Island/Island.gltf");
			}
			if (frame.contains("islandPos"))
			{
				laneData.m_islandData.m_islandPos = ParseVector3(frame, "islandPos", { 0.0f, 0.0f, 0.0f });
			}

			// 3-3. 島のデコレーションを読み込む
			if (frame.contains("decorations"))
			{
				IslandDecorationData decoData;
				for (const auto& deco : frame["decorations"])
				{
					// 情報クリア
					decoData = {};

					// モデルパスを取得
					decoData.m_modelPath = deco.value("modelPath", "Asset/Models/Terrain/Decoration/Stone1/Stone1.gltf");

					// SRT情報を取得
					decoData.m_srtData.m_position = ParseVector3(deco, "position", { 0.0f,0.0f,0.0f });
					decoData.m_srtData.m_rotation = ParseVector3(deco, "rotation", { 0.0f,0.0f,0.0f });
					decoData.m_srtData.m_scale = ParseVector3(deco, "scale", { 1.0f,1.0f,1.0f });

					laneData.m_decorationData.push_back(decoData);
				}
			}

			// 3-4. 地形パスを取得
			laneData.m_terrainPath = frame.value("terrainPath", "Asset/Models/Terrain/Stage01/Stage01.gltf");

			// 3-5. ギミックを取得
			if (frame.contains("gimmicks"))
			{
				for (const auto& gimmick : frame["gimmicks"])
				{
					// 情報クリア
					gimmickData = {};

					// 共通情報を取得
					gimmickData.m_type = gimmick.value("type", "Goal");
					gimmickData.m_data.m_position = ParseVector3(gimmick, "position", { 0.0f, 0.0f, 0.0f });
					gimmickData.m_data.m_rotation = ParseVector3(gimmick, "rotation", { 0.0f, 0.0f, 0.0f });
					gimmickData.m_data.m_scale = ParseVector3(gimmick, "scale", { 1.0f, 1.0f, 1.0f });

					// タイプで分岐し固有情報を取得
					switch (ConvertGimmickTypeStringToEnum(gimmickData.m_type))
					{
					case GimmickType::FinishArea:
					{
						FinishAreaParams param;
						gimmickData.m_param = param;
						break;
					}
					case GimmickType::SpeedUpArea:
					{
						SpeedUpAreaParams param;
						gimmickData.m_param = param;
						break;
					}
					case GimmickType::RotatingTerrain:
					{
						RotatingParams param;
						param.m_modelPath = Utf8ToMultiByte(gimmick.value("modelPath", "Error"));
						param.m_rotateSpeed = gimmick.value("rotateSpeed", 1.0f);
						param.m_rotPivotPosOfs = ParseVector3(gimmick, "rotatePivot", { 0.0f,0.0f,0.0f });
						param.m_rotateMode = gimmick.value("rotateMode", RotatingParams::RotateMode::Circle);
						// バウンスなら追加情報
						if (param.m_rotateMode == RotatingParams::RotateMode::Bounce)
						{
							param.m_bounceDeg = gimmick.value("bounceDeg", 0.1f);
						}
						gimmickData.m_param = param;
						break;
					}
					case GimmickType::MovingTerrain:
					{
						MovingParams param;
						param.m_modelPath = Utf8ToMultiByte(gimmick.value("modelPath", "Error"));
						param.m_speed = gimmick.value("moveSpeed", 0.0f);
						param.m_movePattern = gimmick.value("movePattern", MovingParams::MovePattern::Linear);
						param.m_startPos = ParseVector3(gimmick, "startPos", { 0.0f, 0.0f, 0.0f });
						param.m_goalPos = ParseVector3(gimmick, "goalPos", { 0.0f, 0.0f, 0.0f });
						param.m_stopTime = gimmick.value("stopTime", 0.0f);
						if (gimmick.contains("wayPoints"))
						{
							for (const auto& wayPoints : gimmick["wayPoints"])
							{
								Math::Vector3 position = ParseVector3(wayPoints, "position", { 0.0f, 0.0f, 0.0f });
								param.m_waypoints.push_back(position);
							}
						}
						gimmickData.m_param = param;
						break;
					}
					default:
					{
						FinishAreaParams param;
						gimmickData.m_param = param;
						break;
					}
					}

					// レーンデータに追加
					laneData.m_laneGimmickData.push_back(gimmickData);
				}
			}

			// 3-6. ピンを取得
			if (frame.contains("pins"))
			{
				for (const auto& pin : frame["pins"])
				{
					// 情報クリア
					pinData = {};

					// 各情報を取得
					pinData.m_index = pin.value("index", -1);
					pinData.m_type = ConvertStringToPinType(pin.value("type", "error"));
					pinData.m_data.m_position = ParseVector3(pin, "position", { 0.0f, 0.0f, 0.0f });
					pinData.m_data.m_rotation = ParseVector3(pin, "rotation", { 0.0f, 0.0f, 0.0f });
					pinData.m_data.m_scale = ParseVector3(pin, "scale", { 1.0f, 1.0f, 1.0f });

					// レーンデータに追加
					laneData.m_lanePinData.push_back(pinData);
				}
			}

			// 3-7. プレイヤーを取得
			if (frame.contains("player"))
			{
				const auto& player = frame["player"];

				// 各情報を取得
				playerData.m_position = ParseVector3(player, "position", { 0.0f, 0.0f, 0.0f });
				playerData.m_rotation = ParseVector3(player, "rotation", { 0.0f, 0.0f, 0.0f });

				// レーンデータに設定
				laneData.m_playerData = playerData;
			}

			// 3-8.全体データに追加
			m_stageOverallData.m_stageLaneData.push_back(laneData);
		}
	}

	return true;
}

void StageManager::BuildStage_D(int laneNumber)
{
	// 本体を呼ぶ
	BuildStage(laneNumber);

	// デバッグ用で操作を有効に
	m_wpCharaHandler.lock()->GetPlayerBall()->SetIsInputEnabled(true);
}

void StageManager::SetMode(StageMode mode)
{
	m_mode = mode;
}

void StageManager::Init()
{
	m_debugWireFrame = std::make_unique<KdDebugWireFrame>();

	if (!LoadStageMasterData())
	{
		//ロード失敗時の処理があるなら書く
	}
}

void StageManager::BuildAllStageObjects(int laneNumber, StageBuildMode mode)
{
	// 空の生成
	BuildSky();

	// ステージオブジェクトの生成
	BuildStage(laneNumber, mode);
}

void StageManager::BuildStage(int laneNumber, StageBuildMode mode)
{
	// 一応レーン番号確認
	if (laneNumber > BowlingSystemConsts::FrameCount)return;
	if (laneNumber < BowlingSystemConsts::StartFrame)return;

	// 島・島デコレーションの生成
	BuildIslandAndDecorations(laneNumber);

	// メイン地形の生成
	BuildMainTerrain(laneNumber);

	// ギミックの生成
	BuildGimmicks(laneNumber);

	// StageBuildModeが背景なら終了
	if (mode == StageBuildMode::Background)return;

	// ピンの生成
	BuildPins(laneNumber);

	// プレイヤーの配置
	BuildPlayer(laneNumber);
}

void StageManager::BuildSky()
{
	// リセット
	ResetSky();

	// 天球生成
	std::shared_ptr<SkySphere> sky = std::make_shared<SkySphere>(m_stageOverallData.m_skyPath);
	// ゲームシーンの管理リストに追加
	SCENEMGR.AddObject(sky);
	// 後で消せるようにWP持ち
	m_wpSkySphere = sky;
}

void StageManager::BuildIslandAndDecorations(int laneNumber)
{
	// リセット
	ResetIslandAndDecorations();

	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// 島の生成
	std::shared_ptr<Island> island = std::make_shared<Island>(laneData.m_islandData.m_modelPath, laneData.m_islandData.m_islandPos);
	// ゲームシーンの管理リストに追加
	SCENEMGR.AddObject(island);
	// 後で消せるようにWP持ち
	m_wpIsland = island;

	// 島のデコレーション生成
	for (const auto& decoData : laneData.m_decorationData)
	{
		// インデックスは現在のリストサイズをそのまま管理番号として付与
		int decoIndex = m_wpIslandDecorations.size();

		std::shared_ptr<IslandDecoration> islandDeco = std::make_shared<IslandDecoration>(decoData.m_modelPath, decoData.m_srtData.m_position, decoData.m_srtData.m_rotation, decoData.m_srtData.m_scale, decoIndex);
		// ゲームシーンの管理リストに追加
		SCENEMGR.AddObject(islandDeco);
		// 後で消せるようにWP持ち
		m_wpIslandDecorations.push_back(islandDeco);
	}
}

void StageManager::ResetSky()
{
	//天球削除
	if (!m_wpSkySphere.expired())
	{
		m_wpSkySphere.lock()->SetExpire();
	}
}

void StageManager::ResetIslandAndDecorations()
{
	// 島削除
	if (!m_wpIsland.expired())
	{
		m_wpIsland.lock()->SetExpire();
		m_wpIsland.lock()->ReleasePhysics();
	}

	// デコレーション削除
	for (auto& obj : m_wpIslandDecorations)
	{
		if (obj.expired())continue;

		//削除
		obj.lock()->SetExpire();
		obj.lock()->ReleasePhysics();
	}
	m_wpIslandDecorations.clear();
}

void StageManager::BuildMainTerrain(int laneNumber)
{
	// リセット
	ResetTerrain();

	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// 地形生成
	std::shared_ptr<MainTerrain> mainTerrain = std::make_shared<MainTerrain>(laneData.m_terrainPath, Math::Vector3::Zero, Math::Quaternion::Identity);
	// ゲームシーンの管理リストに追加
	SCENEMGR.AddObject(mainTerrain);
	// 後で消せるようにWP持ち
	m_wpMainTerrain = mainTerrain;
}

void StageManager::BuildGimmicks(int laneNumber)
{
	// リセット
	ResetGimmicks();

	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// ギミック生成
	for (const auto& gimmickData : laneData.m_laneGimmickData)
	{
		// ギミック生成
		std::shared_ptr<TerrainBase> gimmickObj;
		// 有効タイプ確認
		bool isValidType = false;
		// インデックスは現在のリストサイズをそのまま管理番号として付与
		int  gimmickIndex = m_wpStageGimmicks.size();

		// 各ギミック
		switch (ConvertGimmickTypeStringToEnum(gimmickData.m_type))
		{
		case GimmickType::FinishArea:
			if (auto* param = std::get_if<FinishAreaParams>(&gimmickData.m_param))
			{
				gimmickObj = std::make_shared<FinishArea>(gimmickData.m_data.m_position, gimmickData.m_data.m_rotation, gimmickData.m_data.m_scale, gimmickIndex);
				isValidType = true;
			}
			break;
		case GimmickType::SpeedUpArea:
			if (auto* param = std::get_if<SpeedUpAreaParams>(&gimmickData.m_param))
			{
				gimmickObj = std::make_shared<SpeedUpArea>(gimmickData.m_data.m_position, gimmickData.m_data.m_rotation, gimmickData.m_data.m_scale, gimmickIndex);
				isValidType = true;
			}
			break;
		case GimmickType::RotatingTerrain:
			if (auto* param = std::get_if<RotatingParams>(&gimmickData.m_param))
			{
				gimmickObj = std::make_shared<RotatingTerrain>(gimmickData.m_data.m_position, gimmickData.m_data.m_rotation, gimmickData.m_data.m_scale, *param, gimmickIndex);
				isValidType = true;
			}
			break;
		case GimmickType::MovingTerrain:
			if (auto* param = std::get_if<MovingParams>(&gimmickData.m_param))
			{
				gimmickObj = std::make_shared<MovingTerrain>(param->m_startPos, gimmickData.m_data.m_rotation, gimmickData.m_data.m_scale, *param, gimmickIndex);
				isValidType = true;
			}
			break;
		default:
			break;
		}

		// 有効ならゲームシーンに追加
		if (isValidType)
		{
			// ゲームシーンの管理リストに追加
			SCENEMGR.AddObject(gimmickObj);
			// 後で消せるようにリスト持ち
			m_wpStageGimmicks.push_back(gimmickObj);
		}
	}
}

void StageManager::BuildPins(int laneNumber)
{
	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// ピン生成（ハンドラー）
	if (!m_wpPinHandler.expired())
	{
		m_wpPinHandler.lock()->SpawnPinsForThisFrame(laneData.m_lanePinData);
	}
}

void StageManager::BuildPlayer(int laneNumber)
{
	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// プレイヤー配置
	if (!m_wpCharaHandler.expired())
	{
		m_wpCharaHandler.lock()->SetNextThrow(laneData.m_playerData.m_position, laneData.m_playerData.m_rotation);
	}
}

void StageManager::RespawnStageObjects(int laneNumber, bool isRespawnAllPins)
{
	// 一応レーン番号確認
	if (laneNumber > BowlingSystemConsts::FrameCount)return;
	if (laneNumber < BowlingSystemConsts::StartFrame)return;

	// レーンデータ
	const StageLaneData& laneData = m_stageOverallData.m_stageLaneData[laneNumber];

	// ピンの再配置
	if (auto spPinHandler = m_wpPinHandler.lock())
	{
		// 全ピンをリセットするかを確認
		if (isRespawnAllPins)
		{
			spPinHandler->SpawnPinsForThisFrame(laneData.m_lanePinData);
		}
		else
		{
			spPinHandler->CheckAndResetRemainingPins(laneData.m_lanePinData);
		}
	}

	// プレイヤー再配置
	if (!m_wpCharaHandler.expired())
	{
		m_wpCharaHandler.lock()->SetNextThrow(laneData.m_playerData.m_position, laneData.m_playerData.m_rotation);
	}
}

void StageManager::BonusStage(int laneNumber)
{
	// 全部なくなっているかをチェック
	if (auto spPinHandler = m_wpPinHandler.lock())
	{
		// 残りがあるかによってリスポーンの仕組みが変わる
		RespawnStageObjects(laneNumber, spPinHandler->CheckIsAllPinsFallen());
	}
}

void StageManager::DrawDebugOutline()
{
	// エディットモード中かつ有効なインデックスが選択されている場合のみ
	if (!IsEditMode() || !m_isDebugSphereDraw) return;

	// オブジェクト位置にワイヤーフレームを描画
	m_debugWireFrame->AddDebugSphere(m_debugSpherePos, 1.5f, kBlueColor);
	m_debugWireFrame->Draw();
}

const StageInfo* StageManager::GetStageInfo(int stageNo) const
{
	auto it = m_stageTable.find(stageNo);
	if (it != m_stageTable.end())
	{
		return &(it->second);
	}
	return nullptr;
}

const StageInfo* StageManager::GetStageInfo() const
{
	//現在のステージ番号を見る
	return GetStageInfo(SCENEMGR.GetStageNo());
}

void StageManager::CreatePinPool()
{
	// ハンドラーがないならリターン
	if (m_wpPinHandler.expired())return;

	// ピン種ごとの「最大必要数」を記録するマップ
	std::unordered_map<PinType, size_t> maxRequiredCounts;

	// 各レーンを見てピンごとに最大値を計算
	for (const auto& data : m_stageOverallData.m_stageLaneData)
	{
		// このレーン内でのピン種ごとの個数を一時カウント
		std::unordered_map<PinType, size_t> currentLaneCounts;

		// このレーンにあるピンを見てデータを追加
		for (const auto& pins : data.m_lanePinData)
		{
			PinType type = pins.m_type;

			if (type != PinType::Error)
			{
				currentLaneCounts[type]++;
			}
		}

		// これまでの最大数と比較して多ければ更新
		for (const auto& [type, count] : currentLaneCounts)
		{
			if (count > maxRequiredCounts[type])
			{
				maxRequiredCounts[type] = count;
			}
		}
	}

	// 計算した数をベースにハンドラーの作成処理を呼ぶ
	auto pinHandler = m_wpPinHandler.lock();
	for (const auto& [type, count] : maxRequiredCounts)
	{
		pinHandler->CreatePinPool(type, count);
	}
}

const JPH::BodyID& StageManager::GetBodyID(SelectedTargetCategory category, int index)
{
	// カテゴリ分け
	switch (category)
	{
	case SelectedTargetCategory::Decoration:
		// 有効値確認
		if (index >= 0 && index < m_wpIslandDecorations.size())
		{
			// 取得
			if (const auto& spIslandDecoration = m_wpIslandDecorations[index].lock())
			{
				// ID返却
				return spIslandDecoration->GetBodyID();
			}
		}
		break;
	case SelectedTargetCategory::Gimmick:
		// 有効値確認
		if (index >= 0 && index < m_wpStageGimmicks.size())
		{
			// 取得
			if (const auto& spStageGimmick = m_wpStageGimmicks[index].lock())
			{
				// ID返却
				return spStageGimmick->GetBodyID();
			}
		}
		break;
	case SelectedTargetCategory::Pin:
		// 有効確認
		if (index >= 0 && index < BowlingSystemConsts::PinCount)
		{
			// ハンドラー確認
			if (const auto& spPinHandler = m_wpPinHandler.lock())
			{
				// ハンドラーに投げる
				return spPinHandler->GetBodyID(index);
			}
		}
		break;
	case SelectedTargetCategory::Player:
		// ハンドラー確認
		if (const auto& spCharaHandler = m_wpCharaHandler.lock())
		{
			// ハンドラーに投げる
			return spCharaHandler->GetBodyID();
		}
		break;
	}

	// 見つからない
	return JPH::BodyID();
}

SimulationResult StageManager::RunSimulationWorld(const Math::Vector3& startPos, const Math::Vector3& direction, float power)
{
	SimulationResult result;

	// 世界の作成
	const auto& simWorld = PHYSICSMGR.CreateSimulationWorld();

	// 投球終了確認（simWorld を渡してログの BodyInterface 切り替えに対応）
	std::shared_ptr<ThrowFlowHandler> throwFlowHandler = std::make_shared<ThrowFlowHandler>();
	throwFlowHandler->Init(true, simWorld.get());
	throwFlowHandler->BeginThrow();

	// シミュレーション用オブジェクトの一括管理リスト
	std::vector<std::shared_ptr<KdGameObject>> simObjects;

	// --- 1. 実機の BuildStage と同じ順序で物理ボディを生成・追加する ---

	// 島
	std::shared_ptr<KdGameObject> simIsland;
	if (const auto& spIsland = m_wpIsland.lock())
	{
		simIsland = spIsland->CreateSimulationClone(simWorld.get());
	}

	// 島デコレーション
	std::vector<std::shared_ptr<KdGameObject>> simDecorations;
	for (const auto& wpDeco : m_wpIslandDecorations)
	{
		if (const auto& spDeco = wpDeco.lock())
		{
			if (auto simDeco = spDeco->CreateSimulationClone(simWorld.get()))
			{
				simDecorations.push_back(simDeco);
			}
		}
	}

	// メイン地形
	std::shared_ptr<KdGameObject> simMainTerrain;
	if (const auto& spMainTerrain = m_wpMainTerrain.lock())
	{
		simMainTerrain = spMainTerrain->CreateSimulationClone(simWorld.get());
	}

	// ギミック
	std::vector<std::shared_ptr<KdGameObject>> simGimmicks;
	for (const auto& wpGimmick : m_wpStageGimmicks)
	{
		if (const auto& spGimmick = wpGimmick.lock())
		{
			if (auto simGimmick = spGimmick->CreateSimulationClone(simWorld.get()))
			{
				simGimmicks.push_back(simGimmick);
			}
		}
	}

	// ピンハンドラー
	std::shared_ptr<PinHandler> simPinHandler;
	if (auto spPinHandler = m_wpPinHandler.lock())
	{
		simPinHandler = spPinHandler->CreateSimulationClone(simWorld.get());
	}
	throwFlowHandler->RegistPinHandler(simPinHandler);

	// キャラハンドラー
	std::shared_ptr<CharaHandler> simCharaHandler;
	if (auto spCharaHandler = m_wpCharaHandler.lock())
	{
		simCharaHandler = spCharaHandler->CreateSimulationClone(simWorld.get());
	}
	throwFlowHandler->RegistCharaHandler(simCharaHandler);

	// 全ボディ追加後にブロードフェーズのツリー構造を最適化
	simWorld->OptimizeBroadPhase();

	// --- 2. 実機の SceneManager (m_objList) と同じ順序で simObjects に登録する ---
	// （GameScene::Init では CreatePinPool → CharaHandler::Init → BuildStage の順で AddObject される）
	if (simPinHandler)
	{
		for (const auto& spPin : simPinHandler->GetActivePins())
		{
			if (spPin)
			{
				simObjects.push_back(spPin);
			}
		}
	}

	std::shared_ptr<BowlingBall> simBall;
	if (simCharaHandler)
	{
		if (const auto& spMainBall = simCharaHandler->GetPlayerBall())
		{
			simBall = spMainBall;
			if (simBall)
			{
				simObjects.push_back(simBall);
			}
		}
	}

	if (simIsland) simObjects.push_back(simIsland);
	for (auto& d : simDecorations) simObjects.push_back(d);
	if (simMainTerrain) simObjects.push_back(simMainTerrain);
	for (auto& g : simGimmicks) simObjects.push_back(g);

	// ボールが存在しない場合は終了
	if (!simBall)
	{
		THROW_LOG_END();	// 途中終了時もSimログを閉じる
		return result;
	}

	// 本番と同じく ExecuteThrow 実行直前にログ開始・READY出力を行うコールバックを登録
	std::weak_ptr<ThrowFlowHandler> wpFlow = throwFlowHandler;
	simBall->SetOnThrowExecuted([wpFlow]()
		{
			if (const auto spFlow = wpFlow.lock())
			{
				spFlow->OnThrowExecuted();
			}
		});

	// 投球リクエストをセット
	simBall->Throw(direction, power);

	// 本番と同じ固定タイムステップで進める
	const float fixedDt = PhysicsConsts::PhysicsStepRate;

	if (!throwFlowHandler)
	{
		THROW_LOG_END();
		return result;
	}

	while (!throwFlowHandler->IsFinished())
	{
		// 1. PreJoltUpdate（全シミュレーションオブジェクトを一括更新）
		for (auto& obj : simObjects)
		{
			obj->PreJoltUpdate();
		}

		// 2. JoltUpdate（全シミュレーションオブジェクトを一括更新）
		for (auto& obj : simObjects)
		{
			obj->JoltUpdate(fixedDt);
		}

		// 3. 物理ステップを進める
		simWorld->Update(fixedDt, PHYSICSMGR.GetJobSystem());

		// 4. PostJoltUpdate（全シミュレーションオブジェクトを一括更新）
		for (auto& obj : simObjects)
		{
			obj->PostJoltUpdate();
		}

		// 5. 投球終了判定
		throwFlowHandler->FixedUpdate();

		// このステップでボールがピンに触れていたら最後の接触ステップを更新
		if (simBall->ConsumeIsHitPinThisStep())
		{
			result.m_lastPinHitStep = throwFlowHandler->GetTotalThrowSteps();
		}
	}

	// シミュレーション結果を構造体に格納
	result.m_totalSteps = throwFlowHandler->GetTotalThrowSteps();
	result.m_isAllPinsFallen = throwFlowHandler->IsStrikeFinish();

	// DEBUG
	// シミュレーション結果をログ出力
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Simulation Results\n");
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Total Steps : %d\n", result.m_totalSteps);
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "All Pins Fallen : %d\n", result.m_isAllPinsFallen ? 1 : 0);
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Last Pin Hit Step : %d\n", result.m_lastPinHitStep);
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PlayerPos : %.2f, %.2f, %.2f\n", simBall->GetPos().x, simBall->GetPos().y, simBall->GetPos().z);
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PinFallen : %d\n", simPinHandler ? simPinHandler->GetFallenPinCount() : 0);

	// simWorld が破棄される前に、全シミュレーションオブジェクトの PhysicsComponent を先に解放する
	simBall.reset();
	simObjects.clear();
	simIsland.reset();
	simDecorations.clear();
	simMainTerrain.reset();
	simGimmicks.clear();
	simCharaHandler.reset();
	simPinHandler.reset();

	return result;
}

bool StageManager::LoadStageMasterData()
{
	// パスはクラス内部に直書きで保持
	const std::string masterJsonPath = "Asset/Data/StageData/StageMasterData.json";

	std::ifstream file(masterJsonPath);
	if (!file.is_open())
	{
		return false; // ファイルが開けない場合
	}

	nlohmann::json rootJson;
	try
	{
		file >> rootJson;
	}
	catch (...)
	{
		file.close();
		return false; // JSONの構文エラー等
	}
	file.close();

	// 既存データをクリア
	m_stageTable.clear();

	// 配列要素を1つずつ走査して構造体に格納
	for (const auto& item : rootJson)
	{
		StageInfo info;

		// .value("キー名", デフォルト値) を使うことで、キーが存在しなくても安全に取得可能
		info.m_stageNo = item.value("stageNo", 0);
		info.m_stageListName = Utf8ToMultiByte(item.value("stageListName", "エラー"));
		info.m_stageName = Utf8ToMultiByte(item.value("stageName", "エラー"));
		info.m_stageThumbPath = item.value("thumbnail", "Asset/Textures/System/WhiteNoise.png");
		info.m_fallOutLine = item.value("fallOutLine", -10.0f);

		// stageNo をキーとしてマップに格納
		if (info.m_stageNo > 0)
		{
			m_stageTable[info.m_stageNo] = info;
		}
	}

	return true;
}

void StageManager::Release()
{}


const GimmickType StageManager::ConvertGimmickTypeStringToEnum(std::string str)
{
	// 範囲Forで確認
	for (auto& check : GimmickTypeNameData)
	{
		if (check.m_str == str)
		{
			return check.m_type;
		}
	}

	// エラー
	return GimmickType::Error;
}

const std::string StageManager::ConvertGimmickTypeEnumToString(GimmickType type)
{
	// 範囲Forで確認
	for (auto& check : GimmickTypeNameData)
	{
		if (check.m_type == type)
		{
			return check.m_str;
		}
	}

	// エラー
	return "Error";
}