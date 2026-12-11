// title.cpp
#include "main.h"
#include "manager.h"
#include "Input.h"
#include "title.h"
#include "titleMenu.h"
#include "titleSet.h"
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
#include "battleSound.h"
#include "titleFx.h"
#include "titleAwaken.h"
#include "titleLogo.h"
#include <cmath>

void Title::Init()
{
	GameTime::Reset();

	// 光: 奥(ボス側)から手前へ向かう逆光。前面は暗めにして、輪郭とリムライトで主役を見せる
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(0.15f, -0.55f, -0.80f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.70f, 0.66f, 0.74f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.22f, 0.21f, 0.26f, 1.0f));
	light->SetBaseMood(0.12f, XMFLOAT3(1.0f, 0.86f, 0.80f));
	light->SnapMood();

	Arena::SetTheme(Arena::ThemeSeal);
	Manager::AddGameObject<Arena>();
	Manager::AddGameObject<TitleSet>();

	// 奥: 祭壇の上で剣を突き立てて待つラスボス(少し大きく見せる)
	const Vector3 playerPos(1.8f, 0.0f, -3.0f);
	const Vector3 bossPos(TitleSet::kDaisX, TitleSet::kDaisTop, TitleSet::kDaisZ);

	Boss* boss = Manager::AddGameObject<Boss>();
	boss->SetTitleMode(true);
	boss->SetDrawScale(2.3f);
	boss->SetPosition(bossPos);
	boss->SetYaw(atan2f(playerPos.x - bossPos.x, playerPos.z - bossPos.z));

	// 手前: プレイヤー。カメラの方へ斜めに体を向ける(背後にボス)
	Player* player = Manager::AddGameObject<Player>();
	player->SetDemoMode(true);
	player->SetTitleIdle(true);
	player->SetPosition(playerPos);
	player->SetYaw(-2.35f);

	// カメラ: 低い目線でプレイヤーを斜め前から、奥のボスも画面に入れる。左右にゆっくりスライド
	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Showcase);
	camera->SetShowcase(Vector3(-0.9f, 1.0f, -8.0f), Vector3(0.7f, 2.4f, 4.0f), Vector3(0.8f, 0.15f, 0.2f), 30.0f);
	{
		// カメラは閉じたCatmull-Rom曲線に沿って一周30秒でゆっくり回り込む(決めの構図からのずれ)
		const Vector3 path[] =
		{
			Vector3(0.0f, 0.0f, 0.0f),
			Vector3(1.4f, 0.35f, 0.6f),
			Vector3(0.6f, 0.9f, -0.4f),
			Vector3(-1.2f, 0.45f, 0.3f),
			Vector3(-1.6f, -0.1f, -0.3f),
		};
		camera->SetShowcasePath(path, 5);
	}

	Manager::AddGameObject<EffectManager>(); // 火の粉など(丸影はステンシルシャドウに置き換え)
	Manager::AddGameObject<TitleFx>();       // 布・パラメトリック曲線・モーフィング・ステンシルシャドウ
	Manager::AddGameObject<TitleAwaken>();   // クリックで覚醒の一閃(最終形態・光の刃・マント)
	Manager::AddGameObject<TitleLogo>();     // ブロックで組んだ立体ロゴ
	Manager::AddGameObject<BattleSound>();   // ロゴ・メニュー・遠雷の効果音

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
