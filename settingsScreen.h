#pragma once

#include "gameObject.h"

class SettingsScreen : public GameObject
{
private:
	bool m_Open = false;
	int m_Selected = 0;

	// STEP-fix(バグ報告4改): 「操作説明を見る」をタイトル専用のシーン遷移
	// ではなく、この設定画面の上に説明文を重ねて出すだけの簡易オーバー
	// レイにした(ゲーム中にシーンを切り替えるとプレイ状態が壊れるため)。
	// これでタイトル/ポーズ中どちらからでも同じ方法で見返せる。
	bool m_ShowingHowToPlay = false;

public:
	void Init() override {}
	void Uninit() override {}
	void Update() override;
	void Draw() override {} 

	bool UpdatesWhilePaused() const override { return true; }

	void Open() { m_Open = true; m_Selected = 0; m_ShowingHowToPlay = false; }
	void Close() { m_Open = false; }
	bool IsOpen() const { return m_Open; }

	void DrawUI();
	void DrawHowToPlayOverlay();
};
