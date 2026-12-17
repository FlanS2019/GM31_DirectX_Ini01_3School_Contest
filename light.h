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

	// BLOCK BREAKER: 画面の雰囲気(暗さ+色味)。フェーズ2(仕様書15章「画面が暗くなる」)と
	// 必殺技中に使う。base=ずっと続く雰囲気、override=一時的な上書き(必殺技など)
	float m_BaseMood = 0.0f;
	XMFLOAT3 m_BaseTint{ 1.0f, 1.0f, 1.0f };
	bool m_OverrideActive = false;
	float m_OverrideMood = 0.0f;
	XMFLOAT3 m_OverrideTint{ 1.0f, 1.0f, 1.0f };
	float m_Mood = 0.0f;
	XMFLOAT3 m_Tint{ 1.0f, 1.0f, 1.0f };

	// DREADBLADE: 一瞬だけ明るくする(タイトル画面の遠雷)
	float m_FlashBoost = 0.0f;
	float m_FlashDecay = 4.0f;
	XMFLOAT3 m_FlashColor{ 1.0f, 1.0f, 1.0f };

	void Push();

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override {}

	bool IsCullable() const override { return false; }
	bool UpdatesWhilePaused() const override { return true; } // ポーズ中に光量を変えても即反映

	void SetDirection(const XMFLOAT4& direction) { m_Direction = direction; }
	XMFLOAT4 GetDirection() const { return m_Direction; }
	void SetDiffuse(const XMFLOAT4& diffuse) { m_Diffuse = diffuse; }
	void SetAmbient(const XMFLOAT4& ambient) { m_Ambient = ambient; }
	XMFLOAT4 GetDiffuse() const { return m_Diffuse; }   // 昼と夜(DayNight)が、シーンの元の色を覚えるのに使う
	XMFLOAT4 GetAmbient() const { return m_Ambient; }

	void SetBrightness01(float brightness01);

	// darkness: 0=通常, 1=かなり暗い。tint: 光の色(1,1,1で変化なし)
	void SetBaseMood(float darkness, const XMFLOAT3& tint) { m_BaseMood = darkness; m_BaseTint = tint; }
	void SetOverrideMood(bool active, float darkness = 0.0f, const XMFLOAT3& tint = XMFLOAT3(1.0f, 1.0f, 1.0f))
	{
		m_OverrideActive = active; m_OverrideMood = darkness; m_OverrideTint = tint;
	}
	// 雰囲気をなめらかに変えず、すぐ目標の値にする(シーン開始時)
	void SnapMood()
	{
		m_Mood = m_OverrideActive ? m_OverrideMood : m_BaseMood;
		m_Tint = m_OverrideActive ? m_OverrideTint : m_BaseTint;
	}
	// 一瞬だけ明るくして、duration秒かけて元に戻す(稲妻・遠雷)
	void Flash(float amount, float duration, const XMFLOAT3& color = XMFLOAT3(1.0f, 1.0f, 1.0f))
	{
		m_FlashBoost = amount; m_FlashDecay = (duration > 0.01f) ? amount / duration : 100.0f; m_FlashColor = color;
	}
};
