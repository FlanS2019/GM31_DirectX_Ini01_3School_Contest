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

int Interior::s_House = 0;

void Interior::Init()
{
	GameTime::Reset();
	Arena::SetTown(true);

	// º“à: ‘‹‚©‚ç‚Ìã‚¢Œõ‚ÆA‚ë‚¤‚»‚­E’g˜F‚Ì’g‚©‚¢–¾‚©‚è
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.40f, -0.85f, 0.35f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.45f, 0.40f, 0.36f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.42f, 0.36f, 0.32f, 1.0f));

	FieldMap::Prepare(s_House == 0 ? "model\\layout\\house_a.txt" : "model\\layout\\house_b.txt", false);
	Manager::AddGameObject<FieldMap>();

	Vector3 spawn(0.0f, 0.0f, -1.4f);
	float yaw = 0.0f;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetFieldMode(true);
	player->SetTownMode(true); // ‰Æ‚Ì’†‚Å‚ÍUŒ‚‚µ‚È‚¢
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);
	camera->SetDistanceScale(0.62f); // ‹·‚¢•”‰®‚È‚Ì‚Å‹ß‚­‚©‚ç

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownUI>();
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	TownUI::ShowAreaTitle(s_House == 0 ? "ƒxƒ“‚Ì‰Æ" : "ƒZƒ‰‚Ì‰Æ", nullptr);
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
