// quest.h
// DREADBLADE: 交易都市の依頼所(追加改修・最終強化指示書 4-3章)。
//   依頼所の受付リナから受ける6つの依頼。状態は Progress の依頼の欄(セーブの予備の場所)に入る。
//     0 討伐   森のゴブリン退治(8体)
//     1 素材   鉄鉱石の納品(5個)
//     2 宝探し 草原に眠る宝(二本の枯れ木の間を掘る)
//     3 手伝い 薬師ノアの薬草集め(霊木の樹皮 3枚)
//     4 時間   森の駆け抜け(北の入口から封印の門まで 35秒以内)
//     5 強敵   ゴブリン王の討伐
//   受ける → 条件を満たす(QuestCleared。納品は持っていれば) → 依頼所で報告して報酬 → 完了(QuestDone)
#pragma once

#include "main.h"

class Quest
{
public:
	enum Id
	{
		GoblinHunt = 0,
		IronDelivery,
		Treasure,
		HerbHelp,
		ForestRun,
		KingHunt,
		Count
	};

	struct Info
	{
		const char* type;       // 「討伐」など(一覧の札)
		const char* name;
		const char* client;     // 依頼主
		const char* desc;       // 依頼の内容(「。」で2～3行に折り返す)
		int runes;              // 報告した時のルーン
		int potions;
		int hiPotions;
		int minStory;           // この物語の段階から受けられる
	};

	// 討伐・時間の目安
	static const int kGoblinGoal = 8;
	static const int kIronGoal = 5;
	static const int kBarkGoal = 3;
	static constexpr float kRunLimit = 35.0f;

	static const Info& Get(int q);
	static bool IsUnlocked(int q);
	static int GetState(int q);
	static void Accept(int q);
	// 報告できるか(納品は素材を持っていれば)
	static bool CanReport(int q);
	// 報告: 報酬を渡して完了にする。渡した物を通知に出す
	static void Report(int q);
	// 進み具合の文(「4/8 体」など)
	static void GetProgressText(int q, char* out, size_t size);
	// 受けている依頼のうち、報告できる物の数(画面の右上に出す)
	static int CountReportable();
	// 受けている依頼の数
	static int CountActive();

	// ---- 進み具合の知らせ ----
	static void OnGoblinKilled(int rank);   // ゴブリンを倒した(討伐の数・ゴブリン王)
	static void OnTreasureFound();          // 宝を掘り当てた

	// ---- 森の駆け抜け(時間の依頼) ----
	enum RunEvent { RunNone = 0, RunStarted, RunCleared, RunFailed };
	static void ResetRun();                 // 場所を移るたびに(森に入り直すとやり直せる)
	static int UpdateRun(float dt, int place, const Vector3& playerPos);
	static bool IsRunning() { return s_RunState == 1; }
	static float GetRunTime() { return s_RunTime; }

private:
	static int s_RunState;   // 0 = 待ち / 1 = 走っている / 2 = この訪問では終わった
	static bool s_RunArmed;  // 森の北の入口に立った(ここから走り出すと計る)
	static float s_RunTime;
};
