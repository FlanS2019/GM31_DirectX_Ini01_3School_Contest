// arena.h
// BLOCK BREAKER: 戦闘ステージ(仕様書3章)。円形のアリーナ。
//  - 中央: 石畳の主戦闘エリア(半径kPlayRadius以内しか動けない = 見えない壁)
//  - 外周: 低い石の縁 + 松明付きの柱
//  - 背景: 遠くに崖のようなブロックの壁
// 全部 BlockMesh の立方体で描く。
#pragma once

#include "gameObject.h"
#include <vector>

class Arena : public GameObject
{
public:
	static constexpr float kPlayRadius = 13.5f;  // キャラクターが動ける半径
	static constexpr float kRimRadius = 14.6f;   // 石の縁
	static constexpr float kPillarRadius = 18.5f; // 柱の並ぶ半径

	static const int kPillarCount = 10;
	static const int kTorchCount = 6; // 点光源の上限(16)を食いつぶさないよう一部の柱だけ

private:
	struct Tile
	{
		XMFLOAT3 center;
		XMFLOAT3 size;
		XMFLOAT4 color;
	};

	std::vector<Tile> m_Tiles;     // 床・縁・崖などの静的なブロック
	float m_Time = 0.0f;

	void BuildFloor();
	void BuildRim();
	void BuildPillars();
	void BuildBackdrop();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// 円形の見えない壁: posをアリーナの内側に押し戻す(radiusはキャラクターの太さ)
	static void ClampToArena(Vector3& pos, float radius);

	static int GetPillarCount() { return kPillarCount; }
	static void GetPillar(int index, Vector3& outCenter, float& outRadius);
};
