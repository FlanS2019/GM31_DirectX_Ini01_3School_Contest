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
	World::SetHere(World::HouseA + ((s_House >= 0 && s_House < 4) ? s_House : 0));   // セーブした時に再開する場所
	GameTime::Reset();
	Arena::SetTown(true);

	// 室内: 窓からの弱い光と、ろうそく・暖炉の暖かい明かり
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.40f, -0.85f, 0.35f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.45f, 0.40f, 0.36f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.42f, 0.36f, 0.32f, 1.0f));

	static const char* const kFiles[4] = { "model\\layout\\house_a.txt", "model\\layout\\house_b.txt", "model\\layout\\house_c.txt", "model\\layout\\house_d.txt" };
	static const char* const kNames[4] = { "ベンの家", "セラの家", "宿屋「金の杯亭」", "職人の家" };
	int house = (s_House >= 0 && s_House < 4) ? s_House : 0;
	FieldMap::Prepare(kFiles[house], false);
	Manager::AddGameObject<FieldMap>();

	Vector3 spawn(0.0f, 0.0f, -1.4f);
	float yaw = 0.0f;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetFieldMode(true);
	player->SetTownMode(true); // 家の中では攻撃しない
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);
	camera->SetDistanceScale(0.62f); // 狭い部屋なので近くから

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownUI>();
	// 家の中の曲「C4」。外へ出るとこのシーンごと消えて、外の場所の曲に戻る
	Manager::AddGameObject<AreaSound>()->Setup("C4", 0.6f, nullptr, 0.0f);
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
