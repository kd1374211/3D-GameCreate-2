#pragma once

class SkySphere : public KdGameObject
{
public:

	explicit SkySphere(const std::string& modelPath);
	~SkySphere() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawUnLit() override;

private:

	struct SkySphereConsts
	{
		// 回転速度（度/秒）
		static constexpr float RotationSpeed = 1.0f;
	};

	// --- メンバ変数 ---

	// 回転
	float m_angleDeg = 0.0f;

	// モデル
	std::shared_ptr<KdModelData> m_model = nullptr;
};