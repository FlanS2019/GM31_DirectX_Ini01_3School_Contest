#pragma once

#include "gameObject.h"

class PauseMenu : public GameObject
{
public:
	enum class State
	{
		Closed,       // 非表示、ゲーム通常進行中
		Root,         // 4つのボタン
		ConfirmTitle, // 「タイトルへ戻る」の確認
		ConfirmQuit,  // 「ゲーム終了」の確認
		AutoSave,     // 自動セーブしたことを少し見せてから、タイトルへ / 終了
	};

private:
	State m_State = State::Closed;
	int m_Selected = 0;
	static bool s_Blocked; // DREADBLADE: 町の会話・店の間はEscで開かない(店を閉じるEscと重なるため)

	float m_SaveTimer = 0.0f;
	bool m_SaveQuit = false;     // true = ゲーム終了 / false = タイトルへ
	int m_SaveResult = 0;        // 1 = 記録した / 2 = 失敗

	void Open();
	void Close();
	void DoExit();

public:
	void Init() override {}
	void Uninit() override {}
	void Update() override;
	void Draw() override {}

	bool UpdatesWhilePaused() const override { return true; }

	bool IsOpen() const { return m_State != State::Closed; }
	bool IsAutoSaving() const { return m_State == State::AutoSave; }
	// タイトルへ戻る・ゲーム終了の直前に呼ぶ: 選んでいるスロットへ自動で記録して、
	// 「自動セーブしました」を少し見せてから実行する(スロットが無い時はすぐ実行)
	void StartAutoSaveExit(bool quit);
	static void SetBlocked(bool blocked) { s_Blocked = blocked; }

	void DrawUI();
};
