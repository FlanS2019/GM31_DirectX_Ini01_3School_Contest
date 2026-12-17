// propModel.h
// DREADBLADE: 置物の3Dモデル(フリー素材・CC0)を読み込んで描く。
//   model\props\ に、変換済みのOBJ(三角形のみ・左手系・UV調整済み)と共有の props.mtl、テクスチャを置いてある。
//   使った素材: Quaternius「Medieval Village MegaKit」「Fantasy Props MegaKit」「Stylized Nature MegaKit」、
//   Kay Lousberg「KayKit Dungeon Pack」(すべてCC0)。env_ で始まる地面・空・水面は自作。
//   名前(例: "fp_anvil")で呼ぶと初回だけ読み込み、あとは使い回す。キャラクターは今まで通りブロックで描く。
//   葉っぱ・草花のように透ける所はテクスチャのアルファで切り抜く(props.mtl の map_d。シェーダーで discard)。
#pragma once

#include "main.h"
#include <string>
#include <vector>
#include <unordered_map>

class PropModel
{
public:
	struct Subset
	{
		unsigned int start;
		unsigned int count;
		XMFLOAT4 diffuse;
		ID3D11ShaderResourceView* texture;
		bool cutout;   // アルファで切り抜く(葉っぱ・草花)
	};
	struct Mesh
	{
		ID3D11Buffer* vertexBuffer = nullptr;
		unsigned int vertexCount = 0;
		std::vector<Subset> subsets;
		XMFLOAT3 boundsMin{ 0, 0, 0 };
		XMFLOAT3 boundsMax{ 0, 0, 0 };
	};

private:
	struct MaterialDef
	{
		XMFLOAT4 diffuse;
		std::string texture;
		bool cutout;
	};
	static std::unordered_map<std::string, Mesh*> s_Meshes;
	static std::unordered_map<std::string, ID3D11ShaderResourceView*> s_Textures;
	static std::unordered_map<std::string, MaterialDef> s_Materials;
	static bool s_MaterialsLoaded;

	static void LoadMaterials();
	static ID3D11ShaderResourceView* GetTexture(const std::string& file);
	static Mesh* LoadMesh(const char* name);

public:
	// 名前のモデルを取得(無ければ読み込む。ファイルが無ければ nullptr)
	static const Mesh* Get(const char* name);
	// world: 拡大・回転・位置。tint: 色に掛ける(1,1,1,1で元の色)。emission: 自分で光る量
	static void Draw(const char* name, const XMMATRIX& world,
		const XMFLOAT4& tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));
	// よく使う形: 位置・向き(Y軸の回転)・大きさ
	static void Draw(const char* name, const XMFLOAT3& position, float yaw, float scale,
		const XMFLOAT4& tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));
	// 箱(中心・大きさ)にぴったり収まるように引き伸ばして描く。ブロックの箱をそのままモデルに置き換える時に使う。
	//   rotation: 箱の中心まわりの回転(XMMatrixRotationY など)
	static void DrawFit(const char* name, const XMFLOAT3& center, const XMFLOAT3& size, const XMMATRIX& rotation,
		const XMFLOAT4& tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));
	static void DrawFit(const char* name, const XMFLOAT3& center, const XMFLOAT3& size, float yaw = 0.0f,
		const XMFLOAT4& tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), const XMFLOAT3& emission = XMFLOAT3(0.0f, 0.0f, 0.0f));
	// ライトを当てずに、テクスチャの色そのままで描く(空のドーム)
	static void DrawUnlit(const char* name, const XMMATRIX& world, const XMFLOAT4& tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));

	// たくさん並べて描く時用(PropLayout): 準備は呼ぶ側で一度だけ。最後に BlockMesh::Begin() で戻す
	static void DrawMesh(const Mesh* mesh, const XMMATRIX& world, const XMFLOAT4& tint, const XMFLOAT3& emission);
	// 同じモデルをまとめて描く(軽量化): 頂点やシェーダーの切り替えは1回、色はひとつ前と違う時だけ送る。
	//   worldsT: 転置済みのワールド行列 / tints: 色(どちらも count 個)。最後に BlockMesh::Begin() で戻すのは呼ぶ側
	static void DrawMeshBatch(const Mesh* mesh, const XMFLOAT4X4* const* worldsT, const XMFLOAT4* const* tints, int count);
	// モデルを箱に収める拡大(原点合わせ込み)。DrawFit の中身
	static XMMATRIX FitMatrix(const Mesh* mesh, const XMFLOAT3& size);
	// 全部解放(アプリ終了時)
	static void ReleaseAll();
};
