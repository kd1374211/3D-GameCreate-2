#pragma once
#include "../CameraBase.h"

class PointTargetCamera : public CameraBase
{
public:

	PointTargetCamera() = default;
	~PointTargetCamera() override = default;

	// --- 初期化 ---
	using CameraBase::Init;							// 基底の Init() も隠さない
	void Init(const Math::Vector3& targetPos);

	// --- 基本サイクル ---
	void PostUpdate() override;

	// --- 移動 ---
	void MoveCamera();		// 矢印キーとZ/Xキーで、ターゲットと視点を平行移動する
	void RotateCamera();	// マウスの横移動で、視点を中心にターゲットを回す

	// --- ターゲット・視点 ---
	void SetTargetPoint(const Math::Vector3& target);	// 見る先
	void SetViewPoint(const Math::Vector3& point);		// 見る元
	void MoveTargetPoint(const Math::Vector3& target);	// 見る先を移動し、視点も基準の位置へ移す

	// --- ゲッター ---
	const Math::Vector3& GetCurrentViewPoint() const { return m_viewPoint; }

private:

	// クラス内定数
	struct PointTargetCameraConsts
	{
		static constexpr float MovePerFrame = 0.2f;		// 1フレームあたりの移動量
		static constexpr float ViewOffsetY = 0.7f;		// ターゲットから見た、視点の基準位置
		static constexpr float ViewOffsetZ = -3.0f;
	};

	// --- メンバ変数 ---

	// 見る先・見る元
	Math::Vector3 m_targetPoint = Math::Vector3::Zero;
	Math::Vector3 m_viewPoint = Math::Vector3::Zero;
};