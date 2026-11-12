#pragma once

// STEP03 (懐中電灯バッテリー仕様書 11章): バッテリー切れ等、
// 各種の失敗原因が共通で呼ぶ入り口。
//
// 本来の仕様(永遠の通路への遷移、RespawnManagerへの引き渡し等)は
// 地下探索本体(STEP09～11)と一緒に後述で実装予定。現時点(STEP01～03の
// バッテリー実装)では、「失敗したことを画面ではっきり示してから
// タイトルへ戻す」という最小限の暫定処理にとどめてある。
// 呼び出し側(Lightのバッテリー切れ等)のインターフェースは本実装後も
// 変えずに済むようにしてある(TriggerFailure()を呼ぶだけ)。
class FailureManager
{
public:
	// Game::Init()の先頭(GameStats::Reset()と同じ位置)で呼ぶ。
	// 前回プレイの状態を残さないためのリセット。
	static void Reset();

	// 失敗処理の入り口。reasonは画面下部に短く表示する補足テキスト
	// (nullptr可)。すでに作動中なら何もしない(二重発火防止)。
	static void TriggerFailure(const char* reason);

	// Game::Update()から毎フレーム呼ぶ。ポーズ中は呼ばないこと
	// (Manager::IsPaused()で囲む)。
	static void Update();

	// Interact::Draw()のHud::Begin()/End()内から呼ぶ。
	static void Draw();

	static bool IsActive() { return s_Active; }

private:
	static bool s_Active;
	static bool s_FadeStarted;
	static float s_Timer;
	static char s_Reason[128];
};
