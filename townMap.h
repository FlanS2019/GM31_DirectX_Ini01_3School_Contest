// townMap.h
// DREADBLADE: 拠点の町(ストーリー・町・装備成長システム仕様書 4章)。
//   3Dモデル(フリー素材 CC0)を組み立てた小さな町。歩いて回れる立体の空間で、建物の形・看板・明かりの色で場所が分かるようにする。
//   家・石畳・塀・街灯・木や草の配置は model\layout\town.txt(PropLayout)。ここでは人・動く物・店先の品物を受け持つ。
//    - 北: 町長の館(メインの依頼・次のステージの解放)
//    - 西: 武器屋(剣・大剣の購入と装備変更)  東: 道具屋(回復薬)
//    - 中央: 噴水の広場  南: 町の門(ここから各ステージへ出発)
//   建物・柵の当たり(Player::Collider)と、話しかけられる人(Npc)の一覧もここで持つ。
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "Player.h"
#include "propLayout.h"
#include <vector>

class TownMap : public GameObject
{
public:
	enum class Role
	{
		Mayor,       // 町長(メインクエスト)
		WeaponShop,  // 武器屋
		ItemShop,    // 道具屋
		ArmorShop,   // 防具屋
		SkillMaster, // 剣術師範(必殺技を習う・選ぶ)
		Blacksmith,  // 鍛冶屋(武器を鍛える。交易都市)
		Inn,         // 宿屋(休んで記録する。交易都市)
		Guard,       // 門番(出発)
		Villager,    // 町の人(一言)
		QuestKid,    // 交易都市の少年(光る石さがしの頼みごと)
		QuestBoard,  // 依頼所の受付(依頼を受ける・報告する。交易都市)
		MaterialShop,// 珍品商(素材を売り買いする。交易都市)
	};

	struct Npc
	{
		const char* name;
		Role role;
		int talkId;            // 町の人の台詞の番号
		Vector3 position;
		float baseYaw;         // 普段向いている方向
		float yaw;
		float scale;
		Vector3 talkPoint;     // プレイヤーがここに近づくと話しかけられる
		float talkRadius;
		bool drawWeapon;
		BlockCharacter model;
		float phase;
		int walkPath = -1;     // 0 以上: 街の道を歩き続ける人(話しかけられない)
		float walkPos = 0.0f;  // 道の上の進んだ距離
		float walkSpeed = 1.2f;
		bool hidden = false;   // 夜は家に帰っている(描かない)
	};

	// 建物の上に浮かぶ名前(近づくと表示)
	struct Label
	{
		const char* text;
		Vector3 position;
	};

private:
	std::vector<Player::Collider> m_Colliders;
	std::vector<Npc> m_Npcs;
	std::vector<Label> m_Labels;
	PropLayout m_Layout;
	float m_Time = 0.0f;
	bool m_InTown = true;   // プレイヤーが町の中にいるか(出入りで場所の名前を出す)
	bool m_GateClosed = false;
	static int s_City;      // 0 = 最後の町 / 1 = 交易都市リーベルト(作る前に SetCity で決める)
	void InitCity();
	void BuildCityNpcs();
	void AddCityWalkers();
	void AddTownWalkers();
	void AddStoneSparkles();

	void AddBox(float minX, float minZ, float maxX, float maxZ) { m_Colliders.push_back({ minX, minZ, maxX, maxZ }); }
	void BuildNpcs();

	void DrawShopGoods();
	void AddFountainSpray();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	std::vector<Npc>& GetNpcs() { return m_Npcs; }
	static void SetCity(int city) { s_City = city; }
	static int GetCity() { return s_City; }
	const std::vector<Label>& GetLabels() const { return m_Labels; }

	// 町に来た時のプレイヤーの位置と向き
	static const Vector3 kSpawn;
	static const float kSpawnYaw;
};
