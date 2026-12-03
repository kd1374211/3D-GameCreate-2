#pragma once

// ウィンドウサイズ
struct WindowSizeConsts
{
	// 基準サイズ
	static constexpr float WindowWidth = 1280.0f;
	static constexpr float WindowHeight = 720.0f;

	// 位置関連（ウィンドウ中心を原点としたときの端の座標）
	static constexpr float WindowLeftX = -WindowWidth / 2.0f;
	static constexpr float WindowRightX = WindowWidth / 2.0f;
	static constexpr float WindowTopY = WindowHeight / 2.0f;
	static constexpr float WindowBottomY = -WindowHeight / 2.0f;

	// サイズ関連
	static constexpr Math::Vector2 WindowSize = Math::Vector2(WindowWidth, WindowHeight);
	static constexpr Math::Vector2 WindowSizeHalf = Math::Vector2(WindowWidth / 2.0f, WindowHeight / 2.0f);
};