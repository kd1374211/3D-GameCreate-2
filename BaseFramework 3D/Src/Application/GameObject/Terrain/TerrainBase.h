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
	void Update() override {}
	void DrawLit() override;
	void GenerateDepthMapFromLight() override;

	// --- 裏シミュレーション ---
	// クローン生成（派生クラスでオーバーライド）
	virtual std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* /*simWorld*/) const { return nullptr; }

	// --- 設定 ---
	void SetPos(const Math::Vector3& a_pos) { m_pos = a_pos; }	// 座標のメンバだけを変更する（物理ボディ・描画行列には反映しない）
	void SetIsDraw(bool isDraw) { m_isDraw = isDraw; }			// 描画フラグ切り替え
	void RegistToCamera(bool isRegistToLDCamera = false);		// カメラに登録

	// --- 物理ボディ ---
	const JPH::BodyID& GetBodyID() const;	// BodyID取得（ボディが無い場合は無効な ID）
	void ReleasePhysics();					// 物理ボディを今すぐ解放する（同じ BodyID でボディを作り直す前など）

	// DEBUG
	// 生成した地形のBodyIDをログに追加
	void AddLogBodyID(const std::string& name) const
	{
		if (m_cPhysics) m_cPhysics->AddLogBodyID(name);
	}

protected:

	// 地形のモデルと物理ボディを用意して、座標・行列を設定し、カメラに登録する（派生クラスのコンストラクタから呼ぶ）
	// bodyID が有効なら、その ID でボディを作る（無効なら自動で割り当てる）
	void SetupTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot,
		const Math::Vector3& scale, const JPH::BodyID& bodyID, bool isRegistToLDCamera);

	// 裏シミュレーション用：基底クラス共通の物理ボディ・座標・スケールの複製ヘルパー
	void CopyBaseSimulationData(const TerrainBase& src, PhysicsWorld* simWorld);

	std::shared_ptr<KdModelData> m_model = nullptr;
	Math::Vector3 m_pos = Math::Vector3::Zero;
	Math::Quaternion m_rot = Math::Quaternion::Identity;
	Math::Vector3 m_scale = Math::Vector3::One;

	// 物理コンポーネント
	std::shared_ptr<PhysicsComponent> m_cPhysics;

	// 描画するか
	bool m_isDraw = true;
};