// city.cpp
#include "main.h"
#include "city.h"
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
#include "townMap.h"
#include "townUI.h"
#include "world.h"
#include "areaSound.h"
#include "progress.h"

void City::Init()
{
	World::SetHere(World::CityPlace);   // ƒZ[ƒu‚µ‚½‚ÉÄŠJ‚·‚éêŠ
	GameTime::Reset();
	Arena::SetTown(true);

	// —[•é‚ê‚ÌŠX: ’¬‚æ‚è­‚µ–¾‚é‚­A‚É‚¬‚â‚©‚ÈF
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.50f, -0.60f, 0.40f, 0.0f));
	light->SetDiffuse(XMFLOAT4(1.00f, 0.84f, 0.66f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.36f, 0.34f, 0.40f, 1.0f));

	TownMap::SetCity(1); // ŒğˆÕ“ss
	Manager::AddGameObject<TownMap>();

	Vector3 spawn(-37.0f, 0.0f, 0.0f);
	float yaw = XM_PIDIV2;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetTownMode(true);
	player->SetFieldMode(true);
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	// ŠX‚Ì‹Èu“`³‚ÌŒê‚è•”v‚ÆAŠX‚Ì‚´‚í‚ß‚«(audio\BGM / audio\SE ‚©‚ç–¼‘O‚Å’T‚·)
	Manager::AddGameObject<AreaSound>()->Setup("“`³‚ÌŒê‚è•”", 0.6f, "City_Ambi-Street01-1", 0.35f);
	Manager::AddGameObject<TownUI>();
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	bool first = !Progress::IsDiscovered(2);
	Progress::MarkDiscovered(2);
	TownUI::ShowAreaTitle("ŒğˆÕ“ssƒŠ[ƒxƒ‹ƒg", first ? "“Œ‚ÌŠX“¹‚ÌæA¤l‚ÆEl‚ÌW‚Ü‚éŠX" : nullptr);

	Input::SetMouseCaptureEnabled(true);
}

void City::Uninit()
{
	Arena::SetTown(false);
	PauseMenu::SetBlocked(false);
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void City::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}
