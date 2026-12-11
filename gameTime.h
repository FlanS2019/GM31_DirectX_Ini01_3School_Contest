// gameTime.h
// BLOCK BREAKER: ゲーム内時間の管理(ヒットストップ・スローモーション)。
// main.cppは固定60Hzで Manager::Update() を回しているので、実時間のdtは
// 常に 1/60。ゲームプレイ側(Player/Boss/エフェクト)は GameTime::Dt() を
// 使い、ヒットストップ中は時間がほぼ止まる。カメラ揺れやUIなど
// 「止まってほしくないもの」は GameTime::RealDt() を使う。
// 敵(ボス・雑魚)は GameTime::EnemyDt() を使う。ジャスト回避のスローモーション
// (EnemySlow)中は、敵だけがゆっくりになり、プレイヤーは普通に動ける。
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
	static float s_EnemySlowTimer; // 敵だけのスロー: 残り時間(実時間)
	static float s_EnemySlowScale;
	static float s_EnemyScale;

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

	// 敵だけのスローモーション(ジャスト回避)
	static float EnemyDt() { return Dt() * s_EnemyScale; }
	static void EnemySlow(float seconds, float scale);
	static void CancelEnemySlow() { s_EnemySlowTimer = 0.0f; s_EnemyScale = 1.0f; }
	static bool IsEnemySlowed() { return s_EnemySlowTimer > 0.0f; }
	static float EnemySlowRemaining() { return s_EnemySlowTimer; }
};
