#pragma once

// STEP25: 既存result.cpp(「背景画像+Enterでタイトルへ」だけの状態)を
// 拡張する要望に対応 -- 「生還までの時間」「見つけた鍵の数」をリザルト
// 画面に出す。
//
// Resultシーンに切り替わる瞬間、Manager::Update()のシーン切り替え処理が
// g_GameObjectを丸ごと破棄する(pauseMenu.h/settingsScreen.h等で説明済みの
// 制約と同じ)ため、Game中のPlayer/Key等のGameObjectにこれらの値を持たせて
// おくとResultからは読めなくなる。そのためGameSettingsと同じ「GameObject
// ではない静的クラス」に持たせ、ゲーム中に逐次記録しておいたものを
// Result::Init()側からそのまま読みに行く、という設計にしてある。
class GameStats
{
public:
	// Game::Init()の先頭(Map/Key生成より前)で呼ぶ。前回プレイの値が
	// 残らないようにするためのリセット。
	static void Reset();

	// Game::Update()から毎フレーム呼ぶ想定。「生還までの時間」に一時停止中の
	// 時間を含めたくないため、呼び出し側でManager::IsPaused()を見てから
	// 呼ぶこと(ポーズ中は呼ばない)。
	static void Tick();

	// Key::Init()から呼ぶ。マップに配置された鍵の総数を数えるだけ。
	static void NotifyKeySpawned();

	// Key::Update()の取得判定成立時に呼ぶ。Door::Interact()で鍵を消費して
	// (Player::RemoveKey())も、この「これまでに見つけた数」は減らない --
	// Player側のビットマスクとは別に持っているのはこのため。
	static void NotifyKeyCollected();

	static float GetElapsedSeconds();
	static int GetKeysCollected();
	static int GetTotalKeys();

	// STEP-Result(リザルト画面仕様書 STEP01): Item::Init()/Interact()から呼ぶ、
	// 「取得アイテム」用。Key(鍵)とは別カウント -- 鍵は従来通りNotifyKeySpawned/
	// NotifyKeyCollectedのまま、ItemはIDの指す物資(写真・手紙・金属部品)用。
	static void NotifyItemSpawned();
	static void NotifyItemCollected();
	static int GetItemsCollected();
	static int GetTotalItems();

	// 「恐怖イベント」の発生回数。Horror::TriggerJumpScare()/グリッチ開始/
	// 停電演出の発火、それぞれ実際に発生した瞬間にHorror側から呼ぶ。
	static void NotifyFearEvent();
	static int GetFearEventCount();

	// 「懐中電灯残量」。LightはResultシーンに切り替わると(他のGameObjectと
	// 同じく)破棄されるため、結果確定の瞬間(脱出成功/失敗確定)に呼び出し側が
	// 一度だけ記録する。
	static void RecordFinalBatteryPercent(float percent);
	static float GetFinalBatteryPercent();

	// 「最終地点」。結果確定した呼び出し元から短い表示名を渡す。
	static void SetFinalLocation(const char* location);
	static const char* GetFinalLocation();

	// 「探索率」(簡易近似値)。マップ側が自分のオープンセル総数を一度だけ
	// 渡し(SetExplorationTotalCells)、プレイヤーが足を踏み入れたセルを
	// NotifyGridCellVisited()で都度報告する(重複はここで弾く)。
	static void SetExplorationTotalCells(int totalOpenCells);
	static void NotifyGridCellVisited(int cellIndex);
	static float GetExplorationRate(); // 0..100、集計対象が無ければ0

	// 成功/失敗の種別。Result側がこれを見て見出し・表示項目を切り替える。
	static void SetOutcomeFailed(bool failed, const char* reason);
	static bool IsOutcomeFailed();
	static const char* GetFailureReason();
};
