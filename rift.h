// rift.h
// DREADBLADE: 別の世界「狭間の世界」(追加改修・最終強化指示書 9章)。
//   裏ボス「虚無の剣聖」を倒して「虚ろの鍵」を得ると、森の古い祭壇の奥に扉が開く。
//   - 星の海に浮かぶいくつかの浮島を、光る結晶の橋でつないだ小さな世界(配置は model\layout\rift.txt)
//   - 影のゴブリン(ふつうより強い)・三つの「記憶の結晶」・星の祭壇(限定の防具「星霜の外套」)・石板の物語
//   - 空はドームではなく、星・星雲・黒い渦(RiftSky)。浮島の外へは落ちない(縁に見えない壁)
//   浮島を足したり、結晶や敵を増やすのは配置ファイル(tools/rift33.py)だけで広げられる。
#pragma once
#include "Scene.h"
#include "gameObject.h"

class Rift : public Scene
{
public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {}
};

// 狭間の世界の空(星・星雲・黒い渦と光の円盤)。一番奥に描く
class RiftSky : public GameObject
{
private:
	float m_Time = 0.0f;
public:
	void Init() override;
	void Uninit() override;
	void Update() override { m_Time += 1.0f / 60.0f; }
	void Draw() override;
	bool IsCullable() const override { return false; }
};
