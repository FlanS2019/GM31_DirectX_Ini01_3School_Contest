// titleMenu.h
// DREADBLADE: タイトル画面のロゴとメニュー(タイトル画面・ロゴ演出仕様書 3章・6章・8章)。
//  - 左上: ブロックで組んだ立体ロゴ(titleLogo.cpp)の下に「OATH OF RUIN」
//  - 左下: はじめる / 設定 / 終了(明朝体。選択中は明るくなり、左に赤い細い線)
//  - メニュー以外をクリック: 覚醒の一閃(titleAwaken.cpp)。その間はメニューを隠して上下に黒帯
//  - 初回: ブロックが落ちてきてロゴが組み上がり、金属音 → サブタイトル → メニューが順に出る
//          (Enter・Space・クリックで飛ばせる)。タイトルへ戻ってきた時は即時表示
//  - GAME START: メニューを消し、重い打撃音と暗転を挟んで戦闘へ
#pragma once

#include "gameObject.h"
#include "save.h"

class TitleMenu : public GameObject
{
public:
	enum class State
	{
		Root,
		ConfirmQuit,
		Slots,        // はじめる: 3つのスロットから選ぶ
		SlotAction,   // データのあるスロット: 続きから / 最初から / 削除 / 戻る
		SlotConfirm,  // 最初から(上書き)・削除の確認(いいえ / はい)
	};

private:
	State m_State = State::Root;
	int m_Selected = 0;
	float m_Time = 0.0f;        // 演出用の経過時間(実時間)
	bool m_HitDone = false;     // ロゴの金属音・閃光を出したか
	bool m_ScrapeDone = false;
	float m_ShineStart = -100.0f; // 光の帯が走り始めた時刻
	float m_NextShine = 0.0f;
	float m_FlashTimer = 0.0f;  // 画面の白い閃光

	bool m_Starting = false;    // GAME STARTの決定演出中
	float m_StartTimer = 0.0f;
	bool m_SceneRequested = false;

	static bool s_IntroPlayed;  // ロゴ演出は起動して最初の1回だけフルで見せる

	// セーブスロット(追加改修・最終強化指示書 10章)
	int m_Slot = 0;                         // 操作しているスロット
	int m_ConfirmKind = 0;                  // 0 = 最初から(上書き) / 1 = 削除
	SaveSystem::SlotInfo m_Info[SaveSystem::kSlotCount];
	const char* m_SlotMessage = nullptr;
	float m_SlotMessageTimer = 0.0f;
	int m_SlotMouseX = -1;
	int m_SlotMouseY = -1;
	void RefreshSlots();
	int SlotRowCount() const;
	bool HitSlotRow(int mx, int my, int row) const;
	const char* SlotActionLabel(int row) const;
	void UpdateSlots();
	void DrawSlots(float alpha);

	// 放置すると、オープニングを流してからタイトルの最初(ロゴ演出)へ戻る(タイトル画面のループ)
	float m_IdleTimer = 0.0f;
	int m_LastMouseX = -1;
	int m_LastMouseY = -1;
	bool m_AttractRequested = false;
	bool AnyInput();

	void PlayMoveSound();
	void PlayConfirmSound();
	void StartGame(bool loaded);
	void SkipIntro();

	void DrawBackdrop(float alpha);
	void DrawLogo(float uiAlpha);
	void DrawMenu(float uiAlpha);
	void DrawCinematic();
	bool HitAnyRow(int mx, int my) const;

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// ロゴ(titleLogo.cpp)が同じ時間軸で動くための窓口
	float GetTime() const { return m_Time; }
	float GetShineStart() const { return m_ShineStart; }
	bool IsStarting() const { return m_Starting; }
	float GetStartTimer() const { return m_StartTimer; }

	// 次にタイトルへ来た時、ロゴ演出を最初から流す(オープニングから戻る時に呼ぶ)
	static void ResetIntro() { s_IntroPlayed = false; }
};
