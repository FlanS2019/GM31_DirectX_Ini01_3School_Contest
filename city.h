// city.h
// DREADBLADE: 交易都市リーベルト(追加改修・最終強化指示書 4-2「2つ目の村以降は大きな街」)。
//   草原の東の街道の先にある、最初の町より大きな街。武器商・防具商(ラスボス戦向けの装備)、
//   鍛冶屋(武器を鍛える)、薬屋、宿屋(休んで記録する)がある。町の仕組み(TownMap・TownUI)をそのまま使う。
#pragma once

#include "Scene.h"

class City : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};
