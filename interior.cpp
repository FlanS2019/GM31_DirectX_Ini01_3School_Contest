// interior.cpp
#include "main.h"
#include "interior.h"
#include "manager.h"
#include "Input.h"
#include "light.h"
#include "arena.h"
#include "Player.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "menuSound.h"
#include "settingsScreen.h"
#include "pauseMenu.h"
#include "gameTime.h"
#include "subtitle.h"
#include "fieldMap.h"
#include "townUI.h"
#include "world.h"
#include "areaSound.h"

int Interior::s_House = 0;

void Interior::Init()
{
	const bool cave = (s_House == 4);   // X‚Ì‰B‚µ“´ŒA(‰Æ‚Ì’†‚Æ“¯‚¶ì‚èBƒSƒuƒŠƒ“‚ª‚¢‚Äí‚¦‚é)
	World::SetHere(cave ? World::CavePlace : World::HouseA + ((s_House >= 0 && s_House < 4) ? s_House : 0));   // ƒZ[ƒu‚µ‚½‚ÉÄŠJ‚·‚éêŠ
	GameTime::Reset();
	Arena::SetTown(true);

	// º“à: ‘‹‚©‚ç‚Ìã‚¢Œõ‚ÆA‚ë‚¤‚»‚­E’g˜F‚Ì’g‚©‚¢–¾‚©‚è(“´ŒA‚ÍˆÃ‚­A‚½‚¢‚Ü‚Â‚Ì–¾‚©‚è‚¾‚¯)
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.40f, -0.85f, 0.35f, 0.0f));
	light->SetDiffuse(cave ? XMFLOAT4(0.16f, 0.15f, 0.17f, 1.0f) : XMFLOAT4(0.45f, 0.40f, 0.36f, 1.0f));
	light->SetAmbient(cave ? XMFLOAT4(0.20f, 0.19f, 0.22f, 1.0f) : XMFLOAT4(0.42f, 0.36f, 0.32f, 1.0f));

	static const char* const kFiles[5] = { "model\\layout\\house_a.txt", "model\\layout\\house_b.txt", "model\\layout\\house_c.txt", "model\\layout\\house_d.txt", "model\\layout\\cave.txt" };
	static const char* const kNames[5] = { "ƒxƒ“‚Ì‰Æ", "ƒZƒ‰‚Ì‰Æ", "h‰®u‹à‚Ì”t’àv", "El‚Ì‰Æ", "X‚Ì‰B‚µ“´ŒA" };
	int house = (s_House >= 0 && s_House < 5) ? s_House : 0;
	FieldMap::Prepare(kFiles[house], false);
	Manager::AddGameObject<FieldMap>();

	Vector3 spawn(0.0f, 0.0f, -1.4f);
	float yaw = 0.0f;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetFieldMode(true);
	player->SetTownMode(!cave); // ‰Æ‚Ì’†‚Å‚ÍUŒ‚‚µ‚È‚¢(“´ŒA‚Å‚Íí‚¤)
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);
	camera->SetDistanceScale(cave ? 0.85f : 0.62f); // ‹·‚¢•”‰®‚È‚Ì‚Å‹ß‚­‚©‚ç

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownUI>();
	// ‰Æ‚Ì’†‚Ì‹ÈuC4vBŠO‚Öo‚é‚Æ‚±‚ÌƒV[ƒ“‚²‚ÆÁ‚¦‚ÄAŠO‚ÌêŠ‚Ì‹È‚É–ß‚é
	if (cave) Manager::AddGameObject<AreaSound>()->Setup("“`³‚Ì‹u", 0.40f, "forest-ambience", 0.12f);
	else Manager::AddGameObject<AreaSound>()->Setup("C4", 0.6f, nullptr, 0.0f);
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	TownUI::ShowAreaTitle(kNames[house], nullptr);
	Input::SetMouseCaptureEnabled(true);
}

void Interior::Uninit()
{
	Arena::SetTown(false);
	PauseMenu::SetBlocked(false);
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Interior::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}
