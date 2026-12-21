#pragma once

// デバッグキーを切りたい時は、次の行をコメントアウトする（全てのデバッグキー判定が false になる）
//#define ENABLE_DEBUG_KEY

namespace DebugKey
{
	// 確認用関数：#define が有効なら true、コメントアウトされていれば false を返す
	constexpr bool IsEnabled()
	{
#ifdef ENABLE_DEBUG_KEY
		return true;
#else
		return false;
#endif
	}
}