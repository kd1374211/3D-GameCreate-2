#pragma once
#include "../CameraBase.h"

// ステージを自由に見るカメラ
class FreeCamera : public CameraBase
{
public:

	FreeCamera() = default;
	~FreeCamera() override = default;

	// --- 基本サイクル ---
	void Update() override;		// 入力から移動量を決める
	void PostUpdate() override;	// 当たり判定を考慮して移動し、行列を作る

private:

	// クラス内定数
	struct FreeCameraConsts
	{
		// カメラ移動関連
		static constexpr float CameraMoveSpeed = 6.0f;		// カメラ移動速度
		static constexpr float MinMoveLengthSq = 1e-8f;		// これ以下の移動量なら動かさない（静止時の振動防止）

		static constexpr float CameraMoveMinXZ = -40.0f;
		static constexpr float CameraMoveMaxXZ = 40.0f;
		static constexpr float CameraMoveMinY = -10.0f;
		static constexpr float CameraMoveMaxY = 20.0f;

		// カメラ当たり判定
		static constexpr float CamHitRadius = 0.1f;			// カメラの当たり判定の球の半径
		static constexpr float MinPenetrationDepth = 0.001f;	// これ以上めり込んでいたら押し戻す
		static constexpr float SkinWidth = 0.005f;			// 壁から手前で止める距離
		static constexpr int MaxSlideIteration = 3;			// 壁ずりの最大反復回数
		static constexpr float MinSlideLength = 0.0001f;		// 残りの移動量がこれ未満なら打ち切る
		static constexpr float SameSurfaceDot = 0.99f;		// 法線の内積がこれ以上なら同じ面とみなす
		static constexpr float MinCreaseLengthSq = 1e-6f;		// 2面の交線がこれ以下なら角として扱わない
		static constexpr float AngularEpsilon = 1e-6f;		// 回転補間を行う角速度の閾値
	};

	// --- 移動 ---
	void ResolvePenetration(Math::Vector3& pos) const;							// めり込みを解消する
	void SlideMove(Math::Vector3& pos, const Math::Vector3& move) const;		// 壁にぶつかったら沿って滑りながら移動する

	// ボディの物理確定値・速度と端数時間から、補間後のワールド変換行列（CenterOfMass基準）を計算する
	JPH::RMat44 CalcInterpolatedTransform(const JPH::Body& body, float remainTime) const;

	// --- メンバ変数 ---

	// 移動量
	Math::Vector3 m_move = Math::Vector3::Zero;
};