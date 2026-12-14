#include "main.h"
#include "pauseMenu.h"
#include "settingsScreen.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "soundManager.h"
#include "title.h"
#include "menuSound.h"
#include "save.h"

namespace
{
	const int kRootItemCount = 4;
	const int kConfirmItemCount = 2; 

	const float kPauseSeAttenuation = 0.5f;

	const char* kRootLabels[kRootItemCount] =
	{
		"ゲームに戻る",
		"設定",
		"タイトルへ戻る",
		"ゲーム終了",
	};

	const float kPanelW = 630.0f;
	const float kPanelH = 480.0f;
	const float kRowH = 69.0f;
	const float kTitleGap = kRowH;      // Root: 見出しの後の間隔
	const float kQuestionGap = kRowH * 1.2f; // Confirm: 質問文の後の間隔
	const float kItemRowH = kRowH * 0.75f;

	float PanelX() { return (SCREEN_WIDTH - kPanelW) * 0.5f; }
	float PanelY() { return (SCREEN_HEIGHT - kPanelH) * 0.5f; }

	const float kHitHalfWidth = 260.0f;

	bool HitTestRow(int mx, int my, float centerX, float rowTopY, float rowH)
	{
		float top = rowTopY - 6.0f;
		float bottom = top + rowH;
		return mx >= (centerX - kHitHalfWidth) && mx <= (centerX + kHitHalfWidth) && my >= top && my <= bottom;
	}
}

bool PauseMenu::s_Blocked = false;

void PauseMenu::Open()
{
	m_State = State::Root;
	m_Selected = 0;
	Manager::SetPaused(true);
	SoundManager::SetPauseAttenuation(kPauseSeAttenuation);
	Input::SetMouseCaptureEnabled(false);
}

void PauseMenu::Close()
{
	m_State = State::Closed;
	m_Selected = 0;
	Manager::SetPaused(false);
	SoundManager::SetPauseAttenuation(1.0f);
	Input::SetMouseCaptureEnabled(true);
}

void PauseMenu::StartAutoSaveExit(bool quit)
{
	m_SaveQuit = quit;
	m_SaveTimer = 0.0f;
	m_SaveResult = 0;
	if (SaveSystem::GetSlot() >= 0) m_SaveResult = SaveSystem::Save() ? 1 : 2;
	if (m_SaveResult == 0)
	{
		DoExit();
		return;
	}
	m_State = State::AutoSave;
	m_Selected = 0;
}

void PauseMenu::DoExit()
{
	if (m_SaveQuit)
	{
		m_State = State::Closed;
		PostQuitMessage(0);
		return;
	}
	Manager::SetPaused(false);
	SoundManager::SetPauseAttenuation(1.0f);
	Input::SetMouseCaptureEnabled(false);
	m_State = State::Closed;
	m_Selected = 0;
	Manager::ChangeScene<Title>(0.4f);
}

void PauseMenu::Update()
{
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();

	// 自動セーブの表示中: 入力は受けず、少し待ってからタイトルへ / 終了
	if (m_State == State::AutoSave)
	{
		m_SaveTimer += 1.0f / 60.0f;
		if (m_SaveTimer >= 1.3f && !Manager::IsChangingScene()) DoExit();
		return;
	}

	if (settings && settings->IsOpen())
	{
		return;
	}

	if (m_State == State::Closed)
	{
		// STEP: 「タイトルへ戻る」確定直後は m_State==Closed になるが、
		// ChangeScene<Title>(0.4f) のフェードが完了するまでの0.4秒間は
		// まだこのシーンのまま(監査レポート参照)。この間にEscapeを押すと
		// 以前はシーン切替途中にポーズメニューが再表示されてしまっていた。
		// Manager::IsChangingScene()でガードする。
		// STEP08: DebugManagerが開いている間はPauseMenuを開かせない
		// (マウスキャプチャの制御がぶつからないように -- debugManager.cpp側にも同様のガードがある)。
		if (Input::GetKeyTrigger(VK_ESCAPE) && !Manager::IsChangingScene() && !s_Blocked)
		{
			Open();
		}
		return;
	}


	if (Input::GetKeyTrigger(VK_ESCAPE))
	{
		if (m_State == State::Root)
		{
			Close();
		}
		else
		{
			m_State = State::Root;
			m_Selected = 1;
		}
		return;
	}

	int itemCount = (m_State == State::Root) ? kRootItemCount : kConfirmItemCount;

	bool mouseConfirm = false;
	{
		int mx = Input::GetMouseX();
		int my = Input::GetMouseY();
		float centerX = SCREEN_WIDTH * 0.5f;
		float rowY = PanelY() + 45.0f + ((m_State == State::Root) ? kTitleGap : kQuestionGap);
		float rowH = kItemRowH;

		for (int i = 0; i < itemCount; i++)
		{
			if (HitTestRow(mx, my, centerX, rowY, rowH))
			{
				if (m_Selected != i)
				{
					m_Selected = i;
					if (menuSound) menuSound->PlayMove();
				}
				if (Input::GetMouseLeftTrigger())
				{
					mouseConfirm = true;
				}
			}
			rowY += rowH;
		}
	}

	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		m_Selected = (m_Selected + itemCount - 1) % itemCount;
		if (menuSound) menuSound->PlayMove();
	}
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		m_Selected = (m_Selected + 1) % itemCount;
		if (menuSound) menuSound->PlayMove();
	}

	if (Input::GetKeyTrigger(VK_RETURN) || mouseConfirm)
	{
		if (menuSound) menuSound->PlayConfirm();

		if (m_State == State::Root)
		{
			switch (m_Selected)
			{
			case 0: // ゲームに戻る
				Close();
				break;
			case 1: // 設定
				if (settings) settings->Open();
				break;
			case 2: // タイトルへ戻る
				m_State = State::ConfirmTitle;
				m_Selected = 0;
				break;
			case 3: // ゲーム終了
				m_State = State::ConfirmQuit;
				m_Selected = 0; 
				break;
			}
		}
		else if (m_State == State::ConfirmTitle)
		{
			if (m_Selected == 1) // はい: 自動セーブしてからタイトルへ
			{
				StartAutoSaveExit(false);
			}
			else
			{
				m_State = State::Root;
				m_Selected = 2;
			}
		}
		else if (m_State == State::ConfirmQuit)
		{
			if (m_Selected == 1) // はい: 自動セーブしてから終了
			{
				StartAutoSaveExit(true);
			}
			else
			{
				m_State = State::Root;
				m_Selected = 3;
			}
		}
	}
}

void PauseMenu::DrawUI()
{
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	if (settings && settings->IsOpen())
	{
		return; 
	}

	if (m_State == State::Closed) return;

	if (m_State == State::AutoSave)
	{
		// 「自動セーブしました」: 画面を暗くして、真ん中に小さな札
		float k = m_SaveTimer / 0.25f;
		if (k > 1.0f) k = 1.0f;
		Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT, 0.0f, 0.0f, 0.0f, 0.55f * k);
		const float w = 560.0f, h = 170.0f;
		const float x = (SCREEN_WIDTH - w) * 0.5f, y = (SCREEN_HEIGHT - h) * 0.5f;
		Hud::DrawPanel(x, y, w, h);
		const float cx = SCREEN_WIDTH * 0.5f;
		if (m_SaveResult == 1) Hud::DrawTextColor("自動セーブしました", cx, y + 34.0f, 36.0f, 1, 1.0f, 0.92f, 0.70f, k, 2);
		else Hud::DrawTextColor("自動セーブに失敗しました", cx, y + 34.0f, 36.0f, 1, 1.0f, 0.55f, 0.45f, k, 2);
		int dots = ((int)(m_SaveTimer * 4.0f)) % 4;
		char buf[64];
		sprintf_s(buf, "%s%s", m_SaveQuit ? "ゲームを終了します" : "タイトルへ戻ります", dots == 0 ? "" : dots == 1 ? "." : dots == 2 ? ".." : "...");
		Hud::DrawTextColor(buf, cx, y + 98.0f, 26.0f, 1, 0.85f, 0.80f, 0.72f, k, 2);
		return;
	}

	Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT, 0.0f, 0.0f, 0.0f, 0.55f);

	const float panelX = PanelX();
	const float panelY = PanelY();
	Hud::DrawPanel(panelX, panelY, kPanelW, kPanelH);

	const float centerX = SCREEN_WIDTH * 0.5f;
	float y = panelY + 45.0f; 

	if (m_State == State::Root)
	{
		Hud::DrawText("一時停止", centerX, y, 42.0f, true); 
		y += kTitleGap;

		for (int i = 0; i < kRootItemCount; i++)
		{
			char buf[64];
			sprintf_s(buf, "%s%s", (i == m_Selected) ? "> " : "  ", kRootLabels[i]);
			Hud::DrawText(buf, centerX, y, 33.0f, true);
			y += kItemRowH;
		}
	}
	else
	{
		const char* question = (m_State == State::ConfirmTitle)
			? "タイトルへ戻りますか?"
			: "ゲームを終了しますか?";

		Hud::DrawText(question, centerX, y, 36.0f, true);
		y += kQuestionGap;

		const char* confirmLabels[kConfirmItemCount] = { "いいえ", "はい" };
		for (int i = 0; i < kConfirmItemCount; i++)
		{
			char buf[32];
			sprintf_s(buf, "%s%s", (i == m_Selected) ? "> " : "  ", confirmLabels[i]);
			Hud::DrawText(buf, centerX, y, 33.0f, true);
			y += kItemRowH;
		}
	}
}
