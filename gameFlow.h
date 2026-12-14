// gameFlow.h
// DREADBLADE: ゲーム全体の進行(ストーリー・町・装備成長システム仕様書 3章)。
//   町(拠点) → STAGE1: 崩れた採掘場 (石の兵 → 中ボス1「守門兵」)
//          → STAGE2: 古代遺跡の神殿 (神殿の兵 → 中ボス2「双刃の執行者」)
//          → (STAGE3: 黒鉄の砦 は次の段階で追加)
//          → FINAL : 封印の間     (既存のラスボス戦「黒鉄の騎士」)
//   各ステージの後は町へ戻り、買い物・装備を整えてから次へ出発する。
// 戦闘シーン(Battle)は GameFlow::GetStage() を見て、ステージごとの背景・敵・演出を用意する。
// 各ステージの開始時にプレイヤーのHPは全回復(最小構成)。リザルト用の記録はステージをまたいで合計する。
#pragma once

class GameFlow
{
public:
	enum Stage
	{
		Area1 = 0,
		Area2,
		Final,
		StageCount
	};

	struct Record
	{
		float time = 0.0f;
		float damageDealt = 0.0f;
		float damageTaken = 0.0f;
		int maxCombo = 0;
		int parries = 0;
		int dodges = 0;
	};

private:
	static int s_Stage;
	static bool s_IntroSeen[StageCount];   // 一度見たステージ導入演出は再挑戦時に短縮する
	static bool s_BossIntroSeen[StageCount];
	static Record s_Total;                 // クリアしたステージの合計

public:
	// GAME START: エリア1から
	static void StartNewGame();
	static int GetStage() { return s_Stage; }
	static bool IsFinal() { return s_Stage == Final; }
	// ステージをクリアした(記録を合計に足して、次のステージへ)
	static void ClearStage(const Record& record);

	static bool IsIntroSeen(int stage) { return stage >= 0 && stage < StageCount && s_IntroSeen[stage]; }
	static void MarkIntroSeen(int stage) { if (stage >= 0 && stage < StageCount) s_IntroSeen[stage] = true; }
	static bool IsBossIntroSeen(int stage) { return stage >= 0 && stage < StageCount && s_BossIntroSeen[stage]; }
	static void MarkBossIntroSeen(int stage) { if (stage >= 0 && stage < StageCount) s_BossIntroSeen[stage] = true; }

	static const Record& GetTotal() { return s_Total; }

	// セーブ・ロード用 / デバッグのステージ選択用
	struct Snapshot
	{
		int stage;
		bool introSeen[8];
		bool bossIntroSeen[8];
		Record total;
	};
	static void Export(Snapshot& out);
	static void Import(const Snapshot& in);
	static void DebugSetStage(int stage) { s_Stage = (stage < Area1) ? Area1 : (stage > Final ? Final : stage); }

	static const char* GetAreaLabel(int stage);   // 「AREA 1」など
	static const char* GetAreaName(int stage);    // 「崩れた闘技場」など
	static const char* GetObjective(int stage);   // 「敵をすべて倒せ」など

	// 総合評価(S/A/B/C)。合計の記録から計算する
	static const char* CalcRank(const Record& total);
};
