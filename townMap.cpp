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
#include <cmath>

using namespace Combat;

const Vector3 TownMap::kSpawn(0.0f, 0.0f, -13.0f);
const float TownMap::kSpawnYaw = 0.0f; // 北(町長の館・噴水の方)を向く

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
}

// ---------------------------------------------------------------------------
void TownMap::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;

	Player* player = Manager::GetGameObject<Player>();
	Vector3 pp = player ? player->GetPosition() : Vector3(0.0f, 0.0f, 0.0f);

	for (Npc& n : m_Npcs)
	{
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
		if (n.role == Role::Guard || n.role == Role::SkillMaster)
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
	DrawShopGoods();
	FieldMap::DrawChests(m_Layout, m_Time);

	// 町の人
	for (const Npc& n : m_Npcs) n.model.Draw(XMFLOAT3(0.0f, 0.0f, 0.0f), n.drawWeapon);

	// 炎(街灯・松明・火床)と噴水の水しぶき: 不透明な物を全部描いてから重ねる
	FireFx::Begin();
	m_Layout.DrawFires(m_Time);
	m_Layout.DrawSparkles(m_Time);
	AddFountainSpray();
	FireFx::End();
}
