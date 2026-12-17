// world.cpp
#include "main.h"
#include "world.h"
#include "manager.h"
#include "town.h"
#include "forest.h"
#include "interior.h"
#include "city.h"
#include "rift.h"

#include "Player.h"
#include "loadingScreen.h"

int World::s_Spawn = -1;
int World::s_Here = -1;
World::Location World::s_Resume = {};
bool World::s_ResumePending = false;

namespace
{
	struct SpawnPoint
	{
		int id;
		float x, z, yaw;
	};
	// Œü‚«(yaw): 0 = –k(+Z) / ƒÎ = “ì
	const SpawnPoint kSpawns[] =
	{
		{ 1, 0.0f, -97.0f, 0.0f },             // ’¬: X‚Ì“üŒû‚Ì‘O(’¬‚Ì•û‚ğŒü‚­)
		{ 2, -10.0f, -12.0f, XM_PIDIV2 },      // ’¬: ƒxƒ“‚Ì‰Æ‚Ì‘O
		{ 3, 11.0f, 13.0f, -XM_PIDIV2 },       // ’¬: ƒZƒ‰‚Ì‰Æ‚Ì‘O
		{ 10, 0.0f, 41.0f, XM_PI },            // X: –k‚Ì“üŒû
		{ 20, 0.0f, -1.4f, 0.0f },             // ƒxƒ“‚Ì‰Æ‚Ì’†
		{ 30, 0.0f, -1.4f, 0.0f },             // ƒZƒ‰‚Ì‰Æ‚Ì’†
		{ 40, -37.0f, 0.0f, XM_PIDIV2 },       // ŒğˆÕ“ss: ¼–å‚Ì“à‘¤(“Œ‚ğŒü‚­)
		{ 41, 35.5f, -62.0f, -XM_PIDIV2 },     // ‘Œ´: “Œ‚ÌŠX“¹‚Ì“üŒû(¼‚ğŒü‚­)
		{ 50, 0.0f, -2.4f, 0.0f },             // h‰®‚Ì’†
		{ 51, 12.0f, 12.7f, XM_PI },           // ŒğˆÕ“ss: h‰®‚Ì‘O(‚‘ä‚Ìã)
		{ 52, 0.0f, -1.4f, 0.0f },             // El‚Ì‰Æ‚Ì’†
		{ 53, -35.0f, 12.8f, XM_PI },          // ŒğˆÕ“ss: El‚Ì‰Æ‚Ì‘O
		{ 11, -20.0f, 25.0f, 0.0f },           // X: ŒÃ‚¢Õ’d‚Ì‘O(— ƒ{ƒXí‚ÌŒãBÕ’d‚Ì•û‚ğŒü‚­)
		{ 12, -20.0f, 32.6f, XM_PI },          // X: ‹·ŠÔ‚Ì”à‚Ì‘O(‹·ŠÔ‚Ì¢ŠE‚©‚ç–ß‚Á‚½)
		{ 60, 0.0f, -11.0f, 0.0f },            // ‹·ŠÔ‚Ì¢ŠE: ”à‚Ì‘O‚Ì•‚“‡
		{ 13, -26.5f, 4.0f, XM_PIDIV2 },       // X: ‰B‚µ“´ŒA‚ÌŠâŒË‚Ì‘O(“Œ‚ğŒü‚­)
		{ 70, 0.0f, -8.4f, 0.0f },             // X‚Ì‰B‚µ“´ŒA: “üŒû‚Ì“à‘¤
	};
}

namespace
{
	bool IsHouse(int place)
	{
		return place == World::HouseA || place == World::HouseB || place == World::HouseC || place == World::HouseD;
	}
}

void World::ChangeTo(int place, float fade, bool loading)
{
	// ƒGƒŠƒA‚ğˆÚ‚é‚Íƒ[ƒh‰æ–Ê(‰Æ‚Ìo“ü‚è‚Í’Z‚¢ˆÃ“]‚¾‚¯)
	if (loading) LoadingScreen::RequestPlace(place);
	switch (place)
	{
	case ForestPlace:
		Manager::ChangeScene<Forest>(fade > 0.0f ? fade : 0.6f);
		break;
	case CityPlace:
		Manager::ChangeScene<City>(fade > 0.0f ? fade : 0.7f);
		break;
	case RiftPlace:
		Manager::ChangeScene<Rift>(fade > 0.0f ? fade : 0.8f);
		break;
	case CavePlace:
		Interior::SetHouse(4);
		Manager::ChangeScene<Interior>(fade > 0.0f ? fade : 0.6f);
		break;
	case HouseA:
	case HouseB:
	case HouseC:
	case HouseD:
		Interior::SetHouse(place == HouseA ? 0 : place == HouseB ? 1 : place == HouseC ? 2 : 3);
		Manager::ChangeScene<Interior>(fade > 0.0f ? fade : 0.45f);
		break;
	default:
		Manager::ChangeScene<Town>(fade > 0.0f ? fade : 0.6f);
		break;
	}
}

void World::Go(int place, int spawn)
{
	if (Manager::IsChangingScene()) return;
	s_Spawn = spawn;
	s_ResumePending = false;
	// ‚Ç‚±‚ÖˆÚ‚é‚àƒ[ƒh‰æ–Ê(‰Æ‚Ìo“ü‚è‚Í’Z‚ß)
	ChangeTo(place, 0.0f, true);
	if (IsHouse(place) || IsHouse(s_Here)) LoadingScreen::SetQuick(true);
}

void World::CaptureLocation()
{
	if (s_Here < 0) return;   // ƒ{ƒXí’†‚È‚Ç: ‘O‚É‹L˜^‚µ‚½êŠ‚Ì‚Ü‚Ü
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 p = player->GetPosition();
	s_Resume.valid = 1;
	s_Resume.place = s_Here;
	s_Resume.x = p.x;
	s_Resume.y = p.y;
	s_Resume.z = p.z;
	s_Resume.yaw = player->GetYaw();
}

void World::SetResumePlace(int place, float x, float z, float yaw)
{
	s_Resume.valid = 1;
	s_Resume.place = place;
	s_Resume.x = x;
	s_Resume.y = 0.0f;
	s_Resume.z = z;
	s_Resume.yaw = yaw;
}

void World::Resume(float fade)
{
	if (!HasResume())
	{
		LoadingScreen::RequestPlace(TownPlace);
		Manager::ChangeScene<Town>(fade);
		return;
	}
	s_Spawn = -1;
	s_ResumePending = true;
	int place = s_Resume.place;
	if (place < TownPlace || place > CavePlace || place == SealGate) place = TownPlace;
	ChangeTo(place, fade, true);
}

bool World::TakeSpawn(Vector3& outPosition, float& outYaw)
{
	if (s_ResumePending)
	{
		// ƒZ[ƒu‚µ‚½êŠ‚©‚çÄŠJ
		s_ResumePending = false;
		s_Spawn = -1;
		outPosition = Vector3(s_Resume.x, s_Resume.y, s_Resume.z);
		outYaw = s_Resume.yaw;
		return true;
	}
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
	if (spawn == 51 || spawn == 53) return "ŠO‚Öo‚é";   // ŒğˆÕ“ss‚Ì‰Æ‚Ì’† ¨ ŠO
	if (spawn == 12) return "Œ³‚Ì¢ŠE‚Ö–ß‚é";            // ‹·ŠÔ‚Ì¢ŠE ¨ X‚ÌŒÃ‚¢Õ’d
	if (spawn == 13) return "X‚Ö–ß‚é";                  // ‰B‚µ“´ŒA ¨ X
	if (place == CavePlace) return "‰B‚µ“´ŒA‚Ö“ü‚é";
	if (place == ForestPlace) return "[‚¢X‚Ö“ü‚é";
	if (place == SealGate) return "••ˆó‚Ì–å‚ğ‚­‚®‚é";
	if (place == CityPlace) return "“Œ‚ÌŠX“¹‚Ö(ŒğˆÕ“ssƒŠ[ƒxƒ‹ƒg)";
	if (place == RiftPlace) return "‹·ŠÔ‚Ì”à‚ğ‚­‚®‚é";
	if (spawn == 41) return "‘Œ´‚Ö–ß‚é";
	if (place == HouseA || place == HouseB || place == HouseC || place == HouseD) return "“ü‚é";
	if (spawn == 1) return "‘Œ´‚Ö–ß‚é";
	return "ŠO‚Öo‚é";
}
