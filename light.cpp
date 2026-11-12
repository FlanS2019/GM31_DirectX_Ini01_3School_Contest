#include "main.h"
#include "light.h"
#include "manager.h"
#include "camera.h"
#include "Input.h"
#include "gameSettings.h"
#include "failureManager.h"
#include <cstdlib>
#include <cmath>

namespace
{
	// Fluorescent flicker timing, in seconds. Deliberately irregular so it
	// doesn't read as a metronome -- real failing tubes don't blink evenly.
	const float kFlickerMinInterval = 0.04f;
	const float kFlickerMaxInterval = 0.35f;

	// A flickering tube never goes fully black (there's still ambient
	// light in the room) -- it just drops to a dim residual glow.
	const float kFlickerDimScale = 0.12f;

	// Debug flashlight-intensity step ('=' / '-'), and how far it can go.
	const float kFlashlightIntensityStep = 0.25f;
	const float kFlashlightIntensityMin = 0.25f;
	const float kFlashlightIntensityMax = 6.0f;

	// STEP24: 「光量を最大にしても暗さの下限を保つ」(追加仕様書15項) --
	// 素の0..1をそのまま明るさに使うとbrightness=1でホラー演出が台無しに
	// なるため、0.7～1.3倍のレンジへ写像する(既定値0.5がちょうど1.0倍=
	// これまで通りの明るさになるよう中央に置いている)。
	const float kBrightnessScaleMin = 0.7f;
	const float kBrightnessScaleMax = 1.3f;

	// STEP02 (懐中電灯バッテリー仕様書 6.3章): 点灯続けた場合の消費速度。
	// 100%から連続点灯で約150秒(2分半)で残量0になる計算。実際のプレイ感
	// を見ながら調整する前提の仮値。
	const float kBatteryDrainPercentPerSecond = 0.7f;

	// STEP01: この残量%以下で低残量パルス(光量低下)を開始する。
	const float kLowBatteryPulseThreshold = 20.0f;
	const float kLowBatteryPulseMin = 0.35f; // パルスの最暗点で元の最大35%まで暗くなる
	const float kLowBatteryPulseSpeed = 6.0f; // rad/秒 (約1Hz弱)

	float RandomRange(float lo, float hi)
	{
		return lo + (hi - lo) * (float(rand()) / float(RAND_MAX));
	}
}

void Light::Init()
{
	// STEP24: 起動時のsettings.iniの値(無ければ既定の0.5)を反映してから
	// 最初のPush()を行う。
	SetBrightness01(GameSettings::GetBrightness());
	Push();
}

void Light::SetBrightness01(float brightness01)
{
	if (brightness01 < 0.0f) brightness01 = 0.0f;
	if (brightness01 > 1.0f) brightness01 = 1.0f;
	m_BrightnessScale = kBrightnessScaleMin + (kBrightnessScaleMax - kBrightnessScaleMin) * brightness01;
}

void Light::Update()
{
	// STEP01～03 (懐中電灯バッテリー): Update()呼び出し間隔に依存しない
	// 実測のdt。m_FlickerActive用のdt計算と同じ考え方(FPS非依存にするため)で、
	// バッテリー消費・低残量パルスの両方で使う。
	DWORD batteryNowMs = timeGetTime();
	float batteryDt = (m_BatteryLastMs == 0) ? (1.0f / 60.0f) : (batteryNowMs - m_BatteryLastMs) / 1000.0f;
	m_BatteryLastMs = batteryNowMs;
	if (batteryDt > 0.25f) batteryDt = 0.25f;

	// SPEC STEP5: "FキーでON/OFF". STEP03: バッテリー切れ後は再点灯できない(仕様書6.1)。
	if (Input::GetKeyTrigger('F') && !m_BatteryDead)
	{
		ToggleFlashlight();
	}

	// Debug: '=' (the unshifted '+' key) / '-' bump the flashlight's
	// brightness up/down at runtime. Not spec'd -- just for seeing what's
	// actually lit while other systems get built; see the note on
	// m_FlashlightIntensityScale in light.h if this becomes permanent.
	if (Input::GetKeyTrigger(VK_OEM_PLUS))
	{
		m_FlashlightIntensityScale += kFlashlightIntensityStep;
		if (m_FlashlightIntensityScale > kFlashlightIntensityMax) m_FlashlightIntensityScale = kFlashlightIntensityMax;
	}
	if (Input::GetKeyTrigger(VK_OEM_MINUS))
	{
		m_FlashlightIntensityScale -= kFlashlightIntensityStep;
		if (m_FlashlightIntensityScale < kFlashlightIntensityMin) m_FlashlightIntensityScale = kFlashlightIntensityMin;
	}

	if (m_FlickerActive)
	{
		// STEP: FPS無制限設定だと、Update()の呼び出し間隔が一定だという
		// 前提の「1/60固定加算」では点滅が速くなってしまう(実測の経過
		// 時間ではなく、Update()が呼ばれた回数で時間を進めてしまうため)。
		// timeGetTime()で実際に経過した時間を測ってm_FlickerTimerを
		// 進めることで、FPS設定に関係なく同じ速さで点滅するようにする。
		DWORD nowMs = timeGetTime();
		float dt = (m_FlickerLastMs == 0) ? (1.0f / 60.0f) : (nowMs - m_FlickerLastMs) / 1000.0f;
		m_FlickerLastMs = nowMs;
		if (dt > 0.25f) dt = 0.25f; // 読み込み等で一時停止した直後の巻き戻し防止

		m_FlickerTimer += dt;

		if (m_FlickerTimer >= m_FlickerNextEventTime)
		{
			m_FlickerTimer = 0.0f;
			m_FlickerNextEventTime = RandomRange(kFlickerMinInterval, kFlickerMaxInterval);
			m_FlickerOn = !m_FlickerOn;
		}
	}
	else
	{
		m_FlickerOn = true;
		m_FlickerLastMs = 0;
	}

	if (m_FlashlightOn)
	{
		UpdateFlashlightAim();

		// STEP02: 点灯中のみ消費する(仕様書6.1)。
		if (!m_BatteryDead && m_BatteryPercent > 0.0f)
		{
			m_BatteryPercent -= kBatteryDrainPercentPerSecond * batteryDt;
			if (m_BatteryPercent <= 0.0f)
			{
				m_BatteryPercent = 0.0f;
				m_BatteryDead = true;
				m_FlashlightOn = false;

				// STEP03: 「永遠の通路」の本実装はSTEP09～11(地下探索)で追加予定。
				// 現時点ではFailureManager側の暫定失敗処理(failureManager.cpp参照)につなぐだけ。
				FailureManager::TriggerFailure("懐中電灯のバッテリーが切れた...");
			}
		}

		// STEP01: 残量が少ない間、光量を滑らかにパルスさせて危機を伝える(仕様書6.1)。
		if (!m_BatteryDead && m_BatteryPercent > 0.0f && m_BatteryPercent <= kLowBatteryPulseThreshold)
		{
			m_LowBatteryPulseTimer += batteryDt;
			float s = 0.5f + 0.5f * sinf(m_LowBatteryPulseTimer * kLowBatteryPulseSpeed);
			m_FlashlightLowBatteryScale = kLowBatteryPulseMin + (1.0f - kLowBatteryPulseMin) * s;
		}
		else
		{
			m_FlashlightLowBatteryScale = 1.0f;
			m_LowBatteryPulseTimer = 0.0f;
		}
	}
	else
	{
		m_FlashlightLowBatteryScale = 1.0f;
		m_LowBatteryPulseTimer = 0.0f;
	}

	Push();
}

void Light::UpdateFlashlightAim()
{
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;

	Vector3 eye = camera->GetPosition();
	Vector3 forward = camera->GetForward();

	Vector3 worldUp(0.0f, 1.0f, 0.0f);
	Vector3 right = Vector3::cross(worldUp, forward);
	right.normalize();

	// Offset the beam's *origin* forward/right/down from the eye so it
	// reads as coming from a hand held out in front and to the side --
	// no flashlight mesh needed for that to work, it's purely where the
	// light itself starts from. Direction still just follows the camera,
	// same as the eye-mounted version would.
	Vector3 origin = eye + forward * 0.35f + right * 0.28f + Vector3(0.0f, -0.28f, 0.0f);

	m_SpotPosition = XMFLOAT4(origin.x, origin.y, origin.z, 1.0f);
	m_SpotDirection = XMFLOAT4(forward.x, forward.y, forward.z, 0.0f);
}

void Light::Push()
{
	LIGHT light{};
	light.Enable = m_Enable;

	if (m_FlashlightOn)
	{
		light.IsSpot = true;
		light.Position = m_SpotPosition;
		light.Direction = m_SpotDirection;
		// STEP24: m_BrightnessScaleは設定画面の「画面の光量」 -- 懐中電灯にも
		// 周囲のAmbientにも同じスケールをかけて一貫させる。
		light.Ambient = XMFLOAT4(m_Ambient.x * m_BrightnessScale, m_Ambient.y * m_BrightnessScale, m_Ambient.z * m_BrightnessScale, m_Ambient.w);
		light.Diffuse = XMFLOAT4(
			m_FlashlightDiffuse.x * m_FlashlightIntensityScale * m_BrightnessScale * m_FlashlightLowBatteryScale,
			m_FlashlightDiffuse.y * m_FlashlightIntensityScale * m_BrightnessScale * m_FlashlightLowBatteryScale,
			m_FlashlightDiffuse.z * m_FlashlightIntensityScale * m_BrightnessScale * m_FlashlightLowBatteryScale,
			1.0f);
		light.SpotParams = XMFLOAT4(m_FlashlightInnerCos, m_FlashlightOuterCos, m_FlashlightRange, 0.0f);
	}
	else
	{
		light.IsSpot = false;
		light.Direction = m_Direction;
		light.Ambient = XMFLOAT4(m_Ambient.x * m_BrightnessScale, m_Ambient.y * m_BrightnessScale, m_Ambient.z * m_BrightnessScale, m_Ambient.w);

		float scale = m_FlickerOn ? 1.0f : kFlickerDimScale;
		light.Diffuse = XMFLOAT4(m_Diffuse.x * scale * m_BrightnessScale, m_Diffuse.y * scale * m_BrightnessScale, m_Diffuse.z * scale * m_BrightnessScale, 1.0f);
	}

	Renderer::SetLight(light);
}

void Light::StopFlicker()
{
	m_FlickerActive = false;
	m_FlickerOn = true;
}

void Light::AddBattery(float percent)
{
	// STEP02: 電池アイテム取得時の回復。m_BatteryDead(0%ラッチ)は仕様書6.1
	// 「残量0%になると...再点灯できない」に従い、ここでは解除しない
	// (0%に達した時点で失敗が確定している前提のため)。
	if (percent <= 0.0f) return;

	m_BatteryPercent += percent;
	if (m_BatteryPercent > 100.0f) m_BatteryPercent = 100.0f;
}