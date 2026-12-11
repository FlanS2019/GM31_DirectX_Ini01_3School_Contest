// forest.h
// DREADBLADE: 深い森のシーン(オープンワールド・探索追加仕様書 18章・21章)。
//   町外れの草原の南の入口から入る。木々の間の小道、ゴブリンの野営地、光るキノコをたどった先の隠し空き地。
//   北の入口から草原へ戻れる。入り直すとゴブリンはまた現れる(開けた宝箱は開いたまま)。
#pragma once
#include "Scene.h"

class Forest : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};
