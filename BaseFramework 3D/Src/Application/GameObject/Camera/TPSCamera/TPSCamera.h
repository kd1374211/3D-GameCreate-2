#pragma once
#include "../CameraBase.h"

class TPSCamera : public CameraBase
{
public:

	TPSCamera() = default;
	~TPSCamera() override = default;

	// --- 基本サイクル ---
	void Init() override;
	void PostUpdate() override;

	// --- ピボット ---
	void SetPivotToCurrentTarget();		// ピボットを現在のターゲット位置に合わせる

	// --- 回転 ---
	void SetIsCamLocked(bool flg) { m_isCamLocked = flg; }

	// --- 距離 ---
	void SetCamDistMulti(float multi) { m_camDistMulti = multi; }

private:

	// クラス内定数
	struct TPSCameraConsts
	{
		// 追従
		static constexpr float LerpSpeed = 12.0f;		// 追従速度
		static constexpr float MaxDistance = 20.0f;		// ピボットとターゲットの最大距離
		static constexpr float MinDistance = 0.001f;	// これより近ければ一致させる

		// カメラの位置と向き（ピボットから見た）
		static constexpr float LocalPosY = 0.6f;
		static constexpr float LocalPosZ = -3.5f;
		static constexpr float LookDownAngleDeg = 30.0f;	// 見下ろす角度（度）

		// 壁へのめり込み補正
		static constexpr float RayTargetOffsetY = 0.1f;		// ターゲットの少し上を狙ってレイを飛ばす
		static constexpr float WallPushOutDist = 0.4f;		// 壁に当たったとき、壁から離す距離
	};

	// --- ピボット・補正 ---
	void UpdatePivotPos(const Math::Vector3& goalPos, float gameDt);			// ピボット位置を、ターゲットに向けて更新
	void CorrectPosByWall(const std::shared_ptr<KdGameObject>& spTarget);		// カメラが壁にめり込まないよう補正

	// --- メンバ変数 ---
	bool m_isCamLocked = false;
	Math::Matrix m_mLocalRot = Math::Matrix::Identity;
	Math::Vector3 m_currentPivotPos = Math::Vector3::Zero;
	float m_camDistMulti = 1.0f;
};