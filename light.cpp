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
	LIGHT light{};
	light.Enable = TRUE;
	light.IsSpot = FALSE;
	light.Direction = m_Direction;
	light.Diffuse = XMFLOAT4(m_Diffuse.x * m_BrightnessScale, m_Diffuse.y * m_BrightnessScale, m_Diffuse.z * m_BrightnessScale, 1.0f);
	light.Ambient = XMFLOAT4(m_Ambient.x * m_BrightnessScale, m_Ambient.y * m_BrightnessScale, m_Ambient.z * m_BrightnessScale, 1.0f);
	Renderer::SetLight(light);
}
