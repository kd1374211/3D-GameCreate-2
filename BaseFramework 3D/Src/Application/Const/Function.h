#pragma once

// 文字コード変換で使うコードページ
inline constexpr UINT kCodePageShiftJIS = 932;

// オイラー角（度数法: X=Pitch, Y=Yaw, Z=Roll）から Quaternion に変換する
inline Math::Quaternion ConvertEulerVec3ToQuat(const Math::Vector3& eulerDeg)
{
	// ラジアン変換
	const float radX = DirectX::XMConvertToRadians(eulerDeg.x);
	const float radY = DirectX::XMConvertToRadians(eulerDeg.y);
	const float radZ = DirectX::XMConvertToRadians(eulerDeg.z);

	// Quaternion 変換
	Math::Quaternion quat = Math::Quaternion::CreateFromYawPitchRoll(radY, radX, radZ);
	quat.Normalize();

	return quat;
}

// UTF-8 の std::string を Shift-JIS (ANSI) の std::string に変換する。変換できなければ空文字列を返す
inline std::string Utf8ToMultiByte(const std::string& utf8Str)
{
	if (utf8Str.empty()) return "";
	const int utf8Len = static_cast<int>(utf8Str.size());

	// 1. UTF-8 -> ワイド文字列 (UTF-16)
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), utf8Len, nullptr, 0);
	if (wideLen <= 0) return "";

	std::wstring wideStr(wideLen, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), utf8Len, wideStr.data(), wideLen);

	// 2. ワイド文字列 (UTF-16) -> Shift-JIS (CP932)
	const int ansiLen = WideCharToMultiByte(kCodePageShiftJIS, 0, wideStr.c_str(), wideLen, nullptr, 0, nullptr, nullptr);
	if (ansiLen <= 0) return "";

	std::string ansiStr(ansiLen, '\0');
	WideCharToMultiByte(kCodePageShiftJIS, 0, wideStr.c_str(), wideLen, ansiStr.data(), ansiLen, nullptr, nullptr);

	return ansiStr;
}

// Shift-JIS (ANSI) の std::string を UTF-8 の std::string に変換する。変換できなければ空文字列を返す
inline std::string MultiByteToUtf8(const std::string& ansiStr)
{
	if (ansiStr.empty()) return "";
	const int ansiLen = static_cast<int>(ansiStr.size());

	// 1. Shift-JIS (CP932) -> ワイド文字列 (UTF-16)
	const int wideLen = MultiByteToWideChar(kCodePageShiftJIS, 0, ansiStr.c_str(), ansiLen, nullptr, 0);
	if (wideLen <= 0) return "";

	std::wstring wideStr(wideLen, L'\0');
	MultiByteToWideChar(kCodePageShiftJIS, 0, ansiStr.c_str(), ansiLen, wideStr.data(), wideLen);

	// 2. ワイド文字列 (UTF-16) -> UTF-8
	const int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), wideLen, nullptr, 0, nullptr, nullptr);
	if (utf8Len <= 0) return "";

	std::string utf8Str(utf8Len, '\0');
	WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), wideLen, utf8Str.data(), utf8Len, nullptr, nullptr);

	return utf8Str;
}