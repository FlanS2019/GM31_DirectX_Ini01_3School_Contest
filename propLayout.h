// propLayout.h
// DREADBLADE: 置物の配置ファイル(model\layout\*.txt)を読んで、まとめて描く。
//   町の家・石畳・塀・街灯・木や草など、動かない物は全部このファイルに書いてある
//   (ファイルは tools の配置スクリプトで作った。手で書き換えてもいい)。1行に1つ:
//     m <モデル名> x y z 向き(yaw) 大きさ [r g b]   置物(r g b は色を掛ける。省略で元の色)
//     c minX minZ maxX maxZ                        当たり(上から見た四角)
//     f x y z 大きさ                               炎(FireFx)
//     l x y z r g b 届く範囲                        明かり(点光源。少し揺らめく)
//     k minX minY minZ maxX maxY maxZ              カメラが入り込めない箱(家・壁)
//     n <モデル名> x y z 向き sx sy sz              縦横で大きさの違う置物(看板の板など)
//     i 番号 x y z 向き 半径                       調べられる物(番号は loot.h の表。宝箱は向きでモデルを置く)
//     e 行き先 出る場所 x z 半径                    出入口(world.h の番号)
//     g 種類 x z 向き                              ゴブリン(0=剣士 1=投石兵)
//     s x y z 大きさ r g b                         光の粒(ろうそく・光るキノコなど。FireFx)
//     h minX minZ maxX maxZ y0 y1 向き              歩ける高さ(0 = 平らに y0 / 1 = x 方向に y0→y1 / 2 = z 方向に y0→y1 の坂・石段)
//   # から後ろはコメント。
#pragma once

#include "main.h"
#include "propModel.h"
#include "camera.h"
#include <vector>

class PropLayout
{
public:
	struct Box { float minX, minZ, maxX, maxZ; };
	struct Fire { XMFLOAT3 position; float size; };
	struct Lamp { XMFLOAT3 position; XMFLOAT3 color; float range; };
	struct Interact { int id; XMFLOAT3 position; float yaw; float radius; };
	struct Exit { int place; int spawn; float x, z, radius; };
	struct GoblinSpawn { int type; float x, z, yaw; };
	struct Sparkle { XMFLOAT3 position; float size; XMFLOAT3 color; };
	struct Height { float minX, minZ, maxX, maxZ, y0, y1; int axis; };

private:
	struct Item
	{
		const PropModel::Mesh* mesh;
		XMFLOAT4X4 worldT;   // 転置済み(描く時にそのまま送る)
		XMFLOAT4 tint;
		XMFLOAT3 center;   // 遠くの小物を省くための大まかな位置と大きさ
		float radius;
	};
	std::vector<Item> m_Items;
	std::vector<Box> m_Colliders;
	std::vector<Fire> m_Fires;
	std::vector<Lamp> m_Lamps;
	std::vector<Camera::Blocker> m_Blockers;
	std::vector<Interact> m_Interacts;
	std::vector<Exit> m_Exits;
	std::vector<GoblinSpawn> m_Goblins;
	std::vector<Sparkle> m_Sparkles;
	std::vector<Height> m_Heights;

	void AddItem(const char* name, const XMMATRIX& world, const XMFLOAT4& tint);

public:
	bool Load(const char* path);
	void Clear();

	// eye: カメラの位置。小さな物(草など)は遠くなると描かない
	// forward: カメラの向き(長さ1)。画面の外(視野の円すいの外)の物は描かない。(0,0,0) なら省かない
	void Draw(const XMFLOAT3& eye, const XMFLOAT3& forward) const;
	void Draw(const XMFLOAT3& eye) const { Draw(eye, XMFLOAT3(0.0f, 0.0f, 0.0f)); }
	void DrawFires(float time) const;     // FireFx::Begin/End は呼ぶ側で
	void AddLights(float time) const;     // 点光源(Renderer::AddPointLight)

	const std::vector<Box>& GetColliders() const { return m_Colliders; }
	const std::vector<Fire>& GetFires() const { return m_Fires; }
	const std::vector<Camera::Blocker>& GetBlockers() const { return m_Blockers; }
	const std::vector<Interact>& GetInteracts() const { return m_Interacts; }
	const std::vector<Exit>& GetExits() const { return m_Exits; }
	const std::vector<GoblinSpawn>& GetGoblins() const { return m_Goblins; }
	// 光の粒を FireFx に足す(FireFx::Begin/End は呼ぶ側で)
	void DrawSparkles(float time) const;
	size_t GetItemCount() const { return m_Items.size(); }
	// その場所の地面の高さ(h 行の中で一番高い物。どれにも入っていなければ 0)
	float GetGroundHeight(float x, float z) const;
};
