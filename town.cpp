// town.cpp
#include "main.h"
#include "town.h"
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
#include "audio.h"
#include "soundManager.h"
#include "world.h"

namespace
{
	// 町の曲は後で決める。audio\BGM\town.mp3 を置けば流れる
	class TownBgm : public GameObject
	{
	private:
		Audio* m_Bgm = nullptr;
	public:
		void Init() override
		{
			if (!BattleSound::FileExists("audio\\BGM\\syoshinsyanomachi.mp3")) return;
			m_Bgm = AddComponent<Audio>();
			m_Bgm->Load("audio\\BGM\\syoshinsyanomachi.mp3");
			SoundManager::RegisterBgm(m_Bgm, 0.7f);
			m_Bgm->Play(true);
		}
		void Uninit() override
		{
			if (m_Bgm)
			{
				SoundManager::Unregister(m_Bgm);
				m_Bgm->Uninit();
				m_Bgm = nullptr;
			}
			GameObject::Uninit();
		}
		void Update() override {}
		void Draw() override {}
		bool IsCullable() const override { return false; }
	};
}

void Town::Init()
{
	World::SetHere(World::TownPlace);   // セーブした時に再開する場所
	GameTime::Reset();
	Arena::SetTown(true);

	// 夕暮れの町: 西日と、暖かい家々の明かり
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.55f, -0.55f, 0.45f, 0.0f));
	light->SetDiffuse(XMFLOAT4(1.00f, 0.80f, 0.62f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.34f, 0.32f, 0.40f, 1.0f));

	TownMap::SetCity(0); // 最後の町
	Manager::AddGameObject<TownMap>();

	Player* player = Manager::AddGameObject<Player>();
	player->SetTownMode(true);
	player->SetFieldMode(true);
	Vector3 spawn = TownMap::kSpawn;
	float spawnYaw = TownMap::kSpawnYaw;
	World::TakeSpawn(spawn, spawnYaw); // 森や家から戻った時は、その出入口の前
	player->SetPosition(spawn);
	player->SetYaw(spawnYaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(spawnYaw);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownBgm>();
	Manager::AddGameObject<TownUI>();
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	Input::SetMouseCaptureEnabled(true);
}

void Town::Uninit()
{
	Arena::SetTown(false);
	PauseMenu::SetBlocked(false);
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Town::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}
