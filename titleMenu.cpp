// titleMenu.cpp
// DREADBLADE: タイトル画面のロゴとメニュー。
#include "main.h"
#include "titleMenu.h"
#include "settingsScreen.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "battle.h"
#include "battleSound.h"
#include "camera.h"
#include "light.h"
#include "opening.h"
#include "gameFlow.h"
#include "titleAwaken.h"
#include "titleLogo.h"
#include "town.h"
#include "progress.h"
#include "save.h"
#include "world.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>

bool TitleMenu::s_IntroPlayed = false;

namespace
{
	const int kRootItemCount = 3;
	const int kConfirmItemCount = 2; // いいえ / はい(誤操作防止のためデフォルトは「いいえ」)

	const char* kRootLabels[kRootItemCount] =
	{
		"はじめる",
		"設定",
		"終了",
	};

	// ---- ロゴ(左上) ----
	const char* kTitle = "DREADBLADE";
	// ロゴ本体はブロックの立体(titleLogo.cpp)。ここではその下のサブタイトルだけ描く
	const char* kSubtitle = "OATH OF RUIN";
	const float kSubX = 116.0f;
	const float kSubY = 232.0f;
	const float kSubSize = 26.0f;
	const float kSubSpacing = 14.0f;   // サブタイトルの字間

	// ---- メニュー(左下) ----
	const float kMenuX = 150.0f;
	const float kMenuY = 700.0f;
	const float kRowH = 66.0f;
	const float kMenuSize = 38.0f;
	const float kHitLeft = kMenuX - 50.0f;
	const float kHitRight = kMenuX + 320.0f;

	// ---- 初回の演出タイムライン(秒) ----
	const float kFadeIn = 0.9f;      // 暗い画面からフェードイン
	const float kLogoStart = 0.5f;   // ロゴが暗闇から浮かび上がり始める
	const float kLogoDur = 1.5f;
	const float kHitTime = 2.0f;     // 金属音とともに光が走る
	const float kShineDur = 0.8f;
	const float kAttractIdle = 20.0f; // 操作なしでこの秒数たつとオープニングを流す
	const float kSubStart = 2.3f;    // サブタイトル
	const float kSubDur = 0.7f;
	const float kMenuStart = 3.1f;   // メニューを順番にフェードイン
	const float kMenuStagger = 0.14f;
	const float kMenuFade = 0.35f;
	const float kInputReady = kMenuStart + 0.2f;
	const float kIntroEnd = kMenuStart + 0.6f;
	const float kIdleShineInterval = 14.0f; // 控えめに(光らせすぎない)

	// ---- GAME START の決定演出 ----
	const float kStartDelay = 0.6f;

	float Sat(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	float Smooth(float t) { t = Sat(t); return t * t * (3.0f - 2.0f * t); }

	float RowY(int row) { return kMenuY + kRowH * (float)row; }

	bool HitRow(int mx, int my, int row)
	{
		float top = RowY(row) - 4.0f;
		return mx >= kHitLeft && mx <= kHitRight && my >= top && my <= top + kRowH - 6.0f;
	}

	// 字間を空けて1文字ずつ描く。戻り値は全体の幅
	float SpacedWidth(const char* text, float size, float spacing)
	{
		float w = 0.0f;
		int n = (int)strlen(text);
		for (int i = 0; i < n; i++)
		{
			char ch[2] = { text[i], 0 };
			w += (text[i] == ' ') ? size * 0.35f : Hud::MeasureText(ch, size, 1);
			if (i < n - 1) w += spacing;
		}
		return w;
	}

	void DrawSpaced(const char* text, float x, float y, float size, float spacing, float r, float g, float b, float a)
	{
		int n = (int)strlen(text);
		for (int i = 0; i < n; i++)
		{
			char ch[2] = { text[i], 0 };
			float w = (text[i] == ' ') ? size * 0.35f : Hud::MeasureText(ch, size, 1);
			if (text[i] != ' ') Hud::DrawTextColor(ch, x, y, size, 0, r, g, b, a, 1);
			x += w + spacing;
		}
	}
}

void TitleMenu::Init()
{
	m_Layer = 10;
	m_State = State::Root;
	m_Selected = 0;
	m_Starting = false;
	m_StartTimer = 0.0f;
	m_SceneRequested = false;
	m_FlashTimer = 0.0f;
	m_IdleTimer = 0.0f;
	m_LastMouseX = -1;
	m_LastMouseY = -1;
	m_AttractRequested = false;

	if (s_IntroPlayed)
	{
		// タイトルへ戻ってきた時は待たせない(即時表示)
		m_Time = kIntroEnd;
		m_HitDone = true;
		m_ScrapeDone = true;
		m_NextShine = m_Time + 2.0f;
	}
	else
	{
		m_Time = 0.0f;
		m_HitDone = false;
		m_ScrapeDone = false;
		m_NextShine = kHitTime + kIdleShineInterval;
	}
	m_ShineStart = -100.0f;
}

void TitleMenu::PlayMoveSound()
{
	// 短い金属のクリック(連続で動かしても耳障りにならない小ささ)
	BattleSound::PlayGlobal(BattleSe::Guard, 2.6f, 0.22f);
}

void TitleMenu::PlayConfirmSound()
{
	BattleSound::PlayGlobal(BattleSe::Guard, 1.6f, 0.45f);
}

void TitleMenu::SkipIntro()
{
	m_Time = kIntroEnd;
	m_ScrapeDone = true;
	if (!m_HitDone)
	{
		m_HitDone = true;
		m_ShineStart = m_Time;
	}
	m_NextShine = m_Time + kIdleShineInterval;
	s_IntroPlayed = true;
}

void TitleMenu::StartGame(bool loaded)
{
	// 仕様書8章: メニューを消し、短い決定演出と暗転を挟んでゲーム本編へ
	m_Starting = true;
	m_StartTimer = 0.0f;
	if (!loaded)
	{
		GameFlow::StartNewGame(); // STAGE1から
		Progress::NewGame();      // 持ち物・物語も最初から(町のプロローグへ)
		World::ClearResume();
	}
	BattleSound::PlayGlobal(BattleSe::Impact, 0.62f, 1.0f);
	BattleSound::PlayGlobal(BattleSe::HitHeavy, 0.75f, 0.7f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(0.06f, 0.25f); // 決定時だけ、ごく小さく揺らす
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->Flash(0.5f, 0.5f, XMFLOAT3(1.0f, 0.55f, 0.30f));
	m_FlashTimer = 0.25f;
	m_ShineStart = m_Time;
}

bool TitleMenu::AnyInput()
{
	// 放置の判定用: 「今押した」瞬間だけを入力とみなす。
	// 押しっぱなしの状態で見ると、日本語入力(IME)のキーやロック系のキーが
	// ずっと押されている扱いになる環境があり、いつまでもオープニングが始まらなかった。
	bool any = Input::GetMouseLeftTrigger() || Input::GetMouseRightTrigger();
	for (int k = 1; k < 256 && !any; k++)
	{
		switch (k)
		{
		case VK_LBUTTON: case VK_RBUTTON: case VK_MBUTTON: case VK_XBUTTON1: case VK_XBUTTON2:
		case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
		case VK_KANA: case VK_JUNJA: case VK_FINAL: case VK_KANJI:
		case VK_CONVERT: case VK_NONCONVERT: case VK_ACCEPT: case VK_MODECHANGE:
		case VK_PROCESSKEY: case VK_PACKET:
			continue; // マウスのボタン(上で見ている)・ロック/IME系のキーは数えない
		default:
			break;
		}
		if (k >= 0xF0) continue; // OEM固有(IMEの英数/カタカナ/全角などの状態キー)
		if (Input::GetKeyTrigger((BYTE)k)) any = true;
	}
	int mx = Input::GetMouseX();
	int my = Input::GetMouseY();
	if (m_LastMouseX >= 0 && (abs(mx - m_LastMouseX) > 6 || abs(my - m_LastMouseY) > 6)) any = true;
	m_LastMouseX = mx;
	m_LastMouseY = my;
	return any;
}

void TitleMenu::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;
	if (m_FlashTimer > 0.0f) m_FlashTimer -= dt;

	// ---- ロゴ演出の効果音・光 ----
	if (!m_ScrapeDone && m_Time >= kLogoStart)
	{
		m_ScrapeDone = true;
		BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.55f, 0.35f); // 金属を擦るような低い音
	}
	if (!m_HitDone && m_Time >= kHitTime)
	{
		m_HitDone = true;
		m_ShineStart = m_Time;
		m_FlashTimer = 0.2f;
		BattleSound::PlayGlobal(BattleSe::Guard, 0.62f, 0.9f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.55f, 0.7f);
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->Flash(0.35f, 0.5f, XMFLOAT3(1.0f, 0.75f, 0.55f));
	}
	if (m_Time >= kIntroEnd) s_IntroPlayed = true;

	// 待機中もときどきロゴに光が走る(音なし)
	if (m_HitDone && m_Time >= m_NextShine)
	{
		m_ShineStart = m_Time;
		m_NextShine = m_Time + kIdleShineInterval;
	}

	// ---- GAME START の決定演出 ----
	if (m_Starting)
	{
		m_StartTimer += dt;
		if (!m_SceneRequested && m_StartTimer >= kStartDelay)
		{
			m_SceneRequested = true;
			// つづきから: 最後に記録した場所から(無ければ町の広場)
			World::Resume(0.8f);
		}
		return;
	}

	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	TitleAwaken* awaken = Manager::GetGameObject<TitleAwaken>();
	TitleLogo* logo = Manager::GetGameObject<TitleLogo>();
	bool awakening = (awaken && awaken->IsActive()) || (logo && logo->IsGagActive());

	// ---- 放置でオープニングへ(タイトル → OP → タイトルの最初、をくり返す) ----
	if (AnyInput() || awakening || (settings && settings->IsOpen()) || m_State != State::Root || m_Time < kIntroEnd)
	{
		m_IdleTimer = 0.0f;
	}
	else
	{
		m_IdleTimer += dt;
		if (!m_AttractRequested && m_IdleTimer >= kAttractIdle && !Manager::IsChangingScene())
		{
			m_AttractRequested = true;
			Manager::ChangeScene<Opening>(1.2f);
			return;
		}
	}
	if (m_AttractRequested) return;

	if (settings && settings->IsOpen()) return;
	if (Manager::IsChangingScene()) return;

	// 演出中はEnter・Space・クリックで飛ばせる
	if (m_Time < kInputReady)
	{
		if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || Input::GetMouseLeftTrigger())
		{
			SkipIntro();
		}
		return;
	}

	// ---- 覚醒の一閃: メニュー以外の場所をクリック ----
	if (awakening) return;
	if (m_State == State::Root && Input::GetMouseLeftTrigger()
		&& !HitAnyRow(Input::GetMouseX(), Input::GetMouseY()))
	{
		// ロゴの上をクリック: ネタ演出(主人公がロゴを斬る)。それ以外: 覚醒の一閃
		if (logo && logo->HitTest(Input::GetMouseX(), Input::GetMouseY())) logo->StartGag();
		else if (awaken) awaken->Trigger();
		return;
	}

	if (m_SlotMessageTimer > 0.0f) m_SlotMessageTimer -= dt;
	if (m_State == State::Slots || m_State == State::SlotAction || m_State == State::SlotConfirm)
	{
		UpdateSlots();
		return;
	}

	int itemCount = (m_State == State::Root) ? kRootItemCount : kConfirmItemCount;
	int rowOffset = (m_State == State::Root) ? 0 : 1;

	bool mouseConfirm = false;
	{
		int mx = Input::GetMouseX();
		int my = Input::GetMouseY();
		for (int i = 0; i < itemCount; i++)
		{
			if (!HitRow(mx, my, i + rowOffset)) continue;
			if (m_Selected != i)
			{
				m_Selected = i;
				PlayMoveSound();
			}
			if (Input::GetMouseLeftTrigger()) mouseConfirm = true;
		}
	}

	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		m_Selected = (m_Selected + itemCount - 1) % itemCount;
		PlayMoveSound();
	}
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		m_Selected = (m_Selected + 1) % itemCount;
		PlayMoveSound();
	}

	if (m_State == State::ConfirmQuit && Input::GetKeyTrigger(VK_ESCAPE))
	{
		m_State = State::Root;
		m_Selected = 2;
		return;
	}

	if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || mouseConfirm)
	{
		if (m_State == State::Root)
		{
			switch (m_Selected)
			{
			case 0: // GAME START: セーブスロットを選ぶ
				PlayConfirmSound();
				RefreshSlots();
				m_State = State::Slots;
				m_Selected = 0;
				m_SlotMouseX = Input::GetMouseX();
				m_SlotMouseY = Input::GetMouseY();
				break;
			case 1: // SETTINGS
				PlayConfirmSound();
				if (settings) settings->Open();
				break;
			case 2: // EXIT
				PlayConfirmSound();
				m_State = State::ConfirmQuit;
				m_Selected = 0;
				break;
			}
		}
		else if (m_State == State::ConfirmQuit)
		{
			PlayConfirmSound();
			if (m_Selected == 1)
			{
				PostQuitMessage(0);
			}
			else
			{
				m_State = State::Root;
				m_Selected = 2;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void TitleMenu::DrawBackdrop(float alpha)
{
	// ロゴとメニューの後ろだけを左から右へ薄く暗くして、文字を読みやすくする(背景は隠さない)
	const int strips = 26;
	for (int i = 0; i < strips; i++)
	{
		float u = (float)i / (float)strips;
		float k = powf(1.0f - u, 1.4f);
		float x = u * 1300.0f;
		float w = 1300.0f / (float)strips + 1.0f;
		Hud::DrawFilledRect(x, 0.0f, w, 300.0f, 0.0f, 0.0f, 0.0f, 0.36f * k * alpha);
		Hud::DrawFilledRect(x, 300.0f, w, 50.0f, 0.0f, 0.0f, 0.0f, 0.16f * k * alpha);
		if (x < 760.0f)
		{
			float km = powf(1.0f - x / 760.0f, 1.2f);
			Hud::DrawFilledRect(x, 640.0f, w, 300.0f, 0.0f, 0.0f, 0.0f, 0.42f * km * alpha);
		}
	}
}

bool TitleMenu::HitAnyRow(int mx, int my) const
{
	int itemCount = (m_State == State::Root) ? kRootItemCount : kConfirmItemCount;
	int rowOffset = (m_State == State::Root) ? 0 : 1;
	for (int i = 0; i < itemCount; i++) if (HitRow(mx, my, i + rowOffset)) return true;
	return false;
}

void TitleMenu::DrawLogo(float uiAlpha)
{
	// ロゴ本体は titleLogo.cpp(ブロックの立体)。その下にサブタイトルを字間を空けて小さく置くだけ
	float subA = Smooth((m_Time - kSubStart) / kSubDur) * uiAlpha;
	if (subA <= 0.0f) return;
	float sy = kSubY + (1.0f - subA) * 6.0f;
	DrawSpaced(kSubtitle, kSubX + 2.0f, sy + 2.0f, kSubSize, kSubSpacing, 0.0f, 0.0f, 0.0f, 0.7f * subA);
	DrawSpaced(kSubtitle, kSubX, sy, kSubSize, kSubSpacing, 0.72f, 0.67f, 0.62f, subA);
}

void TitleMenu::DrawMenu(float uiAlpha)
{
	float menuFade = uiAlpha;
	if (m_Starting) menuFade *= 1.0f - Sat(m_StartTimer / 0.3f); // 決定したらメニューを消す
	if (menuFade <= 0.0f) return;

	// 飾りは足さない: 選んでいる項目だけ明るくし、左に赤い細い線を引く
	auto drawItem = [&](const char* label, float x, float y, bool selected, float a)
	{
		Hud::DrawTextColor(label, x + 2.0f, y + 2.0f, kMenuSize, 0, 0.0f, 0.0f, 0.0f, 0.75f * a, 2);
		if (selected)
		{
			Hud::DrawFilledRect(x - 24.0f, y + kMenuSize * 0.22f, 3.0f, kMenuSize * 0.95f, 0.80f, 0.16f, 0.08f, a);
			Hud::DrawTextColor(label, x, y, kMenuSize, 0, 0.96f, 0.92f, 0.86f, a, 2);
		}
		else
		{
			Hud::DrawTextColor(label, x, y, kMenuSize, 0, 0.62f, 0.60f, 0.58f, 0.72f * a, 2);
		}
	};

	if (m_State == State::Slots || m_State == State::SlotAction || m_State == State::SlotConfirm)
	{
		DrawSlots(menuFade);
		return;
	}
	if (m_State == State::Root)
	{
		for (int i = 0; i < kRootItemCount; i++)
		{
			float a = Smooth((m_Time - (kMenuStart + i * kMenuStagger)) / kMenuFade) * menuFade;
			if (a <= 0.0f) continue;
			bool selected = (i == m_Selected) && m_Time >= kInputReady;
			float x = kMenuX - (1.0f - a) * 16.0f + (selected ? 6.0f : 0.0f);
			drawItem(kRootLabels[i], x, RowY(i), selected, a);
		}
	}
	else
	{
		Hud::DrawTextColor("ゲームを終了しますか", kMenuX, RowY(0) + 4.0f, 32.0f, 0, 0.90f, 0.86f, 0.80f, menuFade, 2);
		const char* labels[kConfirmItemCount] = { "いいえ", "はい" };
		for (int i = 0; i < kConfirmItemCount; i++)
		{
			bool selected = (i == m_Selected);
			drawItem(labels[i], kMenuX + (selected ? 6.0f : 0.0f), RowY(i + 1), selected, menuFade);
		}
	}

	// 操作ガイド(画面下端・小さく控えめに)
	float guideA = Smooth((m_Time - (kMenuStart + 0.5f)) / 0.5f) * menuFade;
	if (guideA > 0.0f)
	{
		Hud::DrawTextColor("W/S・マウス 選択　　Enter・クリック 決定　　画面をクリック 覚醒　　ロゴをクリック ？", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 52.0f, 20.0f, 1,
			0.72f, 0.69f, 0.66f, 0.45f * guideA, 0);
	}
}

void TitleMenu::DrawCinematic()
{
	// ロゴ斬りの一言(ロゴがあった場所に小さく)
	TitleLogo* logo = Manager::GetGameObject<TitleLogo>();
	if (logo && logo->IsGagActive())
	{
		float g = logo->GetGagTime();
		const char* line = nullptr;
		float a = 0.0f;
		if (g > 0.9f && g < 2.8f) { line = "……斬れた。"; a = Smooth((g - 0.9f) / 0.3f) * (1.0f - Smooth((g - 2.5f) / 0.3f)); }
		else if (g > 3.0f && g < 4.7f) { line = "（ロゴを修復しています）"; a = Smooth((g - 3.0f) / 0.3f) * (1.0f - Smooth((g - 4.4f) / 0.3f)); }
		if (line && a > 0.0f)
		{
			Hud::DrawTextColor(line, 118.0f, 122.0f, 32.0f, 0, 0.0f, 0.0f, 0.0f, 0.7f * a, 2);
			Hud::DrawTextColor(line, 116.0f, 120.0f, 32.0f, 0, 0.88f, 0.84f, 0.78f, a, 2);
		}
	}

	TitleAwaken* awaken = Manager::GetGameObject<TitleAwaken>();
	if (!awaken) return;

	// 覚醒の一閃: 上下の黒帯・周辺の暗がり・命中の閃光
	float box = awaken->GetLetterbox();
	if (box > 0.0f)
	{
		float h = 96.0f * box;
		Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, h, 0.0f, 0.0f, 0.0f, 1.0f);
		Hud::DrawFilledRect(0.0f, (float)SCREEN_HEIGHT - h, (float)SCREEN_WIDTH, h, 0.0f, 0.0f, 0.0f, 1.0f);
		Hud::DrawVignette(0.6f * box);
	}
	float red = awaken->GetFlashRed();
	if (red > 0.0f) Hud::DrawFullScreenTint(0.85f, 0.12f, 0.04f, 0.35f * red);
	float white = awaken->GetFlashWhite();
	if (white > 0.0f) Hud::DrawFullScreenTint(1.0f, 0.93f, 0.86f, white * white);
}

void TitleMenu::Draw()
{
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();

	Hud::Begin();

	TitleAwaken* awaken = Manager::GetGameObject<TitleAwaken>();
	float uiAlpha = 1.0f - (awaken ? awaken->GetUiHide() : 0.0f);

	float backdropA = Smooth((m_Time - 0.3f) / 1.2f) * uiAlpha;
	DrawBackdrop(backdropA);

	DrawLogo(uiAlpha);
	DrawMenu(uiAlpha);
	DrawCinematic();

	// 金属音と同時の閃光 / 決定時の閃光(どちらも弱め)
	if (m_FlashTimer > 0.0f)
	{
		float k = m_FlashTimer / 0.4f;
		if (m_Starting) Hud::DrawFullScreenTint(1.0f, 0.55f, 0.30f, 0.14f * k);
		else Hud::DrawFullScreenTint(1.0f, 0.95f, 0.88f, 0.08f * k * k);
	}

	// 起動時: 暗い画面からフェードイン
	if (m_Time < kFadeIn)
	{
		Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 1.0f - Smooth(m_Time / kFadeIn));
	}

	if (settings) settings->DrawUI();

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}

// ===========================================================================
// セーブスロット(はじめる → スロット選択 → 続きから / 最初から / 削除)
// ===========================================================================
namespace
{
	const float kSlotX = 560.0f;
	const float kSlotW = 800.0f;
	const float kSlotTop = 250.0f;
	const float kSlotRowH = 128.0f;   // スロットの行
	const float kActionRowH = 72.0f;  // 操作の行
}

void TitleMenu::RefreshSlots()
{
	for (int i = 0; i < SaveSystem::kSlotCount; i++) m_Info[i] = SaveSystem::GetInfo(i);
}

int TitleMenu::SlotRowCount() const
{
	if (m_State == State::Slots) return SaveSystem::kSlotCount + 1;   // スロット + 戻る
	if (m_State == State::SlotConfirm) return 2;                       // いいえ / はい
	return m_Info[m_Slot].broken ? 3 : 4;                              // (続きから) / 最初から / 削除 / 戻る
}

const char* TitleMenu::SlotActionLabel(int row) const
{
	if (m_Info[m_Slot].broken) row++;   // 壊れたデータは「続きから」を出さない
	static const char* const kLabels[4] = { "続きから", "最初から", "削除する", "戻る" };
	return (row >= 0 && row < 4) ? kLabels[row] : "";
}

bool TitleMenu::HitSlotRow(int mx, int my, int row) const
{
	float top, h;
	if (m_State == State::Slots)
	{
		top = kSlotTop + 70.0f + kSlotRowH * row;
		h = (row < SaveSystem::kSlotCount) ? kSlotRowH - 12.0f : 60.0f;
	}
	else
	{
		top = kSlotTop + 190.0f + kActionRowH * row;
		h = kActionRowH - 10.0f;
	}
	return mx >= kSlotX + 30.0f && mx <= kSlotX + kSlotW - 30.0f && my >= top && my <= top + h;
}

void TitleMenu::UpdateSlots()
{
	int count = SlotRowCount();
	if (m_Selected >= count) m_Selected = count - 1;
	bool mouseConfirm = false;
	int mx = Input::GetMouseX(), my = Input::GetMouseY();
	bool mouseMoved = (abs(mx - m_SlotMouseX) > 2 || abs(my - m_SlotMouseY) > 2);
	m_SlotMouseX = mx;
	m_SlotMouseY = my;
	for (int i = 0; i < count; i++)
	{
		if (!HitSlotRow(mx, my, i)) continue;
		if (m_Selected != i && mouseMoved) { m_Selected = i; PlayMoveSound(); }
		if (Input::GetMouseLeftTrigger()) { m_Selected = i; mouseConfirm = true; }
	}
	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP)) { m_Selected = (m_Selected + count - 1) % count; PlayMoveSound(); }
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN)) { m_Selected = (m_Selected + 1) % count; PlayMoveSound(); }

	bool back = Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK);
	bool confirm = Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || mouseConfirm;

	if (m_State == State::Slots)
	{
		if (back || (confirm && m_Selected == SaveSystem::kSlotCount))
		{
			PlayConfirmSound();
			m_State = State::Root;
			m_Selected = 0;
			return;
		}
		if (!confirm) return;
		PlayConfirmSound();
		m_Slot = m_Selected;
		if (!m_Info[m_Slot].exists)
		{
			// 空きスロット: ここで新しく始める(町に入った時に最初の記録をする)
			SaveSystem::SetSlot(m_Slot);
			StartGame(false);
			return;
		}
		m_State = State::SlotAction;
		m_Selected = 0;
		return;
	}

	if (m_State == State::SlotAction)
	{
		if (back) { m_State = State::Slots; m_Selected = m_Slot; return; }
		if (!confirm) return;
		PlayConfirmSound();
		const char* label = SlotActionLabel(m_Selected);
		if (strcmp(label, "続きから") == 0)
		{
			if (SaveSystem::Load(m_Slot)) StartGame(true);
			else
			{
				m_SlotMessage = "データを読み込めませんでした";
				m_SlotMessageTimer = 2.5f;
				RefreshSlots();
				m_State = State::Slots;
				m_Selected = m_Slot;
			}
		}
		else if (strcmp(label, "最初から") == 0) { m_ConfirmKind = 0; m_State = State::SlotConfirm; m_Selected = 0; }
		else if (strcmp(label, "削除する") == 0) { m_ConfirmKind = 1; m_State = State::SlotConfirm; m_Selected = 0; }
		else { m_State = State::Slots; m_Selected = m_Slot; }
		return;
	}

	// 確認(いいえ / はい)。誤操作で消えないよう、はじめは「いいえ」
	if (back || (confirm && m_Selected == 0))
	{
		if (confirm) PlayConfirmSound();
		m_State = State::SlotAction;
		m_Selected = 0;
		return;
	}
	if (!confirm) return;
	PlayConfirmSound();
	if (m_ConfirmKind == 0)
	{
		SaveSystem::SetSlot(m_Slot);
		StartGame(false);   // 町に入った時に、このスロットへ新しく記録する(上書き)
		return;
	}
	bool ok = SaveSystem::Delete(m_Slot);
	m_SlotMessage = ok ? "データを削除しました" : "削除できませんでした";
	m_SlotMessageTimer = 2.5f;
	RefreshSlots();
	m_State = State::Slots;
	m_Selected = m_Slot;
}

void TitleMenu::DrawSlots(float alpha)
{
	if (alpha <= 0.0f) return;
	float a = alpha;
	Hud::DrawFilledRect(kSlotX, kSlotTop, kSlotW, 640.0f, 0.03f, 0.025f, 0.03f, 0.82f * a);
	Hud::DrawFilledRect(kSlotX, kSlotTop, kSlotW, 2.0f, 0.55f, 0.20f, 0.12f, 0.9f * a);
	Hud::DrawFilledRect(kSlotX, kSlotTop + 638.0f, kSlotW, 2.0f, 0.55f, 0.20f, 0.12f, 0.9f * a);

	auto rowBack = [&](float y, float h, bool sel)
	{
		if (!sel) return;
		Hud::DrawFilledRect(kSlotX + 30.0f, y, kSlotW - 60.0f, h, 0.30f, 0.08f, 0.05f, 0.85f * a);
		Hud::DrawFilledRect(kSlotX + 30.0f, y, 3.0f, h, 0.85f, 0.20f, 0.10f, a);
	};

	if (m_State == State::Slots)
	{
		Hud::DrawTextColor("記録を選ぶ", kSlotX + 40.0f, kSlotTop + 18.0f, 34.0f, 0, 0.96f, 0.90f, 0.80f, a, 2);
		for (int i = 0; i < SaveSystem::kSlotCount; i++)
		{
			const SaveSystem::SlotInfo& info = m_Info[i];
			float y = kSlotTop + 70.0f + kSlotRowH * i;
			rowBack(y, kSlotRowH - 12.0f, m_Selected == i);
			char buf[128];
			sprintf_s(buf, "記録 %d", i + 1);
			Hud::DrawTextColor(buf, kSlotX + 56.0f, y + 10.0f, 30.0f, 0, 0.95f, 0.70f, 0.45f, a, 2);
			if (!info.exists)
			{
				Hud::DrawTextColor("データなし（ここから新しく始める）", kSlotX + 220.0f, y + 12.0f, 28.0f, 0, 0.70f, 0.68f, 0.64f, a, 2);
			}
			else if (info.broken)
			{
				Hud::DrawTextColor("データが壊れています（削除できます）", kSlotX + 220.0f, y + 12.0f, 28.0f, 0, 0.95f, 0.45f, 0.40f, a, 2);
			}
			else
			{
				Hud::DrawTextColor(SaveSystem::StoryLabel(info.story), kSlotX + 220.0f, y + 10.0f, 30.0f, 0, 0.96f, 0.93f, 0.88f, a, 2);
				char time[32];
				SaveSystem::FormatPlayTime(info.playTime, time, sizeof(time));
				sprintf_s(buf, "%d ルーン　　プレイ時間 %s　　%s", info.runes, time, info.savedAt);
				Hud::DrawTextColor(buf, kSlotX + 220.0f, y + 58.0f, 22.0f, 0, 0.75f, 0.73f, 0.70f, a, 2);
			}
		}
		float y = kSlotTop + 70.0f + kSlotRowH * SaveSystem::kSlotCount;
		rowBack(y, 60.0f, m_Selected == SaveSystem::kSlotCount);
		Hud::DrawTextColor("戻る", kSlotX + 56.0f, y + 10.0f, 30.0f, 0, 0.85f, 0.82f, 0.78f, a, 2);
	}
	else
	{
		const SaveSystem::SlotInfo& info = m_Info[m_Slot];
		char buf[128];
		sprintf_s(buf, "記録 %d", m_Slot + 1);
		Hud::DrawTextColor(buf, kSlotX + 40.0f, kSlotTop + 18.0f, 34.0f, 0, 0.96f, 0.90f, 0.80f, a, 2);
		if (!info.broken)
		{
			char time[32];
			SaveSystem::FormatPlayTime(info.playTime, time, sizeof(time));
			sprintf_s(buf, "%s　　プレイ時間 %s　　%s", SaveSystem::StoryLabel(info.story), time, info.savedAt);
			Hud::DrawTextColor(buf, kSlotX + 40.0f, kSlotTop + 80.0f, 24.0f, 0, 0.80f, 0.78f, 0.74f, a, 2);
		}
		if (m_State == State::SlotAction)
		{
			for (int i = 0; i < SlotRowCount(); i++)
			{
				float y = kSlotTop + 190.0f + kActionRowH * i;
				rowBack(y, kActionRowH - 10.0f, m_Selected == i);
				Hud::DrawTextColor(SlotActionLabel(i), kSlotX + 70.0f, y + 12.0f, 32.0f, 0, 0.95f, 0.92f, 0.86f, a, 2);
			}
		}
		else
		{
			const char* q = (m_ConfirmKind == 0) ? "この記録を消して、最初から始めますか？" : "この記録を削除しますか？（元に戻せません）";
			Hud::DrawTextColor(q, kSlotX + 40.0f, kSlotTop + 130.0f, 28.0f, 0, 0.95f, 0.60f, 0.50f, a, 2);
			const char* labels[2] = { "いいえ", "はい" };
			for (int i = 0; i < 2; i++)
			{
				float y = kSlotTop + 190.0f + kActionRowH * i;
				rowBack(y, kActionRowH - 10.0f, m_Selected == i);
				Hud::DrawTextColor(labels[i], kSlotX + 70.0f, y + 12.0f, 32.0f, 0, 0.95f, 0.92f, 0.86f, a, 2);
			}
		}
	}
	if (m_SlotMessageTimer > 0.0f && m_SlotMessage)
	{
		float ma = (m_SlotMessageTimer < 0.4f) ? m_SlotMessageTimer / 0.4f : 1.0f;
		Hud::DrawTextColor(m_SlotMessage, kSlotX + kSlotW * 0.5f, kSlotTop + 590.0f, 26.0f, 1, 0.95f, 0.85f, 0.60f, ma * a, 2);
	}
}
