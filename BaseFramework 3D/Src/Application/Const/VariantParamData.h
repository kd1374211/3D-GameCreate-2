#pragma once
#include <variant>

// 各ギミック固有のパラメータ構造体

// ゴールエリア（位置・サイズ・回転のみなので固有パラメータは無し）
struct FinishAreaParams
{};

// 加速エリア（位置・サイズ・回転のみなので固有パラメータは無し）
struct SpeedUpAreaParams
{};

// 回転する地形
struct RotatingParams
{
	// 回転モード
	enum class RotateMode { Circle, Bounce };

	std::string m_modelPath = "Asset/Models/Terrain/StageGimmicks/RotatingWall1/RotatingWall1.gltf";
	float m_rotateSpeed = 1.0f;
	Math::Vector3 m_rotPivotPosOfs = Math::Vector3::Zero;

	RotateMode m_rotateMode = RotateMode::Circle;
	float m_bounceDeg = 0.0f;
};

// 移動する地形
struct MovingParams
{
	// 移動パターン
	enum class MovePattern { Linear, Easing };

	std::string m_modelPath = "Asset/Models/Terrain/StageGimmicks/MovingWall1/MovingWall1.gltf";
	MovePattern m_movePattern = MovePattern::Linear;
	float m_speed = 1.0f;

	// 往復用
	Math::Vector3 m_startPos = { 0.0f, 0.0f, 0.0f };
	std::vector<Math::Vector3> m_waypoints;		// 中継点（任意数）
	Math::Vector3 m_goalPos = { 0.0f, 0.0f, 0.0f };
	float m_stopTime = 0.0f;					// 各チェックポイントで停止している時間
};

// ギミック固有パラメータのバリアント型
using GimmickParam = std::variant<FinishAreaParams, SpeedUpAreaParams, RotatingParams, MovingParams>;