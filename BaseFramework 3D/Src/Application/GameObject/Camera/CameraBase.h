#pragma once
#include "../../Physics/PhysicsLayer.h"

class CameraBase : public KdGameObject
{
public:

	CameraBase() = default;
	~CameraBase() override = default;

	// --- 基本サイクル ---
	void Init() override;
	void PreDraw() override;

	// --- ターゲット ---
	void SetTarget(const std::shared_ptr<KdGameObject>& target);
	std::weak_ptr<KdGameObject> GetTarget() const { return m_wpTarget; }

	// --- カメラ本体 ---
	const std::shared_ptr<KdCamera>& GetCamera() const { return m_spCamera; }	// 変更しない（見るだけ）
	std::shared_ptr<KdCamera> WorkCamera() const { return m_spCamera; }			// 中身を変更するかもしれない

	// --- 回転 ---
	void SetDegAng(const Math::Vector3& degAng) { m_degAng = degAng; }
	const Math::Vector3& GetDegAng() const { return m_degAng; }

	Math::Matrix GetRotationMatrix() const
	{
		return Math::Matrix::CreateFromYawPitchRoll(
			DirectX::XMConvertToRadians(m_degAng.y),
			DirectX::XMConvertToRadians(m_degAng.x),
			DirectX::XMConvertToRadians(m_degAng.z));
	}

	Math::Matrix GetRotationYMatrix() const
	{
		return Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(m_degAng.y));
	}

	void SetRotationMatrix(const Math::Matrix& mRot) { m_mRotation = mRot; }

	// --- 当たり判定 ---
	// カメラが衝突を判定するボディの登録
	void RegistHitObject(const JPH::BodyID& id)
	{
		m_hitObjList->AddBody(id);
		m_hitBodyIDs.push_back(id);
	}

	// --- 有効状態 ---
	void SetIsDefault(bool flg) { m_isDefault = flg; }
	bool GetIsDefault() const { return m_isDefault; }

protected:

	// クラス内定数
	struct CameraBaseConsts
	{
		static constexpr float MouseRotateSpeed = 0.15f;	// マウス移動量に対する回転角度（度）の補正値
		static constexpr float PitchMin = -60.0f;			// 縦回転の下限（度）
		static constexpr float PitchMax = 60.0f;			// 縦回転の上限（度）
	};

	// --- マウスによる回転 ---
	void UpdateRotateByMouse();			// 縦横の回転
	float UpdateRotateYOnlyByMouse();	// 横だけ回転し、回した角度（度）を返す（マウス固定中でなければ 0）

	// --- 入力 ---
	bool IsKeyDown(int key) const;		// 押された、または押され続けているか

	// --- メンバ変数 ---

	// カメラ回転用角度
	Math::Vector3 m_degAng = Math::Vector3::Zero;

	std::shared_ptr<KdCamera> m_spCamera = nullptr;
	std::weak_ptr<KdGameObject> m_wpTarget;

	// Jolt のボディフィルター式の、衝突判定リスト（宣言時に作る）
	std::shared_ptr<AdditionTypeBodyFilter> m_hitObjList = std::make_shared<AdditionTypeBodyFilter>(true);
	std::vector<JPH::BodyID> m_hitBodyIDs;

	Math::Matrix m_mLocalPos = Math::Matrix::Identity;
	Math::Matrix m_mRotation = Math::Matrix::Identity;

	// 有効状態か
	bool m_isDefault = false;
};