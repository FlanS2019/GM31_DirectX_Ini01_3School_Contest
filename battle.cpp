// battle.cpp
#include "main.h"
#include "battle.h"
#include "manager.h"
#include "Input.h"
#include "gameTime.h"
#include "gameFlow.h"
#include "light.h"
#include "arena.h"
#include "stageSet.h"
#include "Player.h"
#include "boss.h"
#include "minion.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "battleHud.h"
#include "subtitle.h"
#include "pauseMenu.h"
#include "townMap.h"
#include "world.h"
#include "settingsScreen.h"
#include "menuSound.h"
#include "title.h"
#include "town.h"
#include "townUI.h"
#include "loadingScreen.h"
#include "progress.h"
#include "combat.h"
#include <cstdlib>
#include <cstdio>
#include <cmath>

using namespace Combat;

Battle::Phase Battle::s_Phase = Battle::Phase::Intro;
float Battle::s_PhaseTime = 0.0f;
float Battle::s_BattleTime = 0.0f;
int Battle::s_Stage = 0;
float Battle::s_IntroEventEnd = 0.0f;
bool Battle::s_ShortIntro = false;
bool Battle::s_IntroEventDone = false;
int Battle::s_LineIndex = 0;
int Battle::s_CueIndex = 0;
int Battle::s_Wave = 0;
float Battle::s_WaveDelay = -1.0f;
bool Battle::s_BossLanded = false;
bool Battle::s_ShortBossIntro = false;
bool Battle::s_EndMenuOpen = false;
bool Battle::s_EndConfirmQuit = false;
int Battle::s_EndSelected = 0;
int Battle::s_EndMouseStartX = 0;
int Battle::s_EndMouseStartY = 0;
bool Battle::s_EndMouseMoved = false;
Battle::EndMenu Battle::s_EndMenu = Battle::EndMenu::Defeat;
bool Battle::s_SecretRequest = false;
bool Battle::s_Secret = false;
bool Battle::s_SecretIntroSeen = false;

namespace
{
	// ---- 字幕 ----
	struct Line
	{
		float start;
		float duration;
		const char* text;
		const char* speaker;
	};

	const char* kKnight = "黒鉄の騎士";

	// ステージ開始の導入演出(ゲーム展開案 4章)
	const Line kIntroArea1[] =
	{
		{ 0.6f, 2.8f, "町外れの採掘場。坑夫たちは、ルインの瘴気で石の兵に変わった。", nullptr },
		{ 3.6f, 2.8f, "坑道の奥で、封印の核が脈打っている。", nullptr },
		{ 6.6f, 2.0f, "核を守る番人を討て。", nullptr },
	};
	const Line kIntroArea2[] =
	{
		{ 0.6f, 2.9f, "古代遺跡の神殿。祭壇の炉に、再び火が入る。", nullptr },
		{ 3.8f, 3.0f, "王家が封じた二つ目の核を、刃の守り手が拒む。", nullptr },
	};
	const Line kIntroFinal[] =
	{
		{ 0.6f, 3.0f, "封印の間。最後の核を持つ者が、そこにいた。", nullptr },
		{ 4.0f, 2.7f, "……また一人、誓いを捨てに来たか。", kKnight },
		{ 7.0f, 2.8f, "ならば──その剣ごと、砕いてくれる。", kKnight },
	};
	const float kIntroLength[3] = { 8.6f, 8.2f, 10.0f };
	const float kShortIntroLength = 1.6f;

	// 中ボスの登場
	const Line kBossLineArea1[] = { { 1.5f, 2.4f, "……この坑道、通すわけにはいかぬ。", "守門兵" } };
	const Line kBossLineArea2[] = { { 1.5f, 2.4f, "侵入者は、刃の錆だ。", "双刃の執行者" } };
	const float kBossIntroLength = 4.0f;
	const float kShortBossIntroLength = 2.4f;

	// 中ボス撃破後
	const Line kClearArea1[] =
	{
		{ 2.0f, 2.8f, "守門兵が崩れ、封印の核が光を取り戻した。", nullptr },
		{ 5.0f, 2.0f, "町へ戻ろう──。", nullptr },
	};
	const Line kClearArea2[] =
	{
		{ 2.0f, 3.0f, "落ちた双刃の先に、二つ目の核と黒鉄の紋章が浮かび上がる。", nullptr },
		{ 5.2f, 2.0f, "封印の間への道が、開いた。", nullptr },
	};

	// ラスボス撃破後・敗北
	const Line kVictoryLines[] =
	{
		{ 1.2f, 2.8f, "……この核は……返そう……。", kKnight },
		{ 4.2f, 2.6f, "最後の核は、あるべき場所へ還った。", nullptr },
	};
	const Line kDefeatLines[] = { { 0.9f, 2.4f, "誓いは、ここで潰えるのか──。", nullptr } };

	// 裏ボス「虚無の剣聖」
	const char* kSaint = "虚無の剣聖";
	const Line kIntroSecret[] =
	{
		{ 0.6f, 3.0f, "欠片が砕け、世界の色が抜け落ちる。……虚無の祭壇。", nullptr },
		{ 4.0f, 2.8f, "……ルインを斬った者か。ならば、その剣の重さを見せてみろ。", kSaint },
		{ 7.0f, 2.6f, "我が名は、虚無の剣聖。──いざ。", kSaint },
	};
	const float kIntroSecretLength = 10.0f;
	const Line kClearSecret[] =
	{
		{ 1.6f, 3.0f, "……見事だ。この剣は、お前が持っていけ。", kSaint },
		{ 4.8f, 2.6f, "虚空剣ヌルと、虚ろの鍵を手に入れた。祭壇の奥に、狭間の扉が開く。", nullptr },
	};

	template<int N>
	void RunLines(const Line(&lines)[N], float t, int& index)
	{
		while (index < N && t >= lines[index].start)
		{
			Subtitle::Show(lines[index].text, lines[index].duration, lines[index].speaker);
			index++;
		}
	}

	// ---- ウェーブ ----
	const int kWaveSizes[2][2] = { { 3, 4 }, { 4, 5 } };

	Vector3 Mix(const Vector3& a, const Vector3& b, float t) { return a + (b - a) * t; }
	float U(float t, float start, float end) { return SmoothStep01((t - start) / (end - start)); }

	const Vector3 kPlayerStart(0.0f, 0.0f, -7.0f);
	const Vector3 kFinalBossPos(0.0f, 0.0f, 6.0f);
	const Vector3 kMidBossPos(0.0f, 0.0f, 7.0f);
}

int Battle::GetWaveCount()
{
	return (s_Stage == GameFlow::Area1 || s_Stage == GameFlow::Area2) ? 2 : 0;
}

// ===========================================================================
// 初期化
// ===========================================================================
void Battle::Init()
{
	GameTime::Reset();
	Subtitle::Clear();

	s_Stage = GameFlow::GetStage();
	s_Secret = s_SecretRequest;
	s_SecretRequest = false;
	s_Phase = Phase::Intro;
	s_PhaseTime = 0.0f;
	s_BattleTime = 0.0f;
	s_LineIndex = 0;
	s_CueIndex = 0;
	s_Wave = 0;
	s_WaveDelay = -1.0f;
	s_BossLanded = false;
	s_IntroEventDone = false;
	s_EndMenuOpen = false;
	s_EndConfirmQuit = false;
	s_EndSelected = 0;
	s_EndMouseMoved = false;

	s_ShortIntro = s_Secret ? s_SecretIntroSeen : GameFlow::IsIntroSeen(s_Stage);
	s_ShortBossIntro = GameFlow::IsBossIntroSeen(s_Stage);
	s_IntroEventEnd = s_ShortIntro ? kShortIntroLength : (s_Secret ? kIntroSecretLength : kIntroLength[s_Stage]);

	// ---- 背景(ステージごとのテーマ)と光 ----
	int theme = (s_Stage == GameFlow::Area1) ? Arena::ThemeRuins : (s_Stage == GameFlow::Area2 ? Arena::ThemeForge : Arena::ThemeSeal);
	if (s_Secret) theme = Arena::ThemeVoid;   // 裏ボス: 星の海に浮かぶ虚無の祭壇
	Arena::SetTheme(theme);

	Light* light = Manager::AddGameObject<Light>();
	if (theme == Arena::ThemeVoid)
	{
		// 青白い星明かりと、紫の深い影
		light->SetDirection(XMFLOAT4(0.70f, -0.50f, 0.52f, 0.0f));
		light->SetDiffuse(XMFLOAT4(0.82f, 0.86f, 1.00f, 1.0f));
		light->SetAmbient(XMFLOAT4(0.30f, 0.25f, 0.44f, 1.0f));
		light->SetBaseMood(0.22f, XMFLOAT3(0.80f, 0.70f, 1.0f));
	}
	else if (theme == Arena::ThemeRuins)
	{
		// 夕暮れ: 低い西日
		light->SetDirection(XMFLOAT4(-0.60f, -0.45f, 0.65f, 0.0f));
		light->SetDiffuse(XMFLOAT4(1.00f, 0.74f, 0.52f, 1.0f));
		light->SetAmbient(XMFLOAT4(0.36f, 0.30f, 0.32f, 1.0f));
	}
	else if (theme == Arena::ThemeForge)
	{
		// 炉と溶岩の赤い照り返し
		light->SetDirection(XMFLOAT4(0.30f, -0.80f, 0.40f, 0.0f));
		light->SetDiffuse(XMFLOAT4(0.80f, 0.48f, 0.32f, 1.0f));
		light->SetAmbient(XMFLOAT4(0.30f, 0.19f, 0.16f, 1.0f));
	}

	Manager::AddGameObject<Arena>();
	if (theme != Arena::ThemeSeal && theme != Arena::ThemeVoid)
	{
		StageSet* set = Manager::AddGameObject<StageSet>();
		if (theme == Arena::ThemeForge && s_ShortIntro) set->IgniteAll();
	}

	Player* player = Manager::AddGameObject<Player>();
	player->SetPosition(kPlayerStart);
	player->SetYaw(0.0f);
	player->SetInputEnabled(false);

	// ラスボス・裏ボスは最初から祭壇の前に。中ボスはウェーブの後に登場する
	if (s_Stage == GameFlow::Final || s_Secret)
	{
		Boss* boss = Manager::AddGameObject<Boss>();
		boss->SetVariant(s_Secret ? Boss::Variant::Phantom : Boss::Variant::Final);
		boss->SetPosition(kFinalBossPos);
		boss->SetYaw(XM_PI);
		if (!s_ShortIntro)
		{
			// ラスボス前の演出: 眠りから目覚め、剣を構える
			boss->SetOpeningMode(true);
			boss->SetOpeningPose(Boss::OpeningPose::Dormant, 0.0f);
		}
	}

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(s_ShortIntro ? Camera::Mode::Battle : Camera::Mode::Script);
	if (!s_ShortIntro) camera->SetScriptView(Vector3(0.0f, 2.0f, -12.0f), Vector3(0.0f, 2.0f, 0.0f));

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
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Battle::ChangePhase(Phase phase)
{
	s_Phase = phase;
	s_PhaseTime = 0.0f;
	s_LineIndex = 0;
	s_CueIndex = 0;
}

void Battle::SetEventCamera(const Vector3& position, const Vector3& target, float fov)
{
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;
	if (camera->GetMode() != Camera::Mode::Script) camera->SetMode(Camera::Mode::Script);
	camera->SetScriptView(position, target, fov);
}

bool Battle::SkipPressed()
{
	return Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || Input::GetMouseLeftTrigger();
}

// ===========================================================================
// 更新
// ===========================================================================
void Battle::Update()
{
	// Scene::Update()はポーズ中も呼ばれるので自分で止める
	if (Manager::IsPaused()) return;

	GameTime::Update();

	const float realDt = GameTime::RealDt();
	Progress::AddPlayTime(realDt);
	s_PhaseTime += realDt;

	switch (s_Phase)
	{
	case Phase::Intro:
		UpdateIntro();
		break;

	case Phase::Fight:
		s_BattleTime += realDt;
		UpdateWaves();
		break;

	case Phase::BossIntro:
		s_BattleTime += realDt;
		UpdateBossIntro();
		break;

	case Phase::AreaClear:
		UpdateAreaClear();
		break;

	case Phase::Victory:
	case Phase::Defeat:
		UpdateEnding();
		break;
	}
}

// ---------------------------------------------------------------------------
// 導入演出(ゲーム展開案 4章: ゲーム開始 / エリア2開始 / ラスボス前)
// ---------------------------------------------------------------------------
void Battle::FinishIntroEvent()
{
	if (s_IntroEventDone) return;
	s_IntroEventDone = true;
	Subtitle::Clear();

	StageSet* set = Manager::GetGameObject<StageSet>();
	if (set && s_Stage == GameFlow::Area2) set->IgniteAll();

	// ラスボス: 剣を構えた姿勢で「BATTLE START」を待つ(戦闘開始で通常の動きへ)
	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss && boss->IsOpeningMode()) boss->SetOpeningPose(Boss::OpeningPose::Rise, 2.0f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera && camera->GetMode() != Camera::Mode::Battle) camera->SetMode(Camera::Mode::Battle);

	if (s_Secret) s_SecretIntroSeen = true;
	else GameFlow::MarkIntroSeen(s_Stage);
}

void Battle::UpdateIntro()
{
	const float t = s_PhaseTime;
	const float end = s_IntroEventEnd;

	if (!s_IntroEventDone)
	{
		// 演出を飛ばす
		if (!s_ShortIntro && t > 0.3f && t < end - 0.2f && SkipPressed())
		{
			s_PhaseTime = end;
			FinishIntroEvent();
			return;
		}

		if (!s_ShortIntro)
		{
			Player* player = Manager::GetGameObject<Player>();
			Boss* boss = Manager::GetGameObject<Boss>();
			StageSet* set = Manager::GetGameObject<StageSet>();
			Vector3 p = player ? player->GetPosition() : kPlayerStart;

			switch (s_Secret ? (int)GameFlow::Final : s_Stage)
			{
			case GameFlow::Area1:
				RunLines(kIntroArea1, t, s_LineIndex);
				// 主人公の背後の低い位置から、封印された門を見上げる
				SetEventCamera(Mix(Vector3(-1.2f, 0.7f, -10.5f), Vector3(-0.6f, 1.0f, -9.6f), U(t, 0.0f, end)),
					Mix(Vector3(0.0f, 7.0f, StageSet::kGateZ), Vector3(0.0f, 5.5f, StageSet::kGateZ), U(t, 0.0f, end)), -0.04f);
				break;

			case GameFlow::Area2:
			{
				RunLines(kIntroArea2, t, s_LineIndex);
				// 炉に順番に火が入る
				const float igniteTimes[StageSet::kFurnaceCount] = { 0.9f, 1.7f, 2.5f, 3.3f };
				while (s_CueIndex < StageSet::kFurnaceCount && t >= igniteTimes[s_CueIndex])
				{
					if (set) set->Ignite(s_CueIndex);
					BattleSound::PlayGlobal(BattleSe::Impact, 0.6f + 0.05f * s_CueIndex, 0.6f);
					Camera* camera = Manager::GetGameObject<Camera>();
					if (camera) camera->AddShake(0.06f, 0.2f);
					s_CueIndex++;
				}
				if (t < 5.0f)
				{
					// 鍛冶場を見渡しながら横へ回り込む
					float a = XM_PI + 0.9f - 1.8f * U(t, 0.0f, 5.0f);
					SetEventCamera(Vector3(sinf(a) * 10.0f, 3.2f, cosf(a) * 10.0f), Vector3(0.0f, 2.5f, 6.0f), 0.05f);
				}
				else
				{
					SetEventCamera(Mix(Vector3(1.4f, 1.2f, -10.6f), Vector3(1.0f, 1.4f, -9.8f), U(t, 5.0f, end)),
						Vector3(0.0f, 3.0f, 6.0f), 0.0f);
				}
				break;
			}

			default:
			{
				if (s_Secret) RunLines(kIntroSecret, t, s_LineIndex);
				else RunLines(kIntroFinal, t, s_LineIndex);
				// 騎士が目を覚まし(3.6秒)、剣を引き抜いて構える(6.6秒)
				if (boss)
				{
					if (t < 3.6f) boss->SetOpeningPose(Boss::OpeningPose::Dormant, t);
					else if (t < 6.6f) boss->SetOpeningPose(Boss::OpeningPose::Awaken, t - 3.6f);
					else boss->SetOpeningPose(Boss::OpeningPose::Rise, t - 6.6f);

					if (s_CueIndex == 0 && t >= 3.6f)
					{
						s_CueIndex++;
						BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 0.6f);
						EffectManager* effects = EffectManager::Get();
						if (effects) effects->SpawnColoredFlash(FromXM(boss->GetHeadPosition()), 1.8f, s_Secret ? XMFLOAT3(0.45f, 0.80f, 1.0f) : XMFLOAT3(1.0f, 0.25f, 0.1f), 0.5f);
					}
					if (s_CueIndex == 1 && t >= 7.15f)
					{
						s_CueIndex++;
						BattleSound::PlayGlobal(BattleSe::Impact, 0.7f, 0.8f);
						Camera* camera = Manager::GetGameObject<Camera>();
						if (camera) camera->AddShake(0.18f, 0.3f);
						EffectManager* effects = EffectManager::Get();
						if (effects)
						{
							Vector3 tip = FromXM(boss->GetBladeTip());
							effects->SpawnDebris(Vector3(tip.x, 0.0f, tip.z), 16, 0.9f);
							effects->SpawnDust(Vector3(tip.x, 0.0f, tip.z), 10, 0.8f);
						}
					}
				}

				Vector3 head = boss ? FromXM(boss->GetHeadPosition()) : kFinalBossPos + Vector3(0.0f, 3.3f, 0.0f);
				Vector3 chest = boss ? FromXM(boss->GetChestPosition()) : kFinalBossPos + Vector3(0.0f, 2.4f, 0.0f);
				if (t < 3.6f)
				{
					SetEventCamera(Mix(Vector3(-2.5f, 1.0f, -9.5f), Vector3(-1.8f, 1.2f, -8.6f), U(t, 0.0f, 3.6f)), chest, -0.05f);
				}
				else if (t < 6.6f)
				{
					// 足元から見上げる
					SetEventCamera(Mix(Vector3(1.5f, 0.8f, 2.6f), Vector3(1.1f, 0.9f, 3.2f), U(t, 3.6f, 6.6f)), head, -0.10f);
				}
				else
				{
					// 主人公の肩越しに、剣を構えた騎士
					SetEventCamera(p + Mix(Vector3(1.0f, 1.9f, -2.6f), Vector3(0.9f, 1.8f, -2.2f), U(t, 6.6f, end)), chest, 0.0f);
				}
				break;
			}
			}
		}

		if (t >= end) FinishIntroEvent();
		return;
	}

	// 「BATTLE START」の後に戦闘開始
	if (t >= end + kBattleStartDuration) StartFight();
}

void Battle::StartFight()
{
	ChangePhase(Phase::Fight);

	Player* player = Manager::GetGameObject<Player>();
	if (player) player->SetInputEnabled(true);

	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss)
	{
		if (boss->IsOpeningMode()) boss->SetOpeningMode(false);
		boss->ReleaseIntro();
	}

	if (HasWaves() && s_Wave == 0) s_WaveDelay = 0.2f;
}

// ---------------------------------------------------------------------------
// 通常敵のウェーブ(エリア1・2) → 中ボス
// ---------------------------------------------------------------------------
void Battle::SpawnWave(int wave)
{
	int area = (s_Stage == GameFlow::Area2) ? 1 : 0;
	int count = kWaveSizes[area][wave];
	int variant = (s_Stage == GameFlow::Area2) ? 2 : 1;

	// プレイヤーの反対側に扇形に並べる
	Player* player = Manager::GetGameObject<Player>();
	Vector3 p = player ? player->GetPosition() : Vector3(0.0f, 0.0f, 0.0f);
	float baseAngle = atan2f(-p.x, -p.z);
	if (p.x * p.x + p.z * p.z < 4.0f) baseAngle = RandomRange(0.0f, XM_2PI);
	for (int i = 0; i < count; i++)
	{
		float offset = (count > 1) ? ((float)i / (float)(count - 1) - 0.5f) * 2.4f : 0.0f;
		float a = baseAngle + offset;
		float r = RandomRange(7.5f, 10.0f);
		Vector3 pos(sinf(a) * r, 0.0f, cosf(a) * r);
		Minion::Spawn(pos, atan2f(p.x - pos.x, p.z - pos.z), variant);
	}

	char buf[32];
	sprintf_s(buf, "WAVE %d", wave + 1);
	BattleHud::ShowNotice(buf, 1.0f);
	BattleSound::PlayGlobal(BattleSe::Roar, 1.6f, 0.4f);
}

void Battle::UpdateWaves()
{
	if (!HasWaves()) return;
	if (Manager::GetGameObject<Boss>()) return; // 中ボス戦中

	if (s_WaveDelay >= 0.0f)
	{
		s_WaveDelay -= GameTime::RealDt();
		if (s_WaveDelay < 0.0f)
		{
			SpawnWave(s_Wave);
			s_Wave++;
		}
		return;
	}

	if (Minion::CountAlive() > 0) return;

	if (s_Wave < GetWaveCount())
	{
		s_WaveDelay = 1.6f;
		BattleHud::ShowNotice("WAVE CLEAR", 1.0f);
	}
	else
	{
		StartBossIntro();
	}
}

void Battle::StartBossIntro()
{
	ChangePhase(Phase::BossIntro);
	s_BossLanded = false;

	Player* player = Manager::GetGameObject<Player>();
	if (player) player->SetInputEnabled(false);

	// 空から落ちてくる
	Boss* boss = Manager::AddGameObject<Boss>();
	boss->SetVariant(s_Stage == GameFlow::Area1 ? Boss::Variant::Gatekeeper : Boss::Variant::Executioner);
	Vector3 p = player ? player->GetPosition() : kPlayerStart;
	Vector3 pos = kMidBossPos;
	if ((p - pos).length() < 5.0f) pos = Vector3(-p.x * 0.5f, 0.0f, -p.z * 0.5f); // 近すぎたら反対側へ
	boss->SetPosition(pos);
	boss->SetYaw(atan2f(p.x - pos.x, p.z - pos.z));
	boss->DropFrom(14.0f);

	BattleSound::PlayGlobal(BattleSe::Dodge, 0.6f, 0.9f);
}

void Battle::UpdateBossIntro()
{
	const float t = s_PhaseTime;
	const float length = s_ShortBossIntro ? kShortBossIntroLength : kBossIntroLength;
	Boss* boss = Manager::GetGameObject<Boss>();
	Player* player = Manager::GetGameObject<Player>();

	// 着地: 衝撃波・揺れ・プレイヤーを押し返す
	if (boss && !s_BossLanded && t > 0.1f && boss->GetJumpHeight() <= 0.0f)
	{
		s_BossLanded = true;
		Vector3 b = boss->GetPosition();
		EffectManager* effects = EffectManager::Get();
		if (effects)
		{
			effects->SpawnShockwave(b, 7.0f, true);
			effects->SpawnDust(b, 18, 1.5f);
			effects->SpawnDebris(b, 20, 1.2f);
		}
		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera) camera->AddShake(0.45f, 0.5f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.55f, 1.0f);
		if (player)
		{
			Vector3 d = player->GetPosition() - b;
			d.y = 0.0f;
			float len = d.length();
			if (len < 6.0f && len > 0.01f) player->AddPush(d * (1.0f / len) * 7.0f);
		}
	}

	if (!s_ShortBossIntro)
	{
		if (s_Stage == GameFlow::Area1) RunLines(kBossLineArea1, t, s_LineIndex);
		else RunLines(kBossLineArea2, t, s_LineIndex);
	}

	// カメラ: 落ちてくる中ボスを横から見る → 戦闘カメラへ
	if (boss && t < length - 0.6f)
	{
		Vector3 b = boss->GetPosition();
		Vector3 p = player ? player->GetPosition() : kPlayerStart;
		Vector3 mid = (b + p) * 0.5f;
		Vector3 dir = b - p;
		dir.y = 0.0f;
		if (dir.length() < 0.01f) dir = Vector3(0.0f, 0.0f, 1.0f);
		dir.normalize();
		Vector3 side(dir.z, 0.0f, -dir.x);
		Vector3 camPos = mid + side * 8.5f + dir * -2.0f + Vector3(0.0f, 2.2f, 0.0f);
		Vector3 look = b + Vector3(0.0f, 2.0f + boss->GetJumpHeight() * 0.6f, 0.0f);
		SetEventCamera(camPos, look, 0.05f);
	}
	else
	{
		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera && camera->GetMode() != Camera::Mode::Battle) camera->SetMode(Camera::Mode::Battle);
	}

	if (!s_ShortBossIntro && t > 0.8f && t < length - 0.8f && SkipPressed())
	{
		s_PhaseTime = length - 0.6f;
		Subtitle::Clear();
	}

	if (t >= length)
	{
		GameFlow::MarkBossIntroSeen(s_Stage);
		Subtitle::Clear();
		s_Phase = Phase::Fight;
		s_PhaseTime = 0.0f;
		if (player) player->SetInputEnabled(true);
		if (boss) boss->ReleaseIntro();
	}
}

// ---------------------------------------------------------------------------
// 中ボス撃破後: クリア演出 → AREA CLEAR → 次のエリアへ
// ---------------------------------------------------------------------------
void Battle::UpdateAreaClear()
{
	const float t = s_PhaseTime;
	StageSet* set = Manager::GetGameObject<StageSet>();

	if (s_Secret)
	{
		// 裏ボス撃破: 剣聖の言葉 → 報酬。倒れた剣聖のまわりをゆっくり回る
		RunLines(kClearSecret, t, s_LineIndex);
		Boss* boss = Manager::GetGameObject<Boss>();
		if (s_CueIndex == 0 && t >= 4.6f)
		{
			s_CueIndex++;
			BattleSound::PlayGlobal(BattleSe::Ultimate, 0.7f, 0.9f);
			Light* light = Manager::GetGameObject<Light>();
			if (light) light->Flash(0.6f, 0.8f, XMFLOAT3(0.55f, 0.75f, 1.0f));
			EffectManager* effects = EffectManager::Get();
			if (effects && boss) effects->SpawnSparks(FromXM(boss->GetChestPosition()), Vector3(0.0f, 1.0f, 0.0f), 50, SparkStyle::Void, 1.4f);
		}
		if (t >= 1.4f && boss)
		{
			Vector3 b = boss->GetPosition();
			float a = 0.6f + 0.25f * (t - 1.4f);
			SetEventCamera(b + Vector3(sinf(a) * 6.5f, 2.4f, cosf(a) * 6.5f), b + Vector3(0.0f, 1.2f, 0.0f), -0.02f);
		}
	}
	else if (s_Stage == GameFlow::Area1)
	{
		RunLines(kClearArea1, t, s_LineIndex);
		if (s_CueIndex == 0 && t >= 2.0f)
		{
			s_CueIndex++;
			if (set) set->OpenGate();
			BattleSound::PlayGlobal(BattleSe::Impact, 0.4f, 0.9f);
			BattleSound::PlayGlobal(BattleSe::Roar, 0.45f, 0.4f); // 重い扉がこすれる音
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.15f, 2.4f);
		}
		if (t >= 1.6f)
		{
			// 開いていく門を見る
			SetEventCamera(Mix(Vector3(-3.0f, 1.6f, -2.0f), Vector3(-2.0f, 2.2f, 0.5f), U(t, 1.6f, 7.0f)),
				Vector3(0.0f, 5.0f, StageSet::kGateZ), 0.0f);
		}
	}
	else
	{
		RunLines(kClearArea2, t, s_LineIndex);
		if (s_CueIndex == 0 && t >= 2.0f)
		{
			s_CueIndex++;
			if (set) set->ShowCrest();
			BattleSound::PlayGlobal(BattleSe::Ultimate, 0.6f, 0.8f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.5f, 0.7f);
			Light* light = Manager::GetGameObject<Light>();
			if (light) light->Flash(0.5f, 0.8f, XMFLOAT3(1.0f, 0.3f, 0.2f));
		}
		if (t >= 1.6f)
		{
			Vector3 crest = StageSet::GetCrestPosition();
			SetEventCamera(Mix(Vector3(-2.5f, 1.4f, -4.0f), Vector3(-1.5f, 2.0f, -2.0f), U(t, 1.6f, 7.0f)), crest, -0.04f);
		}
	}

	if (t >= kAreaClearTextTime + 0.5f && !s_EndMenuOpen && !Manager::IsChangingScene())
	{
		OpenEndMenu(EndMenu::AreaClear);
	}
	if (s_EndMenuOpen) UpdateEndMenu();
}

// ---------------------------------------------------------------------------
// ラスボス撃破後・敗北
// ---------------------------------------------------------------------------
void Battle::UpdateEnding()
{
	const float t = s_PhaseTime;
	bool victory = (s_Phase == Phase::Victory);
	if (victory) RunLines(kVictoryLines, t, s_LineIndex);
	else RunLines(kDefeatLines, t, s_LineIndex);

	float delay = victory ? kVictoryResultTime + 0.6f : kEndInputDelay;
	if (t >= delay && !s_EndMenuOpen && !Manager::IsChangingScene())
	{
		OpenEndMenu(victory ? EndMenu::Victory : EndMenu::Defeat);
	}
	if (s_EndMenuOpen) UpdateEndMenu();
}

void Battle::OpenEndMenu(EndMenu menu)
{
	if (Input::IsMouseCaptureEnabled()) Input::SetMouseCaptureEnabled(false);
	s_EndMenu = menu;
	s_EndMenuOpen = true;
	s_EndConfirmQuit = false;
	s_EndSelected = 0;
	s_EndMouseStartX = Input::GetMouseX();
	s_EndMouseStartY = Input::GetMouseY();
	s_EndMouseMoved = false;
}

const char* Battle::GetEndLabel(int index)
{
	if (index == 1) return (s_EndMenu == EndMenu::Defeat) ? (s_Secret ? "森へ戻る" : "町へ戻る") : "タイトルへ戻る";
	if (index == 2) return "ゲームを終了";
	switch (s_EndMenu)
	{
	case EndMenu::Victory:   return "町へ戻る";   // クリア後の世界へ(最初からはタイトルの新しいスロットで)
	case EndMenu::AreaClear: return s_Secret ? "森へ戻る" : "町へ戻る";
	default:                 return "もう一度戦う";
	}
}

void Battle::UpdateEndMenu()
{
	if (Manager::IsChangingScene()) return;
	if (Input::IsMouseCaptureEnabled()) Input::SetMouseCaptureEnabled(false);

	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	const int count = s_EndConfirmQuit ? 2 : 3;
	const int rowOffset = s_EndConfirmQuit ? 1 : 0;

	// 自動セーブの表示中(タイトルへ / 終了の直前)は何も受けつけない
	PauseMenu* pause = Manager::GetGameObject<PauseMenu>();
	if (pause && pause->IsAutoSaving()) return;

	// 中ボスを倒した後: このエリアの記録を合計に足し、物語を次の段階へ(町へ戻る・タイトルへ・終了のどれでも)
	auto applyAreaClear = [&]()
	{
		Player* player = Manager::GetGameObject<Player>();
		GameFlow::Record r;
		r.time = s_BattleTime;
		if (player)
		{
			r.damageDealt = player->GetTotalDamage();
			r.damageTaken = player->GetDamageTaken();
			r.maxCombo = player->GetMaxCombo();
			r.parries = player->GetParryCount();
			r.dodges = player->GetDodgeSuccessCount();
		}
		GameFlow::ClearStage(r);
		Progress::AddRunes(100);
		Progress::SetStory(s_Stage == GameFlow::Area1 ? Progress::ToStage2 : Progress::ToFinal);
		TownUI::SetArrivalMessage(s_Stage == GameFlow::Area1
			? "封印の核を取り戻した ── 町長に報告しよう"
			: "二つ目の核を取り戻した ── 町長に報告しよう");
		World::SetResumePlace(World::TownPlace, TownMap::kSpawn.x, TownMap::kSpawn.z, TownMap::kSpawnYaw);   // 続きは町の広場から
	};
	// タイトルへ / 終了: 自動セーブしてから(「自動セーブしました」を出す)
	auto autoSaveExit = [&](bool quit)
	{
		if (s_EndMenu == EndMenu::AreaClear && !s_Secret) applyAreaClear();
		if (s_Secret) World::SetResumePlace(World::ForestPlace, -20.0f, 25.0f, 0.0f);   // 続きは森の古い祭壇の前から
		if (pause) pause->StartAutoSaveExit(quit);
		else if (quit) PostQuitMessage(0);
		else Manager::ChangeScene<Title>(0.8f);
	};

	// マウス: 一度動かすまでは反応しない(攻撃の連打がそのまま決定にならないように)
	int mx = Input::GetMouseX();
	int my = Input::GetMouseY();
	if (!s_EndMouseMoved && (abs(mx - s_EndMouseStartX) > 6 || abs(my - s_EndMouseStartY) > 6))
	{
		s_EndMouseMoved = true;
	}

	bool mouseConfirm = false;
	if (s_EndMouseMoved)
	{
		const float centerX = SCREEN_WIDTH * 0.5f;
		for (int i = 0; i < count; i++)
		{
			float top = GetEndRowY(i + rowOffset);
			bool hit = mx >= centerX - kEndHalfWidth && mx <= centerX + kEndHalfWidth
				&& my >= top && my <= top + kEndRowH - 8.0f;
			if (!hit) continue;
			if (s_EndSelected != i)
			{
				s_EndSelected = i;
				if (menuSound) menuSound->PlayMove();
			}
			if (Input::GetMouseLeftTrigger()) mouseConfirm = true;
		}
	}

	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		s_EndSelected = (s_EndSelected + count - 1) % count;
		if (menuSound) menuSound->PlayMove();
	}
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		s_EndSelected = (s_EndSelected + 1) % count;
		if (menuSound) menuSound->PlayMove();
	}

	if (s_EndConfirmQuit && Input::GetKeyTrigger(VK_BACK))
	{
		s_EndConfirmQuit = false;
		s_EndSelected = 2;
		return;
	}

	// 決定はEnterかボタンのクリックだけ(Spaceは回避の連打と被るので使わない)
	if (!Input::GetKeyTrigger(VK_RETURN) && !mouseConfirm) return;
	if (menuSound) menuSound->PlayConfirm();

	if (s_EndConfirmQuit)
	{
		if (s_EndSelected == 1)
		{
			autoSaveExit(true);
		}
		else
		{
			s_EndConfirmQuit = false;
			s_EndSelected = 2;
		}
		return;
	}

	switch (s_EndSelected)
	{
	case 0:
		if (s_Secret && s_EndMenu != EndMenu::Defeat)
		{
			// 裏ボス戦の後: 森の古い祭壇の前へ
			World::Go(World::ForestPlace, 11);
			break;
		}
		if (s_EndMenu == EndMenu::AreaClear)
		{
			// このエリアの記録を合計に足して、次のエリアへ(町長の話・店の品ぞろえが変わる)
			applyAreaClear();
			LoadingScreen::Request("最後の町", "封印の核を手に、帰還する", LoadingScreen::ThemeTown);
			Manager::ChangeScene<Town>(0.9f);
			break;
		}
		else if (s_EndMenu == EndMenu::Victory)
		{
			// クリア後の町へ(王国に灯が戻った世界。裏ボスや別の世界への道しるべが現れる)
			World::SetResumePlace(World::TownPlace, TownMap::kSpawn.x, TownMap::kSpawn.z, TownMap::kSpawnYaw);
			LoadingScreen::Request("最後の町", "灯の戻った王国で", LoadingScreen::ThemeTown);
			Manager::ChangeScene<Town>(0.9f);
			break;
		}
		// 敗北: 同じステージをもう一度(裏ボス戦なら裏ボス戦をもう一度)
		if (s_Secret)
		{
			SetSecret(true);
			LoadingScreen::Request("虚無の祭壇", "もう一度、挑む", LoadingScreen::ThemeVoid);
		}
		else LoadingScreen::RequestBattle(true);
		Manager::ChangeScene<Battle>(0.8f);
		break;
	case 1:
		if (s_EndMenu == EndMenu::Defeat && s_Secret)
		{
			// 裏ボスに敗れた: 森の古い祭壇の前で立て直す
			World::Go(World::ForestPlace, 11);
		}
		else if (s_EndMenu == EndMenu::Defeat)
		{
			// 町で準備し直す
			LoadingScreen::Request("最後の町", "態勢を立て直す", LoadingScreen::ThemeTown);
			Manager::ChangeScene<Town>(0.8f);
		}
		else autoSaveExit(false);
		break;
	case 2: // ゲームを終了(確認へ。誤操作防止のためデフォルトは「いいえ」)
		s_EndConfirmQuit = true;
		s_EndSelected = 0;
		break;
	}
}

// ---------------------------------------------------------------------------
void Battle::NotifyBossDefeated()
{
	if (s_Phase == Phase::Victory || s_Phase == Phase::Defeat || s_Phase == Phase::AreaClear) return;

	bool final = (s_Stage == GameFlow::Final) && !s_Secret;
	ChangePhase(final ? Phase::Victory : Phase::AreaClear);
	Subtitle::Clear();
	if (s_Secret)
	{
		// 裏ボスの報酬: 限定の剣「虚空剣ヌル」・虚ろの鍵(狭間の世界へ)・称号・ルーン
		bool first = !Progress::HasVoidKey();
		Progress::MarkLooted(Progress::FlagSecretBoss);
		Progress::GiveWeapon(Progress::VoidSword);
		Progress::AddRunes(first ? 1500 : 300);
	}
	// 中ボスの報酬(まとまったルーン) / ラスボス: 物語の終わり
	else if (final) Progress::SetStory(Progress::Ending);
	else Progress::AddRunes(150);

	// 最後の一撃 → スローモーション → ボスが倒れる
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

	// 残っている雑魚も消える
	Minion::KillAll(false);
}

void Battle::NotifyPlayerDefeated()
{
	if (s_Phase == Phase::Victory || s_Phase == Phase::Defeat || s_Phase == Phase::AreaClear) return;

	ChangePhase(Phase::Defeat);
	Subtitle::Clear();

	GameTime::SlowMotion(1.2f, 0.3f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.4f, 0.5f);
		camera->AddFovKick(-0.08f);
	}
}

// ---------------------------------------------------------------------------
// 画面に出すエリアの名前(裏ボス戦は専用)
// ---------------------------------------------------------------------------
const char* Battle::GetAreaLabelText() { return s_Secret ? "SECRET" : GameFlow::GetAreaLabel(s_Stage); }
const char* Battle::GetAreaNameText() { return s_Secret ? "虚無の祭壇" : GameFlow::GetAreaName(s_Stage); }
const char* Battle::GetObjectiveText() { return s_Secret ? "目的: 虚無の剣聖を討て" : GameFlow::GetObjective(s_Stage); }
