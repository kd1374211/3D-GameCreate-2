#pragma once
#include "../../../Const/BowlingSystemConst.h"
#include "../../../Const/WindowConsts.h"
#include "../../../Const/MouseTexturesConst.h"

// シーンUI（タイトル・ステージ選択・ゲーム・リザルト）で共通の描画処理
namespace SceneUIHelper
{
	// ============================================================
	// 共通の定数
	// ============================================================
	struct SceneUIConsts
	{
		// 「決定」「選択」のガイド（タイトル・リザルトで共通）
		static constexpr Math::Vector2 SelectGuideIconPos = Math::Vector2(465.0f, -320.0f);
		static constexpr Math::Vector2 SelectGuideTextPos = Math::Vector2(620.0f, -320.0f);
	};

	// ============================================================
	// ウィンドウ用のキャンバス
	// ============================================================

	// ウィンドウ風のUIを、いったん画面と同じサイズのテクスチャに描いてから、拡大縮小して描画するためのキャンバス
	// レンダーターゲットは、初回に1度だけ作って使い回す（毎フレーム作り直さない）
	// 描画先は Begin() で保存して End() で元に戻すので、別のキャンバスの中でも使える（キャンバスは別のものを持つこと）
	class WindowCanvas
	{
	public:

		WindowCanvas() = default;

		// コピー禁止（描画先の保存情報を持つため）
		WindowCanvas(const WindowCanvas&) = delete;
		WindowCanvas& operator=(const WindowCanvas&) = delete;

		// 描画先をこのキャンバスに切り替える（透明で塗りつぶす）。End() とセットで使う
		void Begin()
		{
			// 初回だけ作る
			if (!m_renderTarget.m_RTTexture)
			{
				m_renderTarget.CreateRenderTarget(static_cast<int>(WindowSizeConsts::WindowWidth), static_cast<int>(WindowSizeConsts::WindowHeight));
			}

			// 前の描画でシェーダーに残っているテクスチャ（このキャンバス自身）を外しておく
			ID3D11ShaderResourceView* nullSRV = nullptr;
			KdDirect3D::Instance().WorkDevContext()->PSSetShaderResources(0, 1, &nullSRV);

			// 現在の描画先を保存して、このキャンバスに切り替え、透明で塗りつぶす
			m_changer.ChangeRenderTarget(m_renderTarget);
			m_renderTarget.ClearTexture(Math::Color(0, 0, 0, 0));
		}

		// 描画先を、Begin() の前の状態に戻す
		void End()
		{
			m_changer.UndoRenderTarget();
		}

		// 描いた内容のテクスチャ
		const std::shared_ptr<KdTexture>& GetTex() const { return m_renderTarget.m_RTTexture; }

	private:

		KdRenderTargetPack m_renderTarget;		// キャンバス本体（レンダーターゲットとビューポート）
		KdRenderTargetChanger m_changer;		// 描画先の保存・復元
	};

	// ============================================================
	// テクスチャの読み込み
	// ============================================================

	// テクスチャを読み込む
	inline std::shared_ptr<KdTexture> LoadTex(const std::string& path)
	{
		std::shared_ptr<KdTexture> tex = std::make_shared<KdTexture>();
		tex->Load(path);
		return tex;
	}

	// マウス・キーのガイド画像を読み込む
	inline std::shared_ptr<KdTexture> LoadGuideTex(MouseTexturesConsts::MouseAndKeyTexType type)
	{
		return LoadTex(GetMouseAndKeyTexPath(type));
	}

	// ============================================================
	// 操作ガイド
	// ============================================================

	// 操作ガイド（アイコン + 右揃えのテキスト）を描画する
	template <typename FontType>
	inline void DrawGuide(const std::shared_ptr<KdTexture>& iconTex, const Math::Vector2& iconPos,
		FontType fontType, const Math::Vector2& textPos, const char* text)
	{
		auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

		spriteShader.DrawTex(iconTex, iconPos.x, iconPos.y);
		spriteShader.DrawFont(fontType, textPos, &kWhiteColor, text, TextAlign::Right);
	}

	// ============================================================
	// スコア表
	// ============================================================

	// スコア表の配置（フレーム番号・投球スコア・フレームスコアの3段）
	struct ScoreBoardLayout
	{
		float frameNumberPosY;		// フレーム番号の描画位置Y
		float throwRecordPosY;		// 投球スコアの描画位置Y
		float frameScorePosY;		// フレームスコアの描画位置Y
		float frameStartX;			// フレーム番号・フレームスコアの描画位置Xスタート
		float throwRecordStartX;	// 投球スコアの描画位置Xスタート
		float frameDiffX;			// 1フレームごとの描画位置ずれX
		float throwDiffX;			// 1投ごとの描画位置ずれX
		float lastFrameDiffX;		// 最終フレームの描画位置ずれX（投球数が多いので、中央に寄せる）
	};

	// スコア表を描画する
	inline void DrawScoreBoard(const ScoreDatas::GameResult& result, const ScoreBoardLayout& layout, const Math::Color& color)
	{
		auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

		// 各フレームごとに
		for (const auto& data : result.m_frameResult)
		{
			const int frameNumber = data.m_frameNumber;
			const float frameOfsX = frameNumber * layout.frameDiffX;
			const float lastFrameOfsX = (frameNumber == BowlingSystemConsts::LastFrame) ? layout.lastFrameDiffX : 0.0f;

			// フレーム番号表示
			const std::string frameNumText = std::to_string(frameNumber + 1);
			spriteShader.DrawFont(FontTypeConst::Game_MiddleResultFrameNo,
				Math::Vector2(layout.frameStartX + frameOfsX + lastFrameOfsX, layout.frameNumberPosY),
				&color, frameNumText.c_str(), TextAlign::Center);

			// 投球スコア表示
			int throwNumber = 0;
			for (const auto& throwRec : data.m_throwRecord)
			{
				spriteShader.DrawFont(FontTypeConst::Game_MiddleResultThrowRecord,
					Math::Vector2(layout.throwRecordStartX + frameOfsX + throwNumber * layout.throwDiffX, layout.throwRecordPosY),
					&color, throwRec.c_str(), TextAlign::Center);

				// ずらすためのカウント
				throwNumber++;
			}

			// フレームスコア表示
			spriteShader.DrawFont(FontTypeConst::Game_MiddleResultFrameScore,
				Math::Vector2(layout.frameStartX + frameOfsX + lastFrameOfsX, layout.frameScorePosY),
				&color, data.m_totalScore.c_str(), TextAlign::Center);
		}
	}
}