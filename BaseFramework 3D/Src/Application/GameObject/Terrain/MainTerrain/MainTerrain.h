#pragma once
#include "../TerrainBase.h"

class MainTerrain : public TerrainBase
{
public:

	MainTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot);
	~MainTerrain() override = default;

private:

};