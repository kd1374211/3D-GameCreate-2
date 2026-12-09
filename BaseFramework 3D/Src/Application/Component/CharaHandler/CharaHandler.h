#pragma once

class BowlingBall;
class PhysicsWorld;

class CharaHandler
{
public:

	CharaHandler() = default;
	~CharaHandler() { Release(); }

	// 初期化（ボールを生成してシーンに追加）
	void Init();
	void InitAsSimulationClone(const CharaHandler& srcCharaHandler, PhysicsWorld* simWorld);

	// --- ハンドラークローンの作成 ---
	std::shared_ptr<CharaHandler> CreateSimulationClone(PhysicsWorld* simWorld) const;

	// 次の投球を開始（リセット＆位置・方向設定）
	void SetNextThrow(const Math::Vector3& pos, const Math::Vector3& rot);

	// ボール投球確認
	void CheckBallThrow();

	// ボールの投球可能フラグをオン
	void StartThrow();
	// ボールの終了時処理
	void EndThrow();

	// プレイヤー取得
	std::shared_ptr<BowlingBall> GetPlayerBall()const { return m_playerBall; }
	// BodyID取得（ボール未生成の場合は無効な ID を返す）
	const JPH::BodyID& GetBodyID()const;

	// ボール投球後か
	bool IsBallThrown()const { return m_isBallThrown; }
	// ボールが動いているかの確認
	bool IsBallRolling()const;

private:

	// クラス内定数
	struct CharaHandlerConsts
	{
		static constexpr float BowlingBallRadius = 0.1f;
	};

	// ボールの破棄と物理の開放
	void Release();

	// ボール保持
	std::shared_ptr<BowlingBall> m_playerBall;

	// ボール投球後フラグ
	bool m_isBallThrown = false;
};