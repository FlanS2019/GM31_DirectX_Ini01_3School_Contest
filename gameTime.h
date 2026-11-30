// gameTime.h
// BLOCK BREAKER: ゲーム内時間の管理(ヒットストップ・スローモーション)。
// main.cppは固定60Hzで Manager::Update() を回しているので、実時間のdtは
// 常に 1/60。ゲームプレイ側(Player/Boss/エフェクト)は GameTime::Dt() を
// 使い、ヒットストップ中は時間がほぼ止まる。カメラ揺れやUIなど
// 「止まってほしくないもの」は GameTime::RealDt() を使う。
#pragma once

class GameTime
{
private:
	static float s_TimeScale;
	static float s_HitStopTimer;   // 残りヒットストップ時間(実時間)
	static float s_HitStopScale;   // ヒットストップ中の時間倍率(0に近いほど止まる)
	static float s_SlowTimer;      // 残りスローモーション時間(実時間)
	static float s_SlowScale;
	static float s_TotalGameTime;  // 経過ゲーム時間(スケール込み)

public:
	static void Reset();

	// シーンのUpdate()から1フレームに1回だけ呼ぶ(ポーズ中は呼ばない)。
	static void Update();

	static float RealDt() { return 1.0f / 60.0f; }
	static float Dt() { return (1.0f / 60.0f) * s_TimeScale; }
	static float Scale() { return s_TimeScale; }
	static float Total() { return s_TotalGameTime; }

	// 攻撃が当たった瞬間の「止まり」。より長い/強い要求が来たら上書きする。
	static void HitStop(float seconds, float scale = 0.03f);

	// 必殺技・撃破時などのスローモーション。
	static void SlowMotion(float seconds, float scale);

	static bool IsHitStopping() { return s_HitStopTimer > 0.0f; }
};
