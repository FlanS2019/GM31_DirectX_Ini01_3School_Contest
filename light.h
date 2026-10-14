#pragma once

#include "gameObject.h"
#include "renderer.h"

class Light : public GameObject
{
private:
	bool m_Enable = true;

	XMFLOAT4 m_Direction = XMFLOAT4(0.3f, -1.0f, 0.2f, 0.0f);
	XMFLOAT4 m_Ambient = XMFLOAT4(0.02f, 0.02f, 0.025f, 1.0f);
	XMFLOAT4 m_Diffuse = XMFLOAT4(0.08f, 0.08f, 0.07f, 1.0f);

	bool m_FlickerActive = false;
	bool m_FlickerOn = true;
	float m_FlickerTimer = 0.0f;
	float m_FlickerNextEventTime = 0.0f; // seconds until the next on/off flip

	// FPS無制限時にUpdate()の呼び出し間隔がブレても点滅速度が変わらない
	// よう、1/60固定ではなく実測の経過時間でm_FlickerTimerを進める。
	// 0は「前回時刻未計測」を表す(StartFlicker()直後、または非点滅中)。
	DWORD m_FlickerLastMs = 0;

	bool m_FlashlightOn = false;
	float m_FlashlightRange = 14.0f;
	float m_FlashlightInnerCos = 0.93f; // full brightness inside this cone (~22 deg half-angle)
	float m_FlashlightOuterCos = 0.82f; // fades to 0 by this cone's edge (~35 deg half-angle)
	XMFLOAT4 m_FlashlightDiffuse = XMFLOAT4(1.6f, 1.55f, 1.3f, 1.0f); // slightly warm bulb color
	XMFLOAT4 m_SpotPosition{};  // computed each frame from the camera, see UpdateFlashlightAim()
	XMFLOAT4 m_SpotDirection{};

	float m_FlashlightIntensityScale = 1.0f;

	float m_BrightnessScale = 1.0f;

	void Push(); // uploads the current state to Renderer::SetLight()
	void UpdateFlashlightAim();

public:
	void Init() override;
	void Update() override;

	void StartFlicker() { m_FlickerActive = true; m_FlickerTimer = 0.0f; m_FlickerNextEventTime = 0.0f; m_FlickerLastMs = 0; }
	void StopFlicker();

	void SetEnable(bool enable) { m_Enable = enable; }

	void SetDirection(const XMFLOAT4& direction) { m_Direction = direction; }
	void SetAmbient(const XMFLOAT4& ambient) { m_Ambient = ambient; }
	void SetDiffuse(const XMFLOAT4& diffuse) { m_Diffuse = diffuse; }

	void SetFlashlight(bool on) { m_FlashlightOn = on; }
	void ToggleFlashlight() { m_FlashlightOn = !m_FlashlightOn; }
	bool IsFlashlightOn() const { return m_FlashlightOn; }

	void SetBrightness01(float brightness01);
};