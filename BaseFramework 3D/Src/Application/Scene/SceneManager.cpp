#include "SceneManager.h"

// シーン
#include "BaseScene/BaseScene.h"
#include "TitleScene/TitleScene.h"
#include "StageSelectScene/StageSelectScene.h"
#include "GameScene/GameScene.h"
#include "ResultScene/ResultScene.h"

// マネージャー
#include "../main.h"
#include "../Physics/PhysicsManager.h"
#include "../StageManager/StageManager.h"
#include "../FadeManager/FadeManager.h"
#include "../Cursor/CursorManager.h"
#include "../Sound/SoundManager.h"
#include "../GameObject/Effect/EffectManager.h"

// ============================================================
// 初期化・終了
// ============================================================

void SceneManager::Init()
{
	// 開始シーンに切り替え
	ChangeScene(m_currentSceneType);
}

void SceneManager::Release()
{
	// シーン破壊
	m_currentScene = nullptr;
}

// ============================================================
// 更新
// ============================================================

void SceneManager::PreUpdate()
{
	// 最初にマウス位置更新
	CURSOR.Update();

	// 音の消滅確認
	SOUNDMGR.Update();

	// エフェクト消滅確認
	EFFECTMGR.PreUpdate();

	// このフレームで進める物理ステップ数を計算
	CalcStepThisFrame();

	// シーン切替
	if (m_currentSceneType != m_nextSceneType)
	{
		ChangeScene(m_nextSceneType);
	}

	m_currentScene->PreUpdate();
}

void SceneManager::Update()
{
	// 暗転用
	FADEMGR.Update();

	// 呼ぶ必要がある
	KdAudioManager::Instance().Update();

	m_currentScene->Update();
}

void SceneManager::JoltUpdate()
{
	// エディットモード中は物理シミュレーションの更新ステップをスキップ
	// ボディ解放のため0フレーム進める
	if (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop())
	{
		PHYSICSMGR.Update(0.0f);
	}
	else
	{
		for (int adv = 0; adv < GetStepThisFrame(); adv++)
		{
			// 各オブジェクトのJoltPhysics関連の更新（PreJoltUpdate）
			m_currentScene->PreJoltUpdate();

			// 各オブジェクトのJoltPhysics関連の更新
			m_currentScene->JoltUpdate();

			// JoltPhysicsを1ステップ進める
			PHYSICSMGR.Update(PhysicsConsts::PhysicsStepRate);

			// 各オブジェクトのJoltPhysics関連の更新（PostJoltUpdate）
			m_currentScene->PostJoltUpdate();
		}
	}

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "Object Count", "%d", static_cast<int>(m_currentScene->GetObjList().size()));
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Current Body Num", "%d", static_cast<int>(PHYSICSMGR.GetSystem().GetNumBodies()));
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Advanced Steps", "%d", GetStepThisFrame());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Accumulate Time", "%.2f", GetAccumulateTime());
}

void SceneManager::PostUpdate()
{
	m_currentScene->PostUpdate();
}

// ============================================================
// 描画
// ============================================================

void SceneManager::PreDraw()
{
	m_currentScene->PreDraw();
}

void SceneManager::Draw()
{
	m_currentScene->Draw();

	STAGEMGR.DrawDebugOutline();
}

void SceneManager::DrawSprite()
{
	m_currentScene->DrawSprite();

	// 暗転用
	FADEMGR.DrawFade();

	// カーソル用
	CURSOR.DrawCursor();
}

void SceneManager::DrawDebug()
{
	m_currentScene->DrawDebug();
}

// ============================================================
// オブジェクト
// ============================================================

const std::list<std::shared_ptr<KdGameObject>>& SceneManager::GetObjList()
{
	return m_currentScene->GetObjList();
}

void SceneManager::AddObject(const std::shared_ptr<KdGameObject>& obj)
{
	m_currentScene->AddObject(obj);
}

// ============================================================
// ゲームスピード
// ============================================================

float SceneManager::GetDeltaGameTime() const
{
	return Application::Instance().GetDeltaTime() * m_gameSpeedMulti;
}

// ============================================================
// 内部処理
// ============================================================

void SceneManager::ChangeScene(SceneType sceneType)
{
	// 次のシーンを作成し、現在のシーンにする
	switch (sceneType)
	{
	case SceneType::Title:
		m_currentScene = std::make_shared<TitleScene>();
		break;
	case SceneType::StageSelect:
		m_currentScene = std::make_shared<StageSelectScene>();
		break;
	case SceneType::Game:
		m_currentScene = std::make_shared<GameScene>();
		break;
	case SceneType::Result:
		m_currentScene = std::make_shared<ResultScene>();
		break;
	}

	// シーンの初期化
	m_currentScene->Init();

	// 現在のシーン情報を更新
	m_currentSceneType = sceneType;
}

void SceneManager::CalcStepThisFrame()
{
	// 前のフレームでのステップカウントを破棄
	m_stepThisFrame = 0;

	// 貯金追加
	m_accumulator += GetDeltaGameTime();

	// 貯金が貯まっている分だけ、1フレームの上限までステップ数を進める
	while (m_accumulator > PhysicsConsts::PhysicsStepRate && m_stepThisFrame < PhysicsConsts::MaxStepPerFrame)
	{
		// ステップ数を増加
		m_stepThisFrame++;

		// 貯金を減らす
		m_accumulator -= PhysicsConsts::PhysicsStepRate;
	}

	// 上限に達して、まだ貯金が溜まっている場合は、残りの時間を捨てる（大きな DT で固まるのを防ぐ）
	if (m_accumulator > PhysicsConsts::PhysicsStepRate)
	{
		m_accumulator = 0.0f;
	}
}