// title.h
// BLOCK BREAKER: タイトル画面(仕様書2.1)。
// 背景には戦闘ステージとプレイヤー・ボスを置き、カメラがゆっくり回る
// (静止画だけの画面にしない)。メニューは titleMenu.cpp。
#pragma once
#include "Scene.h"

class Title : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;
};
