#pragma once
#include "../../SceneUIHelper.h"

// 紙吹雪を降らせる画面演出（GameUIObjects が持つ）
class ConfettiSpawner
{
public:

	ConfettiSpawner();
	~ConfettiSpawner() = default;

	// --- 基本サイクル ---
	void Update(float dt);
	void DrawSprite();

	// --- 操作 ---
	void StartSpawn();		// 紙吹雪を降らせ始める
	void StopAndClear();	// 降らせるのをやめて、今ある紙吹雪も全部消す

private:

	// クラス内定数
	struct ConfettiSpawnerConsts
	{
		// 画像
		static constexpr const char* SquareTexPath = "Asset/Textures/UI/SceneUI/Game/RandomColoredSquare.png";

		// 1F毎の出現確率（1 / この値）
		static constexpr int ConfettiSpawnChance = 8;

		// 各ランダム要素の最大・最小
		static constexpr float ScaleMin = 0.5f;
		static constexpr float ScaleMax = 0.9f;

		static constexpr float PosXMin = -600.0f;
		static constexpr float PosXMax = 600.0f;

		static constexpr float MoveSpeedMin = 70.0f;
		static constexpr float MoveSpeedMax = 150.0f;

		static constexpr float MoveDirMin = -10.0f;
		static constexpr float MoveDirMax = 10.0f;

		static constexpr float RotateSpeedMin = 10.0f;
		static constexpr float RotateSpeedMax = 70.0f;

		// 色は、RGBの合計がこの値を超えるようにする
		static constexpr float ColorTotalValueMin = 1.0f;

		// 召喚位置
		static constexpr float StartPosY = 380.0f;

		// 消去位置
		static constexpr float ExpirePosX = 670.0f;
		static constexpr float ExpirePosY = 390.0f;
	};

	// 紙吹雪1枚
	struct Confetti
	{
		Math::Vector3 m_pos = Math::Vector3::Zero;		// 座標
		Math::Vector3 m_moveDir = Math::Vector3::Zero;	// 落下方向（正規化済み）
		float m_fallSpeed = 0.0f;						// 落下速度
		float m_rotateSpeed = 0.0f;						// 回転速度
		float m_angleDeg = 0.0f;						// 現在の角度
		float m_scale = 1.0f;							// サイズ
		Math::Color m_color = Math::Color(1.0f, 1.0f, 1.0f, 1.0f);	// 色
	};

	// 紙吹雪を1枚召喚する
	void SpawnConfetti();

	// --- メンバ変数 ---

	// 召喚中か
	bool m_isSpawning = false;

	// 紙吹雪のリスト
	std::vector<Confetti> m_confettiList;

	// 紙吹雪の画像
	std::shared_ptr<KdTexture> m_squareTex = nullptr;

	// 表示用キャンバス
	SceneUIHelper::WindowCanvas m_canvas;
};