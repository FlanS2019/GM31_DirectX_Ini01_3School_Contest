#pragma once
#include "gameObject.h"

// STEP06(仕様書4): 表の「タイトル／開始直後」行。世界観や目的を説明する
// 断片的な文を、暗い画面に数行ずつ表示する(読み飛び可能)。
// Introシーン(intro.h/.cpp)の中でだけ使う。終了時(全文読了/ESCスキップ
// どちらでも)は常にHowToPlayへ進み、操作チュートリアル自体は必ず見せる。
class IntroText : public GameObject
{
private:
	int m_LineIndex = 0;
	float m_LineTimer = 0.0f; // この行のフェードイン経過時間

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override;
};
