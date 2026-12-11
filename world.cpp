// world.cpp
#include "main.h"
#include "world.h"
#include "manager.h"
#include "town.h"
#include "forest.h"
#include "interior.h"

int World::s_Spawn = -1;

namespace
{
	struct SpawnPoint
	{
		int id;
		float x, z, yaw;
	};
	// 向き(yaw): 0 = 北(+Z) / π = 南
	const SpawnPoint kSpawns[] =
	{
		{ 1, 0.0f, -97.0f, 0.0f },             // 町: 森の入口の前(町の方を向く)
		{ 2, -10.0f, -12.0f, XM_PIDIV2 },      // 町: ベンの家の前
		{ 3, 11.0f, 13.0f, -XM_PIDIV2 },       // 町: セラの家の前
		{ 10, 0.0f, 41.0f, XM_PI },            // 森: 北の入口
		{ 20, 0.0f, -1.4f, 0.0f },             // ベンの家の中
		{ 30, 0.0f, -1.4f, 0.0f },             // セラの家の中
	};
}

void World::Go(int place, int spawn)
{
	if (Manager::IsChangingScene()) return;
	s_Spawn = spawn;
	switch (place)
	{
	case ForestPlace:
		Manager::ChangeScene<Forest>(0.6f);
		break;
	case HouseA:
	case HouseB:
		Interior::SetHouse(place == HouseA ? 0 : 1);
		Manager::ChangeScene<Interior>(0.45f);
		break;
	default:
		Manager::ChangeScene<Town>(0.6f);
		break;
	}
}

bool World::TakeSpawn(Vector3& outPosition, float& outYaw)
{
	int id = s_Spawn;
	s_Spawn = -1;
	for (const SpawnPoint& s : kSpawns)
	{
		if (s.id != id) continue;
		outPosition = Vector3(s.x, 0.0f, s.z);
		outYaw = s.yaw;
		return true;
	}
	return false;
}

const char* World::ExitPrompt(int place, int spawn)
{
	if (place == ForestPlace) return "深い森へ入る";
	if (place == SealGate) return "封印の門をくぐる";
	if (place == HouseA || place == HouseB) return "入る";
	if (spawn == 1) return "草原へ戻る";
	return "外へ出る";
}
