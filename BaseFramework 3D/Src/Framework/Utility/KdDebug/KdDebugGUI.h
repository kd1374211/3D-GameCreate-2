#pragma once
#include "../../../Application/Const/StageDataConsts.h"

struct ImGuiAppLog
{
	ImGuiTextBuffer     Buf;
	ImGuiTextFilter     Filter;
	ImVector<int>       LineOffsets;        // Index to lines offset. We maintain this with AddLog() calls, allowing us to have a random access on lines
	bool                AutoScroll;
	bool                ScrollToBottom;

	ImGuiAppLog()
	{
		AutoScroll = true;
		ScrollToBottom = false;
		Clear();
	}

	void    Clear()
	{
		Buf.clear();
		LineOffsets.clear();
		LineOffsets.push_back(0);
	}

	void    AddLog(const char* fmt, ...) IM_FMTARGS(2)
	{
		int old_size = Buf.size();
		va_list args;
		va_start(args, fmt);
		Buf.appendfv(fmt, args);
		va_end(args);
		for (int new_size = Buf.size(); old_size < new_size; old_size++)
			if (Buf[old_size] == '\n')
				LineOffsets.push_back(old_size + 1);
		if (AutoScroll)
			ScrollToBottom = true;
	}

	// 外枠の Begin/End を持たない中身だけの描画（タブ内で使用）
	void    DrawContents()
	{
		//// Options menu
		//if (ImGui::BeginPopup("Options"))
		//{
		//	if (ImGui::Checkbox("Auto-scroll", &AutoScroll))
		//		if (AutoScroll)
		//			ScrollToBottom = true;
		//	ImGui::EndPopup();
		//}

		//// Main window
		//if (ImGui::Button("Options"))
		//	ImGui::OpenPopup("Options");
		//ImGui::SameLine();
		//bool clear = ImGui::Button("Clear");
		//ImGui::SameLine();
		//bool copy = ImGui::Button("Copy");
		//ImGui::SameLine();
		//Filter.Draw("Filter", -100.0f);

		//ImGui::Separator();
		ImGui::BeginChild("scrolling", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

		//if (clear)
		//	Clear();
		//if (copy)
		//	ImGui::LogToClipboard();

		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
		const char* buf = Buf.begin();
		const char* buf_end = Buf.end();
		if (Filter.IsActive())
		{
			for (int line_no = 0; line_no < LineOffsets.Size; line_no++)
			{
				const char* line_start = buf + LineOffsets[line_no];
				const char* line_end = (line_no + 1 < LineOffsets.Size) ? (buf + LineOffsets[line_no + 1] - 1) : buf_end;
				if (Filter.PassFilter(line_start, line_end))
					ImGui::TextUnformatted(line_start, line_end);
			}
		}
		else
		{
			ImGuiListClipper clipper;
			clipper.Begin(LineOffsets.Size);
			while (clipper.Step())
			{
				for (int line_no = clipper.DisplayStart; line_no < clipper.DisplayEnd; line_no++)
				{
					const char* line_start = buf + LineOffsets[line_no];
					const char* line_end = (line_no + 1 < LineOffsets.Size) ? (buf + LineOffsets[line_no + 1] - 1) : buf_end;
					ImGui::TextUnformatted(line_start, line_end);
				}
			}
			clipper.End();
		}
		ImGui::PopStyleVar();

		if (ScrollToBottom)
			ImGui::SetScrollHereY(1.0f);
		ScrollToBottom = false;
		ImGui::EndChild();
	}

	// 従来の単一ウィンドウ描画（中身は DrawContents に委譲）
	void    Draw(const char* title, bool* p_open = NULL)
	{
		if (!ImGui::Begin(title, p_open))
		{
			ImGui::End();
			return;
		}
		DrawContents();
		ImGui::End();
	}
};

// ログのページ
enum class LogSheet
{
	General = 0, // 全体ログ（従来の AddLog の出力先）
	Physics,     // 投球・物理ステップ検証用
	Simulation,  // シミュレーション予測検証用
	System,      // ステージ読み込み・エラー等
	Count
};

// 11/09
enum class SelectedTargetCategory
{
	None,
	Decoration,
	Gimmick,
	Pin,
	Player
};

// 追加9/8
class ScoreHandler;
class PointTargetCamera;
class StageEditor;

class KdDebugGUI
{
public:
	void GuiInit(int w, int h);
	void GuiProcess();

	// 従来のログ追加（General シートへ出力）
	void AddLog(const char* fmt, ...);
	// シート指定のログ追加（指定シート + General シートへ出力）
	void AddLog(LogSheet sheet, const char* fmt, ...);
	// シート指定なし（General シートに表示）
	void Watch(const char* label, const char* fmt, ...);
	// 毎フレーム変動する値の表示（フレーム終了時に自動リセットされる）
	void Watch(LogSheet sheet, const char* label, const char* fmt, ...);

	// 全シートクリア
	void ClearLog();
	//指定シートのみクリア
	void ClearLog(LogSheet sheet);

	// 11-09
	// 各処理分け
	void ToggleStageEditor(int& currentStageNo, int& currentLaneNo);				// エディター開始・終了
	void UpdateCamera(std::shared_ptr<PointTargetCamera> camera);
	void ToggleGimmickStop();
	void UpdateStageEditor(int& currentStageNo, int& currentLaneNo, std::shared_ptr<PointTargetCamera> camera);						// 1. エディター本体

	// 追加9/8
	// 仮スコア表示用
	void RegistScoreHandler(std::shared_ptr<ScoreHandler> handler) { m_wpScoreHandler = handler; }

private:
	void InitStageEditor();
	void GuiRelease();

	// デバッグキー入力（RShiftでページ切り替え等）の更新
	void UpdateDebugKeys();
	// Excel風タブ付きログウィンドウの描画
	void DrawLogWindow();

	// 共通内部ヘルパー（va_list 受け取り）
	void AddLogV(LogSheet sheet, bool alsoGeneral, const char* fmt, va_list args);
	void WatchV(LogSheet sheet, const char* label, const char* fmt, va_list args);

	// ImGui（★シートごとのログバッファに変更）
	std::array<std::unique_ptr<ImGuiAppLog>, static_cast<size_t>(LogSheet::Count)> m_uqLogs;

	// ★追加：現在選択中のログシート番号（RShiftで切り替え）
	size_t m_activeLogSheet = 0;
	bool   m_requestTabSelect = false; // キー操作でタブ切り替えをImGuiへ反映するフラグ

	// ★追加：毎フレームリセットされるライブ監視データ（シートごと）
	struct WatchEntry
	{
		std::string label;
		std::string value;
	};
	std::array<std::vector<WatchEntry>, static_cast<size_t>(LogSheet::Count)> m_watchEntries;

	// 追加9/8
	// 仮スコア表示用
	void DrawDebugScoreGUI();
	std::weak_ptr<ScoreHandler> m_wpScoreHandler;

	// ステージエディター
	std::unique_ptr<StageEditor> m_upStageEditor;

	// 各ウィンドウのフラグ
	bool m_isLogWindowOpen = false;
	bool m_isScoreWindowOpen = false;
	bool m_isDebugCursorShow = false;
	
	//=====================================================
	// シングルトンパターン
	//=====================================================
private:
	KdDebugGUI();
	~KdDebugGUI();

public:
	static KdDebugGUI& Instance() {
		static KdDebugGUI Instance;
		return Instance;
	}
};