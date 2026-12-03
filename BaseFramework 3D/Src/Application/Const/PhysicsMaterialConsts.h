#pragma once

// マテリアル種
enum class ModelMaterialType
{
	NormalGround,
	NormalWall,
	GutterGround,
	GutterWall,
	IslandGround,
	IslandWall,
	Number
};

// マテリアル種の数（以下の配列は全て ModelMaterialType の並び順）
inline constexpr size_t ModelMaterialTypeCount = static_cast<size_t>(ModelMaterialType::Number);

// マテリアル毎の物理ステータス
//                                                                   NormalGround, NormalWall, GutterGround, GutterWall, IslandGround, IslandWall
struct MatPhysicsConst
{
	static constexpr float Friction[ModelMaterialTypeCount] = { 0.05f,         0.0f,       0.8f,         0.0f,       2.4f,         0.0f };
	static constexpr float Restitution[ModelMaterialTypeCount] = { 0.0f,          1.0f,       0.0f,         0.0f,       0.0f,         0.0f };
	static constexpr float RollingResistance[ModelMaterialTypeCount] = { -1.0f,         -1.0f,      6.0f,         6.0f,       6.0f,         6.0f };
};

// マテリアル名（Jolt のマテリアル名・コンタクト判定で使用）
inline const std::string PhysicMaterialName[ModelMaterialTypeCount] =
{
	"NormalGround",
	"NormalWall",
	"GutterGround",
	"GutterWall",
	"IslandGround",
	"IslandWall"
};

// モデルのマテリアル名から種類を判定するキーワード（小文字）
inline const std::string PhysicMaterialKeyWord[ModelMaterialTypeCount] =
{
	"normalground",
	"normalwall",
	"gutterground",
	"gutterwall",
	"islandground",
	"islandwall"
};

// マテリアル名による判定
struct MaterialNameCheck
{
	// 種類を取得（見つからなければ通常地面）
	static ModelMaterialType GetMaterialType(const std::string& name)
	{
		for (size_t type = 0; type < ModelMaterialTypeCount; type++)
		{
			if (name == PhysicMaterialName[type])
			{
				return static_cast<ModelMaterialType>(type);
			}
		}

		return ModelMaterialType::NormalGround;
	}

	// 島チェック
	static bool IsIsland(const std::string& name)
	{
		return IsType(name, ModelMaterialType::IslandGround)
			|| IsType(name, ModelMaterialType::IslandWall);
	}

	// 地面チェック
	static bool IsGround(const std::string& name)
	{
		return IsType(name, ModelMaterialType::NormalGround)
			|| IsType(name, ModelMaterialType::GutterGround)
			|| IsType(name, ModelMaterialType::IslandGround);
	}

	// 壁チェック
	static bool IsWall(const std::string& name)
	{
		return IsType(name, ModelMaterialType::NormalWall)
			|| IsType(name, ModelMaterialType::GutterWall)
			|| IsType(name, ModelMaterialType::IslandWall);
	}

	// 衝突音が鳴るかチェック
	static bool IsImpactSound(const std::string& name)
	{
		return IsType(name, ModelMaterialType::NormalGround)
			|| IsType(name, ModelMaterialType::NormalWall)
			|| IsType(name, ModelMaterialType::IslandGround);
	}

private:

	// 名前が指定の種類のマテリアル名と一致するか
	static bool IsType(const std::string& name, ModelMaterialType type)
	{
		return name == PhysicMaterialName[static_cast<size_t>(type)];
	}
};