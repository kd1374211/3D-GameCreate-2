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

	// 開始予約があれば、ステップ計算の前に記録モードをオン・物理加速する
	REPLAYCONTROL.TryStartRecording();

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
		for (int adv = 0; adv < GetPhysicsStepThisFrame(); adv++)
		{
			// 記録モード中はバッファ上限等を確認し、これ以上記録できなければストップ
			if (REPLAYCONTROL.IsRecordingMode() && !REPLAYCONTROL.CanRecordMore())
			{
				break;
			}

			// 記録ステップを1つ進める
			if (REPLAYCONTROL.IsRecordingMode())
			{
				REPLAYCONTROL.AdvanceRecordStep();
			}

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
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Is Recording", "%d", REPLAYCONTROL.IsRecordingMode());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Play Steps-Frame", "%d", GetPlayStepThisFrame());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Physics Steps-Frame", "%d", GetPhysicsStepThisFrame());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Play Accumulate Time", "%.4f", GetPlayAccumulateTime());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Record Step", "%d", REPLAYCONTROL.GetRecordStep());
	KdDebugGUI::Instance().Watch(LogSheet::Physics, "Play Step", "%d", REPLAYCONTROL.GetPlayStep());
}

void SceneManager::PostUpdate()
{
	if (REPLAYCONTROL.IsRecordingMode())
	{
		REPLAYCONTROL.DispatchPlayEventsAndAdvancePlaySteps();
	}

	m_currentScene->PostUpdate();

	if (REPLAYCONTROL.IsRecordingMode())
	{
		REPLAYCONTROL.TryFinishRecording();
	}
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
// ステップ管理
// ============================================================

int SceneManager::GetPlayStepThisFrame() const
{
	int playStep = 0;

	// 記録中は再生時間参照
	if (REPLAYCONTROL.IsRecordingMode())
	{
		playStep = REPLAYCONTROL.GetPlayStepThisFrame();
	}
	// で無いなら物理時間参照
	else
	{
		playStep = GetPhysicsStepThisFrame();
	}

	// 返却
	return playStep;
}

bool SceneManager::IsPlayStepThisFrame() const
{
	// 1以上なら進んだ
	return GetPlayStepThisFrame() >= 1;
}

float SceneManager::GetPlayAccumulateTime() const
{
	float playAccumuTime = 0.0f;

	// 記録中は再生時間参照
	if (REPLAYCONTROL.IsRecordingMode())
	{
		playAccumuTime = REPLAYCONTROL.GetPlayAccumTime();
	}
	// で無いなら物理時間参照
	else
	{
		playAccumuTime = m_physicsAccumulator;
	}

	// 返却
	return playAccumuTime;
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
	m_physicsStepThisFrame = 0;

	const float gameDt = GetDeltaGameTime();

	// 貯金追加（物理進行 ＝ DT * ゲーム速 * 物理速）
	m_physicsAccumulator += gameDt * m_physicsSpeedMulti;

	// 貯金が貯まっている分だけ、1フレームの上限までステップ数を進める
	while (m_physicsAccumulator > PhysicsConsts::PhysicsStepRate && m_physicsStepThisFrame < PhysicsConsts::MaxStepPerFrame * m_physicsSpeedMulti)
	{
		// ステップ数を増加
		m_physicsStepThisFrame++;

		// 貯金を減らす
		m_physicsAccumulator -= PhysicsConsts::PhysicsStepRate;
	}

	// 上限に達して、まだ貯金が溜まっている場合は、残りの時間を捨てる（大きな DT で固まるのを防ぐ）
	if (m_physicsAccumulator > PhysicsConsts::PhysicsStepRate)
	{
		m_physicsAccumulator = 0.0f;
	}

	// 記録モード中：再生進行（DT * ゲーム速）のステップ数を計算し、追い越しを防止する
	if (REPLAYCONTROL.IsRecordingMode())
	{
		// 再生ステップ数を計算（内部で playAccumulator += gameDt する想定）
		REPLAYCONTROL.CalcPlayStepThisFrame(gameDt);

		// 計算後の再生ステップが、現在記録済みのステップ＋今回進める物理ステップを追い越す場合、
		// 足りない分だけ物理ステップを増やして無効な参照を防ぐ
		const int requiredSteps = REPLAYCONTROL.GetRequiredPhysicsSteps(m_physicsStepThisFrame);
		if (requiredSteps > 0)
		{
			m_physicsStepThisFrame += requiredSteps;
		}
	}
}