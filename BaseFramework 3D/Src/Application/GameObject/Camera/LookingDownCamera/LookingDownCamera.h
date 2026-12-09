#pragma once
#include "../CameraBase.h"

class TerrainBase;

// ステージを真上から見下ろすカメラ（現在は使っていない）
class LookingDownCamera : public CameraBase
{
public:

	LookingDownCamera() = default;
	~LookingDownCamera() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void PostUpdate() override;

	// --- 設定 ---
	void CalcViewPointYFromMainTerrain();	// メイン地形を基準に、見下ろし基準位置を算出
	void SetViewPointXZ(float x, float z) { m_viewPos.x = x; m_viewPos.z = z; }	// XZ座標を設定

private:

	// クラス内定数
	struct LookingDownCameraConsts
	{
		// カーソル速度関連
		static constexpr float CursorSpeedLimit = 1000.0f;

		// カメラ移動関連
		static constexpr float CameraMoveSpeed = 0.015f;	// カメラ移動速度
		static constexpr float CameraMovePosLimit = 25.0f;	// カメラ移動範囲MAX

		// カメラ位置・向き関連
		static constexpr float LookingDownPosY = 10.0f;		// どれだけ上から見るか
		static constexpr float LookDownAngleDeg = 90.0f;	// 真下を向く角度（度）

		// 隠す範囲
		static constexpr float HidingAreaHalf = 2.0f;		// XZ半径
		static constexpr float HidingAreaY = 100.0f;		// Yの下方向
	};

	// --- 移動 ---
	void MoveByCursor(float gameDt);	// 左クリックしながらのカーソル移動で、カメラを移動する
	void ResetStoredCursorMove() { m_storedTotalCursorMove = Math::Vector2::Zero; }	// カーソル蓄積をリセット

	// --- 邪魔なオブジェクトの非表示 ---
	void CheckHidingObject();	// 邪魔な地形を隠す
	void ResetHiddenObjects();	// 隠した地形を戻す

	// --- メンバ変数 ---

	// 蓄積カーソル移動距離
	Math::Vector2 m_storedTotalCursorMove = Math::Vector2::Zero;

	// Y座標はどこか
	float m_lookingDownPosY = 0.0f;

	// 現在の座標
	Math::Vector3 m_viewPos = Math::Vector3::Zero;

	// 隠した地形の UserData のリスト
	std::vector<uint64_t> m_hiddenObjectList;
};