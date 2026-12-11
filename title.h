// title.h
// DREADBLADE: OATH OF RUIN のタイトル画面(タイトル画面・ロゴ演出仕様書)。
// コンセプトは「決戦の直前」。手前に剣を持ったプレイヤー、奥の祭壇にラスボス。
//  - 3D背景: 闘技場(Arena) + タイトル専用の門・祭壇・紋章・火の粉・霧・遠雷(TitleSet)
//  - カメラ: 低い目線の決めの構図から、左右にゆっくりスライド(Camera::Mode::Showcase)
//  - UI: 左上にロゴ、左下にメニュー(TitleMenu)
// 戦闘のAI・当たり判定は動かさない(プレイヤーもボスも待機モーションだけ)。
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
