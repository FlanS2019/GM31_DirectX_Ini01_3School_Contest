// opening.h
// DREADBLADE: オープニング(起動ロゴ → オープニング → タイトル)。
// ゲーム内のブロックキャラ・闘技場・演出をそのまま使った、セリフなしの約22秒のカットシーン。
//
//  カット1 (0.0～4.0)  遠景: 霧の中の崩れた闘技場。遠雷が奥の巨大な門を一瞬照らす
//  カット2 (4.0～8.0)  祭壇の上でうなだれて眠る黒鉄の騎士。心音 → 目に赤い火がともる
//  カット3 (8.0～12.0) 主人公の足元を追う → 背後から、大剣を担いで祭壇へ歩く姿
//  カット4 (12.0～15.0) 主人公の正面。立ち止まり、肩の大剣を振り下ろして構える(刃がきらめく)
//  カット5 (15.0～18.5) 騎士が剣を地面から引き抜き、天を仰いで咆哮(衝撃波・画面振動)
//  カット6 (18.5～21.4) 刃の寄り → 騎士の目の寄り → 引きの画で両者が駆け出し、剣が激突
//  → 白い閃光 → 暗転 → タイトル画面(ロゴが暗闇から浮かび上がる演出へそのままつながる)
//
// 各カットには物語(「封印剣を取り戻せ」)の短い字幕が入る。
// Enter・Space・Esc・クリックでいつでもスキップできる。
// 戦闘のAIや当たり判定は動かさず、OpeningDirectorがカメラと役者(Player/Boss)を秒単位で動かす。
#pragma once
#include "Scene.h"
#include "gameObject.h"

class Opening : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};

// オープニングの「監督」: タイムラインに沿ってカメラ・役者・演出・効果音を動かし、
// 画面の上下の黒帯・暗転・閃光・スキップ表示を描く
class OpeningDirector : public GameObject
{
private:
	float m_Time = 0.0f;       // タイムライン(ゲーム時間: 激突のヒットストップで止まる)
	float m_RealTime = 0.0f;   // 実時間(スキップ表示など)
	float m_WhiteTimer = 0.0f; // 激突の白い閃光(実時間)
	int m_LastStep = 0;
	int m_NextLine = 0;        // 次に出す字幕
	bool m_Skipped = false;
	bool m_Finished = false;

	// 一度だけ起こすイベント
	enum Event
	{
		EvLightning1 = 0,
		EvLightning2,
		EvHeartbeat,
		EvAwaken,
		EvStepsStart,
		EvStepsStop,
		EvDraw,
		EvGlint,
		EvPullOut,
		EvRoar,
		EvBladeShine,
		EvEyeFlare,
		EvCharge,
		EvClash,
		EvCount
	};
	bool m_Done[EvCount] = {};

	class Audio* m_Heartbeat = nullptr;
	class Audio* m_LowAccent = nullptr;
	class Audio* m_Steps = nullptr;
	class Audio* m_Bgm = nullptr;

	class Audio* LoadSound(const char* path, float volume, bool bgm);
	bool Once(Event e, float time);
	void Finish(float fadeTime);

	void UpdateActors(float dt);
	void UpdateCamera();
	void UpdateEvents();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }
};
