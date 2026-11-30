// titleMenu.cpp
// BLOCK BREAKER: タイトルメニュー(仕様書2.1: GAME START / SETTINGS / EXIT)。
#include "main.h"
#include "titleMenu.h"
#include "settingsScreen.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "battle.h"
#include "menuSound.h"
#include <cstdio>
#include <cmath>

namespace
{
	const int kRootItemCount = 3;
	const int kConfirmItemCount = 2; // いいえ / はい(誤操作防止のためデフォルトは「いいえ」側)

	const char* kRootLabels[kRootItemCount] =
	{
		"GAME START",
		"SETTINGS",
		"EXIT",
	};

	const float kCenterX = SCREEN_WIDTH * 0.5f;
	const float kRootStartY = SCREEN_HEIGHT * 0.60f;
	const float kRowH = 72.0f;
	const float kConfirmGap = kRowH * 1.2f;
	const float kConfirmRowH = kRowH * 0.75f;

	const float kHitHalfWidth = 320.0f;

	// Update()のマウス判定とDraw()の描画位置で同じ値を使う
	bool HitTestRow(int mx, int my, float rowTopY, float rowH)
	{
		float top = rowTopY - 6.0f;
		float bottom = top + rowH;
		return mx >= (kCenterX - kHitHalfWidth) && mx <= (kCenterX + kHitHalfWidth) && my >= top && my <= bottom;
	}
}

void TitleMenu::Update()
{
	m_Time += 1.0f / 60.0f;

	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();

	if (settings && settings->IsOpen()) return;
	if (Manager::IsChangingScene()) return;

	int itemCount = (m_State == State::Root) ? kRootItemCount : kConfirmItemCount;

	bool mouseConfirm = false;
	{
		int mx = Input::GetMouseX();
		int my = Input::GetMouseY();
		float rowY = (m_State == State::Root) ? kRootStartY : (kRootStartY + kConfirmGap);
		float rowH = (m_State == State::Root) ? kRowH : kConfirmRowH;

		for (int i = 0; i < itemCount; i++)
		{
			if (HitTestRow(mx, my, rowY, rowH))
			{
				if (m_Selected != i)
				{
					m_Selected = i;
					if (menuSound) menuSound->PlayMove();
				}
				if (Input::GetMouseLeftTrigger()) mouseConfirm = true;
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

	if (m_State == State::ConfirmQuit && Input::GetKeyTrigger(VK_ESCAPE))
	{
		m_State = State::Root;
		m_Selected = 2;
		return;
	}

	if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE) || mouseConfirm)
	{
		if (menuSound) menuSound->PlayConfirm();

		if (m_State == State::Root)
		{
			switch (m_Selected)
			{
			case 0: // GAME START
				Manager::ChangeScene<Battle>(0.8f);
				break;
			case 1: // SETTINGS
				if (settings) settings->Open();
				break;
			case 2: // EXIT
				m_State = State::ConfirmQuit;
				m_Selected = 0;
				break;
			}
		}
		else if (m_State == State::ConfirmQuit)
		{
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

void TitleMenu::Draw()
{
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();

	Hud::Begin();

	// 画面の上下を少し暗くして文字を読みやすく
	Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, 330.0f, 0.0f, 0.0f, 0.0f, 0.35f);
	Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.56f, (float)SCREEN_WIDTH, SCREEN_HEIGHT * 0.44f, 0.0f, 0.0f, 0.0f, 0.30f);

	// ロゴ(フェードイン)
	float logoAlpha = m_Time / 1.2f;
	if (logoAlpha > 1.0f) logoAlpha = 1.0f;
	Hud::DrawTextAlpha("BLOCK BREAKER", kCenterX, 110.0f, 124.0f, true, logoAlpha);
	Hud::DrawTextAlpha("3D BATTLE ACTION  -  COMBAT SHOWCASE", kCenterX, 268.0f, 28.0f, true, logoAlpha * 0.8f);

	float y = kRootStartY;
	if (m_State == State::Root)
	{
		for (int i = 0; i < kRootItemCount; i++)
		{
			bool selected = (i == m_Selected);
			char buf[32];
			sprintf_s(buf, "%s%s%s", selected ? "> " : "  ", kRootLabels[i], selected ? " <" : "  ");
			if (selected)
			{
				float pulse = 0.75f + 0.25f * sinf(m_Time * 5.0f);
				Hud::DrawFilledRect(kCenterX - 260.0f, y - 4.0f, 520.0f, kRowH - 12.0f, 0.75f, 0.15f, 0.12f, 0.45f * pulse);
			}
			Hud::DrawTextAlpha(buf, kCenterX, y, 40.0f, true, selected ? 1.0f : 0.7f);
			y += kRowH;
		}
	}
	else
	{
		Hud::DrawText("ゲームを終了しますか?", kCenterX, y, 36.0f, true);
		y += kConfirmGap;

		const char* confirmLabels[kConfirmItemCount] = { "いいえ", "はい" };
		for (int i = 0; i < kConfirmItemCount; i++)
		{
			char buf[32];
			sprintf_s(buf, "%s%s", (i == m_Selected) ? "> " : "  ", confirmLabels[i]);
			Hud::DrawText(buf, kCenterX, y, 33.0f, true);
			y += kConfirmRowH;
		}
	}

	Hud::DrawTextAlpha("W/S・マウスで選択  Enter・クリックで決定", kCenterX, SCREEN_HEIGHT - 60.0f, 22.0f, true, 0.55f);

	if (settings) settings->DrawUI();

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}
