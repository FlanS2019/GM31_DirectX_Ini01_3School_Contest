//game.cpp
#include "main.h"
#include "manager.h"
#include "renderer.h"
#include "polygon2d.h"
#include "Input.h"
#include "field.h"
#include "camera.h"
#include "player.h"
#include "gameObject.h"
#include "enemy.h"
#include "bullet.h"
#include "tree.h"
#include "grass.h"
#include "explosion.h"
#include "box.h"
#include "particle.h"
#include "Map.h"
#include "Game.h"
#include "title.h"
#include "result.h"
#include "Score.h"
#include "bgmPlayer.h"
#include "shadow.h"
#include "light.h"
#include "interact.h"
#include "horror.h" 
#include "pauseMenu.h" 
#include "settingsScreen.h" 
#include "gameStats.h" 
#include "menuSound.h" 
#include "gameStartText.h" 
#include "loadingScreen.h"
#include "failureManager.h" // STEP03
#include <list>


void Game::Init()
{
	GameStats::Reset();
	FailureManager::Reset(); // STEP03: 前回プレイの失敗状態を持ち越さない

	// STEP01(stage2): Underground overrides Player's spawn point via
	// Player::SetSpawnPosition() -- reset it back to Game's own original
	// start position here, so returning to Game later is never silently
	// affected by whatever the underground stage last set it to.
	Player::SetSpawnPosition(Vector3(0.0f, 0.0f, 0.0f));

	Manager::AddGameObject<LoadingScreen>();
}

void Game::Uninit()
{
	Input::SetMouseCaptureEnabled(false); 
}

void Game::Update()
{
	if (!Manager::IsPaused())
	{
		GameStats::Tick();
		FailureManager::Update(); // STEP03: ポーズ中は失敗タイマーも進めない
	}

	// STEP: F2/F3はデバッグ用のパーティクル停止/再開テストキーだったが、
	// _DEBUGで囲っていなく製品版でも有効だった上、Sceneレベルの
	// Update()はGameObjectレベルと違いポーズ中も止まらず呼ばれるため、
	// ポーズ中でもF2/F3が効いてしまっていた(監査レポート参照)。
#if _DEBUG
	if (!Manager::IsPaused())
	{
		// stop particles
		if (Input::GetKeyPress(VK_F2))
		{
			auto particles = Manager::GetGameObjects<Particle>();

			for (auto particle : particles)
			{
				particle->SetActive(false);
			}
		}

		// resume particles
		if (Input::GetKeyPress(VK_F3))
		{
			auto particles = Manager::GetGameObjects<Particle>();

			for (auto particle : particles)
			{
				particle->SetActive(true);
			}
		}
	}
#endif
}

void Game::Draw()
{
}