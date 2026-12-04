#pragma once

struct DeviceAndKeyConsts
{
	// メイン登録デバイス名
	static inline const std::string DeviceRegistName = "MainDevice";

	// キー登録名（仮想キーコード → 登録名）
	static inline const std::unordered_map<int, std::string> KeyRegistNames =
	{
		{ VK_SPACE,   "SpaceKey" },
		{ VK_CONTROL, "CtrlKey" },
		{ VK_LBUTTON, "Mouse_LeftClick" },
		{ VK_RBUTTON, "Mouse_RightClick" },
		{ 'W',        "WKey" },
		{ 'A',        "AKey" },
		{ 'S',        "SKey" },
		{ 'D',        "DKey" },
		{ 'M',        "MKey" }
	};
};

// キー登録名取得関数（未登録のキーは "Error" を返す）
inline const std::string& GetKeyRegistName(int key)
{
	static const std::string unregisteredName = "Error";

	const auto it = DeviceAndKeyConsts::KeyRegistNames.find(key);
	return (it != DeviceAndKeyConsts::KeyRegistNames.end()) ? it->second : unregisteredName;
}