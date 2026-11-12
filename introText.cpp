#include "main.h"
#include "introText.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "howToPlay.h"
#include "menuSound.h"

namespace
{
	// STEP06(仕様書4): 「導入文は長い説明にせず、断片的な文や現場に
	// 残されたメモで世界観を伝える。」-- Enter/E/クリックで次へ。
	const char* kLines[] =
	{
		"……ここは、かつて誰かが暮らしていた場所。",
		"今はもう、誰も住んでいない。",
		"散らばったメモ、割れた窓、消えない足音。",
		"目的はひとつ――鍵をすべて集め、この廃墟から脱出すること。",
	};
	const int kLineCount = 4;

	const float kFadeIn = 0.5f;
}

void IntroText::Init()
{
	m_Layer = 10;
	m_LineIndex = 0;
	m_LineTimer = 0.0f;
}

void IntroText::Update()
{
	m_LineTimer += 1.0f / 60.0f;

	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();

	// STEP06(仕様書4): 「読み飛び可能」-- ESCで導入文全体をスキップして
	// そのまま操作チュートリアルへ(チュートリアル自体はスキップしない)。
	if (Input::GetKeyTrigger(VK_ESCAPE))
	{
		Manager::ChangeScene<HowToPlay>();
		return;
	}

	if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger('E') || Input::GetMouseLeftTrigger())
	{
		m_LineIndex++;
		m_LineTimer = 0.0f;
		if (menuSound) menuSound->PlayMove();

		if (m_LineIndex >= kLineCount)
		{
			Manager::ChangeScene<HowToPlay>();
			return;
		}
	}
}

void IntroText::Draw()
{
	Hud::Begin();

	// STEP06(仕様書4): 「暗い画面」-- MenuBackgroundSceneの3D背景の上に
	// さらに強めの黒フィルタを重ねて暗転させる。
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.88f);

	float alpha = m_LineTimer / kFadeIn;
	if (alpha > 1.0f) alpha = 1.0f;

	if (m_LineIndex < kLineCount)
	{
		Hud::DrawTextAlpha(kLines[m_LineIndex], SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.46f, 34.0f, true, alpha);
	}

	Hud::DrawText("[Enter] つづける　[ESC] スキップ", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 80.0f, 22.0f, true);

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}
