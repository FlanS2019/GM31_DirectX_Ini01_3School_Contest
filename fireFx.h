// fireFx.h
// DREADBLADE: 炎・火の粉・水しぶきなどの光の粒(カメラの方を向く板を加算合成で重ねる)。
//   松明・かがり火・街灯・炉の火は、ブロックではなくこれで描く。
//   粒の位置は時間から計算するだけ(覚えておく状態が無い)ので、呼ぶ側は Add を並べるだけでいい。
//     FireFx::Begin();
//     FireFx::AddFlame(位置, 大きさ, 時間, 番号);
//     FireFx::End();   ← ここでまとめて描く
#pragma once

#include "main.h"
#include "renderer.h"
#include <vector>

class FireFx
{
private:
	static ID3D11Buffer* s_VertexBuffer;
	static ID3D11ShaderResourceView* s_Texture;
	static ID3D11BlendState* s_AddBlend;
	static ID3D11DepthStencilState* s_DepthRead;
	static std::vector<VERTEX_3D> s_Vertices;
	static XMFLOAT3 s_Right;
	static XMFLOAT3 s_Up;

	static void CreateResources();

public:
	static void Begin();
	// 炎ひとつ: base = 炎の根元、size = 大きさ(1で松明くらい)、seed = 炎ごとに揺れ方を変える番号
	static void AddFlame(const XMFLOAT3& base, float size, float time, int seed, float strength = 1.0f);
	// 丸い光の粒ひとつ(火の粉・水しぶき・魔法の光など)。color は加算する色(明るさ込み)
	static void AddSprite(const XMFLOAT3& position, float size, const XMFLOAT3& color);
	static void End();

	static void Release();
};
