// propLayout.h
// DREADBLADE: 置物の配置ファイル(model\layout\*.txt)を読んで、まとめて描く。
//   町の家・石畳・塀・街灯・木や草など、動かない物は全部このファイルに書いてある
//   (ファイルは tools の配置スクリプトで作った。手で書き換えてもいい)。1行に1つ:
//     m <モデル名> x y z 向き(yaw) 大きさ [r g b]   置物(r g b は色を掛ける。省略で元の色)
//     c minX minZ maxX maxZ                        当たり(上から見た四角)
//     f x y z 大きさ                               炎(FireFx)
//     l x y z r g b 届く範囲                        明かり(点光源。少し揺らめく)
//   # から後ろはコメント。
#pragma once

#include "main.h"
#include "propModel.h"
#include <vector>

class PropLayout
{
public:
	struct Box { float minX, minZ, maxX, maxZ; };
	struct Fire { XMFLOAT3 position; float size; };
	struct Lamp { XMFLOAT3 position; XMFLOAT3 color; float range; };

private:
	struct Item
	{
		const PropModel::Mesh* mesh;
		XMFLOAT4X4 world;
		XMFLOAT4 tint;
		XMFLOAT3 center;   // 遠くの小物を省くための大まかな位置と大きさ
		float radius;
	};
	std::vector<Item> m_Items;
	std::vector<Box> m_Colliders;
	std::vector<Fire> m_Fires;
	std::vector<Lamp> m_Lamps;

public:
	bool Load(const char* path);
	void Clear();

	// eye: カメラの位置。小さな物(草など)は遠くなると描かない
	void Draw(const XMFLOAT3& eye) const;
	void DrawFires(float time) const;     // FireFx::Begin/End は呼ぶ側で
	void AddLights(float time) const;     // 点光源(Renderer::AddPointLight)

	const std::vector<Box>& GetColliders() const { return m_Colliders; }
	const std::vector<Fire>& GetFires() const { return m_Fires; }
	size_t GetItemCount() const { return m_Items.size(); }
};
