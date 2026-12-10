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
	int m_stageNo = 0;				// ステージ番号
	std::string m_stageListName;	// リスト上でのステージ名
	std::string m_stageName;		// 詳細上でのステージ名（本当の名前）
	std::string m_stageThumbPath;	// サムネイル画像パス
	float m_fallOutLine = -8.0f;	// 落下死境界
};

// 事前シミュレーション結果まとめ構造体（削除予定）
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

	static StageManager& Instance()
	{
		static StageManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	StageManager(const StageManager&) = delete;
	StageManager& operator=(const StageManager&) = delete;
	StageManager(StageManager&&) = delete;
	StageManager& operator=(StageManager&&) = delete;

	// --- 初期化 ---
	void Init();

	// --- ステージの生成 ---
	void BuildAllStageObjects(int laneNumber = BowlingSystemConsts::StartFrame, StageBuildMode mode = StageBuildMode::Full);	// 全体の生成
	void BuildStage(int laneNumber = BowlingSystemConsts::StartFrame, StageBuildMode mode = StageBuildMode::Full);			// ステージオブジェクトの生成
	void BuildSky();																										// 空の生成

	// ステージの生成(分割)
	void BuildIslandAndDecorations(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildMainTerrain(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildGimmicks(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildPins(int laneNumber = BowlingSystemConsts::StartFrame);
	void BuildPlayer(int laneNumber = BowlingSystemConsts::StartFrame);

	// --- ステージの再配置（同じステージでピンなどを再配置） ---
	void RespawnStageObjects(int laneNumber = BowlingSystemConsts::StartFrame, bool isRespawnAllPins = false);
	void BonusStage(int laneNumber = BowlingSystemConsts::StartFrame);

	// --- ステージデータの保存・読み込み ---
	bool SaveStage(int stageNo);
	bool SaveStage(const std::string& filePath);
	bool LoadStage(int stageNo);
	bool LoadStage(const std::string& filePath);

	// --- モード ---
	void SetMode(StageMode mode) { m_mode = mode; }
	StageMode GetMode() const { return m_mode; }
	bool IsEditMode() const { return m_mode == StageMode::Edit; }

	// ギミック停止
	void SetIsGimmickStop(bool flg) { m_isGimmickStop = flg; }
	bool GetIsGimmickStop() const { return m_isGimmickStop; }

	// --- マスタデータ ---
	const StageInfo* GetStageInfo(int stageNo) const;	// ステージ番号からマスタ情報を取得（存在しない場合は nullptr）
	const StageInfo* GetStageInfo() const;				// 現在のステージのマスタ情報

	int GetMaxStageNo() const { return static_cast<int>(m_stageTable.size()); }	// ステージ数ゲッター（仮置き）
	int GetMinStageNo() const { return 1; }

	// --- ハンドラー ---
	void RegistPinHandler(const std::shared_ptr<PinHandler>& handler) { m_wpPinHandler = handler; }			// ピンハンドラー登録
	void CreatePinPool();																					// ピンハンドラーにプールを作成
	void RegistCharaHandler(const std::shared_ptr<CharaHandler>& handler) { m_wpCharaHandler = handler; }	// キャラハンドラー登録

	// --- ゲッター（カメラ用） ---
	const std::weak_ptr<TerrainBase>& GetTerrain() const { return m_wpMainTerrain; }

	// --- エディター用 ---
	StageOverallData& WorkStageData() { return m_stageOverallData; }

	// 選択中のオブジェクトのBodyIDを取得（無ければ無効な ID）
	const JPH::BodyID& GetBodyID(SelectedTargetCategory category, int index);

	// アウトラインの位置を設定
	void SetDebugOutlinePos(bool isSelect, const Math::Vector3& pos)
	{
		m_debugSpherePos = pos;
		m_isDebugSphereDraw = isSelect;
	}

	// 選択時アウトライン追加
	void DrawDebugOutline();

	// --- デバッグ ---
	void BuildStage_D(int laneNumber = 0);

	// --- シミュレーション（削除予定） ---
	// シミュレーション世界の作成と実行
	SimulationResult RunSimulationWorld(const Math::Vector3& startPos, const Math::Vector3& direction, float power);

private:

	StageManager() = default;
	~StageManager() = default;

	// --- マスターデータ ---
	bool LoadStageMasterData();

	// --- レーンデータ ---
	// レーン番号のデータを取得（範囲外なら nullptr）
	const StageLaneData* FindLaneData(int laneNumber) const;

	// --- 地形のリセット関連 ---
	void ResetSky();
	void ResetIslandAndDecorations();
	void ResetTerrain();
	void ResetGimmicks();

	// --- メンバ変数 ---

	// オブジェクトのリスト管理
	std::weak_ptr<KdGameObject> m_wpSkySphere;
	std::weak_ptr<TerrainBase> m_wpIsland;
	std::weak_ptr<TerrainBase> m_wpMainTerrain;
	std::vector<std::weak_ptr<TerrainBase>> m_wpIslandDecorations;
	std::vector<std::weak_ptr<TerrainBase>> m_wpStageGimmicks;

	// ステージデータ
	StageOverallData m_stageOverallData;

	StageMode m_mode = StageMode::Play;	// 初期状態はプレイモード
	bool m_isGimmickStop = true;

	// デバッグ用
	Math::Vector3 m_debugSpherePos = Math::Vector3::Zero;
	bool m_isDebugSphereDraw = false;
	std::unique_ptr<KdDebugWireFrame> m_debugWireFrame;

	// stageNo をキーにしたマスタデータ保持用マップ
	std::unordered_map<int, StageInfo> m_stageTable;

	// ハンドラー
	std::weak_ptr<PinHandler> m_wpPinHandler;
	std::weak_ptr<CharaHandler> m_wpCharaHandler;
};

#define STAGEMGR StageManager::Instance()