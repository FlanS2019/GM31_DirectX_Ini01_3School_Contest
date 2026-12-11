// town.h
// DREADBLADE: 拠点の町のシーン(ストーリー・町・装備成長システム仕様書 4章・12章)。
//   町で準備 → 南の門から出発(戦闘シーン) → 中ボス撃破 → 町へ帰還 → 買い物・装備 → 次のステージ、をくり返す。
//   町の中は安全地帯(敵は出ない)。プレイヤーは歩く・回避だけできる。
#pragma once
#include "Scene.h"

class Town : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};
