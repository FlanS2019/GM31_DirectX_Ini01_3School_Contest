#include "main.h"
#include "failureManager.h"
#include "manager.h"
#include "title.h"
#include "hud.h"
#include "Input.h"
#include <cstring>

namespace
{
	// STEP03暫定: 失敗表示を出してからタイトルへのフェードを開始する
	// までの秒数。仕様書6.2の「数秒程度の暗闇」に対応(環境音・足音等の
	// 本実装はSTEP09以降、地下探索と一緒に追加予定)。
	const float kFailureDelayBeforeFade = 3.0f;

	const float kFailureFadeSeconds = 1.0f;
}

bool FailureManager::s_Active = false;
bool FailureManager::s_FadeStarted = false;
float FailureManager::s_Timer = 0.0f;
char FailureManager::s_Reason[128] = {};

void FailureManager::Reset()
{
	s_Active = false;
	s_FadeStarted = false;
	s_Timer = 0.0f;
	s_Reason[0] = '\0';
}

void FailureManager::TriggerFailure(const char* reason)
{
	if (s_Active) return; // 多重発火防止(例: バッテリー切れ中に別の失敗条件も重なる等)

	s_Active = true;
	s_FadeStarted = false;
	s_Timer = 0.0f;
	strncpy_s(s_Reason, reason ? reason : "", _TRUNCATE);

	// STEP03: 仕様書6.2 step1 「通常操作を制限する」の一環。
	// マウス操作(視点回転)を止める。プレイヤー自身の移動停止は
	// Player::Update()側がFailureManager::IsActive()を見て自分で止まる(player.cpp参照)。
	Input::SetMouseCaptureEnabled(false);
}

void FailureManager::Update()
{
	if (!s_Active) return;

	s_Timer += 1.0f / 60.0f;

	if (!s_FadeStarted && s_Timer >= kFailureDelayBeforeFade)
	{
		s_FadeStarted = true;

		// STEP09～11(地下探索)で ChangeScene<EternalCorridor>() 等、仕様書11章の
		// 本来の遷移先に差し替え予定。現時点では暫定的にタイトルへ戻す。
		Manager::ChangeScene<Title>(kFailureFadeSeconds);
	}
}

void FailureManager::Draw()
{
	if (!s_Active) return;

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.75f);
	Hud::DrawText("失敗", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f - 30.0f, 54.0f, true);

	if (s_Reason[0] != '\0')
	{
		Hud::DrawText(s_Reason, SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f + 40.0f, 24.0f, true);
	}
}
