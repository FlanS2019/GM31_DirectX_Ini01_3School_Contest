// townMap.cpp
#include "main.h"
#include "townMap.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "combat.h"
#include "propModel.h"
#include "fireFx.h"
#include "camera.h"
#include "fieldMap.h"
#include "townUI.h"
#include "progress.h"
#include "dayNight.h"
#include <cmath>

using namespace Combat;

const Vector3 TownMap::kSpawn(0.0f, 0.0f, -13.0f);
int TownMap::s_City = 0;
namespace
{
	// 交易都市の地面の高さ(配置ファイルの h 行)
	const PropLayout* s_GroundLayout = nullptr;
	float CityGround(float x, float z) { return s_GroundLayout ? s_GroundLayout->GetGroundHeight(x, z) : 0.0f; }
}
const float TownMap::kSpawnYaw = 0.0f; // 北(町長の館・噴水の方)を向く

namespace
{
	// ---- 交易都市を歩き回る人の道(x, z の点の並び)。loop = 最後の点から最初へ戻る / それ以外は行って戻る ----
	struct WalkPath { int count; bool loop; float pts[4][2]; };
	const WalkPath kCityPaths[] =
	{
		{ 4, true,  { { -36.0f, -2.2f }, { 8.0f, -2.2f }, { 8.0f, 2.2f }, { -36.0f, 2.2f } } },   // 0 大通り
		{ 4, true,  { { 11.5f, -8.2f }, { 26.5f, -8.2f }, { 26.5f, 7.2f }, { 11.5f, 7.2f } } },   // 1 中央広場
		{ 2, false, { { 7.0f, -14.6f }, { 31.0f, -14.6f } } },                                   // 2 市場通り
		{ 2, false, { { -37.0f, -23.2f }, { 37.0f, -23.2f } } },                                 // 3 川の南岸(2つの橋をまたぐ)
		{ 2, false, { { 4.0f, 12.3f }, { 30.5f, 12.3f } } },                                     // 4 高台の通り
		{ 3, false, { { 28.0f, 12.5f }, { 28.0f, 23.5f }, { 35.0f, 26.0f } } },                  // 5 坂道 → 見晴らし台
		{ 3, false, { { -31.0f, 5.0f }, { -31.0f, 16.4f }, { -2.0f, 16.4f } } },                 // 6 北の裏通り
		{ 4, true,  { { 29.0f, -2.8f }, { 36.4f, -2.8f }, { 36.4f, 2.8f }, { 29.0f, 2.8f } } },   // 7 東門の前
	};
	const int kCityPathCount = (int)(sizeof(kCityPaths) / sizeof(kCityPaths[0]));
	// ---- 最後の町を歩く人の道 ----
	const WalkPath kTownPaths[] =
	{
		{ 4, true,  { { -6.0f, -5.2f }, { 6.0f, -5.2f }, { 6.0f, 9.4f }, { -6.0f, 9.4f } } },   // 0 噴水の広場のまわり
		{ 2, false, { { 1.2f, -7.0f }, { 1.2f, -21.0f } } },                                   // 1 南門への大通り
		{ 2, false, { { -9.0f, -7.6f }, { 9.0f, -7.6f } } },                                   // 2 広場の南の横道
	};
	const int kTownPathCount = (int)(sizeof(kTownPaths) / sizeof(kTownPaths[0]));

	float SegLen(const WalkPath& p, int i)
	{
		int j = (i + 1) % p.count;
		float dx = p.pts[j][0] - p.pts[i][0];
		float dz = p.pts[j][1] - p.pts[i][1];
		return sqrtf(dx * dx + dz * dz);
	}

	// 道の上を s だけ進んだ位置と、進む向き
	void PathPoint(const WalkPath& p, float s, float& x, float& z, float& dirX, float& dirZ)
	{
		int segs = p.loop ? p.count : p.count - 1;
		float total = 0.0f;
		for (int i = 0; i < segs; i++) total += SegLen(p, i);
		bool back = false;
		if (total <= 0.0f) s = 0.0f;
		else if (p.loop) s = fmodf(s, total);
		else
		{
			s = fmodf(s, total * 2.0f);
			if (s > total) { s = total * 2.0f - s; back = true; }
		}
		for (int i = 0; i < segs; i++)
		{
			float len = SegLen(p, i);
			if (s <= len || i == segs - 1)
			{
				int j = (i + 1) % p.count;
				float t = (len > 0.0f) ? s / len : 0.0f;
				if (t > 1.0f) t = 1.0f;
				float ex = p.pts[j][0] - p.pts[i][0];
				float ez = p.pts[j][1] - p.pts[i][1];
				x = p.pts[i][0] + ex * t;
				z = p.pts[i][1] + ez * t;
				dirX = back ? -ex : ex;
				dirZ = back ? -ez : ez;
				return;
			}
			s -= len;
		}
		x = p.pts[0][0]; z = p.pts[0][1]; dirX = 0.0f; dirZ = 1.0f;
	}

	// 歩く人: 道に沿って進み、坂や橋では地面の高さに合わせる。手足を振って歩く
	void WalkStep(TownMap::Npc& n, float dt, float time, const WalkPath* paths, int pathCount)
	{
		if (n.walkPath < 0 || n.walkPath >= pathCount) return;
		n.walkPos += n.walkSpeed * dt;
		float x, z, dx, dz;
		PathPoint(paths[n.walkPath], n.walkPos, x, z, dx, dz);
		n.position = Vector3(x, Player::GroundAt(x, z), z);
		float target = atan2f(dx, dz);
		float diff = target - n.yaw;
		while (diff > XM_PI) diff -= XM_2PI;
		while (diff < -XM_PI) diff += XM_2PI;
		n.yaw += diff * Saturate(6.0f * dt);

		float cycle = n.walkPos * 3.2f / n.scale + n.phase;
		float sw = sinf(cycle);
		BlockPose pose;
		pose.legL.x = -sw * 0.55f;
		pose.legR.x = sw * 0.55f;
		pose.armL = XMFLOAT3(sw * 0.45f, 0.0f, -0.08f);
		pose.armR = XMFLOAT3(-sw * 0.45f, 0.0f, 0.08f);
		pose.bodyY = fabsf(cosf(cycle)) * 0.035f;
		pose.body.x = 0.05f;
		pose.head.y = sinf(time * 0.5f + n.phase) * 0.18f;
		n.model.SetPose(pose);
		n.model.SetTransform(XMFLOAT3(n.position.x, n.position.y, n.position.z), n.yaw, n.scale);
		n.model.UpdateMatrices();
	}
}

namespace
{
	// ---- 町の大きさ(外周の石壁の位置。配置ファイルの壁と合わせる) ----
	const float kHalfX = 22.0f;
	const float kSouthZ = -24.0f;
	const float kNorthZ = 22.0f;
	const float kGateHalf = 1.0f;   // 南門(アーチ)の通り道の幅の半分

	const char* kLayoutFile = "model\\layout\\town.txt";

	BlockStyle VillagerStyle(const XMFLOAT4& torso, const XMFLOAT4& legs, const XMFLOAT4& hair, const XMFLOAT4& trim)
	{
		BlockStyle s;
		s.torso = torso;
		s.sleeve = torso;
		s.legs = legs;
		s.hair = hair;
		s.trim = trim;
		s.boots = XMFLOAT4(0.25f, 0.17f, 0.11f, 1.0f);
		return s;
	}
}

// ===========================================================================
void TownMap::Init()
{
	BlockMesh::Init();
	m_Layer = 1;
	m_Time = 0.0f;
	Player::SetGroundFunction(nullptr);
	if (s_City == 1)
	{
		InitCity();
		return;
	}

	// ---- 家・石畳・塀・街灯・木などの置物(配置ファイル) ----
	m_Layout.Load(kLayoutFile);

	// ---- 当たり: 外周の壁と南門(門は閉じている。出発は門番に話しかける) + 置物の当たり ----
	m_Colliders.clear();
	AddBox(-kHalfX - 1.0f, kSouthZ - 1.0f, -kGateHalf, kSouthZ + 0.5f);
	AddBox(kGateHalf, kSouthZ - 1.0f, kHalfX + 1.0f, kSouthZ + 0.5f);
	AddBox(-kHalfX - 1.0f, kNorthZ - 0.5f, kHalfX + 1.0f, kNorthZ + 1.0f);
	AddBox(-kHalfX - 1.0f, kSouthZ, -kHalfX + 0.5f, kNorthZ);
	AddBox(kHalfX - 0.5f, kSouthZ, kHalfX + 1.0f, kNorthZ);
	for (const PropLayout::Box& b : m_Layout.GetColliders()) AddBox(b.minX, b.minZ, b.maxX, b.maxZ);
	// 店先の品物(このファイルで描く物)
	AddBox(-9.6f, -2.0f, -8.4f, -1.2f);     // 金床
	AddBox(-9.9f, -3.6f, -8.7f, -2.4f);     // 砥石
	AddBox(8.5f, -2.3f, 9.5f, -1.3f);       // 大鍋
	AddBox(-8.9f, -6.3f, -8.1f, -5.7f);     // 練習用の人形
	AddBox(-11.7f, 4.8f, -10.7f, 6.0f);     // 武器立て
	AddBox(-9.6f, 13.0f, -7.4f, 14.2f);     // 防具屋の売り台
	AddBox(-10.9f, 13.4f, -10.1f, 14.2f);   // 防具屋の盾立て
	AddBox(9.9f, 13.6f, 10.7f, 14.4f);      // 剣術師範の稽古用の人形
	AddBox(6.4f, 14.2f, 7.2f, 15.0f);       // 剣術師範の武器立て

	// 町長の話を聞くまでは南門から出られない(門の通り道をふさぐ。最後に足して、開く時に外す)
	m_GateClosed = (Progress::GetStory() == Progress::Prologue);
	if (m_GateClosed) AddBox(-kGateHalf - 0.5f, kSouthZ - 0.6f, kGateHalf + 0.5f, kSouthZ + 0.6f);

	// ---- 建物の名前(近づくと浮かぶ) ----
	m_Labels.clear();
	m_Labels.push_back({ "町長の館", Vector3(0.0f, 9.4f, 12.5f) });
	m_Labels.push_back({ "武器屋", Vector3(-11.0f, 5.6f, 2.0f) });
	m_Labels.push_back({ "道具屋", Vector3(11.0f, 5.6f, 2.0f) });
	m_Labels.push_back({ "防具屋", Vector3(-8.5f, 4.6f, 13.8f) });
	m_Labels.push_back({ "剣術師範", Vector3(8.5f, 4.6f, 14.0f) });
	m_Labels.push_back({ "南門", Vector3(0.0f, 6.8f, kSouthZ) });
	m_Labels.push_back({ "宿屋 灯火亭", Vector3(14.0f, 5.4f, -12.0f) });

	BuildNpcs();
	Player::SetColliders(&m_Colliders);
	Camera::SetBlockers(&m_Layout.GetBlockers());
	Camera::SetFarClip(FieldMap::kOutdoorFarClip);
	FieldMap::SetActiveLayout(&m_Layout);
	FieldMap::ResetChestAnims();
	FieldMap::SpawnGoblins(m_Layout);
	m_InTown = true;
}

void TownMap::Uninit()
{
	Player::SetColliders(nullptr);
	Player::SetGroundFunction(nullptr);
	s_GroundLayout = nullptr;
	Camera::SetBlockers(nullptr);
	Camera::SetFarClip(Camera::kFarClip);
	FieldMap::SetActiveLayout(nullptr);
	m_Layout.Clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void TownMap::BuildNpcs()
{
	m_Npcs.clear();
	auto add = [&](const char* name, Role role, int talkId, const Vector3& pos, float yaw, float scale,
		const BlockStyle& style, const Vector3& talkPoint, float radius, bool weapon)
	{
		Npc n;
		n.name = name;
		n.role = role;
		n.talkId = talkId;
		n.position = pos;
		n.baseYaw = yaw;
		n.yaw = yaw;
		n.scale = scale;
		n.talkPoint = talkPoint;
		n.talkRadius = radius;
		n.drawWeapon = weapon;
		n.model.SetStyle(style);
		n.phase = RandomRange(0.0f, XM_2PI);
		m_Npcs.push_back(n);
	};

	// 町長: 白髪に紫の長衣、金の縁取り
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.34f, 0.20f, 0.42f, 1.0f), XMFLOAT4(0.30f, 0.18f, 0.38f, 1.0f),
			XMFLOAT4(0.88f, 0.88f, 0.86f, 1.0f), XMFLOAT4(0.80f, 0.64f, 0.26f, 1.0f));
		add("町長 オルド", Role::Mayor, 0, Vector3(0.0f, 0.0f, 11.3f), XM_PI, 1.0f, s, Vector3(0.0f, 0.0f, 9.7f), 2.2f, false);
	}
	// 武器屋: 茶色の前掛け、黒髪。カウンターの奥から東を向く
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.42f, 0.30f, 0.20f, 1.0f), XMFLOAT4(0.22f, 0.20f, 0.20f, 1.0f),
			XMFLOAT4(0.12f, 0.10f, 0.09f, 1.0f), XMFLOAT4(0.30f, 0.30f, 0.32f, 1.0f));
		add("武器屋 ガルド", Role::WeaponShop, 0, Vector3(-11.9f, 0.0f, 2.0f), XM_PIDIV2, 1.05f, s, Vector3(-9.3f, 0.0f, 2.0f), 2.0f, false);
	}
	// 道具屋: 緑の服、赤茶の髪。西を向く
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.26f, 0.48f, 0.32f, 1.0f), XMFLOAT4(0.20f, 0.30f, 0.22f, 1.0f),
			XMFLOAT4(0.55f, 0.25f, 0.12f, 1.0f), XMFLOAT4(0.90f, 0.85f, 0.70f, 1.0f));
		add("道具屋 ミナ", Role::ItemShop, 0, Vector3(11.9f, 0.0f, 2.0f), -XM_PIDIV2, 0.95f, s, Vector3(9.3f, 0.0f, 2.0f), 2.0f, false);
	}
	// 防具屋: 鎖帷子の灰色、赤い頭巾のような髪。売り台の奥から南(広場)を向く
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.50f, 0.52f, 0.56f, 1.0f), XMFLOAT4(0.24f, 0.22f, 0.22f, 1.0f),
			XMFLOAT4(0.55f, 0.16f, 0.12f, 1.0f), XMFLOAT4(0.75f, 0.60f, 0.25f, 1.0f));
		add("防具屋 ブレン", Role::ArmorShop, 0, Vector3(-8.5f, 0.0f, 14.9f), XM_PI, 1.05f, s, Vector3(-8.5f, 0.0f, 12.2f), 2.0f, false);
	}
	// 剣術師範: 黒い道着、白髪。稽古場(広場の北東)から南を向く
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.16f, 0.15f, 0.18f, 1.0f), XMFLOAT4(0.14f, 0.13f, 0.15f, 1.0f),
			XMFLOAT4(0.85f, 0.85f, 0.82f, 1.0f), XMFLOAT4(0.70f, 0.18f, 0.14f, 1.0f));
		add("剣術師範 ヴァルド", Role::SkillMaster, 0, Vector3(8.5f, 0.0f, 14.6f), XM_PI, 1.0f, s, Vector3(8.5f, 0.0f, 12.4f), 2.0f, true);
	}
	// 門番: 鉄の兜と剣
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.32f, 0.34f, 0.38f, 1.0f), XMFLOAT4(0.22f, 0.22f, 0.26f, 1.0f),
			XMFLOAT4(0.20f, 0.14f, 0.10f, 1.0f), XMFLOAT4(0.55f, 0.18f, 0.14f, 1.0f));
		s.helmet = true;
		s.helmetColor = XMFLOAT4(0.42f, 0.43f, 0.46f, 1.0f);
		s.eye = XMFLOAT4(0.05f, 0.05f, 0.05f, 1.0f);
		add("門番 ライル", Role::Guard, 0, Vector3(-3.2f, 0.0f, kSouthZ + 2.4f), 0.35f, 1.0f, s, Vector3(0.0f, 0.0f, kSouthZ + 2.6f), 2.6f, true);
	}
	// 宿屋の主人(南東の家の前。休むと記録して、次はここから再開できる)
	add("宿屋の主人 トマス", Role::Inn, 0, Vector3(9.7f, 0.0f, -11.6f), XM_PIDIV2, 1.05f,
		VillagerStyle(XMFLOAT4(0.50f, 0.34f, 0.22f, 1.0f), XMFLOAT4(0.26f, 0.22f, 0.18f, 1.0f), XMFLOAT4(0.30f, 0.22f, 0.16f, 1.0f), XMFLOAT4(0.92f, 0.90f, 0.84f, 1.0f)),
		Vector3(8.4f, 0.0f, -11.6f), 1.8f, false);
	// 町の人
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.80f, 0.42f, 0.48f, 1.0f), XMFLOAT4(0.70f, 0.36f, 0.42f, 1.0f),
			XMFLOAT4(0.92f, 0.78f, 0.40f, 1.0f), XMFLOAT4(0.95f, 0.95f, 0.95f, 1.0f));
		add("少女 リコ", Role::Villager, 0, Vector3(3.4f, 0.0f, -2.6f), -0.8f, 0.72f, s, Vector3(3.4f, 0.0f, -3.6f), 1.8f, false);
	}
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.38f, 0.36f, 0.30f, 1.0f), XMFLOAT4(0.30f, 0.28f, 0.24f, 1.0f),
			XMFLOAT4(0.70f, 0.70f, 0.68f, 1.0f), XMFLOAT4(0.25f, 0.22f, 0.18f, 1.0f));
		add("老人 ベン", Role::Villager, 1, Vector3(-8.6f, 0.0f, -10.2f), 0.6f, 0.95f, s, Vector3(-8.0f, 0.0f, -9.0f), 1.8f, false);
	}
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.30f, 0.42f, 0.66f, 1.0f), XMFLOAT4(0.24f, 0.24f, 0.34f, 1.0f),
			XMFLOAT4(0.30f, 0.20f, 0.12f, 1.0f), XMFLOAT4(0.85f, 0.85f, 0.80f, 1.0f));
		add("町の女性 セラ", Role::Villager, 2, Vector3(7.4f, 0.0f, 7.6f), -2.4f, 0.95f, s, Vector3(6.6f, 0.0f, 6.8f), 1.8f, false);
	}
	AddTownWalkers();
}

// 最後の町を行き来する人たち(話しかけられない)。都市より少なめ
void TownMap::AddTownWalkers()
{
	static const XMFLOAT4 kTorso[] =
	{
		XMFLOAT4(0.50f, 0.36f, 0.24f, 1.0f), XMFLOAT4(0.32f, 0.40f, 0.30f, 1.0f), XMFLOAT4(0.55f, 0.30f, 0.26f, 1.0f),
		XMFLOAT4(0.38f, 0.36f, 0.48f, 1.0f), XMFLOAT4(0.62f, 0.56f, 0.40f, 1.0f),
	};
	static const XMFLOAT4 kHair[] =
	{
		XMFLOAT4(0.18f, 0.12f, 0.08f, 1.0f), XMFLOAT4(0.60f, 0.60f, 0.62f, 1.0f), XMFLOAT4(0.50f, 0.30f, 0.14f, 1.0f),
	};
	struct W { int path; float pos; float speed; float scale; };
	static const W kWalkers[] =
	{
		{ 0, 0.0f, 1.05f, 0.98f }, { 0, 17.0f, 0.95f, 0.72f }, { 0, 34.0f, 1.15f, 1.02f },
		{ 1, 0.0f, 1.00f, 0.95f }, { 1, 9.0f, 0.90f, 1.0f },
		{ 2, 0.0f, 1.10f, 0.96f }, { 2, 11.0f, 0.85f, 0.94f },
	};
	int k = 0;
	for (const W& w : kWalkers)
	{
		Npc n;
		n.name = "町の人";
		n.role = Role::Villager;
		n.talkId = 0;
		n.position = Vector3(0.0f, 0.0f, 0.0f);
		n.baseYaw = 0.0f;
		n.yaw = 0.0f;
		n.scale = w.scale;
		n.talkPoint = Vector3(0.0f, -100.0f, 0.0f);
		n.talkRadius = 0.0f;   // 話しかけられない
		n.drawWeapon = false;
		n.model.SetStyle(VillagerStyle(kTorso[k % 5], XMFLOAT4(0.24f, 0.22f, 0.20f, 1.0f), kHair[(k * 2 + 1) % 3], kTorso[(k + 2) % 5]));
		n.phase = RandomRange(0.0f, XM_2PI);
		n.walkPath = w.path;
		n.walkPos = w.pos;
		n.walkSpeed = w.speed;
		float x, z, dx, dz;
		PathPoint(kTownPaths[w.path], w.pos, x, z, dx, dz);
		n.yaw = atan2f(dx, dz);
		m_Npcs.push_back(n);
		k++;
	}
}

// ---------------------------------------------------------------------------
void TownMap::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;

	Player* player = Manager::GetGameObject<Player>();
	Vector3 pp = player ? player->GetPosition() : Vector3(0.0f, 0.0f, 0.0f);

	// 夜は町を歩く人の半分ほどが家に帰る(プレイヤーから離れている時に消えたり現れたりする)
	bool night = DayNight::NightFactor() > 0.6f;
	int walker = 0;
	for (Npc& n : m_Npcs)
	{
		if (n.walkPath >= 0)
		{
			if (s_City == 1) WalkStep(n, dt, m_Time, kCityPaths, kCityPathCount);
			else WalkStep(n, dt, m_Time, kTownPaths, kTownPathCount);
			bool want = night && (walker % 2 == 1);
			if (want != n.hidden)
			{
				float dx = n.position.x - pp.x, dz = n.position.z - pp.z;
				if (dx * dx + dz * dz > 24.0f * 24.0f || m_Time < 0.1f) n.hidden = want;
			}
			walker++;
			continue;
		}
		// 近くに来たら、その人の方を向く(遠ざかると元の向きへ)
		float dx = pp.x - n.position.x;
		float dz = pp.z - n.position.z;
		float d2 = dx * dx + dz * dz;
		float target = (d2 < 5.0f * 5.0f) ? atan2f(dx, dz) : n.baseYaw;
		float diff = target - n.yaw;
		while (diff > XM_PI) diff -= XM_2PI;
		while (diff < -XM_PI) diff += XM_2PI;
		n.yaw += diff * Saturate(4.0f * dt);

		// 待機: 呼吸と、ときどき首を傾ける
		BlockPose pose;
		float breath = sinf(m_Time * 1.7f + n.phase);
		pose.bodyY = breath * 0.012f;
		pose.body.x = 0.03f + breath * 0.01f;
		pose.armL = XMFLOAT3(0.05f, 0.0f, -0.08f);
		pose.armR = XMFLOAT3(0.05f, 0.0f, 0.08f);
		pose.head.y = sinf(m_Time * 0.4f + n.phase) * 0.25f;
		pose.head.x = sinf(m_Time * 0.6f + n.phase * 2.0f) * 0.05f;
		if (n.role == Role::QuestKid)
		{
			// 少年: 落ち着きなく体を揺らす
			pose.bodyY = fabsf(sinf(m_Time * 3.0f + n.phase)) * 0.03f;
			pose.armR = XMFLOAT3(-0.3f + sinf(m_Time * 2.2f) * 0.25f, 0.0f, 0.25f);
		}
		if (n.drawWeapon)
		{
			// 門番: 剣を立てて持つ
			pose.armR = XMFLOAT3(-0.55f, 0.0f, 0.10f);
			pose.weapon = XMFLOAT3(2.1f, 0.0f, 0.0f);
		}
		if (n.role == Role::Mayor)
		{
			pose.armL = XMFLOAT3(-0.45f, 0.35f, 0.0f); // 後ろ手を組むような姿勢
			pose.armR = XMFLOAT3(-0.45f, -0.35f, 0.0f);
			pose.body.x = 0.08f;
		}
		n.model.SetPose(pose);
		n.model.SetTransform(XMFLOAT3(n.position.x, n.position.y, n.position.z), n.yaw, n.scale);
		n.model.UpdateMatrices();
	}

	if (s_City == 1)
	{
		// 交易都市: 街の中はすべて安全(壁の中から出られない。外へは西門の出口から)
		m_Layout.AddLights(m_Time);
		if (player) player->SetTownMode(true);
		return;
	}

	// 町の明かり(街灯・店先・門の松明など。配置ファイルの l の行。点光源は16個まで)
	m_Layout.AddLights(m_Time);
	FieldMap::UpdateChestAnims(dt);
	if (m_GateClosed && Progress::GetStory() != Progress::Prologue)
	{
		m_GateClosed = false;
		m_Colliders.pop_back();
	}

	// 町の中か外(草原)か: 町の中は安全(攻撃しない・敵も入ってこない)
	if (player)
	{
		bool inTown = fabsf(pp.x) < kHalfX && pp.z > kSouthZ - 0.3f && pp.z < kNorthZ;
		player->SetTownMode(inTown);
		if (inTown != m_InTown)
		{
			m_InTown = inTown;
			if (!inTown)
			{
				bool first = !Progress::IsDiscovered(0);
				Progress::MarkDiscovered(0);
				TownUI::ShowAreaTitle("町外れの草原", first ? "北に町、南に深い森が広がる" : nullptr);
			}
			else
			{
				TownUI::ShowAreaTitle("最後の町", nullptr);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void TownMap::DrawShopGoods()
{
	// ---- 武器屋: 売り台の上の剣と斧(寝かせて置く)、壁の剣と盾、武器立て、金床と砥石 ----
	PropModel::Draw("fp_sword_bronze", XMMatrixRotationRollPitchYaw(XM_PIDIV2, 0.0f, 0.0f) * XMMatrixTranslation(-10.6f, 0.93f, 1.0f));
	PropModel::Draw("fp_axe_bronze", XMMatrixRotationRollPitchYaw(XM_PIDIV2, 0.0f, 0.0f) * XMMatrixTranslation(-10.6f, 0.91f, 3.1f));
	PropModel::Draw("kk_sword_shield", XMFLOAT3(-11.8f, 2.9f, 4.4f), XM_PIDIV2, 0.45f);
	PropModel::Draw("fp_weaponstand", XMFLOAT3(-11.2f, 0.0f, 5.4f), XM_PIDIV2, 1.0f);
	PropModel::Draw("fp_anvil", XMFLOAT3(-9.0f, 0.03f, -1.6f), 0.2f, 1.0f);
	PropModel::Draw("fp_whetstone", XMFLOAT3(-9.3f, 0.03f, -3.0f), 0.9f, 0.9f);

	// ---- 道具屋: 売り台の上の薬瓶、店先の大鍋(ほんのり緑に光る)と野菜の箱 ----
	const char* potions[3] = { "fp_potion_1", "fp_potion_2", "fp_potion_4" };
	for (int i = 0; i < 5; i++)
	{
		PropModel::Draw(potions[i % 3], XMFLOAT3(10.6f, 0.9f, 0.3f + i * 0.8f), i * 0.7f, 2.2f);
	}
	PropModel::Draw("fp_cauldron", XMFLOAT3(9.0f, 0.03f, -1.8f), 0.4f, 1.0f, XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), XMFLOAT3(0.05f, 0.12f, 0.03f));
	PropModel::Draw("fp_farmcrate_apple", XMFLOAT3(8.7f, 0.03f, 5.4f), -0.3f, 1.0f);
	PropModel::Draw("fp_farmcrate_carrot", XMFLOAT3(8.6f, 0.03f, 4.7f), 0.2f, 1.0f);

	// ---- 防具屋: 売り台、盾と鎧を掛けた台 ----
	PropModel::Draw("fp_stall_empty", XMFLOAT3(-8.5f, 0.0f, 13.6f), 0.0f, 1.0f);
	PropModel::Draw("fp_shield_wooden", XMFLOAT3(-9.1f, 0.95f, 13.55f), XM_PI, 0.9f);
	PropModel::Draw("kk_sword_shield", XMFLOAT3(-7.8f, 0.95f, 13.6f), 0.0f, 0.35f);
	PropModel::Draw("fp_weaponstand", XMFLOAT3(-10.5f, 0.0f, 13.8f), 0.4f, 0.9f);
	PropModel::Draw("fp_dummy", XMFLOAT3(-6.6f, 0.0f, 14.3f), -0.4f, 1.0f, XMFLOAT4(0.62f, 0.64f, 0.70f, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f));

	// ---- 剣術師範の稽古場: 人形と武器立て ----
	PropModel::Draw("fp_dummy", XMFLOAT3(10.3f, 0.0f, 14.0f), -0.6f, 1.0f);
	PropModel::Draw("fp_weaponstand", XMFLOAT3(6.8f, 0.0f, 14.6f), 0.3f, 0.9f);

	// ---- 広場の端: 練習用の人形 ----
	PropModel::Draw("fp_dummy", XMFLOAT3(-8.5f, 0.0f, -6.0f), 0.4f, 1.0f);
}

void TownMap::AddFountainSpray()
{
	// 噴水の柱の上から四方へ落ちる水しぶき(光の粒)
	for (int i = 0; i < 16; i++)
	{
		float a = (float)i / 16.0f * XM_2PI;
		float t = fmodf(m_Time * 0.9f + i * 0.37f, 1.0f);
		float r = 0.35f + 1.6f * t;
		float y = 2.55f + 1.2f * t - 2.2f * t * t;
		float k = 0.55f * (1.0f - t * 0.6f);
		FireFx::AddSprite(XMFLOAT3(sinf(a) * r, y, cosf(a) * r), 0.22f, XMFLOAT3(0.30f * k, 0.55f * k, 0.85f * k));
	}
	// 水面のきらめき
	for (int i = 0; i < 6; i++)
	{
		float a = i * 1.9f + m_Time * 0.3f;
		float r = 0.9f + 0.8f * sinf(i * 2.3f);
		float k = 0.25f * (0.5f + 0.5f * sinf(m_Time * 3.0f + i * 1.3f));
		FireFx::AddSprite(XMFLOAT3(sinf(a) * r, 0.47f, cosf(a) * r), 0.35f, XMFLOAT3(0.5f * k, 0.8f * k, 1.0f * k));
	}
}

void TownMap::Draw()
{
	BlockMesh::Begin();

	// 空(カメラについて動く)→ 家・石畳・塀・街灯・木や草(遠くの草や画面の外の物は省く)
	XMFLOAT3 eye, forward;
	FieldMap::GetEye(eye, forward);
	FieldMap::DrawSkyDome(eye);
	m_Layout.Draw(eye, forward);
	if (s_City == 0) DrawShopGoods();
	FieldMap::DrawChests(m_Layout, m_Time);
	FieldMap::DrawSecretFx(m_Layout, m_Time);   // 草原の鉄の鉱脈・依頼の宝の光

	// 町の人(夜に家へ帰った人は描かない。軽量化: 遠い人・カメラの後ろの人も描かない)
	for (const Npc& n : m_Npcs)
	{
		if (n.hidden) continue;
		float dx = n.position.x - eye.x, dz = n.position.z - eye.z;
		float d2 = dx * dx + dz * dz;
		if (d2 > 75.0f * 75.0f) continue;
		if (d2 > 9.0f && dx * forward.x + dz * forward.z < -3.0f) continue;
		n.model.Draw(XMFLOAT3(0.0f, 0.0f, 0.0f), n.drawWeapon);
	}

	// 炎(街灯・松明・火床)と噴水の水しぶき: 不透明な物を全部描いてから重ねる
	FireFx::Begin();
	m_Layout.DrawFires(m_Time);
	m_Layout.DrawSparkles(m_Time);
	if (s_City == 0) AddFountainSpray();
	if (s_City == 1) AddStoneSparkles();
	FireFx::End();
}

// ===========================================================================
// 交易都市リーベルト(2つ目の街)
// ===========================================================================
void TownMap::InitCity()
{
	// 建物・壁・店先の品・当たり・明かり・出口は、すべて配置ファイル(tools/city19.py で作成)
	m_Layout.Load("model\\layout\\city.txt");
	m_Colliders.clear();
	for (const PropLayout::Box& b : m_Layout.GetColliders()) AddBox(b.minX, b.minZ, b.maxX, b.maxZ);
	m_GateClosed = false;

	m_Labels.clear();
	m_Labels.push_back({ "武器屋", Vector3(-26.0f, 7.4f, 7.0f) });
	m_Labels.push_back({ "防具屋", Vector3(-14.0f, 5.4f, 7.0f) });
	m_Labels.push_back({ "薬屋", Vector3(-26.0f, 5.4f, -7.0f) });
	m_Labels.push_back({ "鍛冶屋", Vector3(-14.0f, 5.4f, -7.0f) });
	m_Labels.push_back({ "宿屋 金の杯亭", Vector3(12.0f, 10.6f, 14.0f) });
	m_Labels.push_back({ "職人の家", Vector3(-35.0f, 5.0f, 14.0f) });
	m_Labels.push_back({ "市場", Vector3(19.0f, 3.4f, -12.0f) });
	m_Labels.push_back({ "見晴らし台", Vector3(32.0f, 6.2f, 25.0f) });
	m_Labels.push_back({ "西門", Vector3(-40.0f, 6.8f, 0.0f) });
	m_Labels.push_back({ "依頼所", Vector3(30.6f, 3.6f, -7.6f) });
	m_Labels.push_back({ "珍品商", Vector3(20.0f, 3.2f, -12.0f) });

	BuildCityNpcs();
	s_GroundLayout = &m_Layout;
	Player::SetGroundFunction(CityGround);   // 高台・石段・坂道・見晴らし台・橋
	Player::SetColliders(&m_Colliders);
	Camera::SetBlockers(&m_Layout.GetBlockers());
	Camera::SetFarClip(FieldMap::kOutdoorFarClip);
	FieldMap::SetActiveLayout(&m_Layout);
	FieldMap::ResetChestAnims();
	m_InTown = true;
}

void TownMap::BuildCityNpcs()
{
	m_Npcs.clear();
	auto add = [&](const char* name, Role role, int talkId, const Vector3& pos, float yaw, float scale,
		const BlockStyle& style, const Vector3& talkPoint, float radius, bool weapon)
	{
		Npc n;
		n.name = name;
		n.role = role;
		n.talkId = talkId;
		n.position = pos;
		n.baseYaw = yaw;
		n.yaw = yaw;
		n.scale = scale;
		n.talkPoint = talkPoint;
		n.talkRadius = radius;
		n.drawWeapon = weapon;
		n.model.SetStyle(style);
		n.phase = RandomRange(0.0f, XM_2PI);
		m_Npcs.push_back(n);
	};
	// 武器商: 赤い上着に黒い前掛け
	add("武器商 ロルフ", Role::WeaponShop, 0, Vector3(-26.0f, 0.0f, 6.4f), XM_PI, 1.05f,
		VillagerStyle(XMFLOAT4(0.60f, 0.18f, 0.14f, 1.0f), XMFLOAT4(0.18f, 0.16f, 0.16f, 1.0f), XMFLOAT4(0.20f, 0.14f, 0.10f, 1.0f), XMFLOAT4(0.80f, 0.65f, 0.28f, 1.0f)),
		Vector3(-26.0f, 0.0f, 3.6f), 2.0f, false);
	// 防具商: 青い上着、金髪
	add("防具商 イルザ", Role::ArmorShop, 0, Vector3(-14.0f, 0.0f, 6.4f), XM_PI, 0.95f,
		VillagerStyle(XMFLOAT4(0.22f, 0.32f, 0.58f, 1.0f), XMFLOAT4(0.20f, 0.20f, 0.28f, 1.0f), XMFLOAT4(0.92f, 0.80f, 0.45f, 1.0f), XMFLOAT4(0.85f, 0.85f, 0.80f, 1.0f)),
		Vector3(-14.0f, 0.0f, 3.6f), 2.0f, false);
	// 薬師: 緑の長衣
	add("薬師 ノア", Role::ItemShop, 0, Vector3(-26.0f, 0.0f, -6.4f), 0.0f, 0.95f,
		VillagerStyle(XMFLOAT4(0.24f, 0.45f, 0.30f, 1.0f), XMFLOAT4(0.20f, 0.30f, 0.22f, 1.0f), XMFLOAT4(0.35f, 0.22f, 0.12f, 1.0f), XMFLOAT4(0.90f, 0.85f, 0.70f, 1.0f)),
		Vector3(-26.0f, 0.0f, -3.6f), 2.0f, false);
	// 鍛冶師: 革の前掛け、たくましい
	add("鍛冶師 ドルガン", Role::Blacksmith, 0, Vector3(-14.0f, 0.0f, -6.2f), 0.0f, 1.12f,
		VillagerStyle(XMFLOAT4(0.40f, 0.27f, 0.17f, 1.0f), XMFLOAT4(0.22f, 0.20f, 0.20f, 1.0f), XMFLOAT4(0.15f, 0.12f, 0.10f, 1.0f), XMFLOAT4(0.30f, 0.30f, 0.32f, 1.0f)),
		Vector3(-14.0f, 0.0f, -3.6f), 2.0f, true);
	// 宿の女将
	add("宿の女将 マーサ", Role::Inn, 0, Vector3(14.8f, 1.6f, 13.3f), XM_PI, 0.95f,
		VillagerStyle(XMFLOAT4(0.62f, 0.36f, 0.50f, 1.0f), XMFLOAT4(0.40f, 0.26f, 0.32f, 1.0f), XMFLOAT4(0.50f, 0.25f, 0.12f, 1.0f), XMFLOAT4(0.95f, 0.95f, 0.92f, 1.0f)),
		Vector3(14.6f, 1.6f, 12.6f), 1.6f, false);
	// 西門の衛兵(案内だけ)
	{
		BlockStyle s = VillagerStyle(XMFLOAT4(0.30f, 0.32f, 0.40f, 1.0f), XMFLOAT4(0.22f, 0.22f, 0.26f, 1.0f), XMFLOAT4(0.20f, 0.14f, 0.10f, 1.0f), XMFLOAT4(0.25f, 0.35f, 0.70f, 1.0f));
		s.helmet = true;
		s.helmetColor = XMFLOAT4(0.45f, 0.46f, 0.50f, 1.0f);
		add("衛兵 カイ", Role::Villager, 3, Vector3(-36.5f, 0.0f, 3.6f), XM_PIDIV2 + 0.4f, 1.0f, s, Vector3(-36.0f, 0.0f, 2.4f), 2.2f, true);
	}
	// 市場の商人たち
	add("旅の商人 ベルタ", Role::Villager, 4, Vector3(24.0f, 0.0f, -11.0f), 0.0f, 0.95f,
		VillagerStyle(XMFLOAT4(0.70f, 0.55f, 0.25f, 1.0f), XMFLOAT4(0.35f, 0.25f, 0.18f, 1.0f), XMFLOAT4(0.25f, 0.18f, 0.12f, 1.0f), XMFLOAT4(0.60f, 0.20f, 0.15f, 1.0f)),
		Vector3(24.0f, 0.0f, -13.3f), 1.8f, false);
	add("果物売り ハンナ", Role::Villager, 5, Vector3(8.0f, 0.0f, -11.0f), 0.0f, 0.92f,
		VillagerStyle(XMFLOAT4(0.80f, 0.42f, 0.30f, 1.0f), XMFLOAT4(0.30f, 0.28f, 0.22f, 1.0f), XMFLOAT4(0.55f, 0.30f, 0.14f, 1.0f), XMFLOAT4(0.95f, 0.92f, 0.80f, 1.0f)),
		Vector3(8.0f, 0.0f, -13.3f), 1.8f, false);
	// 広場の吟遊詩人
	add("吟遊詩人 リュカ", Role::Villager, 6, Vector3(22.5f, 0.0f, 4.2f), -2.4f, 1.0f,
		VillagerStyle(XMFLOAT4(0.30f, 0.50f, 0.55f, 1.0f), XMFLOAT4(0.25f, 0.22f, 0.30f, 1.0f), XMFLOAT4(0.85f, 0.75f, 0.50f, 1.0f), XMFLOAT4(0.85f, 0.70f, 0.30f, 1.0f)),
		Vector3(22.0f, 0.0f, 3.2f), 1.8f, false);
	// 光る石を落とした少年(頼みごと)
	add("少年 ティム", Role::QuestKid, 0, Vector3(15.6f, 0.0f, 3.2f), -2.6f, 0.70f,
		VillagerStyle(XMFLOAT4(0.85f, 0.65f, 0.25f, 1.0f), XMFLOAT4(0.30f, 0.35f, 0.55f, 1.0f), XMFLOAT4(0.40f, 0.24f, 0.12f, 1.0f), XMFLOAT4(0.30f, 0.55f, 0.35f, 1.0f)),
		Vector3(15.2f, 0.0f, 2.2f), 1.8f, false);
	// 依頼所の受付: 紺の制服、栗色の髪
	add("依頼所の受付 リナ", Role::QuestBoard, 0, Vector3(28.9f, 0.0f, -6.6f), 0.25f, 0.95f,
		VillagerStyle(XMFLOAT4(0.18f, 0.24f, 0.42f, 1.0f), XMFLOAT4(0.16f, 0.16f, 0.24f, 1.0f), XMFLOAT4(0.48f, 0.26f, 0.14f, 1.0f), XMFLOAT4(0.90f, 0.82f, 0.45f, 1.0f)),
		Vector3(28.9f, 0.0f, -4.6f), 2.0f, false);
	// 珍品商: 紫の外套の旅の商人
	add("珍品商 ゼノ", Role::MaterialShop, 0, Vector3(20.0f, 0.0f, -11.0f), XM_PI, 1.0f,
		VillagerStyle(XMFLOAT4(0.40f, 0.22f, 0.48f, 1.0f), XMFLOAT4(0.20f, 0.16f, 0.24f, 1.0f), XMFLOAT4(0.70f, 0.70f, 0.72f, 1.0f), XMFLOAT4(0.85f, 0.70f, 0.30f, 1.0f)),
		Vector3(20.0f, 0.0f, -13.3f), 1.8f, false);

	AddCityWalkers();
}

// 街を行き交う人たち(人込み)。話しかけられない。道ごとに間をあけて並べる
void TownMap::AddCityWalkers()
{
	static const XMFLOAT4 kTorso[] =
	{
		XMFLOAT4(0.55f, 0.22f, 0.18f, 1.0f), XMFLOAT4(0.25f, 0.35f, 0.55f, 1.0f), XMFLOAT4(0.30f, 0.45f, 0.28f, 1.0f),
		XMFLOAT4(0.62f, 0.52f, 0.30f, 1.0f), XMFLOAT4(0.45f, 0.30f, 0.50f, 1.0f), XMFLOAT4(0.70f, 0.66f, 0.58f, 1.0f),
		XMFLOAT4(0.35f, 0.28f, 0.22f, 1.0f), XMFLOAT4(0.20f, 0.45f, 0.50f, 1.0f),
	};
	static const XMFLOAT4 kLegs[] =
	{
		XMFLOAT4(0.22f, 0.20f, 0.18f, 1.0f), XMFLOAT4(0.30f, 0.26f, 0.20f, 1.0f), XMFLOAT4(0.20f, 0.22f, 0.30f, 1.0f),
	};
	static const XMFLOAT4 kHair[] =
	{
		XMFLOAT4(0.15f, 0.11f, 0.08f, 1.0f), XMFLOAT4(0.45f, 0.28f, 0.12f, 1.0f), XMFLOAT4(0.85f, 0.75f, 0.45f, 1.0f),
		XMFLOAT4(0.60f, 0.60f, 0.62f, 1.0f), XMFLOAT4(0.55f, 0.18f, 0.10f, 1.0f),
	};
	// { 道の番号, 道の上の始めの位置, 速さ, 大きさ }
	struct W { int path; float pos; float speed; float scale; };
	static const W kWalkers[] =
	{
		{ 0, 0.0f, 1.25f, 1.0f }, { 0, 17.0f, 1.10f, 0.95f }, { 0, 33.0f, 1.35f, 1.05f }, { 0, 52.0f, 1.15f, 0.72f },
		{ 0, 70.0f, 1.20f, 0.98f }, { 0, 84.0f, 1.05f, 0.92f },
		{ 1, 0.0f, 0.90f, 0.95f }, { 1, 20.0f, 1.00f, 1.02f }, { 1, 41.0f, 1.30f, 0.70f },
		{ 2, 0.0f, 0.95f, 0.97f }, { 2, 16.0f, 1.10f, 1.0f }, { 2, 31.0f, 1.00f, 0.93f },
		{ 3, 10.0f, 1.10f, 1.0f }, { 3, 80.0f, 0.95f, 0.96f },
		{ 4, 6.0f, 0.90f, 0.94f },
		{ 5, 0.0f, 0.85f, 1.0f },
		{ 6, 12.0f, 1.10f, 0.97f },
		{ 7, 0.0f, 0.95f, 1.0f }, { 7, 13.0f, 1.10f, 0.72f },
	};
	int k = 0;
	for (const W& w : kWalkers)
	{
		Npc n;
		n.name = "町の人";
		n.role = Role::Villager;
		n.talkId = 0;
		n.position = Vector3(0.0f, 0.0f, 0.0f);
		n.baseYaw = 0.0f;
		n.yaw = 0.0f;
		n.scale = w.scale;
		n.talkPoint = Vector3(0.0f, -100.0f, 0.0f);
		n.talkRadius = 0.0f;   // 話しかけられない
		n.drawWeapon = false;
		n.model.SetStyle(VillagerStyle(kTorso[k % 8], kLegs[(k * 5 + 1) % 3], kHair[(k * 3 + 2) % 5], kTorso[(k + 3) % 8]));
		n.phase = RandomRange(0.0f, XM_2PI);
		n.walkPath = w.path;
		n.walkPos = w.pos;
		n.walkSpeed = w.speed;
		// 最初の向きを道の向きに合わせておく(いきなり振り向かない)
		float x, z, dx, dz;
		PathPoint(kCityPaths[w.path], w.pos, x, z, dx, dz);
		n.yaw = atan2f(dx, dz);
		m_Npcs.push_back(n);
		k++;
	}
}

// 光る石(loot 27..31)の場所に、まだ拾っていなければキラキラを出す
void TownMap::AddStoneSparkles()
{
	for (const PropLayout::Interact& it : m_Layout.GetInteracts())
	{
		if (it.id < 27 || it.id > 31 || Progress::IsLooted(it.id)) continue;
		float k = 0.7f + 0.3f * sinf(m_Time * 3.0f + (float)it.id);
		float bob = 0.25f + 0.08f * sinf(m_Time * 2.0f + (float)it.id * 1.7f);
		FireFx::AddSprite(XMFLOAT3(it.position.x, it.position.y + bob, it.position.z), 0.55f * k, XMFLOAT3(1.0f * k, 0.85f * k, 0.45f * k));
		FireFx::AddSprite(XMFLOAT3(it.position.x, it.position.y + bob + 0.05f, it.position.z), 0.22f, XMFLOAT3(1.0f, 1.0f, 0.9f));
	}
}
