// opening.cpp
#include "main.h"
#include "opening.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "audio.h"
#include "soundManager.h"
#include "gameTime.h"
#include "light.h"
#include "arena.h"
#include "titleSet.h"
#include "Player.h"
#include "boss.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "title.h"
#include "titleMenu.h"
#include "combat.h"
#include "subtitle.h"
#include <cmath>

using namespace Combat;

namespace
{
	// ---- 役者の立ち位置 ----
	const Vector3 kBossPos(TitleSet::kDaisX, TitleSet::kDaisTop, TitleSet::kDaisZ);
	const Vector3 kBossLand(TitleSet::kDaisX, 0.0f, 2.9f);   // 跳び降りて着地する場所
	const float kPlayerX = 0.6f;
	const float kWalkStartZ = -9.8f;
	const float kWalkSpeed = 1.45f;
	const float kStopZ = -4.0f;                               // 立ち止まる場所(床の紋章の手前)
	const float kRunEndZ = 0.2f;

	// ---- カット割り(秒) ----
	const float kCut2 = 4.0f;
	const float kCut3 = 8.0f;
	const float kCut3b = 10.0f;
	const float kCut4 = 12.0f;
	const float kCut5 = 15.0f;
	const float kCut6a = 18.5f;
	const float kCut6b = 19.3f;
	const float kCut6c = 20.0f;
	const float kClash = 21.0f;
	const float kBlackout = 21.45f;
	const float kEnd = 22.2f;

	// ---- 役者の演技の切り替え(秒) ----
	const float kAwaken = 6.4f;
	const float kDrawStart = 13.0f;
	const float kRiseStart = 15.2f;
	const float kRoarStart = 16.7f;
	const float kLeapStart = 20.15f;
	const float kLeapLift = 20.35f;
	const float kSlamStart = 20.9f;
	const float kRunStart = 20.0f;
	const float kRunTime = 0.85f;
	const float kSlashStart = 20.75f;

	const float kLetterbox = 130.0f; // 上下の黒帯(シネマスコープ)

	// 字幕(ナレーション)。物語「封印剣を取り戻せ」の導入
	struct Line { float start; float duration; const char* text; };
	const Line kLines[] =
	{
		{ 0.8f, 3.0f, "かつて、この地を守る一振りの剣があった。" },
		{ 4.4f, 3.3f, "剣は奪われ、封印の間に“黒鉄の騎士”が目を覚ます。" },
		{ 8.4f, 3.4f, "誓いを継ぐ者が、ひとり。" },
		{ 12.3f, 2.6f, "取り戻せ──滅びに誓われた、その刃を。" },
	};
	const int kLineCount = sizeof(kLines) / sizeof(kLines[0]);

	float Sat(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	float Smooth(float t) { t = Sat(t); return t * t * (3.0f - 2.0f * t); }
	Vector3 Mix(const Vector3& a, const Vector3& b, float t) { return a + (b - a) * t; }
	// カット内の進み具合(0→1)
	float CutU(float t, float start, float end) { return Sat((t - start) / (end - start)); }
}

// ===========================================================================
// シーン
// ===========================================================================
void Opening::Init()
{
	GameTime::Reset();

	// タイトル画面と同じ逆光(奥から手前へ)。オープニングは少し暗め
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(0.15f, -0.55f, -0.80f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.70f, 0.66f, 0.74f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.20f, 0.19f, 0.24f, 1.0f));
	light->SetBaseMood(0.25f, XMFLOAT3(0.95f, 0.85f, 0.85f));
	light->SnapMood();

	Arena::SetTheme(Arena::ThemeSeal);
	Manager::AddGameObject<Arena>();
	TitleSet* set = Manager::AddGameObject<TitleSet>();
	set->SetAutoLightning(false);
	set->SetEmblemBoost(0.35f);

	Boss* boss = Manager::AddGameObject<Boss>();
	boss->SetOpeningMode(true);
	boss->SetDrawScale(2.3f);
	boss->SetPosition(kBossPos);
	boss->SetYaw(XM_PI);
	boss->SetOpeningPose(Boss::OpeningPose::Dormant, 0.0f);

	Player* player = Manager::AddGameObject<Player>();
	player->SetOpeningMode(true);
	player->SetPosition(Vector3(kPlayerX, 0.0f, -60.0f)); // カット3まで画面の外
	player->SetYaw(0.0f);
	player->SetOpeningPose(Player::OpeningPose::Walk, 0.0f);

	// 監督は役者の後・カメラの前に更新する(役者の今の位置を見てカメラを決めるため)
	Manager::AddGameObject<OpeningDirector>();

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Script);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();

	Input::SetMouseCaptureEnabled(false);
}

void Opening::Uninit()
{
	Subtitle::Clear();
	GameTime::Reset();
}

void Opening::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}

// ===========================================================================
// 監督
// ===========================================================================
Audio* OpeningDirector::LoadSound(const char* path, float volume, bool bgm)
{
	if (!BattleSound::FileExists(path)) return nullptr;
	Audio* audio = AddComponent<Audio>();
	audio->Load(path);
	if (bgm) SoundManager::RegisterBgm(audio, volume);
	else SoundManager::RegisterSe(audio, volume);
	return audio;
}

void OpeningDirector::Init()
{
	m_Layer = 10;
	m_Time = 0.0f;
	m_RealTime = 0.0f;
	m_WhiteTimer = 0.0f;
	m_NextLine = 0;
	for (int i = 0; i < EvCount; i++) m_Done[i] = false;
	Subtitle::Clear();

	m_Heartbeat = LoadSound("audio\\SE\\Heartbeat03-1(Slow-Reverb).mp3", 0.9f, false);
	m_LowAccent = LoadSound("audio\\SE\\Horror_Accent01-2(Low).mp3", 0.7f, false);
	m_Steps = LoadSound("audio\\SE\\kawagutu_arukuoto.mp3", 0.45f, false);
	// 専用のオープニング曲(audio\BGM\opening.mp3)を置けば流れる。無ければ効果音だけで見せる
	m_Bgm = LoadSound("audio\\BGM\\opening.mp3", 0.9f, true);
	if (m_Bgm) m_Bgm->Play(false);
}

void OpeningDirector::Uninit()
{
	Audio* sounds[4] = { m_Heartbeat, m_LowAccent, m_Steps, m_Bgm };
	for (Audio* a : sounds)
	{
		if (a) { a->Stop(); SoundManager::Unregister(a); }
	}
	m_Heartbeat = m_LowAccent = m_Steps = m_Bgm = nullptr;
	GameObject::Uninit();
}

bool OpeningDirector::Once(Event e, float time)
{
	if (m_Done[e] || m_Time < time) return false;
	m_Done[e] = true;
	return true;
}

void OpeningDirector::Finish(float fadeTime)
{
	if (m_Finished) return;
	m_Finished = true;
	if (m_Steps) m_Steps->Stop();
	Subtitle::Clear();
	TitleMenu::ResetIntro(); // タイトルの最初(ロゴ演出)から見せ直す
	Manager::ChangeScene<Title>(fadeTime);
}

void OpeningDirector::Update()
{
	m_RealTime += GameTime::RealDt();
	if (m_WhiteTimer > 0.0f) m_WhiteTimer -= GameTime::RealDt();
	Subtitle::Update(GameTime::RealDt());
	if (m_Finished) return;

	// スキップ
	if (m_RealTime > 0.4f && (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE)
		|| Input::GetKeyTrigger(VK_ESCAPE) || Input::GetMouseLeftTrigger()))
	{
		m_Skipped = true;
		Finish(0.6f);
		return;
	}

	// タイムラインはゲーム時間で進める(激突のヒットストップで本当に止まる)
	float dt = GameTime::Dt();
	m_Time += dt;

	UpdateActors(dt);
	UpdateEvents();
	UpdateCamera();

	// 字幕
	while (m_NextLine < kLineCount && m_Time >= kLines[m_NextLine].start)
	{
		Subtitle::Show(kLines[m_NextLine].text, kLines[m_NextLine].duration);
		m_NextLine++;
	}

	if (m_Time >= kEnd) Finish(0.3f);
}

// ---------------------------------------------------------------------------
// 役者
// ---------------------------------------------------------------------------
void OpeningDirector::UpdateActors(float dt)
{
	const float t = m_Time;
	Boss* boss = Manager::GetGameObject<Boss>();
	Player* player = Manager::GetGameObject<Player>();
	EffectManager* effects = EffectManager::Get();

	// ---- 黒鉄の騎士 ----
	if (boss)
	{
		if (t < kAwaken) boss->SetOpeningPose(Boss::OpeningPose::Dormant, t);
		else if (t < kRiseStart) boss->SetOpeningPose(Boss::OpeningPose::Awaken, t - kAwaken);
		else if (t < kRoarStart) boss->SetOpeningPose(Boss::OpeningPose::Rise, t - kRiseStart);
		else if (t < kCut6a) boss->SetOpeningPose(Boss::OpeningPose::Roar, t - kRoarStart);
		else if (t < kLeapStart) boss->SetOpeningPose(Boss::OpeningPose::Rise, 2.0f);
		else if (t < kSlamStart) boss->SetOpeningPose(Boss::OpeningPose::Leap, t - kLeapStart);
		else boss->SetOpeningPose(Boss::OpeningPose::Slam, t - kSlamStart);

		// 祭壇から主人公の方へ跳び降りる
		float u = CutU(t, kLeapLift, kClash);
		Vector3 pos = Mix(kBossPos, kBossLand, u);
		boss->SetPosition(pos);
		boss->SetOpeningHeight(3.2f * 4.0f * u * (1.0f - u));
	}

	// ---- 主人公 ----
	if (player)
	{
		Vector3 pos(kPlayerX, 0.0f, -60.0f);
		if (t >= kCut3 && t < kCut4)
		{
			player->SetOpeningPose(Player::OpeningPose::Walk, t - kCut3);
			pos.z = kWalkStartZ + (t - kCut3) * kWalkSpeed;

			// 足音に合わせて砂ぼこり
			int step = (int)((t - kCut3) * 5.2f / XM_PI);
			if (step != m_LastStep)
			{
				m_LastStep = step;
				if (effects) effects->SpawnDust(pos, 2, 0.15f);
			}
		}
		else if (t >= kCut4)
		{
			pos.z = kStopZ;
			if (t < kDrawStart) player->SetOpeningPose(Player::OpeningPose::Stand, t - kCut4);
			else if (t < kDrawStart + 0.8f) player->SetOpeningPose(Player::OpeningPose::Draw, t - kDrawStart);
			else if (t < kRunStart) player->SetOpeningPose(Player::OpeningPose::Guard, t);
			else
			{
				float u = Sat((t - kRunStart) / kRunTime);
				pos.z = kStopZ + (kRunEndZ - kStopZ) * powf(u, 1.3f);
				if (t < kSlashStart) player->SetOpeningPose(Player::OpeningPose::Run, t - kRunStart);
				else player->SetOpeningPose(Player::OpeningPose::Slash, t - kSlashStart);

				int step = 100 + (int)((t - kRunStart) * 11.0f / XM_PI);
				if (step != m_LastStep && t < kClash)
				{
					m_LastStep = step;
					if (effects) effects->SpawnDust(pos, 3, 0.3f);
				}
			}
		}
		player->SetPosition(pos);
		player->SetYaw(0.0f);
	}

	// 主人公が紋章に近づくほど、床の紋章が目を覚ます
	TitleSet* set = Manager::GetGameObject<TitleSet>();
	if (set && t >= kCut3 && t < kRoarStart + 0.35f)
	{
		float k = 0.35f + 0.65f * Smooth((t - kCut3) / 4.0f);
		set->SetEmblemBoost(k);
	}
	(void)dt;
}

// ---------------------------------------------------------------------------
// 一度だけ起こす出来事(光・音・エフェクト)
// ---------------------------------------------------------------------------
void OpeningDirector::UpdateEvents()
{
	Boss* boss = Manager::GetGameObject<Boss>();
	Player* player = Manager::GetGameObject<Player>();
	Camera* camera = Manager::GetGameObject<Camera>();
	Light* light = Manager::GetGameObject<Light>();
	TitleSet* set = Manager::GetGameObject<TitleSet>();
	EffectManager* effects = EffectManager::Get();

	// カット1: 遠雷が門を照らす
	if (Once(EvLightning1, 1.5f) && set) set->TriggerLightning(-26.0f);
	if (Once(EvLightning2, 3.2f) && set) set->TriggerLightning(22.0f);

	// カット2: 心音 → 目覚め
	if (Once(EvHeartbeat, 5.0f) && m_Heartbeat) m_Heartbeat->Play(false);
	if (Once(EvAwaken, kAwaken))
	{
		if (m_LowAccent) m_LowAccent->Play(false);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 0.6f);
		if (boss && effects)
		{
			Vector3 head = FromXM(boss->GetHeadPosition());
			effects->SpawnColoredFlash(head, 2.2f, XMFLOAT3(1.0f, 0.25f, 0.10f), 0.5f);
			effects->SpawnEmbers(head, 25, 0.8f, SparkStyle::Damage);
		}
		if (light) light->Flash(0.45f, 0.7f, XMFLOAT3(1.0f, 0.30f, 0.20f));
		if (camera)
		{
			camera->AddShake(0.10f, 0.4f);
			camera->AddFovKick(-0.06f);
		}
	}

	// カット3: 足音
	if (Once(EvStepsStart, kCut3) && m_Steps) m_Steps->Play(true);
	if (Once(EvStepsStop, kCut4) && m_Steps) m_Steps->Stop();

	// カット4: 剣を構える → 刃のきらめき
	if (Once(EvDraw, kDrawStart)) BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.8f, 0.6f);
	if (Once(EvGlint, kDrawStart + 0.45f))
	{
		BattleSound::PlayGlobal(BattleSe::Guard, 1.4f, 0.7f);
		if (player && effects)
		{
			effects->SpawnImpactFlash(FromXM(player->GetBladeTip()), 1.2f, false);
			effects->SpawnEmbers(player->GetPosition() + Vector3(0.0f, 1.0f, 0.0f), 16, 1.0f, SparkStyle::Heavy);
		}
	}

	// カット5: 剣を引き抜く → 咆哮
	if (Once(EvPullOut, kRiseStart + 0.55f))
	{
		BattleSound::PlayGlobal(BattleSe::Impact, 0.7f, 0.8f);
		if (boss && effects)
		{
			Vector3 tip = FromXM(boss->GetBladeTip());
			Vector3 ground(tip.x, TitleSet::kDaisTop, tip.z);
			effects->SpawnDebris(ground, 18, 0.9f);
			effects->SpawnDust(ground, 10, 0.8f);
			effects->SpawnSparks(ground, Vector3(0.0f, 1.0f, 0.0f), 24, SparkStyle::Heavy);
		}
		if (camera) camera->AddShake(0.18f, 0.3f);
	}
	if (Once(EvRoar, kRoarStart + 0.35f))
	{
		BattleSound::PlayGlobal(BattleSe::Roar, 0.6f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.5f, 0.9f);
		if (camera)
		{
			camera->AddShake(0.45f, 1.3f);
			camera->AddFovKick(-0.12f);
		}
		if (effects)
		{
			effects->SpawnShockwave(Vector3(kBossPos.x, 0.0f, kBossPos.z), 9.0f, true);
			if (boss) effects->SpawnEmbers(FromXM(boss->GetChestPosition()), 50, 1.6f, SparkStyle::Damage);
		}
		if (light) light->Flash(0.55f, 0.9f, XMFLOAT3(1.0f, 0.35f, 0.20f));
		if (set) set->SetEmblemBoost(2.2f);
	}

	// カット6: 刃の光 → 目の光 → 激突
	if (Once(EvBladeShine, kCut6a + 0.35f))
	{
		BattleSound::PlayGlobal(BattleSe::Guard, 2.0f, 0.4f);
		if (player && effects)
		{
			Vector3 mid = (FromXM(player->GetBladeBase()) + FromXM(player->GetBladeTip())) * 0.5f;
			effects->SpawnImpactFlash(mid, 0.8f, false);
		}
	}
	if (Once(EvEyeFlare, kCut6b + 0.15f))
	{
		if (m_LowAccent) m_LowAccent->Play(false);
		if (boss && effects) effects->SpawnColoredFlash(FromXM(boss->GetHeadPosition()), 1.4f, XMFLOAT3(1.0f, 0.25f, 0.10f), 0.3f);
	}
	if (Once(EvCharge, kCut6c))
	{
		BattleSound::PlayGlobal(BattleSe::Dodge, 0.8f, 0.8f);
		BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.5f, 0.8f);
		if (effects) effects->SpawnDust(Vector3(kBossPos.x, TitleSet::kDaisTop, kBossPos.z), 12, 1.0f);
	}
	if (Once(EvClash, kClash))
	{
		// 剣と剣の激突: 時間が止まり、白い閃光 → 暗転
		Vector3 point(kPlayerX, 1.8f, (kRunEndZ + kBossLand.z) * 0.5f);
		if (player && boss) point = (FromXM(player->GetBladeTip()) + FromXM(boss->GetBladeTip())) * 0.5f;

		if (effects)
		{
			effects->SpawnSparks(point, Vector3(0.0f, 0.6f, -1.0f), 110, SparkStyle::Heavy, 1.3f);
			effects->SpawnSparks(point, Vector3(0.0f, 0.6f, 1.0f), 70, SparkStyle::Parry, 1.2f);
			effects->SpawnColoredFlash(point, 5.0f, XMFLOAT3(1.0f, 0.95f, 0.85f), 0.45f);
			effects->SpawnShockwave(Vector3(point.x, 0.0f, point.z), 8.0f, true);
			effects->SpawnDebris(Vector3(point.x, 0.0f, point.z), 24, 1.4f);
		}
		BattleSound::PlayGlobal(BattleSe::Guard, 0.8f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Parry, 1.0f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.6f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::HitHeavy, 0.7f, 0.8f);
		GameTime::HitStop(0.35f, 0.0f);
		if (camera)
		{
			camera->AddShake(0.5f, 0.5f);
			camera->AddFovKick(-0.15f);
		}
		if (light) light->Flash(1.2f, 0.4f, XMFLOAT3(1.0f, 0.95f, 0.9f));
		m_WhiteTimer = 0.5f;
	}
}

// ---------------------------------------------------------------------------
// カメラ(カット割り)
// ---------------------------------------------------------------------------
void OpeningDirector::UpdateCamera()
{
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;

	const float t = m_Time;
	Boss* boss = Manager::GetGameObject<Boss>();
	Player* player = Manager::GetGameObject<Player>();
	Vector3 head = boss ? FromXM(boss->GetHeadPosition()) : Vector3(kBossPos.x, 4.4f, kBossPos.z);
	Vector3 chest = boss ? FromXM(boss->GetChestPosition()) : Vector3(kBossPos.x, 3.4f, kBossPos.z);
	Vector3 p = player ? player->GetPosition() : Vector3(kPlayerX, 0.0f, kStopZ);

	Vector3 pos, target;
	float fov = 0.0f;

	if (t < kCut2)
	{
		// カット1: 霧の向こうの闘技場へ、高い所からゆっくり降りていく
		float u = Smooth(t / kCut2);
		pos = Mix(Vector3(-3.0f, 10.0f, -24.0f), Vector3(-1.2f, 6.5f, -15.5f), u);
		target = Mix(Vector3(0.0f, 5.5f, 16.0f), Vector3(0.0f, 3.8f, 12.0f), u);
	}
	else if (t < kCut3)
	{
		// カット2: 眠る騎士を下から見上げ、じわじわ寄る
		float u = Smooth(CutU(t, kCut2, kCut3));
		pos = Mix(Vector3(2.6f, 2.4f, 2.4f), Vector3(1.7f, 2.9f, 3.6f), u);
		target = Mix(head + Vector3(0.0f, -0.6f, 0.0f), head, u);
		fov = -0.12f;
	}
	else if (t < kCut3b)
	{
		// カット3前半: 足元を横から追う
		pos = p + Vector3(1.5f, 0.35f, 0.9f);
		target = p + Vector3(0.0f, 0.35f, 0.6f);
		fov = -0.05f;
	}
	else if (t < kCut4)
	{
		// カット3後半: 背後の低い位置から持ち上がり、奥の祭壇の騎士を見せる
		float u = Smooth(CutU(t, kCut3b, kCut4));
		pos = p + Mix(Vector3(-1.0f, 0.5f, -2.4f), Vector3(-0.9f, 1.7f, -3.4f), u);
		target = Mix(p + Vector3(0.0f, 1.2f, 3.0f), Vector3(kBossPos.x, 3.0f, kBossPos.z), u);
	}
	else if (t < kCut5)
	{
		// カット4: 主人公の正面。立ち止まって剣を構える
		float u = Smooth(CutU(t, kCut4, kCut5));
		pos = p + Mix(Vector3(1.7f, 1.35f, 2.8f), Vector3(1.3f, 1.45f, 2.2f), u);
		target = p + Vector3(0.0f, 1.45f, 0.0f);
		fov = -0.06f;
	}
	else if (t < kCut6a)
	{
		// カット5: 騎士の足元から見上げる(剣を引き抜く → 咆哮)
		float u = Smooth(CutU(t, kCut5, kCut6a));
		pos = Mix(Vector3(-2.4f, 1.5f, 3.0f), Vector3(-2.0f, 1.4f, 3.6f), u);
		target = Mix(chest, head, u);
	}
	else if (t < kCut6b)
	{
		// カット6a: 刃の寄り(刃に沿ってカメラが滑る)
		Vector3 base = player ? FromXM(player->GetBladeBase()) : p + Vector3(0.3f, 1.0f, 0.6f);
		Vector3 tip = player ? FromXM(player->GetBladeTip()) : p + Vector3(0.0f, 1.6f, 1.6f);
		Vector3 dir = tip - base;
		if (dir.length() < 0.001f) dir = Vector3(0.0f, 0.0f, 1.0f);
		dir.normalize();
		Vector3 side = Vector3::cross(dir, Vector3(0.0f, 1.0f, 0.0f));
		if (side.length() < 0.001f) side = Vector3(1.0f, 0.0f, 0.0f);
		side.normalize();
		if (side.x < 0.0f) side = side * -1.0f; // 画面の右側(カメラ側)から映す
		float u = Smooth(CutU(t, kCut6a, kCut6b));
		Vector3 mid = Mix(base, tip, 0.3f + 0.45f * u);
		pos = mid + side * 0.9f + Vector3(0.0f, 0.12f, -0.25f);
		target = mid;
		fov = -0.25f;
	}
	else if (t < kCut6c)
	{
		// カット6b: 騎士の目の寄り
		float u = Smooth(CutU(t, kCut6b, kCut6c));
		pos = head + Mix(Vector3(0.35f, -0.05f, -1.8f), Vector3(0.25f, -0.05f, -1.3f), u);
		target = head;
		fov = -0.25f;
	}
	else
	{
		// カット6c: 横からの引きの画。両者が駆け寄り、剣が激突する
		float u = Smooth(CutU(t, kCut6c, kClash));
		pos = Mix(Vector3(9.5f, 2.2f, 0.8f), Vector3(8.6f, 2.0f, 1.2f), u);
		target = Vector3(0.5f, 1.8f, 1.6f);
		fov = 0.12f;
	}

	camera->SetScriptView(pos, target, fov);
}

// ---------------------------------------------------------------------------
// 画面(黒帯・暗転・閃光・スキップ表示)
// ---------------------------------------------------------------------------
void OpeningDirector::Draw()
{
	Hud::Begin();

	const float t = m_Time;
	float black = 0.0f;

	// 起動直後: 暗闇からフェードイン
	if (t < 1.4f) black = 1.0f - Smooth(t / 1.4f);

	// カットの変わり目で一瞬だけ暗くする(カット2・3の頭)
	const float dips[2] = { kCut2, kCut3 };
	for (int i = 0; i < 2; i++)
	{
		float d = fabsf(t - dips[i]);
		if (d < 0.18f)
		{
			float k = 1.0f - d / 0.18f;
			if (k > black) black = k;
		}
	}

	// 激突のあとは暗転したままタイトルへ
	if (t >= kBlackout) black = 1.0f;
	if (m_Skipped) black = 0.0f; // スキップ時はManagerのフェードに任せる

	if (black > 0.0f) Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, black);

	// 激突の白い閃光(時間が止まっている間も実時間で消える)
	if (m_WhiteTimer > 0.0f)
	{
		float k = m_WhiteTimer / 0.5f;
		Hud::DrawFullScreenTint(1.0f, 0.97f, 0.92f, k);
	}

	// シネマスコープの黒帯
	Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, kLetterbox, 0.0f, 0.0f, 0.0f, 1.0f);
	Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT - kLetterbox, (float)SCREEN_WIDTH, kLetterbox, 0.0f, 0.0f, 0.0f, 1.0f);

	// 字幕(下の黒帯の中)
	if (!m_Finished) Subtitle::Draw(SCREEN_HEIGHT - kLetterbox * 0.5f);

	// スキップの案内(下の黒帯の中に小さく)
	if (!m_Finished && m_RealTime > 1.0f)
	{
		float a = Sat((m_RealTime - 1.0f) / 0.8f) * 0.45f;
		Hud::DrawTextColor("Enter / クリック: スキップ", SCREEN_WIDTH - 60.0f, SCREEN_HEIGHT - kLetterbox * 0.5f - 12.0f, 20.0f, 2,
			0.80f, 0.76f, 0.72f, a, 0);
	}

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}
