#pragma once

struct MouseTexturesConsts
{
	// ガイド表示用テクスチャの種類
	enum class MouseAndKeyTexType
	{
		Mouse_LeftClick,
		Mouse_LeftClickRelease,
		Mouse_RightClick,
		Mouse_Move,
		Mouse_LeftHoldMove,
		Mouse_Move_Horizonal,
		Mouse_Move_Horizonal_Locked,
		Mouse_UpAndRightClickRelease,
		Key_WASD,
		Key_SpaceAndCtrl,
		Number
	};

	// 種類 → テクスチャパス
	static inline const std::map<MouseAndKeyTexType, std::string> MouseAndKeyTypeTexPath =
	{
		{ MouseAndKeyTexType::Mouse_LeftClick,               "Asset/Textures/UI/Guide/MouseLeftClick.png" },
		{ MouseAndKeyTexType::Mouse_LeftClickRelease,        "Asset/Textures/UI/Guide/MouseLeftRelease.png" },
		{ MouseAndKeyTexType::Mouse_RightClick,              "Asset/Textures/UI/Guide/MouseRightClick.png" },
		{ MouseAndKeyTexType::Mouse_Move,                    "Asset/Textures/UI/Guide/MouseMove.png" },
		{ MouseAndKeyTexType::Mouse_LeftHoldMove,            "Asset/Textures/UI/Guide/MouseHoldMove.png" },
		{ MouseAndKeyTexType::Mouse_Move_Horizonal,          "Asset/Textures/UI/Guide/MouseMoveHorizonal.png" },
		{ MouseAndKeyTexType::Mouse_Move_Horizonal_Locked,   "Asset/Textures/UI/Guide/MouseMoveHorizonalLocked.png" },
		{ MouseAndKeyTexType::Mouse_UpAndRightClickRelease,  "Asset/Textures/UI/Guide/MouseUpAndRelease.png" },
		{ MouseAndKeyTexType::Key_WASD,                      "Asset/Textures/UI/Guide/KeyGuide_WASD.png" },
		{ MouseAndKeyTexType::Key_SpaceAndCtrl,              "Asset/Textures/UI/Guide/KeyGuide_SpaceCtrl.png" },
	};
};

// テクスチャパス取得関数（未登録の種類は "Error" を返す）
inline const std::string& GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType type)
{
	static const std::string unregisteredPath = "Error";

	const auto it = MouseTexturesConsts::MouseAndKeyTypeTexPath.find(type);
	return (it != MouseTexturesConsts::MouseAndKeyTypeTexPath.end()) ? it->second : unregisteredPath;
}