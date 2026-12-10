#include "StageManager.h"

// 定数
#include "../Const/Function.h"
#include "../Const/PhysicsBodyIDs.h"
#include "../Const/ThrowDebugLog.h"

// シーン・物理
#include "../Scene/SceneManager.h"
#include "../Physics/PhysicsManager.h"

// ハンドラー・ゲームオブジェクト
#include "../Component/CharaHandler/CharaHandler.h"
#include "../Component/PinHandler/PinHandler.h"
#include "../Component/ThrowFlowHandler/ThrowFlowHandler.h"
#include "../GameObject/BowlingBall/BowlingBall.h"
#include "../GameObject/BowlingPin/PinBase/PinBase.h"

namespace
{
	// ============================================================
	// 定数
	// ============================================================
	struct StageManagerConsts
	{
		// ファイルパス
		static constexpr const char* StagePathFormat = "Asset/Data/StageData/Stage%02d.json";
		static constexpr const char* MasterDataPath = "Asset/Data/StageData/StageMasterData.json";

		// 読み込み時の既定値（ステージデータ）
		static constexpr const char* DefaultSkyPath = "Asset/Models/Sky/SkySphere/SkySphere.gltf";
		static constexpr const char* DefaultIslandPath = "Asset/Models/Terrain/Island/Island.gltf";
		static constexpr const char* DefaultDecorationPath = "Asset/Models/Terrain/Decoration/Stone1/Stone1.gltf";
		static constexpr const char* DefaultTerrainPath = "Asset/Models/Terrain/Stage01/Stage01.gltf";
		static constexpr const char* DefaultGimmickType = "Goal";
		static constexpr const char* DefaultGimmickModelPath = "Error";
		static constexpr const char* DefaultPinType = "error";
		static constexpr float DefaultRotateSpeed = 1.0f;
		static constexpr float DefaultBounceDeg = 0.1f;

		// 読み込み時の既定値（マスタデータ）
		static constexpr const char* DefaultStageName = "エラー";
		static constexpr const char* DefaultThumbnailPath = "Asset/Textures/System/WhiteNoise.png";
		static constexpr float DefaultFallOutLine = -10.0f;

		// 保存時の JSON のインデント幅
		static constexpr int JsonIndent = 4;

		// デバッグ
		static constexpr float DebugSphereRadius = 1.5f;
	};

	// ギミックの種類名と GimmickType の対応データ
	struct GimmickTypeName
	{
		const char* m_str;
		GimmickType m_type;
	};

	constexpr GimmickTypeName kGimmickTypeNames[] =
	{
		{ "Goal",            GimmickType::FinishArea },
		{ "SpeedUp",         GimmickType::SpeedUpArea },
		{ "RotatingTerrain", GimmickType::RotatingTerrain },
		{ "MovingTerrain",   GimmickType::MovingTerrain }
	};

	// ============================================================
	// 共通ヘルパー
	// ============================================================

	// ステージパス生成
	std::string GetStagePath(int stageNo)
	{
		char path[64];
		snprintf(path, sizeof(path), StageManagerConsts::StagePathFormat, stageNo);
		return std::string(path);
	}

	// ギミックタイプ文字列を GimmickType に変換する（無ければ Error）
	GimmickType ConvertGimmickTypeStringToEnum(const std::string& str)
	{
		for (const auto& check : kGimmickTypeNames)
		{
			if (str == check.m_str)
			{
				return check.m_type;
			}
		}

		return GimmickType::Error;
	}

	// Jsonの要素確認をして変換するヘルパー(Vector3)
	Math::Vector3 ParseVector3(const nlohmann::json& j, const std::string& key, const Math::Vector3& defaultValue)
	{
		if (j.contains(key) && j[key].is_array() && j[key].size() >= 3)
		{
			return { j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>() };
		}
		return defaultValue;
	}

	// Vector3 を Json の配列にする
	nlohmann::json ToJson(const Math::Vector3& v)
	{
		return nlohmann::json::array({ v.x, v.y, v.z });
	}

	// ============================================================
	// 生成・リセットのヘルパー
	// ============================================================

	// 地形系のオブジェクトを破棄する（同じ BodyID で次を作るので、物理ボディを先に破棄する）
	void ExpireTerrain(const std::weak_ptr<TerrainBase>& wpTerrain)
	{
		if (const auto spTerrain = wpTerrain.lock())
		{
			spTerrain->SetExpire();
			spTerrain->ReleasePhysics();
		}
	}

	// ギミックを1つ生成する（有効なタイプ・パラメータでなければ nullptr）
	std::shared_ptr<TerrainBase> CreateGimmick(const LaneGimmickData& gimmickData, int gimmickIndex)
	{
		const Math::Vector3& pos = gimmickData.m_data.m_position;
		const Math::Vector3& rot = gimmickData.m_data.m_rotation;
		const Math::Vector3& scale = gimmickData.m_data.m_scale;

		switch (ConvertGimmickTypeStringToEnum(gimmickData.m_type))
		{
		case GimmickType::FinishArea:
			if (std::holds_alternative<FinishAreaParams>(gimmickData.m_param))
			{
				return std::make_shared<FinishArea>(pos, rot, scale, gimmickIndex);
			}
			break;

		case GimmickType::SpeedUpArea:
			if (std::holds_alternative<SpeedUpAreaParams>(gimmickData.m_param))
			{
				return std::make_shared<SpeedUpArea>(pos, rot, scale, gimmickIndex);
			}
			break;

		case GimmickType::RotatingTerrain:
			if (const auto* param = std::get_if<RotatingParams>(&gimmickData.m_param))
			{
				return std::make_shared<RotatingTerrain>(pos, rot, scale, *param, gimmickIndex);
			}
			break;

		case GimmickType::MovingTerrain:
			if (const auto* param = std::get_if<MovingParams>(&gimmickData.m_param))
			{
				// 移動ギミックは、スタート地点に配置する
				return std::make_shared<MovingTerrain>(param->m_startPos, rot, scale, *param, gimmickIndex);
			}
			break;

		default:
			break;
		}

		return nullptr;
	}

	// 地形系オブジェクトの BodyID を取得する（オブジェクトが無ければ invalidBodyID）
	const JPH::BodyID& GetTerrainBodyID(const std::weak_ptr<TerrainBase>& wpTerrain, const JPH::BodyID& invalidBodyID)
	{
		const auto spTerrain = wpTerrain.lock();
		return spTerrain ? spTerrain->GetBodyID() : invalidBodyID;
	}

	// ============================================================
	// 保存（Json への変換）
	// パスは、メモリ上は Shift-JIS(ANSI)、ファイルでは UTF-8 にする
	// ============================================================

	// ギミック固有のパラメータを Json に追加する
	void SaveGimmickParam(nlohmann::json& gimmickJson, const LaneGimmickData& gimmick)
	{
		switch (ConvertGimmickTypeStringToEnum(gimmick.m_type))
		{
		case GimmickType::RotatingTerrain:
			if (const auto* param = std::get_if<RotatingParams>(&gimmick.m_param))
			{
				gimmickJson["modelPath"] = MultiByteToUtf8(param->m_modelPath);
				gimmickJson["rotateSpeed"] = param->m_rotateSpeed;
				gimmickJson["rotatePivot"] = ToJson(param->m_rotPivotPosOfs);
				gimmickJson["rotateMode"] = param->m_rotateMode;

				// バウンスなら追加情報
				if (param->m_rotateMode == RotatingParams::RotateMode::Bounce)
				{
					gimmickJson["bounceDeg"] = param->m_bounceDeg;
				}
			}
			break;

		case GimmickType::MovingTerrain:
			if (const auto* param = std::get_if<MovingParams>(&gimmick.m_param))
			{
				gimmickJson["modelPath"] = MultiByteToUtf8(param->m_modelPath);
				gimmickJson["moveSpeed"] = param->m_speed;
				gimmickJson["movePattern"] = param->m_movePattern;
				gimmickJson["startPos"] = ToJson(param->m_startPos);
				gimmickJson["goalPos"] = ToJson(param->m_goalPos);
				gimmickJson["stopTime"] = param->m_stopTime;

				// 中間地点
				nlohmann::json wayPointsArray = nlohmann::json::array();
				for (const auto& wayPoint : param->m_waypoints)
				{
					nlohmann::json wayPointJson;
					wayPointJson["position"] = ToJson(wayPoint);
					wayPointsArray.push_back(wayPointJson);
				}
				gimmickJson["wayPoints"] = wayPointsArray;
			}
			break;

		default:
			// ゴール・加速エリアは、固有パラメータなし
			break;
		}
	}

	// ギミック1つ分を Json にする
	nlohmann::json SaveGimmick(const LaneGimmickData& gimmick)
	{
		nlohmann::json gimmickJson;
		gimmickJson["type"] = gimmick.m_type;
		gimmickJson["position"] = ToJson(gimmick.m_data.m_position);
		gimmickJson["rotation"] = ToJson(gimmick.m_data.m_rotation);
		gimmickJson["scale"] = ToJson(gimmick.m_data.m_scale);

		// 固有パラメータ
		SaveGimmickParam(gimmickJson, gimmick);

		return gimmickJson;
	}

	// レーン1つ分（フレーム）を Json にする
	nlohmann::json SaveLane(int frameNo, const StageLaneData& lane)
	{
		nlohmann::json frameJson;
		frameJson["frameNumber"] = frameNo;

		// 島の情報
		frameJson["islandModelPath"] = MultiByteToUtf8(lane.m_islandData.m_modelPath);
		frameJson["islandPos"] = ToJson(lane.m_islandData.m_islandPos);

		// デコレーションの情報
		nlohmann::json decorationsArray = nlohmann::json::array();
		for (const auto& deco : lane.m_decorationData)
		{
			nlohmann::json decoJson;
			decoJson["modelPath"] = MultiByteToUtf8(deco.m_modelPath);
			decoJson["position"] = ToJson(deco.m_srtData.m_position);
			decoJson["rotation"] = ToJson(deco.m_srtData.m_rotation);
			decoJson["scale"] = ToJson(deco.m_srtData.m_scale);
			decorationsArray.push_back(decoJson);
		}
		frameJson["decorations"] = decorationsArray;

		// メイン地形のパス
		frameJson["terrainPath"] = MultiByteToUtf8(lane.m_terrainPath);

		// ギミックの情報
		nlohmann::json gimmickArray = nlohmann::json::array();
		for (const auto& gimmick : lane.m_laneGimmickData)
		{
			gimmickArray.push_back(SaveGimmick(gimmick));
		}
		frameJson["gimmicks"] = gimmickArray;

		// ピンの情報
		nlohmann::json pinArray = nlohmann::json::array();
		for (const auto& pin : lane.m_lanePinData)
		{
			nlohmann::json pinJson;
			pinJson["index"] = pin.m_index;
			pinJson["type"] = ConvertPinTypeToString(pin.m_type);	// 例: "Normal" 等の文字列変換
			pinJson["position"] = ToJson(pin.m_data.m_position);
			pinJson["rotation"] = ToJson(pin.m_data.m_rotation);
			pinJson["scale"] = ToJson(pin.m_data.m_scale);
			pinArray.push_back(pinJson);
		}
		frameJson["pins"] = pinArray;

		// プレイヤー情報
		frameJson["player"]["position"] = ToJson(lane.m_playerData.m_position);
		frameJson["player"]["rotation"] = ToJson(lane.m_playerData.m_rotation);

		return frameJson;
	}

	// ============================================================
	// 読み込み（Json からの変換）
	// ============================================================

	// 回転ギミックの固有パラメータ
	RotatingParams ParseRotatingParams(const nlohmann::json& gimmick)
	{
		RotatingParams param;
		param.m_modelPath = Utf8ToMultiByte(gimmick.value("modelPath", StageManagerConsts::DefaultGimmickModelPath));
		param.m_rotateSpeed = gimmick.value("rotateSpeed", StageManagerConsts::DefaultRotateSpeed);
		param.m_rotPivotPosOfs = ParseVector3(gimmick, "rotatePivot", Math::Vector3::Zero);
		param.m_rotateMode = gimmick.value("rotateMode", RotatingParams::RotateMode::Circle);

		// バウンスなら追加情報
		if (param.m_rotateMode == RotatingParams::RotateMode::Bounce)
		{
			param.m_bounceDeg = gimmick.value("bounceDeg", StageManagerConsts::DefaultBounceDeg);
		}

		return param;
	}

	// 移動ギミックの固有パラメータ
	MovingParams ParseMovingParams(const nlohmann::json& gimmick)
	{
		MovingParams param;
		param.m_modelPath = Utf8ToMultiByte(gimmick.value("modelPath", StageManagerConsts::DefaultGimmickModelPath));
		param.m_speed = gimmick.value("moveSpeed", 0.0f);
		param.m_movePattern = gimmick.value("movePattern", MovingParams::MovePattern::Linear);
		param.m_startPos = ParseVector3(gimmick, "startPos", Math::Vector3::Zero);
		param.m_goalPos = ParseVector3(gimmick, "goalPos", Math::Vector3::Zero);
		param.m_stopTime = gimmick.value("stopTime", 0.0f);

		// 中間地点
		if (gimmick.contains("wayPoints"))
		{
			for (const auto& wayPoint : gimmick["wayPoints"])
			{
				param.m_waypoints.push_back(ParseVector3(wayPoint, "position", Math::Vector3::Zero));
			}
		}

		return param;
	}

	// ギミック1つ分
	LaneGimmickData ParseGimmick(const nlohmann::json& gimmick)
	{
		LaneGimmickData gimmickData;

		// 共通情報を取得
		gimmickData.m_type = gimmick.value("type", StageManagerConsts::DefaultGimmickType);
		gimmickData.m_data.m_position = ParseVector3(gimmick, "position", Math::Vector3::Zero);
		gimmickData.m_data.m_rotation = ParseVector3(gimmick, "rotation", Math::Vector3::Zero);
		gimmickData.m_data.m_scale = ParseVector3(gimmick, "scale", Math::Vector3::One);

		// タイプで分岐し固有情報を取得
		switch (ConvertGimmickTypeStringToEnum(gimmickData.m_type))
		{
		case GimmickType::SpeedUpArea:
			gimmickData.m_param = SpeedUpAreaParams();
			break;
		case GimmickType::RotatingTerrain:
			gimmickData.m_param = ParseRotatingParams(gimmick);
			break;
		case GimmickType::MovingTerrain:
			gimmickData.m_param = ParseMovingParams(gimmick);
			break;
		case GimmickType::FinishArea:
		default:
			gimmickData.m_param = FinishAreaParams();
			break;
		}

		return gimmickData;
	}

	// デコレーション1つ分
	IslandDecorationData ParseDecoration(const nlohmann::json& deco)
	{
		IslandDecorationData decoData;
		decoData.m_modelPath = Utf8ToMultiByte(deco.value("modelPath", StageManagerConsts::DefaultDecorationPath));
		decoData.m_srtData.m_position = ParseVector3(deco, "position", Math::Vector3::Zero);
		decoData.m_srtData.m_rotation = ParseVector3(deco, "rotation", Math::Vector3::Zero);
		decoData.m_srtData.m_scale = ParseVector3(deco, "scale", Math::Vector3::One);
		return decoData;
	}

	// ピン1つ分
	LanePinData ParsePin(const nlohmann::json& pin)
	{
		LanePinData pinData;
		pinData.m_index = pin.value("index", -1);
		pinData.m_type = ConvertStringToPinType(pin.value("type", StageManagerConsts::DefaultPinType));
		pinData.m_data.m_position = ParseVector3(pin, "position", Math::Vector3::Zero);
		pinData.m_data.m_rotation = ParseVector3(pin, "rotation", Math::Vector3::Zero);
		pinData.m_data.m_scale = ParseVector3(pin, "scale", Math::Vector3::One);
		return pinData;
	}

	// レーン1つ分（フレーム）
	StageLaneData ParseLane(const nlohmann::json& frame)
	{
		StageLaneData laneData;

		// レーン番号
		laneData.m_frameNumber = frame.value("frameNumber", -1);

		// ステージ島
		if (frame.contains("islandModelPath"))
		{
			laneData.m_islandData.m_modelPath = Utf8ToMultiByte(frame.value("islandModelPath", StageManagerConsts::DefaultIslandPath));
		}
		if (frame.contains("islandPos"))
		{
			laneData.m_islandData.m_islandPos = ParseVector3(frame, "islandPos", Math::Vector3::Zero);
		}

		// 島のデコレーション
		if (frame.contains("decorations"))
		{
			for (const auto& deco : frame["decorations"])
			{
				laneData.m_decorationData.push_back(ParseDecoration(deco));
			}
		}

		// 地形パス
		laneData.m_terrainPath = Utf8ToMultiByte(frame.value("terrainPath", StageManagerConsts::DefaultTerrainPath));

		// ギミック
		if (frame.contains("gimmicks"))
		{
			for (const auto& gimmick : frame["gimmicks"])
			{
				laneData.m_laneGimmickData.push_back(ParseGimmick(gimmick));
			}
		}

		// ピン
		if (frame.contains("pins"))
		{
			for (const auto& pin : frame["pins"])
			{
				laneData.m_lanePinData.push_back(ParsePin(pin));
			}
		}

		// プレイヤー
		if (frame.contains("player"))
		{
			const auto& player = frame["player"];
			laneData.m_playerData.m_position = ParseVector3(player, "position", Math::Vector3::Zero);
			laneData.m_playerData.m_rotation = ParseVector3(player, "rotation", Math::Vector3::Zero);
		}

		return laneData;
	}
}

// ============================================================
// 初期化
// ============================================================

void StageManager::Init()
{
	m_debugWireFrame = std::make_unique<KdDebugWireFrame>();

	if (!LoadStageMasterData())
	{
		// ロード失敗時の処理があるなら書く
	}
}

// ============================================================
// ステージの生成
// ============================================================

void StageManager::BuildAllStageObjects(int laneNumber, StageBuildMode mode)
{
	// 空の生成
	BuildSky();

	// ステージオブジェクトの生成
	BuildStage(laneNumber, mode);
}

void StageManager::BuildStage(int laneNumber, StageBuildMode mode)
{
	// レーン番号の確認
	if (!FindLaneData(laneNumber)) return;

	// 島・島デコレーションの生成
	BuildIslandAndDecorations(laneNumber);

	// メイン地形の生成
	BuildMainTerrain(laneNumber);

	// ギミックの生成
	BuildGimmicks(laneNumber);

	// StageBuildModeが背景なら終了
	if (mode == StageBuildMode::Background) return;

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
	const std::shared_ptr<SkySphere> sky = std::make_shared<SkySphere>(m_stageOverallData.m_skyPath);

	// ゲームシーンの管理リストに追加
	SCENEMGR.AddObject(sky);

	// 後で消せるようにWP持ち
	m_wpSkySphere = sky;
}

void StageManager::BuildIslandAndDecorations(int laneNumber)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// リセット
	ResetIslandAndDecorations();

	// 島の生成
	const std::shared_ptr<Island> island = std::make_shared<Island>(laneData->m_islandData.m_modelPath, laneData->m_islandData.m_islandPos);
	SCENEMGR.AddObject(island);
	m_wpIsland = island;

	// 島のデコレーション生成
	for (const auto& decoData : laneData->m_decorationData)
	{
		// インデックスは現在のリストサイズをそのまま管理番号として付与
		const int decoIndex = static_cast<int>(m_wpIslandDecorations.size());

		// BodyID の範囲を超える場合は、これ以降も生成しない
		if (!PhysicsBodyIDs::IsValidDecorationIndex(decoIndex))
		{
			KdDebugGUI::Instance().AddLog(LogSheet::System, "StageManager: Decoration count exceeds the BodyID limit (%u). The rest are not created.\n", PhysicsBodyIDs::kDecorationMaxCount);
			break;
		}

		const std::shared_ptr<IslandDecoration> islandDeco = std::make_shared<IslandDecoration>(
			decoData.m_modelPath, decoData.m_srtData.m_position, decoData.m_srtData.m_rotation, decoData.m_srtData.m_scale, decoIndex);
		SCENEMGR.AddObject(islandDeco);
		m_wpIslandDecorations.push_back(islandDeco);
	}
}

void StageManager::BuildMainTerrain(int laneNumber)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// リセット
	ResetTerrain();

	// 地形生成
	const std::shared_ptr<MainTerrain> mainTerrain = std::make_shared<MainTerrain>(laneData->m_terrainPath, Math::Vector3::Zero, Math::Quaternion::Identity);
	SCENEMGR.AddObject(mainTerrain);
	m_wpMainTerrain = mainTerrain;
}

void StageManager::BuildGimmicks(int laneNumber)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// リセット
	ResetGimmicks();

	// ギミック生成
	for (const auto& gimmickData : laneData->m_laneGimmickData)
	{
		// インデックスは現在のリストサイズをそのまま管理番号として付与
		const int gimmickIndex = static_cast<int>(m_wpStageGimmicks.size());

		// BodyID の範囲を超える場合は、これ以降も生成しない
		if (!PhysicsBodyIDs::IsValidGimmickIndex(gimmickIndex))
		{
			KdDebugGUI::Instance().AddLog(LogSheet::System, "StageManager: Gimmick count exceeds the BodyID limit (%u). The rest are not created.\n", PhysicsBodyIDs::kGimmickMaxCount);
			break;
		}

		// 有効なタイプでなければスキップ
		const std::shared_ptr<TerrainBase> gimmickObj = CreateGimmick(gimmickData, gimmickIndex);
		if (!gimmickObj) continue;

		// ゲームシーンの管理リストに追加
		SCENEMGR.AddObject(gimmickObj);

		// 後で消せるようにリスト持ち
		m_wpStageGimmicks.push_back(gimmickObj);
	}
}

void StageManager::BuildPins(int laneNumber)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// ピン生成（ハンドラー）
	if (const auto spPinHandler = m_wpPinHandler.lock())
	{
		spPinHandler->SpawnPinsForThisFrame(laneData->m_lanePinData);
	}
}

void StageManager::BuildPlayer(int laneNumber)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// プレイヤー配置
	if (const auto spCharaHandler = m_wpCharaHandler.lock())
	{
		spCharaHandler->SetNextThrow(laneData->m_playerData.m_position, laneData->m_playerData.m_rotation);
	}
}

// ============================================================
// 地形のリセット関連
// ============================================================

void StageManager::ResetSky()
{
	// 天球削除
	if (const auto spSky = m_wpSkySphere.lock())
	{
		spSky->SetExpire();
	}
}

void StageManager::ResetIslandAndDecorations()
{
	// 島削除
	ExpireTerrain(m_wpIsland);

	// デコレーション削除
	for (const auto& wpDeco : m_wpIslandDecorations)
	{
		ExpireTerrain(wpDeco);
	}
	m_wpIslandDecorations.clear();
}

void StageManager::ResetTerrain()
{
	// 地形削除
	ExpireTerrain(m_wpMainTerrain);
}

void StageManager::ResetGimmicks()
{
	// ギミック削除
	for (const auto& wpGimmick : m_wpStageGimmicks)
	{
		ExpireTerrain(wpGimmick);
	}
	m_wpStageGimmicks.clear();
}

// ============================================================
// ステージの再配置
// ============================================================

void StageManager::RespawnStageObjects(int laneNumber, bool isRespawnAllPins)
{
	// レーンデータ
	const StageLaneData* laneData = FindLaneData(laneNumber);
	if (!laneData) return;

	// ピンの再配置
	if (const auto spPinHandler = m_wpPinHandler.lock())
	{
		// 全ピンをリセットするかを確認
		if (isRespawnAllPins)
		{
			spPinHandler->SpawnPinsForThisFrame(laneData->m_lanePinData);
		}
		else
		{
			spPinHandler->CheckAndResetRemainingPins(laneData->m_lanePinData);
		}
	}

	// プレイヤー再配置
	if (const auto spCharaHandler = m_wpCharaHandler.lock())
	{
		spCharaHandler->SetNextThrow(laneData->m_playerData.m_position, laneData->m_playerData.m_rotation);
	}
}

void StageManager::BonusStage(int laneNumber)
{
	// 全部なくなっているかをチェック
	if (const auto spPinHandler = m_wpPinHandler.lock())
	{
		// 残りがあるかによってリスポーンの仕組みが変わる
		RespawnStageObjects(laneNumber, spPinHandler->CheckIsAllPinsFallen());
	}
}

// ============================================================
// ステージデータの保存・読み込み
// ============================================================

bool StageManager::SaveStage(int stageNo)
{
	return SaveStage(GetStagePath(stageNo));
}

bool StageManager::SaveStage(const std::string& filePath)
{
	nlohmann::json rootJson;

	// 1. 天球パス
	rootJson["skyPath"] = MultiByteToUtf8(m_stageOverallData.m_skyPath);

	// 2. フレーム（レーン）配列
	nlohmann::json framesArray = nlohmann::json::array();

	int frameNo = 1;
	for (const auto& lane : m_stageOverallData.m_stageLaneData)
	{
		framesArray.push_back(SaveLane(frameNo, lane));
		frameNo++;
	}

	rootJson["frames"] = framesArray;

	// ファイルへ書き出し（不正な文字があっても、例外を出さずに置き換える）
	std::ofstream file(filePath);
	if (!file.is_open()) return false;

	file << rootJson.dump(StageManagerConsts::JsonIndent, ' ', false, nlohmann::json::error_handler_t::replace);
	return file.good();
}

bool StageManager::LoadStage(int stageNo)
{
	return LoadStage(GetStagePath(stageNo));
}

bool StageManager::LoadStage(const std::string& filePath)
{
	std::ifstream inFile(filePath);
	if (!inFile.is_open()) return false;

	// JSONの構文エラー等の場合は、読み込まない（例外を出さない）
	const nlohmann::json rootJson = nlohmann::json::parse(inFile, nullptr, false);
	if (rootJson.is_discarded()) return false;

	// 0. 現在の情報をリセット
	m_stageOverallData.m_skyPath = "";
	m_stageOverallData.m_stageLaneData.clear();

	try
	{
		// 1. ステージ全体の天球を読み込む
		if (rootJson.contains("skyPath"))
		{
			m_stageOverallData.m_skyPath = Utf8ToMultiByte(rootJson.value("skyPath", StageManagerConsts::DefaultSkyPath));
		}

		// 2. 各フレームのデータを見る
		if (rootJson.contains("frames"))
		{
			for (const auto& frame : rootJson["frames"])
			{
				m_stageOverallData.m_stageLaneData.push_back(ParseLane(frame));
			}
		}
	}
	catch (const nlohmann::json::exception&)
	{
		// 値の型の違いなどで読み込めなかった場合は、途中までのデータを破棄する
		m_stageOverallData.m_skyPath = "";
		m_stageOverallData.m_stageLaneData.clear();
		return false;
	}

	return true;
}

// ============================================================
// マスタデータ
// ============================================================

bool StageManager::LoadStageMasterData()
{
	// ファイルが開けない場合は読み込まない
	std::ifstream file(StageManagerConsts::MasterDataPath);
	if (!file.is_open()) return false;

	// JSONの構文エラー等の場合は、読み込まない
	const nlohmann::json rootJson = nlohmann::json::parse(file, nullptr, false);
	if (rootJson.is_discarded()) return false;

	// 既存データをクリア
	m_stageTable.clear();

	// 配列要素を1つずつ走査して構造体に格納
	for (const auto& item : rootJson)
	{
		if (!item.is_object()) continue;

		StageInfo info;

		// .value(“キー名”, デフォルト値) を使うことで、キーが存在しなくても安全に取得可能
		info.m_stageNo = item.value("stageNo", 0);
		info.m_stageListName = Utf8ToMultiByte(item.value("stageListName", StageManagerConsts::DefaultStageName));
		info.m_stageName = Utf8ToMultiByte(item.value("stageName", StageManagerConsts::DefaultStageName));
		info.m_stageThumbPath = item.value("thumbnail", StageManagerConsts::DefaultThumbnailPath);
		info.m_fallOutLine = item.value("fallOutLine", StageManagerConsts::DefaultFallOutLine);

		// stageNo をキーとしてマップに格納
		if (info.m_stageNo > 0)
		{
			m_stageTable[info.m_stageNo] = info;
		}
	}

	return true;
}

const StageInfo* StageManager::GetStageInfo(int stageNo) const
{
	const auto it = m_stageTable.find(stageNo);
	return (it != m_stageTable.end()) ? &(it->second) : nullptr;
}

const StageInfo* StageManager::GetStageInfo() const
{
	// 現在のステージ番号を見る
	return GetStageInfo(SCENEMGR.GetStageNo());
}

// ============================================================
// ハンドラー
// ============================================================

void StageManager::CreatePinPool()
{
	// ハンドラーがないならリターン
	const auto spPinHandler = m_wpPinHandler.lock();
	if (!spPinHandler) return;

	// ピン種ごとの「最大必要数」を記録するマップ（種類の順に処理するので、std::map で順番を固定する）
	std::map<PinType, size_t> maxRequiredCounts;

	// 各レーンを見てピンごとに最大値を計算
	for (const auto& data : m_stageOverallData.m_stageLaneData)
	{
		// このレーン内でのピン種ごとの個数を一時カウント
		std::map<PinType, size_t> currentLaneCounts;

		// このレーンにあるピンを見てデータを追加
		for (const auto& pin : data.m_lanePinData)
		{
			if (pin.m_type != PinType::Error)
			{
				currentLaneCounts[pin.m_type]++;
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
	for (const auto& [type, count] : maxRequiredCounts)
	{
		spPinHandler->CreatePinPool(type, count);
	}
}

// ============================================================
// エディター用
// ============================================================

const JPH::BodyID& StageManager::GetBodyID(SelectedTargetCategory category, int index)
{
	static const JPH::BodyID invalidBodyID;

	switch (category)
	{
	case SelectedTargetCategory::Decoration:
		// 有効値確認
		if (index >= 0 && static_cast<size_t>(index) < m_wpIslandDecorations.size())
		{
			return GetTerrainBodyID(m_wpIslandDecorations[index], invalidBodyID);
		}
		break;

	case SelectedTargetCategory::Gimmick:
		// 有効値確認
		if (index >= 0 && static_cast<size_t>(index) < m_wpStageGimmicks.size())
		{
			return GetTerrainBodyID(m_wpStageGimmicks[index], invalidBodyID);
		}
		break;

	case SelectedTargetCategory::Pin:
		// 有効確認
		if (index >= 0 && index < BowlingSystemConsts::PinCount)
		{
			// ハンドラーに投げる
			if (const auto spPinHandler = m_wpPinHandler.lock())
			{
				return spPinHandler->GetBodyID(index);
			}
		}
		break;

	case SelectedTargetCategory::Player:
		// ハンドラーに投げる
		if (const auto spCharaHandler = m_wpCharaHandler.lock())
		{
			return spCharaHandler->GetBodyID();
		}
		break;

	default:
		break;
	}

	// 見つからない
	return invalidBodyID;
}

void StageManager::DrawDebugOutline()
{
	// エディットモード中かつ有効なインデックスが選択されている場合のみ
	if (!IsEditMode() || !m_isDebugSphereDraw) return;

	// オブジェクト位置にワイヤーフレームを描画
	m_debugWireFrame->AddDebugSphere(m_debugSpherePos, StageManagerConsts::DebugSphereRadius, kBlueColor);
	m_debugWireFrame->Draw();
}

// ============================================================
// デバッグ
// ============================================================

void StageManager::BuildStage_D(int laneNumber)
{
	// 本体を呼ぶ
	BuildStage(laneNumber);

	// デバッグ用で操作を有効に
	if (const auto spCharaHandler = m_wpCharaHandler.lock())
	{
		if (const auto spBall = spCharaHandler->GetPlayerBall())
		{
			spBall->SetIsInputEnabled(true);
		}
	}
}

// ============================================================
// レーンデータ
// ============================================================

const StageLaneData* StageManager::FindLaneData(int laneNumber) const
{
	const auto& laneDataList = m_stageOverallData.m_stageLaneData;

	// 範囲外なら無し
	if (laneNumber < 0 || static_cast<size_t>(laneNumber) >= laneDataList.size()) return nullptr;

	return &laneDataList[laneNumber];
}

// ============================================================
// シミュレーション（削除予定。変更なし）
// ============================================================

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