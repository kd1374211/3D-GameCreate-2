#include "BaseScene.h"
#include "../SceneManager.h"

// カメラ・ステージ・カーソル
#include "../../GameObject/Camera/StageViewCamera/StageViewCamera.h"
#include "../../GameObject/Camera/CameraManager.h"
#include "../../StageManager/StageManager.h"
#include "../../Cursor/CursorManager.h"

// ============================================================
// 初期化
// ============================================================

void BaseScene::Init()
{
	// 各シーンで必要な内容を実装(オーバーライド)する
}

// ============================================================
// 更新
// ============================================================

void BaseScene::PreUpdate()
{
	// Updateの前の更新処理
	// オブジェクトリストの整理 ・・・ 無効なオブジェクトを削除
	m_objList.remove_if([](const std::shared_ptr<KdGameObject>& obj)
		{
			return obj->IsExpired();	// IsExpired() ・・・ 無効ならtrue
		});

	// ↑の後には有効なオブジェクトだけのリストになっている
	ForEachObject(&KdGameObject::PreUpdate);
}

void BaseScene::Update()
{
	// シーン毎のイベント処理
	Event();

	// KdGameObjectを継承した全てのオブジェクトの更新 (ポリモーフィズム)
	ForEachObject(&KdGameObject::Update);
}

void BaseScene::PostUpdate()
{
	ForEachObject(&KdGameObject::PostUpdate);
}

void BaseScene::PreJoltUpdate()
{
	ForEachObject(&KdGameObject::PreJoltUpdate);
}

void BaseScene::JoltUpdate()
{
	ForEachObject(&KdGameObject::JoltUpdate, PhysicsConsts::PhysicsStepRate);
}

void BaseScene::PostJoltUpdate()
{
	ForEachObject(&KdGameObject::PostJoltUpdate);

	// シーン毎のイベント処理
	PostJoltEvent();
}

// ============================================================
// 描画
// ============================================================

void BaseScene::PreDraw()
{
	ForEachObject(&KdGameObject::PreDraw);
}

void BaseScene::Draw()
{
	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 光を遮るオブジェクト(影を生み出す要因となるオブジェクト)をBeginとEndの間にまとめてDrawする
	KdShaderManager::Instance().m_StandardShader.BeginGenerateDepthMapFromLight();
	{
		ForEachObject(&KdGameObject::GenerateDepthMapFromLight);

		// この間に登録したオブジェクトをまとめて描画
		KdShaderManager::Instance().DrawSeamlessAreas();
	}
	KdShaderManager::Instance().m_StandardShader.EndGenerateDepthMapFromLight();

	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 陰影のないオブジェクト(背景など)はBeginとEndの間にまとめてDrawする
	KdShaderManager::Instance().m_StandardShader.BeginUnLit();
	{
		ForEachObject(&KdGameObject::DrawUnLit);

		// この間に登録したオブジェクトをまとめて描画
		KdShaderManager::Instance().DrawSeamlessAreas();
	}
	KdShaderManager::Instance().m_StandardShader.EndUnLit();

	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 陰影のあるオブジェクト(光源の影響を受けるオブジェクト)はBeginとEndの間にまとめてDrawする
	KdShaderManager::Instance().m_StandardShader.BeginLit();
	{
		ForEachObject(&KdGameObject::DrawLit);

		// この間に登録したオブジェクトをまとめて描画
		KdShaderManager::Instance().DrawSeamlessAreas();
	}
	KdShaderManager::Instance().m_StandardShader.EndLit();

	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 陰影のないオブジェクト(エフェクトなど)はBeginとEndの間にまとめてDrawする
	KdShaderManager::Instance().m_StandardShader.BeginUnLit();
	{
		ForEachObject(&KdGameObject::DrawEffect);

		// この間に登録したオブジェクトをまとめて描画
		KdShaderManager::Instance().DrawSeamlessAreas();
	}
	KdShaderManager::Instance().m_StandardShader.EndUnLit();

	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 光源オブジェクト(自ら光るオブジェクトやエフェクト)はBeginとEndの間にまとめてDrawする
	KdShaderManager::Instance().m_postProcessShader.BeginBright();
	{
		ForEachObject(&KdGameObject::DrawBright);

		// この間に登録したオブジェクトをまとめて描画
		KdShaderManager::Instance().DrawSeamlessAreas();
	}
	KdShaderManager::Instance().m_postProcessShader.EndBright();
}

void BaseScene::DrawSprite()
{
	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// 2Dの描画はこの間で行う
	KdShaderManager::Instance().m_spriteShader.Begin();
	{
		ForEachObject(&KdGameObject::DrawSprite);
	}
	KdShaderManager::Instance().m_spriteShader.End();
}

void BaseScene::DrawDebug()
{
	// ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== ===== =====
	// デバッグ情報の描画はこの間で行う
	KdShaderManager::Instance().m_StandardShader.BeginUnLit();
	{
		ForEachObject(&KdGameObject::DrawDebug);
	}
	KdShaderManager::Instance().m_StandardShader.EndUnLit();
}

// ============================================================
// シーンごとのイベント
// ============================================================

void BaseScene::Event()
{
	// 各シーンで必要な内容を実装(オーバーライド)する
}

// ============================================================
// 共通の準備処理
// ============================================================

void BaseScene::CreateStageViewCamera(float viewDistance)
{
	// ステージ確認カメラ
	const std::shared_ptr<StageViewCamera> camera = std::make_shared<StageViewCamera>();
	camera->Init();
	camera->SetViewDistance(viewDistance);

	// 生成した地形をターゲットに
	if (const auto spTerrain = STAGEMGR.GetTerrain().lock())
	{
		camera->SetTarget(spTerrain);
	}

	AddObject(camera);

	// マネージャーに追加
	CAMERAMGR.SetCamera(CameraType::Game_Normal, camera);
	CAMERAMGR.SetDefaultCamera(CameraType::Game_Normal);
}

void BaseScene::UseMenuCursor()
{
	// カーソル表示・固定解除
	CURSOR.SetIsShowCursor(true);
	CURSOR.UnlockCursor();
}

void BaseScene::UsePlayCursor()
{
	// カーソル固定(&リセット)・非表示
	CURSOR.LockCursor();
	CURSOR.SetIsShowCursor(false);
}