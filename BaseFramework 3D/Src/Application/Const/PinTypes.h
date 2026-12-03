#pragma once

enum class PinType
{
	NormalPin,
	Number,
	Error = 999
};

// 文字列 → ピンの種類（未登録なら Error）
inline PinType ConvertStringToPinType(const std::string& typeStr)
{
	static const std::unordered_map<std::string, PinType> typeMap =
	{
		{ "Normal", PinType::NormalPin },
	};

	const auto it = typeMap.find(typeStr);
	return (it != typeMap.end()) ? it->second : PinType::Error;
}

// ピンの種類 → 文字列（未登録なら "Error"）
inline std::string ConvertPinTypeToString(PinType type)
{
	static const std::unordered_map<PinType, std::string> typeMap =
	{
		{ PinType::NormalPin, "Normal" },
	};

	const auto it = typeMap.find(type);
	return (it != typeMap.end()) ? it->second : "Error";
}