// interior.h
// DREADBLADE: 家の中のシーン(オープンワールド・探索追加仕様書 19章・20章)。
//   町の家(ベンの家・セラの家)の扉から入る。家具を置いた部屋で、棚・宝箱・本などを調べられる。
//   家の中は安全(攻撃はしない)。扉から外へ出ると、その家の前に戻る。
#pragma once
#include "Scene.h"

class Interior : public Scene
{
private:
	static int s_House;   // 0 = ベンの家 / 1 = セラの家 / 2 = 宿屋(交易都市) / 3 = 職人の家(交易都市) / 4 = 森の隠し洞窟

public:
	static void SetHouse(int house) { s_House = house; }

	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};
