// titleFx.h
// DREADBLADE: タイトル画面の技術演出(GY31 学内コンテスト「就職作品タイトル画面」の規定処理)。
//  1) 布の挙動     : 門に吊るした2枚の垂れ幕。質点とバネ(構造・せん断・曲げ)をVerlet積分で解き、
//                    風(時間で変わる突風)になびく。毎フレーム頂点バッファを書き換えて描画
//  2) パラメトリック曲線: 床の紋章から主人公の剣へ、3次ベジェ曲線+らせんで光の粒が吸い込まれる
//                    (カメラの移動経路もCatmull-Rom曲線: camera.cpp の Showcase)
//  3) モーフィング : 床の光の紋様が「円」と「剣の紋章」の間を頂点補間で変形し続ける
//                    (2つの形を同じ頂点数に再標本化しておき、位置と色を補間)
//  4) ステンシルシャドウ: 主人公とラスボスをシャドウ行列で床へ投影し、ステンシルバッファで
//                    「1ピクセルに1回だけ」影を描く(パーツが重なっても影が二重に濃くならない)
//  ※ パーティクル(火の粉・遠雷)とアルファブレンディング(霧・光)は titleSet.cpp / effectManager.cpp
#pragma once

#include "gameObject.h"
#include <vector>

class TitleFx : public GameObject
{
public:
	// 布(1枚の垂れ幕)
	struct Cloth
	{
		int cols = 0;
		int rows = 0;
		float spacingX = 0.0f;
		float spacingY = 0.0f;
		std::vector<Vector3> pos;
		std::vector<Vector3> prev;
		std::vector<Vector3> pin;   // 上の段の固定位置
		struct Spring { int a; int b; float rest; };
		std::vector<Spring> springs;
	};

private:
	Cloth m_Cloth[2];

	// ベジェ曲線で飛ぶ光の粒
	struct Wisp
	{
		Vector3 p0, p1, p2, p3;  // 3次ベジェの制御点
		float t;                 // 0→1
		float speed;
		float phase;
		float radius;            // らせんの半径
	};
	std::vector<Wisp> m_Wisps;
	float m_WispTimer = 0.0f;

	// モーフィング用の2つの形(同じ頂点数)
	std::vector<Vector3> m_ShapeCircle;
	std::vector<Vector3> m_ShapeSword;

	float m_Time = 0.0f;
	float m_WindBoost = 0.0f; // 覚醒演出の溜め・衝撃で風を強くする(0..1)

	ID3D11Buffer* m_DynamicBuffer = nullptr;
	ID3D11BlendState* m_AdditiveBlend = nullptr;
	ID3D11DepthStencilState* m_ShadowState = nullptr;  // 深度テストあり・書き込みなし・ステンシル=0の所だけ描いて+1
	ID3D11DepthStencilState* m_NoWriteState = nullptr; // 深度テストあり・書き込みなし(加算の光)

	void InitCloth(Cloth& c, const Vector3& topLeft, float width, float length, int cols, int rows);
	void UpdateCloth(Cloth& c, float dt, float windPhase);
	void BuildShapes();
	Vector3 EvalWisp(const Wisp& w, float t) const;

	void BindBuffer(D3D11_PRIMITIVE_TOPOLOGY topology);
	void DrawShadows();
	void DrawCloth(const Cloth& c);
	void DrawMorph();
	void DrawWisps();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetWindBoost(float boost) { m_WindBoost = boost; }
};
