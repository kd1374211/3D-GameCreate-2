#pragma once
#include "../../Component/PhysicsComponent/PhysicsComponent.h"
#include "../../Const/PhysicsMaterialConsts.h"

// 前方宣言
class PhysicsWorld;

class TerrainBase : public KdGameObject
{
public:

	TerrainBase() = default;
	~TerrainBase() override = default;

	// --- 基本サイクル ---
	void DrawLit() override;
	void GenerateDepthMapFromLight() override;

	// --- 設定 ---
	void SetPos(const Math::Vector3& a_pos) { m_pos = a_pos; }	// 座標のメンバだけを変更する（物理ボディ・描画行列には反映しない）
	void SetIsDraw(bool isDraw) { m_isDraw = isDraw; }			// 描画フラグ切り替え

	// --- カメラ・物理ボディ ---
	void RegistToCamera(bool isRegistToLDCamera = false);	// カメラに登録
	const JPH::BodyID& GetBodyID() const;					// BodyID取得（ボディが無い場合は無効な ID）
	void ReleasePhysics();									// 物理ボディを今すぐ解放する（同じ BodyID でボディを作り直す前など）

	// --- 裏シミュレーション ---
	// クローン生成（派生クラスでオーバーライド）
	virtual std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* /*simWorld*/) const { return nullptr; }

	// DEBUG
	// 生成した地形のBodyIDをログに追加
	void AddLogBodyID(const std::string& name) const
	{
		if (m_cPhysics) m_cPhysics->AddLogBodyID(name);
	}

protected:

	// --- クラス内定数 ---
	struct TerrainBaseConsts
	{
		static constexpr const char* WayPointDotModelPath = "Asset/Models/Terrain/StageGimmicks/WayPoint/WayPointDot.gltf";	// エディター用の点モデル
		static constexpr const char* ModelCenterNodeName = "ModelCenterPoint";												// モデルの中心点ノード
		static constexpr float AngularEpsilon = 1e-5f;																		// 角速度がほぼ0とみなす値
	};

	// --- 初期化（派生クラス向け） ---
	// 静的な地形：モデルと物理ボディを用意して、座標・行列を設定し、カメラに登録する
	// bodyID が有効なら、その ID でボディを作る（無効なら自動で割り当てる）
	void SetupTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot,
		const Math::Vector3& scale, const JPH::BodyID& bodyID, bool isRegistToLDCamera);

	// 動く地形（キネマティック）：モデルと物理ボディを用意して、座標・行列を設定し、カメラ（見下ろしカメラ含む）に登録する
	void SetupKinematicTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot,
		const Math::Vector3& scale, const JPH::BodyID& bodyID, const Math::Vector3& rotPivotOffset = Math::Vector3::Zero);

	// センサーの箱エリア（静的）：size の箱ボディを用意して、座標・スケール・行列を設定する
	void SetupSensorArea(const Math::Vector3& pos, const Math::Quaternion& rot, const Math::Vector3& size,
		const JPH::ObjectLayer& layer, const JPH::BodyID& bodyID);

	// --- 物理との同期・補間（動く地形向け） ---
	void SyncFromPhysics();											// PostJoltUpdate から：Step直後の確定座標・回転と、補間に使う速度を保存する
	void UpdateDrawMatrix(const Math::Vector3& pivotPos = Math::Vector3::Zero);	// PostUpdate から：端数時間ぶん補間した描画用のワールド行列を作る（pivotPos は回転軸の座標）

	// --- モデル ---
	Math::Vector3 GetModelCenterPos() const;	// モデルの中心点ノードの位置（無ければゼロ）

	// --- 裏シミュレーション ---
	bool IsSimulation() const { return m_cPhysics && m_cPhysics->IsSimulation(); }	// 裏シミュレーション用のオブジェクトか
	void CopyBaseSimulationData(const TerrainBase& src, PhysicsWorld* simWorld);	// 基底クラス共通の物理ボディ・座標・スケールの複製ヘルパー

	// --- メンバ ---
	std::shared_ptr<KdModelData> m_model = nullptr;
	Math::Vector3 m_pos = Math::Vector3::Zero;			// 物理の確定座標（描画用の補間値は m_mWorld にだけ入れる）
	Math::Quaternion m_rot = Math::Quaternion::Identity;	// 物理の確定回転
	Math::Vector3 m_scale = Math::Vector3::One;

	// 物理コンポーネント
	std::shared_ptr<PhysicsComponent> m_cPhysics;

	// 描画するか
	bool m_isDraw = true;

private:

	// --- 初期化の共通処理 ---
	// モデルのロード、物理ボディ生成、座標・行列の設定、カメラ登録を行う
	void SetupModelTerrain(const std::string& modelPath, PhysicsInitData& initData, bool isRegistToLDCamera);

	// 座標・回転・スケールからワールド行列を作り直す
	void RefreshWorldMatrix();

	// --- メンバ（PostJoltUpdate で保存する物理状態。PostUpdate の補間で使う） ---
	Math::Vector3 m_cachedLinearVel = Math::Vector3::Zero;
	Math::Vector3 m_cachedAngularVel = Math::Vector3::Zero;
};