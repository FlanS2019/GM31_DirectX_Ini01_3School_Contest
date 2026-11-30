// blockMesh.h
// BLOCK BREAKER: キャラクター・ステージ・エフェクトの全部を描く共通の
// 「1x1x1の立方体」。モデルファイルを使わず、色とワールド行列だけで
// ブロック型のゲーム全体を描画する(仕様書1.1「モデル制作コストを抑える」)。
//
// 使い方:
//   BlockMesh::Begin();                       // シェーダー・頂点バッファをセット
//   BlockMesh::Draw(world, color, emission);  // 何個でも
//
// 立方体は中心原点・各辺1.0(-0.5..+0.5)。サイズはワールド行列のScalingで決める。
#pragma once

#include "main.h"

class BlockMesh
{
private:
	static int s_RefCount;
	static ID3D11Buffer* s_VertexBuffer;
	static ID3D11Buffer* s_IndexBuffer;
	static ID3D11VertexShader* s_VertexShader;
	static ID3D11PixelShader* s_PixelShader;
	static ID3D11InputLayout* s_VertexLayout;

public:
	// 使うGameObjectのInit()/Uninit()で対にして呼ぶ(参照カウント)。
	static void Init();
	static void Uninit();

	static void Begin();
	static void Draw(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));

	// よく使う形: 中心・サイズ・Y回転だけで描く
	static void DrawBox(const XMFLOAT3& center, const XMFLOAT3& size, float yaw, const XMFLOAT4& color, const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));

	// エフェクト用シェーダー共有(effectManager.cppのリング/軌跡描画で使う)
	static ID3D11VertexShader* GetVertexShader() { return s_VertexShader; }
	static ID3D11PixelShader* GetPixelShader() { return s_PixelShader; }
	static ID3D11InputLayout* GetVertexLayout() { return s_VertexLayout; }
};
