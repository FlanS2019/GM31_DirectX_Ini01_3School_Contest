#pragma once

#include "menuBackgroundScene.h"

// STEP06(仕様書4): 表の「タイトル／開始直後」ステップ。プレイヤーが初めて
// 「廃墟」を確定したときだけ通る(stageSelectMenu.cppのcase 0)。
// IntroText表示後は自動でHowToPlay(操作チュートリアル)へ進む。
class Intro : public MenuBackgroundScene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override {}
	void Draw() override {}
};
