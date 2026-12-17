// battle.h
// BLOCK BREAKER / DREADBLADE: 戦闘シーン。GameFlowのステージに合わせて中身を変える。
//
//  エリア1・2(崩れた闘技場 / 古代鍛冶場):
//    導入演出(字幕・エリア名) → BATTLE START → 通常敵のウェーブ(2回)
//    → 中ボス登場(空から落ちてくる・名前・ひとこと) → 中ボス戦
//    → 撃破 → クリア演出(門が開く / 紋章が浮かぶ・字幕) → AREA CLEAR → 次のエリアへ
//  最終エリア(封印の間): 導入演出(ラスボス前: 騎士が目を覚まし剣を構える・台詞)
//    → BATTLE START → ラスボス戦 → 撃破(台詞・ナレーション) → リザルト(合計記録・評価)
//
// 演出はEnter・Space・クリックで飛ばせる。2回目以降(再挑戦)は導入演出を短縮する。
// 決着後のメニューは選択式(画面のどこをクリックしても決定、にはしない):
//   W/S・↑↓・マウスで選んで、Enterかボタンのクリックで決定。
//   連打の誤操作を防ぐため、Spaceでは決定せず、マウスは一度動かしてからでないと反応しない。
#pragma once
#include "main.h"
#include "Scene.h"
#include "vector3.h"

class Battle : public Scene
{
public:
	enum class Phase
	{
		Intro,      // 導入演出 → 「BATTLE START」(操作不可)
		Fight,      // 戦闘中(ウェーブ・ボス戦)
		BossIntro,  // 中ボスの登場演出(操作不可)
		AreaClear,  // 中ボス撃破後のクリア演出 → 次のエリアへ
		Victory,    // ラスボス撃破後 → リザルト
		Defeat,     // プレイヤー敗北後
	};

	// 決着後のメニューの種類
	enum class EndMenu
	{
		Defeat,     // もう一度戦う / タイトルへ戻る / ゲームを終了
		Victory,    // 最初から遊ぶ / タイトルへ戻る / ゲームを終了
		AreaClear,  // 次のエリアへ / タイトルへ戻る / ゲームを終了
	};

private:
	static Phase s_Phase;
	static float s_PhaseTime;   // 今のフェーズに入ってからの実時間
	static float s_BattleTime;  // 戦闘時間(リザルト用)
	static int s_Stage;         // GameFlow::Stage

	// 導入演出
	static float s_IntroEventEnd;   // 演出部分の長さ(この後に「BATTLE START」)
	static bool s_ShortIntro;       // 再挑戦などで短縮版
	static bool s_IntroEventDone;
	static int s_LineIndex;         // 次に出す字幕
	static int s_CueIndex;          // 次に起こす出来事

	// ウェーブ・中ボス
	static int s_Wave;              // 出したウェーブの数
	static float s_WaveDelay;       // 次のウェーブまでの待ち(負数=待っていない)
	static bool s_BossLanded;
	static bool s_ShortBossIntro;

	// 決着後のメニュー
	static bool s_EndMenuOpen;
	static bool s_EndConfirmQuit;
	static int s_EndSelected;
	static int s_EndMouseStartX;
	static int s_EndMouseStartY;
	static bool s_EndMouseMoved;
	static EndMenu s_EndMenu;

	// 裏ボス戦(森の古い祭壇から)。ストーリーのステージとは別に戦う
	static bool s_SecretRequest;    // 次の戦闘を裏ボス戦にする(SetSecret)
	static bool s_Secret;           // 今の戦闘が裏ボス戦
	static bool s_SecretIntroSeen;

	static void ChangePhase(Phase phase);
	static void UpdateIntro();
	static void UpdateWaves();
	static void UpdateBossIntro();
	static void UpdateAreaClear();
	static void UpdateEnding();
	static void FinishIntroEvent();
	static void StartFight();
	static void StartBossIntro();
	static void SpawnWave(int wave);
	static void OpenEndMenu(EndMenu menu);
	static void UpdateEndMenu();
	static void SetEventCamera(const Vector3& position, const Vector3& target, float fov);
	static bool SkipPressed();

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
	static int GetStage() { return s_Stage; }

	// 導入: 演出部分が終わってからの時間(負数=まだ演出中)。「BATTLE START」の表示に使う
	static float GetBattleStartTime() { return s_PhaseTime - s_IntroEventEnd; }
	static float GetIntroEventEnd() { return s_IntroEventEnd; }
	static bool IsShortIntro() { return s_ShortIntro; }
	static bool IsShortBossIntro() { return s_ShortBossIntro; }

	// ウェーブ(エリア1・2)
	static int GetWave() { return s_Wave; }
	static int GetWaveCount();
	static bool HasWaves() { return s_Stage != 2 && !s_Secret; }

	// 裏ボス戦: ChangeScene<Battle>() の前に SetSecret(true)
	static void SetSecret(bool secret) { s_SecretRequest = secret; }
	static bool IsSecret() { return s_Secret; }
	// 画面に出すエリアの名前(裏ボス戦は専用)
	static const char* GetAreaLabelText();
	static const char* GetAreaNameText();
	static const char* GetObjectiveText();

	// 「BATTLE START」が出ている時間
	static constexpr float kBattleStartDuration = 1.6f;
	// 決着後、操作を受け付けるまでの時間
	static constexpr float kEndInputDelay = 3.0f;
	static constexpr float kVictoryResultTime = 6.6f;  // ラスボス撃破後、リザルトを出す時間
	static constexpr float kAreaClearTextTime = 7.0f;  // 中ボス撃破後、「AREA CLEAR」を出す時間

	// 決着後のメニュー(BattleHudの描画とマウス判定で同じ値を使う)
	static constexpr float kEndMenuY = SCREEN_HEIGHT * 0.5f + 130.0f; // 1行目の上端
	static constexpr float kEndRowH = 62.0f;
	static constexpr float kEndHalfWidth = 230.0f;

	static bool IsEndMenuOpen() { return s_EndMenuOpen; }
	static bool IsEndConfirmQuit() { return s_EndConfirmQuit; }
	static int GetEndSelected() { return s_EndSelected; }
	static const char* GetEndLabel(int index);
	// row番目の行の上端(確認中は1行目に質問文が入るので、選択肢は1行下から)
	static float GetEndRowY(int row) { return kEndMenuY + kEndRowH * (float)row; }
};
