// subtitle.cpp
#include "main.h"
#include "subtitle.h"
#include "hud.h"
#include <cstring>

char Subtitle::s_Text[160] = {};
char Subtitle::s_Speaker[48] = {};
float Subtitle::s_Timer = 0.0f;
float Subtitle::s_Duration = 1.0f;

namespace
{
	const float kFade = 0.25f;
	const float kSize = 34.0f;
}

void Subtitle::Show(const char* text, float duration, const char* speaker)
{
	if (!text) return;
	strncpy_s(s_Text, text, _TRUNCATE);
	if (speaker) strncpy_s(s_Speaker, speaker, _TRUNCATE);
	else s_Speaker[0] = '\0';
	s_Duration = (duration > 0.3f) ? duration : 0.3f;
	s_Timer = s_Duration;
}

void Subtitle::Clear()
{
	s_Timer = 0.0f;
	s_Text[0] = '\0';
	s_Speaker[0] = '\0';
}

void Subtitle::Update(float dt)
{
	if (s_Timer > 0.0f)
	{
		s_Timer -= dt;
		if (s_Timer < 0.0f) s_Timer = 0.0f;
	}
}

void Subtitle::Draw(float centerY)
{
	if (s_Timer <= 0.0f || s_Text[0] == '\0') return;

	float elapsed = s_Duration - s_Timer;
	float a = 1.0f;
	if (elapsed < kFade) a = elapsed / kFade;
	if (s_Timer < kFade) a = s_Timer / kFade;
	if (a <= 0.0f) return;

	const float cx = SCREEN_WIDTH * 0.5f;
	float w = Hud::MeasureText(s_Text, kSize, 0);
	float y = centerY - kSize * 0.62f;

	// “Ç‚Ý‚â‚·‚¢‚æ‚¤‚ÉA•¶Žš‚ÌŒã‚ë‚¾‚¯‘Ñó‚ÉˆÃ‚­‚·‚é(¶‰E‚Í‚Ú‚©‚µ‚½‚æ‚¤‚É”–‚­)
	float bandW = w + 120.0f;
	float bandH = kSize * 1.55f;
	const int steps = 6;
	for (int i = 0; i < steps; i++)
	{
		float k = (float)i / (float)steps;
		float inset = k * 50.0f;
		Hud::DrawFilledRect(cx - bandW * 0.5f + inset, y - 8.0f, bandW - inset * 2.0f, bandH, 0.0f, 0.0f, 0.0f, 0.11f * a);
	}

	if (s_Speaker[0] != '\0')
	{
		Hud::DrawTextColor(s_Speaker, cx, y - 30.0f, 22.0f, 1, 0.95f, 0.45f, 0.18f, 0.95f * a, 0);
	}

	Hud::DrawTextColor(s_Text, cx + 2.0f, y + 2.0f, kSize, 1, 0.0f, 0.0f, 0.0f, 0.85f * a, 0);
	Hud::DrawTextColor(s_Text, cx, y, kSize, 1, 0.96f, 0.93f, 0.88f, a, 0);
}
