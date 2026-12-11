// light.cpp
#include "main.h"
#include "light.h"
#include "gameSettings.h"

namespace
{
	const float kBrightnessScaleMin = 0.7f;
	const float kBrightnessScaleMax = 1.3f;
}

void Light::Init()
{
	SetBrightness01(GameSettings::GetBrightness());
	Push();
}

void Light::Update()
{
	// 雰囲気はなめらかに切り替える(実時間)
	float targetMood = m_OverrideActive ? m_OverrideMood : m_BaseMood;
	XMFLOAT3 targetTint = m_OverrideActive ? m_OverrideTint : m_BaseTint;
	float k = 4.0f / 60.0f;
	m_Mood += (targetMood - m_Mood) * k;
	m_Tint.x += (targetTint.x - m_Tint.x) * k;
	m_Tint.y += (targetTint.y - m_Tint.y) * k;
	m_Tint.z += (targetTint.z - m_Tint.z) * k;

	if (m_FlashBoost > 0.0f)
	{
		m_FlashBoost -= m_FlashDecay / 60.0f;
		if (m_FlashBoost < 0.0f) m_FlashBoost = 0.0f;
	}
	Push();
}

void Light::SetBrightness01(float brightness01)
{
	if (brightness01 < 0.0f) brightness01 = 0.0f;
	if (brightness01 > 1.0f) brightness01 = 1.0f;
	m_BrightnessScale = kBrightnessScaleMin + (kBrightnessScaleMax - kBrightnessScaleMin) * brightness01;
}

void Light::Push()
{
	// 雰囲気: 暗くしつつ色味を混ぜる(m_Mood=0なら今までと同じ)
	float dark = 1.0f - 0.7f * m_Mood;
	float mix = m_Mood * 1.5f;
	if (mix > 1.0f) mix = 1.0f;
	float tr = (1.0f + (m_Tint.x - 1.0f) * mix) * dark * m_BrightnessScale;
	float tg = (1.0f + (m_Tint.y - 1.0f) * mix) * dark * m_BrightnessScale;
	float tb = (1.0f + (m_Tint.z - 1.0f) * mix) * dark * m_BrightnessScale;

	// 稲妻: 平行光と環境光を一瞬だけ足す
	float fr = m_FlashBoost * m_FlashColor.x;
	float fg = m_FlashBoost * m_FlashColor.y;
	float fb = m_FlashBoost * m_FlashColor.z;

	LIGHT light{};
	light.Enable = TRUE;
	light.IsSpot = FALSE;
	light.Direction = m_Direction;
	light.Diffuse = XMFLOAT4(m_Diffuse.x * tr + fr, m_Diffuse.y * tg + fg, m_Diffuse.z * tb + fb, 1.0f);
	light.Ambient = XMFLOAT4(m_Ambient.x * tr + fr * 0.35f, m_Ambient.y * tg + fg * 0.35f, m_Ambient.z * tb + fb * 0.35f, 1.0f);
	Renderer::SetLight(light);
}
