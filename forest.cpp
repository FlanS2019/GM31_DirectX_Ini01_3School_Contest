// forest.cpp
#include "main.h"
#include "forest.h"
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
#include "progress.h"

void Forest::Init()
{
	World::SetHere(World::ForestPlace);   // ƒZ[ƒu‚µ‚½‚ÉÄŠJ‚·‚éêŠ
	GameTime::Reset();
	Arena::SetTown(true); // ƒAƒŠ[ƒi‚Í–³‚¢(ƒJƒƒ‰‚Ì’Œ‚æ‚¯‚ğ‚µ‚È‚¢)

	// X‚Ì’†: –Ø˜R‚ê“ú‚Ìã‚¢Œõ‚ÆA—Î‚ª‚©‚Á‚½ˆÃ‚¢‰e
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(-0.35f, -0.80f, 0.30f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.80f, 0.72f, 0.55f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.22f, 0.28f, 0.24f, 1.0f));

	FieldMap::Prepare("model\\layout\\forest.txt", true);
	Manager::AddGameObject<FieldMap>();

	Vector3 spawn(0.0f, 0.0f, 41.0f);
	float yaw = XM_PI;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetFieldMode(true);
	player->SetTownMode(false);
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownUI>();
	// X‚Ì‹Èu“`³‚Ì‹uv‚ÆA’¹‚â—tC‚ê‚ÌŠÂ‹«‰¹(‹È‚Ì‚¶‚á‚Ü‚ğ‚µ‚È‚¢¬‚³‚ß‚Ì‰¹—Ê)
	Manager::AddGameObject<AreaSound>()->Setup("“`³‚Ì‹u", 0.65f, "forest-ambience", 0.32f);
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	bool first = !Progress::IsDiscovered(1);
	Progress::MarkDiscovered(1);
	TownUI::ShowAreaTitle("[‚¢X", first ? "ƒSƒuƒŠƒ“‚ÌZ‚İ‚©‚ª‚ ‚é‚Æ‚¢‚¤" : nullptr);

	Input::SetMouseCaptureEnabled(true);
}

void Forest::Uninit()
{
	Arena::SetTown(false);
	PauseMenu::SetBlocked(false);
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Forest::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}
