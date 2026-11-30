// title.cpp
#include "main.h"
#include "manager.h"
#include "Input.h"
#include "title.h"
#include "titleMenu.h"
#include "settingsScreen.h"
#include "menuSound.h"
#include "titleBgm.h"
#include "gameTime.h"
#include "light.h"
#include "arena.h"
#include "Player.h"
#include "boss.h"
#include "camera.h"
#include "effectManager.h"

void Title::Init()
{
	GameTime::Reset();

	Manager::AddGameObject<Light>();
	Manager::AddGameObject<Arena>();

	// 背景: 剣を突き立てて待つボスと、それに向き合うプレイヤー
	Boss* boss = Manager::AddGameObject<Boss>();
	boss->SetTitleMode(true);
	boss->SetPosition(Vector3(0.0f, 0.0f, 3.5f));
	boss->SetYaw(XM_PI);

	Player* player = Manager::AddGameObject<Player>();
	player->SetDemoMode(true);
	player->SetPosition(Vector3(0.0f, 0.0f, -4.0f));
	player->SetYaw(0.0f);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Orbit);
	camera->SetOrbit(Vector3(0.0f, 0.0f, 0.0f), 13.0f, 4.5f, 0.08f);

	Manager::AddGameObject<EffectManager>(); // 足元の丸影

	Manager::AddGameObject<TitleMenu>();
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TitleBgm>();

	Input::SetMouseCaptureEnabled(false);
}

void Title::Uninit()
{
}

void Title::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}

void Title::Draw()
{
}
