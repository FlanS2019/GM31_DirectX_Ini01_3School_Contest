// light.h
// BLOCK BREAKER: シーン全体の平行光源(月明かり)+環境光。
// 旧作(廃墟)の懐中電灯・バッテリー処理はすべて削除し、シンプルな
// ディレクショナルライトだけにした。設定画面の「画面の光量」は
// gameSettings.cpp から SetBrightness01() で反映される。
#pragma once

#include "gameObject.h"
#include "renderer.h"

class Light : public GameObject
{
private:
	XMFLOAT4 m_Direction = XMFLOAT4(0.40f, -1.0f, 0.30f, 0.0f);
	XMFLOAT4 m_Diffuse = XMFLOAT4(0.80f, 0.82f, 0.95f, 1.0f);
	XMFLOAT4 m_Ambient = XMFLOAT4(0.36f, 0.36f, 0.42f, 1.0f);

	float m_BrightnessScale = 1.0f;

	void Push();

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override {}

	bool IsCullable() const override { return false; }
	bool UpdatesWhilePaused() const override { return true; } // ポーズ中に光量を変えても即反映

	void SetDirection(const XMFLOAT4& direction) { m_Direction = direction; }
	void SetDiffuse(const XMFLOAT4& diffuse) { m_Diffuse = diffuse; }
	void SetAmbient(const XMFLOAT4& ambient) { m_Ambient = ambient; }

	void SetBrightness01(float brightness01);
};
