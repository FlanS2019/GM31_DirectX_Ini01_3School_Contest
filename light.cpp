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
	// ïµàÕãCÇÕÇ»ÇﬂÇÁÇ©Ç…êÿÇËë÷Ç¶ÇÈ(é¿éûä‘)
	float targetMood = m_OverrideActive ? m_OverrideMood : m_BaseMood;
	XMFLOAT3 targetTint = m_OverrideActive ? m_OverrideTint : m_BaseTint;
	float k = 4.0f / 60.0f;
	m_Mood += (targetMood - m_Mood) * k;
	m_Tint.x += (targetTint.x - m_Tint.x) * k;
	m_Tint.y += (targetTint.y - m_Tint.y) * k;
	m_Tint.z += (targetTint.z - m_Tint.z) * k;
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
	// ïµàÕãC: à√Ç≠ÇµÇ¬Ç¬êFñ°Çç¨Ç∫ÇÈ(m_Mood=0Ç»ÇÁç°Ç‹Ç≈Ç∆ìØÇ∂)
	float dark = 1.0f - 0.7f * m_Mood;
	float mix = m_Mood * 1.5f;
	if (mix > 1.0f) mix = 1.0f;
	float tr = (1.0f + (m_Tint.x - 1.0f) * mix) * dark * m_BrightnessScale;
	float tg = (1.0f + (m_Tint.y - 1.0f) * mix) * dark * m_BrightnessScale;
	float tb = (1.0f + (m_Tint.z - 1.0f) * mix) * dark * m_BrightnessScale;

	LIGHT light{};
	light.Enable = TRUE;
	light.IsSpot = FALSE;
	light.Direction = m_Direction;
	light.Diffuse = XMFLOAT4(m_Diffuse.x * tr, m_Diffuse.y * tg, m_Diffuse.z * tb, 1.0f);
	light.Ambient = XMFLOAT4(m_Ambient.x * tr, m_Ambient.y * tg, m_Ambient.z * tb, 1.0f);
	Renderer::SetLight(light);
}
