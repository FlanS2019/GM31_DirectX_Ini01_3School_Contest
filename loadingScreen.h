// loadingScreen.h
// DREADBLADE: ロード画面。
//   エリアを移る時(町・森・交易都市・ボス戦・つづきから)に、暗転の上へ重ねて出す。
//   - 前のシーンが暗くなるのに合わせて浮かび上がる → 出きったら次のシーンを読み込む(この間は画面が止まって見えても魔法陣の絵のまま)
//   - 読み込みの後も少しだけ見せて、進み具合の帯を最後まで満たしてから、光って消える
//   - 見せている間はゲームを止める(敵や演出の時間が進まない)
//   家の出入りは今まで通りの短い暗転(ロード画面は出さない)。
//   使い方: LoadingScreen::RequestPlace(行き先) などを呼んでから Manager::ChangeScene<T>() する。
//   出す・消すの流れは Manager(manager.cpp)が受け持つ。
#pragma once

class LoadingScreen
{
public:
	enum Theme
	{
		ThemeTown = 0,   // 最後の町: 琥珀の灯
		ThemeForest,     // 深い森: 翠
		ThemeCity,       // 交易都市: 金と青
		ThemeBattle,     // ボス戦: 紅
		ThemeFinal,      // 決戦: 紫と紅
		ThemeVoid,       // 裏ボス・狭間の世界: 青白い光と深い紫
	};

	// 次のシーン切り替えでロード画面を出す(行き先の名前・ひとこと・色)
	static void Request(const char* title, const char* subtitle, int theme);
	static void RequestPlace(int place);          // World::Place の名前で
	static void RequestBattle(bool retry);        // GameFlow の今のステージへ
	static bool IsRequested() { return s_Requested; }
	static void SetQuick(bool quick) { if (s_Requested) s_Quick = quick; }   // 家の出入りなど: 短めに出す
	static void CancelRequest() { s_Requested = false; }

	// ---- Manager から呼ぶ ----
	static void Start();                 // 前のシーンが暗くなりきった
	static void Update(float dt);
	static bool IsActive() { return s_Phase != Phase::None; }
	static bool WantsLoad();             // 次のシーンを読み込んでよい(1回だけ true)
	static void OnLoaded();              // 読み込みが終わった
	static bool BlocksGame();            // ゲーム(シーンと物)を止めておく間 true
	static float GetAlpha(float sceneFadeAlpha);   // 0 = 出ていない / 1 = 画面を覆っている
	static void Draw(float alpha);

private:
	enum class Phase { None, Intro, Loading, Hold, Complete, Reveal };
	static Phase s_Phase;
	static bool s_Requested;
	static float s_Anim;        // 頼まれてからの時間(演出用。前のシーンの暗転中から動く)
	static float s_Time;        // 出きってからの時間
	static float s_PhaseTime;
	static float s_HoldEnd;     // この時間まで見せる
	static float s_CompleteAt;  // 読み込みが済んで光った時刻(s_Anim)
	static int s_Theme;
	static bool s_Quick;
	static int s_Tip;
	static char s_Title[64];
	static char s_Subtitle[96];

	static float GetProgress();
	static void SetPhase(Phase phase) { s_Phase = phase; s_PhaseTime = 0.0f; }
};
