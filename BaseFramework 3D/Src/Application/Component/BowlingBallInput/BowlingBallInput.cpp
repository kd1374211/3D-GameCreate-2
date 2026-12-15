#include "BowlingBallInput.h"

// ゲームオブジェクト・カメラ
#include "../../GameObject/BowlingBall/BowlingBall.h"
#include "../../GameObject/Camera/CameraManager.h"
#include "../../GameObject/Camera/TPSCamera/TPSCamera.h"

// UI
#include "../../GameObject/UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../../GameObject/UI/ShotUI/ShotCursor/ShotCursor.h"
#include "../../GameObject/UI/ShotUI/ShotPowerBar/ShotPowerBar.h"

// 定数・カーソル・シーン
#include "../../Const/DeviceAndKey.h"
#include "../../Cursor/CursorManager.h"
#include "../../Scene/SceneManager.h"

// 同じ方向・同じ強さで投げる再現性テスト用。
// 本番の投球（カメラ方向＋マウス速度）に戻すときは、この行をコメントアウトする。
//#define BOWLING_DEBUG_FIXED_THROW

namespace
{
	// weak_ptr のロックを毎回書かずに済ませるヘルパー
	void SetCamLocked(const std::weak_ptr<TPSCamera>& wpCam, bool locked)
	{
		if (const auto cam = wpCam.lock()) cam->SetIsCamLocked(locked);
	}

	void SetGuideMode(const std::weak_ptr<GameUIObjects>& wpUI, MouseGuideMode mode)
	{
		if (const auto ui = wpUI.lock()) ui->ChangeGuideMode(mode);
	}

	bool IsNoUIMode(const std::weak_ptr<GameUIObjects>& wpUI)
	{
		const auto ui = wpUI.lock();
		return ui && ui->GetIsNoUIMode();
	}
}

// ============================================================
// 初期化
// ============================================================

void BowlingBallInput::Init()
{
	// カーソル生成
	const std::shared_ptr<ShotCursor> cursor = std::make_shared<ShotCursor>();
	SCENEMGR.AddObject(cursor);
	m_wpCursor = cursor;

	// バー生成
	const std::shared_ptr<ShotPowerBar> bar = std::make_shared<ShotPowerBar>();
	SCENEMGR.AddObject(bar);
	bar->SetIsDraw(true);
	bar->SetPower(0.0f);
	m_wpPowerBar = bar;
}

// ============================================================
// 更新
// ============================================================

void BowlingBallInput::Update(BowlingBall& owner, float gameDt, bool isThrown, bool canRoll)
{
	// 投げられていないときは投球前操作
	if (!isThrown)
	{
		UpdatePreThrowInput(owner, gameDt, canRoll);
	}

	// カメラとカーソルの更新
	UpdateCursorAndCamera(owner.GetPos(), gameDt);
}

void BowlingBallInput::UpdateVisuals(const Math::Vector3& drawPos)
{
	UpdateArrow(drawPos);
	UpdatePowerBarVisibility();
}

// ============================================================
// リセット・リスポーン
// ============================================================

void BowlingBallInput::OnReset()
{
	m_isInputEnabled = false;
	m_isFreeCamMode = false;
	m_isShootStart = false;
	m_speedStoreData.clear();
	m_totalStoredTime = 0.0f;
	m_isCamUnlockWait = false;

	SetCamLocked(m_wpCamera, false);
	if (const auto powerBar = m_wpPowerBar.lock())
	{
		powerBar->SetPower(0.0f);
	}
}

void BowlingBallInput::OnRespawn(const Math::Quaternion& quat, const Math::Vector3& eulerRot)
{
	// カメラの向きも合わせる
	if (const auto gameCam = m_wpCamera.lock())
	{
		gameCam->SetRotationMatrix(Math::Matrix::CreateFromQuaternion(quat));
		gameCam->SetDegAng(eulerRot);
	}
}

void BowlingBallInput::SetCamDistMulti(float multi)
{
	// ズーム設定
	if (const auto gameCam = m_wpCamera.lock())
	{
		gameCam->SetCamDistMulti(multi);
	}
}

// ============================================================
// 投球入力
// ============================================================

void BowlingBallInput::UpdatePreThrowInput(BowlingBall& owner, float gameDt, bool canRoll)
{
	if (!canRoll) return;

	// フリーカメラモード切り替え（チャージ中は切り替えない）
	if (!m_isShootStart && KdInputManager::Instance().IsPress(GetKeyRegistName(VK_RBUTTON)))
	{
		ToggleFreeCamMode();
	}

	if (m_isFreeCamMode || !m_isInputEnabled) return;

	const float cursorY = std::max(CURSOR.GetFixedCursorPosVec2().y, 0.0f);

	if (KdInputManager::Instance().IsHold(GetKeyRegistName(VK_LBUTTON)))
	{
		// 左クリック押下中：パワーチャージ
		if (!m_isShootStart)
		{
			BeginCharge();
		}
		UpdateCharge(gameDt, cursorY);
	}
	else if (m_isShootStart)
	{
		// 左クリックを離した：投球またはキャンセル
		ReleaseCharge(owner, gameDt, cursorY);
	}
}

void BowlingBallInput::BeginCharge()
{
	m_isShootStart = true;
	m_speedStoreData.clear();
	m_totalStoredTime = 0.0f;

	SetGuideMode(m_wpGameUI, MouseGuideMode::ReadyThrow);
	SetCamLocked(m_wpCamera, true);
}

void BowlingBallInput::PushSpeedSample(float gameDt, float moveDist)
{
	m_speedStoreData.emplace_back(gameDt, moveDist);
	m_totalStoredTime += gameDt;
}

void BowlingBallInput::TrimSpeedSamples()
{
	// 平均を取る時間幅(AverageCalcTime)を超えた古いサンプルを破棄
	while (!m_speedStoreData.empty() &&
		(m_totalStoredTime - m_speedStoreData.front().m_gameDt > InputConsts::AverageCalcTime))
	{
		m_totalStoredTime -= m_speedStoreData.front().m_gameDt;
		m_speedStoreData.pop_front();
	}
}

void BowlingBallInput::UpdateCharge(float gameDt, float cursorY)
{
	PushSpeedSample(gameDt, cursorY);
	TrimSpeedSamples();

	if (const auto powerBar = m_wpPowerBar.lock())
	{
		const float powerRatio = std::clamp(CalcAvgMoveSpeed() / InputConsts::ThrowSpeedDiv, 0.0f, InputConsts::ThrowSpeedMax);
		powerBar->SetPower(powerRatio);
	}
}

void BowlingBallInput::ReleaseCharge(BowlingBall& owner, float gameDt, float cursorY)
{
	// 離した瞬間のサンプルを追加（元の挙動どおり、ここでは古いサンプルの破棄はしない）
	PushSpeedSample(gameDt, cursorY);
	m_isShootStart = false;

	const float throwPower = std::min(CalcAvgMoveSpeed() / InputConsts::ThrowSpeedDiv, InputConsts::ThrowSpeedMax);

	// パワーが足りなければキャンセル
	if (throwPower <= InputConsts::ThrowSpeedMin)
	{
		SetCamLocked(m_wpCamera, false);
		SetGuideMode(m_wpGameUI, MouseGuideMode::Default);
		return;
	}

#ifdef BOWLING_DEBUG_FIXED_THROW
	// デバッグ固定値（Y軸5度・パワー1.0）
	const Math::Matrix debugRotY = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(5.0f));
	owner.Throw(debugRotY.Backward(), 1.0f);
#else
	Math::Vector3 direction = Math::Vector3::Backward;
	if (const auto gameCam = m_wpCamera.lock())
	{
		direction = gameCam->GetRotationYMatrix().Backward();
	}
	owner.Throw(direction, throwPower);
#endif

	m_camUnlockTime = InputConsts::CameraUnlockTimeAfterThrow;
	m_isCamUnlockWait = true;
	m_isInputEnabled = false;

	SetGuideMode(m_wpGameUI, MouseGuideMode::AfterThrow);
}

float BowlingBallInput::CalcAvgMoveSpeed() const
{
	float moveDist = 0.0f;
	float gdt = 0.0f;

	// 保持しているデータの合計gdtと移動距離を計算
	for (const auto& data : m_speedStoreData)
	{
		moveDist += data.m_moveDist;
		gdt += data.m_gameDt;
	}

	// gdtが0に近い場合は0を返す
	if (gdt <= InputConsts::MinSampleTime) return 0.0f;

	// 平均移動速度を返す
	return moveDist / gdt;
}

// ============================================================
// カメラ・UI
// ============================================================

void BowlingBallInput::UpdateCursorAndCamera(const Math::Vector3& ballPos, float gameDt)
{
	if (const auto cursor = m_wpCursor.lock())
	{
		cursor->SetIsDraw(m_isShootStart);

		if (m_isShootStart)
		{
			if (const auto activeCam = CAMERAMGR.GetActiveCamera().lock())
			{
				Math::Vector3 resultPos;
				activeCam->WorkCamera()->ConvertWorldToScreenDetail(ballPos, resultPos);
				cursor->SetDrawPos(Math::Vector2(resultPos.x, resultPos.y));
			}
		}
	}

	// 投球後、一定時間でカメラロックを解除
	if (m_isCamUnlockWait)
	{
		m_camUnlockTime -= gameDt;
		if (m_camUnlockTime <= 0.0f)
		{
			m_isCamUnlockWait = false;
			SetCamLocked(m_wpCamera, false);
		}
	}
}

void BowlingBallInput::ToggleFreeCamMode()
{
	// フラグ反転
	m_isFreeCamMode = !m_isFreeCamMode;

	// オンになったならフリーカメラを現在のカメラ位置・向きに合わせる
	if (m_isFreeCamMode)
	{
		if (const auto spFreeCam = CAMERAMGR.GetCamera(CameraType::Game_FreeCam).lock())
		{
			if (const auto activeCam = CAMERAMGR.GetActiveCamera().lock())
			{
				spFreeCam->SetPos(activeCam->GetPos());
				spFreeCam->SetDegAng(activeCam->GetDegAng());
			}
		}
	}

	// アクティブカメラ更新
	CAMERAMGR.SetDefaultCamera(m_isFreeCamMode ? CameraType::Game_FreeCam : CameraType::Game_Normal);

	// UIマウスガイド更新
	SetGuideMode(m_wpGameUI, m_isFreeCamMode ? MouseGuideMode::FreeCam : MouseGuideMode::Default);

	// ショットバーの表示・非表示
	if (const auto spPowerBar = m_wpPowerBar.lock())
	{
		spPowerBar->SetIsDraw(!m_isFreeCamMode);
	}
}

void BowlingBallInput::UpdateArrow(const Math::Vector3& drawPos)
{
	if (!m_isInputEnabled) return;

	// チャージ中は矢印をパワーに応じて伸ばす
	float lengthMulti = 1.0f;
	if (m_isShootStart)
	{
		lengthMulti += std::min(CalcAvgMoveSpeed() / InputConsts::CursorPowerDiv, InputConsts::CursorPowerMax);
	}
	const Math::Vector3 scaleMulti(1.0f, lengthMulti, 1.0f);

	// カメラのY軸回転に合わせて、描画位置に追従させる
	Math::Matrix rotY = Math::Matrix::Identity;
	if (const auto gameCam = m_wpCamera.lock())
	{
		rotY = gameCam->GetRotationYMatrix();
	}

	const Math::Matrix arrowScale = Math::Matrix::CreateScale(InputConsts::ShotArrowScale * scaleMulti);
	const Math::Matrix arrowRotX = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(InputConsts::ArrowPitchDeg));
	const Math::Matrix arrowLocalPos = Math::Matrix::CreateTranslation(0.0f, 0.0f, InputConsts::ArrowForwardOffset);
	m_arrowMat = (arrowScale * arrowRotX * arrowLocalPos) * rotY * Math::Matrix::CreateTranslation(drawPos);
}

void BowlingBallInput::UpdatePowerBarVisibility()
{
	// フリーカメラ中は ToggleFreeCamMode 側で制御している
	if (m_isFreeCamMode) return;

	if (const auto pBar = m_wpPowerBar.lock())
	{
		pBar->SetIsDraw(!IsNoUIMode(m_wpGameUI));
	}
}