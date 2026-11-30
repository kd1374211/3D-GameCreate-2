#pragma once

struct MouseTexturesConsts
{
	enum class MouseAndKeyTexType
	{
		Mouse_LeftClick,
		Mouse_LeftClickRelease,
		Mouse_RightClick,
		Mouse_Move,
		Mouse_LeftHoldMove,
		Mouse_Move_Horizonal,
		Mouse_UpAndRightClickRelease,
		Key_WASD,
		Key_SpaceAndCtrl,
		Number
	};

	static inline std::map<MouseAndKeyTexType, std::string> MouseAndKeyTypeTexPath =
	{
		{ MouseAndKeyTexType::Mouse_LeftClick,"Asset/Textures/UI/Guide/MouseLeftClick.png" },
		{ MouseAndKeyTexType::Mouse_LeftClickRelease,"Asset/Textures/UI/Guide/MouseLeftRelease.png" },
		{ MouseAndKeyTexType::Mouse_RightClick,"Asset/Textures/UI/Guide/MouseRightClick.png" },
		{ MouseAndKeyTexType::Mouse_Move,"Asset/Textures/UI/Guide/MouseMove.png" },
		{ MouseAndKeyTexType::Mouse_LeftHoldMove,"Asset/Textures/UI/Guide/MouseHoldMove.png" },
		{ MouseAndKeyTexType::Mouse_Move_Horizonal,"Asset/Textures/UI/Guide/MouseMoveHorizonal.png" },
		{ MouseAndKeyTexType::Mouse_UpAndRightClickRelease,"Asset/Textures/UI/Guide/MouseUpAndRelease.png" },
		{ MouseAndKeyTexType::Key_WASD,"Asset/Textures/UI/Guide/KeyGuide_WASD.png" },
		{ MouseAndKeyTexType::Key_SpaceAndCtrl,"Asset/Textures/UI/Guide/KeyGuide_SpaceCtrl.png" },
	};
};

static inline const std::string& GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType type)
{
	// 捜索
	const auto& found = MouseTexturesConsts::MouseAndKeyTypeTexPath.find(type);

	// 見つかれば
	if (found != MouseTexturesConsts::MouseAndKeyTypeTexPath.end())
	{
		return found->second;
	}

	// 見つからなければ
	return "Error";
}