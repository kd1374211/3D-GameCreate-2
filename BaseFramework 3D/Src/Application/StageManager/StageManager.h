#pragma once
#include "../GameObject/Terrain/StageObjectInclude.h"
#include "../Const/BowlingSystemConst.h"
#include "../Const/PinTypes.h"
#include "../Const/StageDataConsts.h"

enum class StageMode
{
	Edit,   // エディットモード（物理停止・編集可能）
	Play    // プレイモード（物理動作・編集不可）
};

// ステージ生成をどこまでするか
enum class StageBuildMode
{
	Full,       // 本編用（地形＋天球＋プレイヤー＋ピン＋ギミック等）
	Background  // 背景用（地形＋天球のみ）
};

struct StageInfo
{
	int m_stageNo = 0;				//ステージ番号
	std::string m_stageListName;	//リスト上でのステージ名
	std::string m_stageName;		//詳細上でのステージ名（本当の名前）
	std::string m_stageThumbPath;	//サムネイル画像パス
	float m_fallOutLine = -8.0f;	//落下死境界
};

// 事前シミュレーション結果まとめ構造体
struct SimulationResult
{
	int m_totalSteps = 0;			// 総ステップ数
	bool m_isAllPinsFallen = false;	// ピンが全部倒れたか（ストライク終了か）
	int m_lastPinHitStep = -1;		// ボールが最後にピンに触れたステップ（未接触時は -1）
};

class PinHandler;
class CharaHandler;
enum class PinType;
class TerrainBase;

class StageManager
{
public:

	//初期化
	void Init();

	// 全体の生成
	void BuildAllStageObjects(int laneNumber = BowlingSystemConsts::StartFrame, StageBuildMode mode = StageBuildMode::Full);
	// ステージオブジェクトの生成
	void BuildStage(int laneNumber = BowlingSystemConsts::StartFrame, StageBuildMode mode = StageBuildMode::Full);

	// 空の生成
	void BuildSky();

	// ステージの生成(分割)
	void BuildIslandAndDecorations(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildMainTerrain(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildGimmicks(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildPins(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildPlayer(int laneNumber = BowlingSystemConsts::StartFrame);

	// 同じステージでピンなどを再配置
	void RespawnStageObjects(int laneNumber = BowlingSystemConsts::StartFrame, bool isRespawnAllPins = false);
	void BonusStage(int laneNumber = BowlingSystemConsts::StartFrame);

	// ステージデータの保存・読み込み
	bool SaveStage(int stageNo);
	bool SaveStage(const std::string& filePath);
	bool LoadStage(int stageNo);
	bool LoadStage(const std::string& filePath);

	// デバッグ
	void BuildStage_D(int laneNumber = 0);

	//ゲッター（カメラ用）
	std::weak_ptr<TerrainBase>& GetTerrain() { return m_wpMainTerrain; }

	// モード切り替え関連
	void SetMode(StageMode mode);
	StageMode GetMode() const { return m_mode; }
	bool IsEditMode() const { return m_mode == StageMode::Edit; }

	// ギミック停止
	void SetIsGimmickStop(bool flg) { m_isGimmickStop = flg; }
	bool GetIsGimmickStop()const { return m_isGimmickStop; }

	// アウトラインの位置を設定
	void SetDebugOutlinePos(bool isSelect, const Math::Vector3& pos) {
		m_debugSpherePos = pos;
		m_isDebugSphereDraw = isSelect;
	}

	// 選択時アウトライン追加
	void DrawDebugOutline();

	// ステージ番号からマスタ情報を取得（存在しない場合は nullptr）
	const StageInfo* GetStageInfo(int stageNo) const;
	const StageInfo* GetStageInfo() const;

	//ステージ数ゲッター（仮置き）
	int GetMaxStageNo()const { return static_cast<int>(m_stageTable.size()); }
	int GetMinStageNo()const { return 1; }

	// ピンハンドラー登録
	void RegistPinHandler(std::shared_ptr<PinHandler> handler) { m_wpPinHandler = handler; }
	// ピンハンドラーにプールを作成
	void CreatePinPool();

	// キャラハンドラー登録
	void RegistCharaHandler(std::shared_ptr<CharaHandler> handler) { m_wpCharaHandler = handler; }

	// エディター用
	StageOverallData& WorkStageData() { return m_stageOverallData; }

	// エディター用
	// 選択中のオブジェクトのBodyIDを取得
	const JPH::BodyID& GetBodyID(SelectedTargetCategory category, int index);

	// シミュレーション世界の作成と実行
	SimulationResult RunSimulationWorld(const Math::Vector3& startPos, const Math::Vector3& direction, float power);	// ★Changed

private:

	//いつもの
	StageManager() {}
	~StageManager() { Release(); }

	//マスターデータ読み込み
	bool LoadStageMasterData();

	void Release();

	// 地形のリセット関連
	void ResetSky();
	void ResetIslandAndDecorations();
	void ResetTerrain();
	void ResetGimmicks();

	//ステージパス生成
	std::string GetStagePath(int stageNo)
	{
		char path[64];

		snprintf(path, sizeof(path), "Asset/Data/StageData/Stage%02d.json", stageNo);

		return std::string(path);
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

	// Jsonの要素確認をして変換するヘルパー(Quarternion)
	Math::Quaternion ParseQuaternion(const nlohmann::json& j, const std::string& key, const Math::Quaternion& defaultValue)
	{
		if (j.contains(key) && j[key].is_array() && j[key].size() >= 4)
		{
			return { j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>(), j[key][3].get<float>() };
		}
		return defaultValue;
	}

	struct GimmickTypeName
	{
		std::string m_str;
		GimmickType m_type;
	};

	// GimmickTypeとstringの対応データ
	const std::list<GimmickTypeName> GimmickTypeNameData =
	{
		GimmickTypeName("Goal",GimmickType::FinishArea),
		GimmickTypeName("SpeedUp",GimmickType::SpeedUpArea),
		GimmickTypeName("RotatingTerrain",GimmickType::RotatingTerrain),
		GimmickTypeName("MovingTerrain",GimmickType::MovingTerrain)
	};

	// ギミックタイプ文字列をindexに変換する関数
	const GimmickType ConvertGimmickTypeStringToEnum(std::string str);

	// indexをギミックタイプ文字列に変換する関数
	const std::string ConvertGimmickTypeEnumToString(GimmickType type);

	//オブジェクトのリスト管理
	std::weak_ptr<KdGameObject> m_wpSkySphere;
	std::weak_ptr<TerrainBase> m_wpIsland;
	std::weak_ptr<TerrainBase> m_wpMainTerrain;
	std::vector<std::weak_ptr<TerrainBase>> m_wpIslandDecorations;
	std::vector<std::weak_ptr<TerrainBase>> m_wpStageGimmicks;

	// ステージデータ
	StageOverallData m_stageOverallData;

	StageMode m_mode = StageMode::Play; // 初期状態はエディットモード
	bool m_isGimmickStop = true;
	Math::Vector3 m_debugSpherePos = Math::Vector3::Zero;
	bool m_isDebugSphereDraw = false;

	//デバッグ用
	std::unique_ptr<KdDebugWireFrame> m_debugWireFrame;

	// stageNo をキーにしたマスタデータ保持用マップ
	std::unordered_map<int, StageInfo> m_stageTable;

	// ピンハンドラーweak
	std::weak_ptr<PinHandler> m_wpPinHandler;

	// キャラハンドラーweak
	std::weak_ptr<CharaHandler> m_wpCharaHandler;

public:

	static StageManager& Instance()
	{
		static StageManager instance;
		return instance;
	}

};

#define STAGEMGR StageManager::Instance()