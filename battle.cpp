// battle.cpp
#include "main.h"
#include "battle.h"
#include "manager.h"
#include "Input.h"
#include "gameTime.h"
#include "light.h"
#include "arena.h"
#include "Player.h"
#include "boss.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "battleHud.h"
#include "pauseMenu.h"
#include "settingsScreen.h"
#include "menuSound.h"
#include "title.h"

Battle::Phase Battle::s_Phase = Battle::Phase::Intro;
float Battle::s_PhaseTime = 0.0f;
float Battle::s_BattleTime = 0.0f;

namespace
{
	const float kIntroDuration = 1.8f; // 「BATTLE START」が出ている時間
}

void Battle::Init()
{
	GameTime::Reset();
	s_Phase = Phase::Intro;
	s_PhaseTime = 0.0f;
	s_BattleTime = 0.0f;

	Manager::AddGameObject<Light>();
	Manager::AddGameObject<Arena>();

	Player* player = Manager::AddGameObject<Player>();
	player->SetPosition(Vector3(0.0f, 0.0f, -7.0f));
	player->SetYaw(0.0f);
	player->SetInputEnabled(false);

	Boss* boss = Manager::AddGameObject<Boss>();
	boss->SetPosition(Vector3(0.0f, 0.0f, 6.0f));
	boss->SetYaw(XM_PI);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<BattleBgm>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();
	Manager::AddGameObject<BattleHud>();

	Input::SetMouseCaptureEnabled(true);
}

void Battle::Uninit()
{
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Battle::Update()
{
	// Scene::Update()はポーズ中も呼ばれるので自分で止める
	if (Manager::IsPaused()) return;

	GameTime::Update();

	const float realDt = GameTime::RealDt();
	s_PhaseTime += realDt;

	switch (s_Phase)
	{
	case Phase::Intro:
		if (s_PhaseTime >= kIntroDuration)
		{
			s_Phase = Phase::Fight;
			s_PhaseTime = 0.0f;

			Player* player = Manager::GetGameObject<Player>();
			if (player) player->SetInputEnabled(true);

			Boss* boss = Manager::GetGameObject<Boss>();
			if (boss) boss->ReleaseIntro();
		}
		break;

	case Phase::Fight:
		s_BattleTime += realDt;
		break;

	case Phase::Victory:
	case Phase::Defeat:
		if (s_PhaseTime >= kEndInputDelay && !Manager::IsChangingScene())
		{
			if (Input::IsMouseCaptureEnabled()) Input::SetMouseCaptureEnabled(false);

			MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
			if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || Input::GetMouseLeftTrigger())
			{
				// もう一度戦う
				if (menuSound) menuSound->PlayConfirm();
				Manager::ChangeScene<Battle>(0.8f);
			}
			else if (Input::GetKeyTrigger(VK_BACK) || Input::GetKeyTrigger('T'))
			{
				if (menuSound) menuSound->PlayConfirm();
				Manager::ChangeScene<Title>(0.8f);
			}
		}
		break;
	}
}

void Battle::NotifyBossDefeated()
{
	if (s_Phase == Phase::Victory || s_Phase == Phase::Defeat) return;

	s_Phase = Phase::Victory;
	s_PhaseTime = 0.0f;

	// 仕様書19.2: 最後の一撃 → スローモーション → ボスが倒れる
	GameTime::SlowMotion(1.6f, 0.25f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.5f, 0.6f);
		camera->AddFovKick(-0.12f);
	}

	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		player->SetInputEnabled(false);
		player->SetVictory();
	}
}

void Battle::NotifyPlayerDefeated()
{
	if (s_Phase == Phase::Victory || s_Phase == Phase::Defeat) return;

	s_Phase = Phase::Defeat;
	s_PhaseTime = 0.0f;

	GameTime::SlowMotion(1.2f, 0.3f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.4f, 0.5f);
		camera->AddFovKick(-0.08f);
	}
}
