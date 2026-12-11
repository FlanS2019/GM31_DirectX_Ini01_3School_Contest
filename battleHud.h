// battleHud.h
// BLOCK BREAKER: 戦闘中のUI(仕様書17章の最小構成)。
//  - 画面上: ボス名・HP・体勢崩し(BREAK)ゲージ
//  - 画面左下: プレイヤーHP・回避の残り回数・武器名
//  - 画面右: コンボ数(仕様書17.3)
//  - 中央: 「PARRY!」「回避成功」などの通知(仕様書17.3)
//  - ダメージ数値(EffectManagerが位置を管理、ここで画面に投影して描く)
//  - 「BATTLE START」「VICTORY」「DEFEAT」の表示、ポーズメニュー/設定画面、フェード
// 本格的なUI(スキルゲージ・必殺技表示など)は STEP10 で作り込む。
// 追加: 雑魚敵の頭上HPバー、フェーズ2のボス再生表示(「再生中 +N/秒」・緑の「+N」)
#pragma once

#include "gameObject.h"

class BattleHud : public GameObject
{
private:
	float m_BossHpShown = 1.0f;     // 白く遅れて減るHPバー(割合)
	float m_PlayerHpShown = 1.0f;
	int m_LastCombo = 0;
	float m_ComboPop = 0.0f;        // コンボ数が増えた瞬間に大きくなる演出
	float m_BreakFlash = 0.0f;
	bool m_WasBroken = false;
	float m_Time = 0.0f;

	// どこからでも呼べる通知・画面フラッシュ(1つのシーンにBattleHudは1つだけなのでstatic)
	static char s_NoticeText[64];
	static float s_NoticeTimer;
	static float s_NoticeDuration;
	static float s_FlashColor[4];
	static float s_FlashTimer;
	static float s_FlashDuration;

	void DrawBossGauge();
	void DrawPlayerGauge();
	void DrawCombo();
	void DrawDamageNumbers();
	void DrawMinionBars();
	void DrawWaveInfo();
	void DrawEndMenu(float alpha);
	bool IsEventView() const;   // 演出中(上下の黒帯を出す)か
	void DrawNotice();
	void DrawPhaseText();

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }
	bool UpdatesWhilePaused() const override { return false; }

	static void ShowNotice(const char* text, float duration);
	static void FlashScreen(float r, float g, float b, float alpha);
};
