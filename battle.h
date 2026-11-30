// battle.h
// BLOCK BREAKER: 戦闘シーン(仕様書2章の流れ: 戦闘開始→戦闘→撃破演出/敗北)。
// リザルト画面(仕様書20章)はまだ無いので、決着後は簡単な結果表示のあと
// 「もう一度戦う」か「タイトルへ」を選ぶ(仕様書2章: 再戦 / タイトル)。
#pragma once
#include "Scene.h"

class Battle : public Scene
{
public:
	enum class Phase
	{
		Intro,    // 「BATTLE START」表示中(操作不可)
		Fight,    // 戦闘中
		Victory,  // ボス撃破後
		Defeat,   // プレイヤー敗北後
	};

private:
	static Phase s_Phase;
	static float s_PhaseTime;   // 今のフェーズに入ってからの実時間
	static float s_BattleTime;  // 戦闘時間(仕様書20章: リザルト用)

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}

	static void NotifyBossDefeated();
	static void NotifyPlayerDefeated();

	static Phase GetPhase() { return s_Phase; }
	static float GetPhaseTime() { return s_PhaseTime; }
	static float GetBattleTime() { return s_BattleTime; }
	static bool IsFighting() { return s_Phase == Phase::Fight; }

	// 決着後、操作(再戦/タイトル)を受け付けるまでの時間
	static constexpr float kEndInputDelay = 3.0f;
};
