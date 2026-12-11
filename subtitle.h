// subtitle.h
// DREADBLADE: 字幕(オープニング・ステージ間の演出・ラスボス戦の台詞)。
// どこからでも Subtitle::Show() で出せる。表示は1行ずつ(新しい字幕が来たら置き換え)。
// 毎フレーム Subtitle::Update() を1回、HUDの描画中に Subtitle::Draw() を呼ぶ。
//  - speaker を渡すと、字幕の上に小さく話し手の名前(赤橙色)を出す。nullptrならナレーション
#pragma once

class Subtitle
{
private:
	static char s_Text[160];
	static char s_Speaker[48];
	static float s_Timer;
	static float s_Duration;

public:
	static void Show(const char* text, float duration, const char* speaker = nullptr);
	static void Clear();
	static void Update(float dt);
	// centerY: 字幕の中心の高さ(画面座標)
	static void Draw(float centerY);
	static bool IsShowing() { return s_Timer > 0.0f; }
};
