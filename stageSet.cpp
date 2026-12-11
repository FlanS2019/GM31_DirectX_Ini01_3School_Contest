// stageSet.cpp
#include "main.h"
#include "stageSet.h"
#include "arena.h"
#include "propModel.h"
#include "renderer.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "gameTime.h"
#include "combat.h"
#include "fireFx.h"
#include <cmath>

using namespace Combat;

namespace
{
	const float kGateOpenTime = 2.6f;
	const float kLavaRadius = 16.2f;
	const int kLavaSegments = 56;
	const float kFurnaceRadius = 22.5f;
	const float kFurnaceAngles[StageSet::kFurnaceCount] = { 0.95f, -0.95f, 2.25f, -2.25f };

	XMFLOAT3 Scale3(const XMFLOAT3& c, float k) { return XMFLOAT3(c.x * k, c.y * k, c.z * k); }

	// ブロック用の色を、テクスチャに掛ける色に直す
	const float kModelGain = 2.4f;
	const char* kRocks[3] = { "nt_rock_medium_1", "nt_rock_medium_2", "nt_rock_medium_3" };
}

void StageSet::AddProp(const XMFLOAT3& center, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission, const char* model, const XMFLOAT3& rotation)
{
	Prop p;
	p.center = center;
	p.size = size;
	p.color = color;
	p.emission = emission;
	p.mesh = model ? PropModel::Get(model) : nullptr;
	p.rotation = rotation;
	if (p.mesh) p.color = XMFLOAT4(color.x * kModelGain, color.y * kModelGain, color.z * kModelGain, color.w);
	m_Props.push_back(p);
}

void StageSet::FurnacePosition(int index, float& outX, float& outZ, float& outYaw)
{
	float a = kFurnaceAngles[index];
	outX = sinf(a) * kFurnaceRadius;
	outZ = cosf(a) * kFurnaceRadius;
	outYaw = a;
}

Vector3 StageSet::GetFurnaceMouth(int index)
{
	float x, z, yaw;
	FurnacePosition(index, x, z, yaw);
	return Vector3(x - sinf(yaw) * 2.3f, 1.4f, z - cosf(yaw) * 2.3f);
}

void StageSet::Init()
{
	BlockMesh::Init();
	m_Theme = Arena::GetTheme();
	m_Props.clear();
	BuildGate();
	if (m_Theme == Arena::ThemeForge)
	{
		BuildForge();
		BuildTemple();
	}
	else
	{
		BuildMine();
	}

	m_GateOpen = -1.0f;
	m_CrestTime = -1.0f;
	for (int i = 0; i < kFurnaceCount; i++)
	{
		m_FurnaceLit[i] = 0.0f;
		m_FurnaceIgniting[i] = false;
	}
}

void StageSet::Uninit()
{
	m_Props.clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

// ---------------------------------------------------------------------------
void StageSet::BuildGate()
{
	const float z = kGateZ;
	XMFLOAT4 stone = (m_Theme == Arena::ThemeForge) ? XMFLOAT4(0.15f, 0.12f, 0.11f, 1.0f) : XMFLOAT4(0.30f, 0.26f, 0.21f, 1.0f);
	XMFLOAT4 stoneLight = (m_Theme == Arena::ThemeForge) ? XMFLOAT4(0.19f, 0.15f, 0.13f, 1.0f) : XMFLOAT4(0.36f, 0.31f, 0.25f, 1.0f);
	XMFLOAT3 none(0.0f, 0.0f, 0.0f);

	for (int side = -1; side <= 1; side += 2)
	{
		float x = 5.6f * side;
		AddProp(XMFLOAT3(x, 6.5f, z), XMFLOAT3(3.2f, 13.0f, 3.2f), stone, none, "kk_pillar");
		AddProp(XMFLOAT3(x, 0.4f, z), XMFLOAT3(3.9f, 0.8f, 3.9f), stoneLight, none, "kk_floor_foundation_allsides");
		AddProp(XMFLOAT3(x, 13.3f, z), XMFLOAT3(3.9f, 0.6f, 3.9f), stoneLight, none, "kk_floor_foundation_allsides");
	}
	AddProp(XMFLOAT3(0.0f, 13.0f, z), XMFLOAT3(14.6f, 2.2f, 3.4f), stone, none, "kk_wall");
	AddProp(XMFLOAT3(0.0f, 11.6f, z), XMFLOAT3(8.4f, 0.8f, 3.0f), stoneLight, none, "kk_floor_foundation_allsides");
}

void StageSet::BuildForge()
{
	XMFLOAT3 none(0.0f, 0.0f, 0.0f);
	const XMFLOAT4 iron(0.13f, 0.12f, 0.12f, 1.0f);
	const XMFLOAT4 ironLight(0.20f, 0.18f, 0.17f, 1.0f);

	// 炉(本体と煙突)
	for (int i = 0; i < kFurnaceCount; i++)
	{
		float x, z, yaw;
		FurnacePosition(i, x, z, yaw);
		AddProp(XMFLOAT3(x, 2.5f, z), XMFLOAT3(4.6f, 5.0f, 4.6f), iron, none, "kk_floor_foundation_allsides", XMFLOAT3(0.0f, yaw, 0.0f));
		AddProp(XMFLOAT3(x, 5.2f, z), XMFLOAT3(5.0f, 0.5f, 5.0f), ironLight, none, "kk_floor_foundation_allsides", XMFLOAT3(0.0f, yaw, 0.0f));
		AddProp(XMFLOAT3(x + sinf(yaw) * 0.8f, 8.5f, z + cosf(yaw) * 0.8f), XMFLOAT3(1.6f, 6.5f, 1.6f), iron, none, "kk_pillar");
	}

	// 金床(左右と手前)
	const float anvilAngles[3] = { 1.6f, -1.6f, 3.14f };
	for (int i = 0; i < 3; i++)
	{
		float a = anvilAngles[i];
		float x = sinf(a) * 19.6f;
		float z = cosf(a) * 19.6f;
		AddProp(XMFLOAT3(x, 0.52f, z), XMFLOAT3(1.8f, 1.05f, 0.9f), XMFLOAT4(0.40f, 0.38f, 0.38f, 1.0f), none, "fp_anvil", XMFLOAT3(0.0f, a, 0.0f));
	}
}

void StageSet::BuildMine()
{
	XMFLOAT3 none(0.0f, 0.0f, 0.0f);
	const XMFLOAT4 wood(0.36f, 0.25f, 0.15f, 1.0f);
	const XMFLOAT4 woodDark(0.24f, 0.17f, 0.11f, 1.0f);
	const XMFLOAT4 rock(0.30f, 0.27f, 0.24f, 1.0f);
	const XMFLOAT4 rail(0.25f, 0.24f, 0.26f, 1.0f);

	// 坑木の枠(柱2本+梁)。アリーナの柱の間に置く
	for (int i = 0; i < 10; i++)
	{
		float a = (float)i / 10.0f * XM_2PI + 0.18f + XM_PI / 10.0f;
		if (cosf(a) > 0.8f) continue; // 奥の門の前は空ける
		float r = 21.5f;
		float cx = sinf(a) * r, cz = cosf(a) * r;
		float tx = cosf(a), tz = -sinf(a); // 接線方向
		for (int s = -1; s <= 1; s += 2)
		{
			AddProp(XMFLOAT3(cx + tx * 1.6f * s, 2.2f, cz + tz * 1.6f * s), XMFLOAT3(0.5f, 4.4f, 0.5f), wood, none, "mv_corner_exteriorwide_wood", XMFLOAT3(0.0f, a, 0.0f));
		}
		// 梁: 縦の柱のモデルを横に寝かせる
		AddProp(XMFLOAT3(cx, 4.5f, cz), XMFLOAT3(0.5f, 3.9f + 0.5f, 0.5f), woodDark, none, "mv_corner_exteriorwide_wood", XMFLOAT3(0.0f, a, XM_PIDIV2));
		// 坑道の奥の暗がり
		AddProp(XMFLOAT3(sinf(a) * (r + 0.8f), 2.2f, cosf(a) * (r + 0.8f)), XMFLOAT3(fabsf(tx) * 2.8f + 0.3f, 4.2f, fabsf(tz) * 2.8f + 0.3f), XMFLOAT4(0.02f, 0.02f, 0.02f, 1.0f), none);
	}

	// トロッコの線路(手前の左右に弧を描いて)と、ひっくり返ったトロッコ
	for (int side = -1; side <= 1; side += 2)
	{
		for (int k = 0; k < 9; k++)
		{
			float a = XM_PI + side * (0.45f + k * 0.12f);
			float r = 16.6f;
			float x = sinf(a) * r, z = cosf(a) * r;
			// 枕木(線路に直角)と、その上の2本のレール
			AddProp(XMFLOAT3(x, 0.08f, z), XMFLOAT3(0.35f, 0.12f, 1.3f), woodDark, none, "mv_floor_wooddark", XMFLOAT3(0.0f, a, 0.0f));
			AddProp(XMFLOAT3(sinf(a) * (r - 0.4f), 0.18f, cosf(a) * (r - 0.4f)), XMFLOAT3(0.9f, 0.1f, 0.9f), rail, none);
			AddProp(XMFLOAT3(sinf(a) * (r + 0.4f), 0.18f, cosf(a) * (r + 0.4f)), XMFLOAT3(0.9f, 0.1f, 0.9f), rail, none);
		}
		float ca = XM_PI + side * 1.6f;
		AddProp(XMFLOAT3(sinf(ca) * 16.8f, 0.7f, cosf(ca) * 16.8f), XMFLOAT3(1.6f, 1.1f, 1.2f), XMFLOAT4(0.30f, 0.27f, 0.25f, 1.0f), none, "kk_box_large", XMFLOAT3(0.0f, ca, 0.0f));
		AddProp(XMFLOAT3(sinf(ca) * 16.8f, 1.3f, cosf(ca) * 16.8f), XMFLOAT3(1.3f, 0.3f, 0.9f), XMFLOAT4(0.20f, 0.30f, 0.45f, 1.0f), XMFLOAT3(0.10f, 0.20f, 0.45f));
	}

	// ルインに侵された結晶(青紫に光る)と岩の山
	for (int i = 0; i < 14; i++)
	{
		float a = (float)i / 14.0f * XM_2PI + 0.4f;
		if (cosf(a) > 0.85f) continue;
		float r = 15.6f + (i % 3) * 0.9f;
		float x = sinf(a) * r, z = cosf(a) * r;
		float h = 0.8f + (float)(i % 4) * 0.45f;
		AddProp(XMFLOAT3(x, 0.5f, z), XMFLOAT3(1.8f, 1.1f, 1.6f), rock, none, kRocks[i % 3], XMFLOAT3(0.0f, a * 2.0f, 0.0f));
		AddProp(XMFLOAT3(x + 0.3f, 1.0f + h * 0.5f, z), XMFLOAT3(0.35f, h, 0.35f), XMFLOAT4(0.45f, 0.35f, 0.85f, 1.0f), XMFLOAT3(0.35f, 0.22f, 0.75f));
		AddProp(XMFLOAT3(x - 0.3f, 0.9f + h * 0.3f, z + 0.25f), XMFLOAT3(0.25f, h * 0.6f, 0.25f), XMFLOAT4(0.45f, 0.35f, 0.85f, 1.0f), XMFLOAT3(0.30f, 0.18f, 0.65f));
	}
}

void StageSet::BuildTemple()
{
	XMFLOAT3 none(0.0f, 0.0f, 0.0f);
	const XMFLOAT4 marble(0.46f, 0.43f, 0.40f, 1.0f);
	const XMFLOAT4 marbleDark(0.32f, 0.30f, 0.28f, 1.0f);
	// 古代の石柱(古代文字の帯が青白く光る)。炉の間に
	for (int i = 0; i < 8; i++)
	{
		float a = (float)i / 8.0f * XM_2PI + XM_PI / 8.0f;
		if (cosf(a) > 0.8f) continue;
		float r = 23.0f;
		float x = sinf(a) * r, z = cosf(a) * r;
		float h = (i % 3 == 1) ? 6.0f : 11.0f; // 折れた柱も混ぜる
		AddProp(XMFLOAT3(x, h * 0.5f, z), XMFLOAT3(1.6f, h, 1.6f), marble, none, "kk_pillar", XMFLOAT3(0.0f, a, 0.0f));
		AddProp(XMFLOAT3(x, 0.3f, z), XMFLOAT3(2.2f, 0.6f, 2.2f), marbleDark, none, "kk_floor_foundation_allsides", XMFLOAT3(0.0f, a, 0.0f));
		AddProp(XMFLOAT3(x, h * 0.55f, z), XMFLOAT3(1.66f, 0.25f, 1.66f), XMFLOAT4(0.6f, 0.8f, 1.0f, 1.0f), XMFLOAT3(0.25f, 0.45f, 0.70f));
		if (h > 8.0f) AddProp(XMFLOAT3(x, h + 0.25f, z), XMFLOAT3(2.2f, 0.5f, 2.2f), marbleDark, none, "kk_floor_foundation_allsides", XMFLOAT3(0.0f, a, 0.0f));
		else AddProp(XMFLOAT3(x + 1.4f, 0.4f, z + 0.6f), XMFLOAT3(1.5f, 0.8f, 1.5f), marble, none, "kk_rubble_large", XMFLOAT3(0.0f, a, 0.0f)); // 崩れた欠片
	}
}

// ---------------------------------------------------------------------------
void StageSet::OpenGate()
{
	if (m_GateOpen >= 0.0f) return;
	m_GateOpen = 0.0f;
}

void StageSet::Ignite(int index)
{
	if (index < 0 || index >= kFurnaceCount) return;
	m_FurnaceIgniting[index] = true;
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 mouth = GetFurnaceMouth(index);
		effects->SpawnColoredFlash(mouth, 3.0f, XMFLOAT3(1.0f, 0.55f, 0.15f), 0.4f);
		effects->SpawnSparks(mouth, mouth * -0.05f + Vector3(0.0f, 1.0f, 0.0f), 30, SparkStyle::Heavy, 0.9f);
	}
}

void StageSet::IgniteAll()
{
	for (int i = 0; i < kFurnaceCount; i++)
	{
		m_FurnaceIgniting[i] = true;
		m_FurnaceLit[i] = 1.0f;
	}
}

void StageSet::ShowCrest()
{
	if (m_CrestTime >= 0.0f) return;
	m_CrestTime = 0.0f;
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnColoredFlash(GetCrestPosition(), 6.0f, XMFLOAT3(1.0f, 0.2f, 0.1f), 0.6f);
		effects->SpawnConverge(GetCrestPosition(), 40, 4.0f, SparkStyle::Damage);
	}
}

void StageSet::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;

	if (m_GateOpen >= 0.0f)
	{
		float before = m_GateOpen;
		m_GateOpen += GameTime::Dt();
		EffectManager* effects = EffectManager::Get();
		if (effects && m_GateOpen < kGateOpenTime && ((int)(m_GateOpen * 20.0f) != (int)(before * 20.0f)))
		{
			float u = m_GateOpen / kGateOpenTime;
			effects->SpawnDust(Vector3(-2.0f - u * 4.0f, 0.0f, kGateZ - 0.5f), 2, 0.8f);
			effects->SpawnDust(Vector3(2.0f + u * 4.0f, 0.0f, kGateZ - 0.5f), 2, 0.8f);
		}
	}

	for (int i = 0; i < kFurnaceCount; i++)
	{
		if (m_FurnaceIgniting[i] && m_FurnaceLit[i] < 1.0f)
		{
			m_FurnaceLit[i] += dt / 0.6f;
			if (m_FurnaceLit[i] > 1.0f) m_FurnaceLit[i] = 1.0f;
		}
	}

	if (m_CrestTime >= 0.0f) m_CrestTime += dt;

	// 鍛冶場: 溶岩から火の粉
	if (m_Theme == Arena::ThemeForge)
	{
		m_EmberTimer -= dt;
		if (m_EmberTimer <= 0.0f)
		{
			m_EmberTimer = 0.12f;
			EffectManager* effects = EffectManager::Get();
			if (effects)
			{
				float a = RandomRange(0.0f, XM_2PI);
				effects->SpawnEmbers(Vector3(sinf(a) * kLavaRadius, 0.2f, cosf(a) * kLavaRadius), 1, 0.6f, SparkStyle::Heavy);
			}
		}
	}
}

// ---------------------------------------------------------------------------
void StageSet::DrawGate()
{
	float open = (m_GateOpen >= 0.0f) ? SmoothStep01(m_GateOpen / kGateOpenTime) : 0.0f;
	const float z = kGateZ;

	// 扉の向こうの光(開くほど明るく見えてくる)
	BlockMesh::DrawBox(XMFLOAT3(0.0f, 5.6f, z + 1.2f), XMFLOAT3(8.0f, 11.2f, 0.3f), 0.0f,
		XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), XMFLOAT3(0.95f * open, 0.80f * open, 0.55f * open));

	// 左右の扉(開くと塔の中へ引き込まれる)
	XMFLOAT4 door = (m_Theme == Arena::ThemeForge) ? XMFLOAT4(0.09f, 0.08f, 0.08f, 1.0f) : XMFLOAT4(0.14f, 0.11f, 0.09f, 1.0f);
	XMFLOAT4 band(0.20f, 0.18f, 0.17f, 1.0f);
	for (int side = -1; side <= 1; side += 2)
	{
		float x = (2.0f + open * 4.1f) * side;
		PropModel::DrawFit("kk_wall", XMFLOAT3(x, 5.6f, z + 0.5f), XMFLOAT3(4.0f, 11.2f, 0.5f), 0.0f,
			XMFLOAT4(door.x * kModelGain, door.y * kModelGain, door.z * kModelGain, 1.0f));
		for (int k = 0; k < 3; k++)
		{
			BlockMesh::DrawBox(XMFLOAT3(x, 2.5f + k * 3.0f, z + 0.2f), XMFLOAT3(4.1f, 0.35f, 0.2f), 0.0f, band);
		}
	}

	// 赤い封印(扉が開くと消える)
	float seal = 1.0f - Saturate(open * 2.5f);
	if (seal > 0.0f)
	{
		float pulse = (0.6f + 0.4f * sinf(m_Time * 1.3f)) * seal;
		XMFLOAT4 col(0.5f, 0.1f, 0.05f, 1.0f);
		XMFLOAT3 glow(1.0f * pulse, 0.18f * pulse, 0.06f * pulse);
		BlockMesh::DrawBox(XMFLOAT3(0.0f, 5.2f, z + 0.18f), XMFLOAT3(0.14f, 9.0f, 0.08f), 0.0f, col, glow);
		const int runes = 20;
		for (int i = 0; i < runes; i++)
		{
			float a = (float)i / (float)runes * XM_2PI + m_Time * 0.15f;
			XMMATRIX world = XMMatrixScaling(0.55f, 0.16f, 0.06f) * XMMatrixRotationZ(a + XM_PIDIV2)
				* XMMatrixTranslation(cosf(a) * 2.2f, 5.6f + sinf(a) * 2.2f, z + 0.16f);
			BlockMesh::Draw(world, col, glow);
		}
	}

	if (open > 0.0f)
	{
		Renderer::AddPointLight(XMFLOAT3(0.0f, 4.0f, z - 1.5f), XMFLOAT3(1.2f * open, 1.0f * open, 0.7f * open), 13.0f);
	}
}

void StageSet::DrawForge()
{
	// 溶岩の溝(光の波がゆっくり回る)
	for (int i = 0; i < kLavaSegments; i++)
	{
		float a = (float)i / (float)kLavaSegments * XM_2PI;
		float wave = 0.65f + 0.35f * sinf(m_Time * 2.0f - a * 3.0f);
		BlockMesh::DrawBox(XMFLOAT3(sinf(a) * kLavaRadius, 0.02f, cosf(a) * kLavaRadius), XMFLOAT3(1.9f, 0.10f, 1.3f), a,
			XMFLOAT4(0.6f, 0.2f, 0.05f, 1.0f), XMFLOAT3(1.0f * wave, 0.36f * wave, 0.06f * wave));
	}
	Renderer::AddPointLight(XMFLOAT3(kLavaRadius, 0.8f, 0.0f), XMFLOAT3(1.4f, 0.5f, 0.1f), 9.0f);
	Renderer::AddPointLight(XMFLOAT3(-kLavaRadius, 0.8f, 0.0f), XMFLOAT3(1.4f, 0.5f, 0.1f), 9.0f);

	// 炉の口(火が入ると明るく揺らめく)
	for (int i = 0; i < kFurnaceCount; i++)
	{
		float x, z, yaw;
		FurnacePosition(i, x, z, yaw);
		float lit = m_FurnaceLit[i];
		float flicker = 0.85f + 0.15f * sinf(m_Time * 9.0f + i * 2.1f) * sinf(m_Time * 5.3f + i);
		float k = lit * flicker;
		Vector3 mouth = GetFurnaceMouth(i);
		BlockMesh::DrawBox(XMFLOAT3(mouth.x, mouth.y, mouth.z), XMFLOAT3(2.2f, 1.6f, 0.25f), yaw,
			XMFLOAT4(0.08f, 0.05f, 0.04f, 1.0f), XMFLOAT3(1.0f * k, 0.45f * k, 0.10f * k));
		BlockMesh::DrawBox(XMFLOAT3(x + sinf(yaw) * 0.8f, 11.8f, z + cosf(yaw) * 0.8f), XMFLOAT3(1.3f, 0.2f, 1.3f), 0.0f,
			XMFLOAT4(0.1f, 0.05f, 0.03f, 1.0f), XMFLOAT3(0.8f * k, 0.25f * k, 0.05f * k));
		if (lit > 0.0f)
		{
			Vector3 lp = mouth + Vector3(-sinf(yaw), 0.0f, -cosf(yaw)) * 1.2f;
			Renderer::AddPointLight(XMFLOAT3(lp.x, lp.y + 0.5f, lp.z), XMFLOAT3(2.0f * k, 0.80f * k, 0.25f * k), 10.0f);
		}
	}

	// 炉の口から上がる炎(光の粒)
	FireFx::Begin();
	for (int i = 0; i < kFurnaceCount; i++)
	{
		if (m_FurnaceLit[i] <= 0.0f) continue;
		float x, z, yaw;
		FurnacePosition(i, x, z, yaw);
		Vector3 mouth = GetFurnaceMouth(i) + Vector3(-sinf(yaw), 0.0f, -cosf(yaw)) * 0.25f;
		FireFx::AddFlame(XMFLOAT3(mouth.x, mouth.y - 0.7f, mouth.z), 1.5f, m_Time, i + 11, m_FurnaceLit[i]);
	}
	FireFx::End();
}

void StageSet::DrawCrest()
{
	if (m_CrestTime < 0.0f) return;
	float t = m_CrestTime;
	float scale = EaseOutCubic(Saturate(t / 1.2f));
	if (scale <= 0.0f) return;
	float pulse = 0.75f + 0.25f * sinf(t * 3.0f);
	Vector3 c = GetCrestPosition();
	c.y += sinf(t * 0.8f) * 0.15f;
	XMFLOAT4 col(0.35f, 0.04f, 0.03f, 1.0f);
	XMFLOAT3 glow(1.2f * pulse, 0.16f * pulse, 0.08f * pulse);

	// 外側の輪
	const int ring = 36;
	for (int i = 0; i < ring; i++)
	{
		float a = (float)i / (float)ring * XM_2PI + t * 0.4f;
		float r = 2.8f * scale;
		XMMATRIX world = XMMatrixScaling(0.5f * scale, 0.14f * scale, 0.1f) * XMMatrixRotationZ(a + XM_PIDIV2)
			* XMMatrixTranslation(c.x + cosf(a) * r, c.y + sinf(a) * r, c.z);
		BlockMesh::Draw(world, col, glow);
	}
	// 回る文字(6つ)
	for (int i = 0; i < 6; i++)
	{
		float a = (float)i / 6.0f * XM_2PI - t * 0.7f;
		float r = 3.5f * scale;
		XMMATRIX world = XMMatrixScaling(0.35f * scale, 0.35f * scale, 0.1f) * XMMatrixRotationZ(XM_PIDIV4)
			* XMMatrixTranslation(c.x + cosf(a) * r, c.y + sinf(a) * r, c.z);
		BlockMesh::Draw(world, col, glow);
	}
	// 中央の剣(下向き)
	BlockMesh::DrawBox(XMFLOAT3(c.x, c.y - 0.2f * scale, c.z), XMFLOAT3(0.32f * scale, 3.4f * scale, 0.1f), 0.0f, col, glow);
	BlockMesh::DrawBox(XMFLOAT3(c.x, c.y + 1.0f * scale, c.z), XMFLOAT3(1.6f * scale, 0.28f * scale, 0.1f), 0.0f, col, glow);
	BlockMesh::DrawBox(XMFLOAT3(c.x, c.y + 1.6f * scale, c.z), XMFLOAT3(0.4f * scale, 0.4f * scale, 0.1f), XM_PIDIV4, col, Scale3(glow, 1.3f));

	Renderer::AddPointLight(XMFLOAT3(c.x, c.y, c.z - 1.0f), XMFLOAT3(1.5f * pulse * scale, 0.2f * pulse * scale, 0.1f * pulse * scale), 14.0f);
}

void StageSet::Draw()
{
	BlockMesh::Begin();

	for (const Prop& p : m_Props)
	{
		XMMATRIX position = XMMatrixTranslation(p.center.x, p.center.y, p.center.z);
		if (p.mesh)
		{
			XMMATRIX rotation = XMMatrixRotationRollPitchYaw(p.rotation.x, p.rotation.y, p.rotation.z);
			PropModel::DrawMesh(p.mesh, PropModel::FitMatrix(p.mesh, p.size) * rotation * position, p.color, p.emission);
			BlockMesh::Begin();
			continue;
		}
		BlockMesh::Draw(XMMatrixScaling(p.size.x, p.size.y, p.size.z) * position, p.color, p.emission);
	}

	DrawGate();
	if (m_Theme == Arena::ThemeForge) DrawForge();
	DrawCrest();
	DrawModels();
}

void StageSet::DrawModels()
{
	// 3Dモデルの置物(フリー素材 CC0)。動ける範囲(半径13.5)の外にだけ置く
	auto at = [](float angle, float r, float y) { return XMFLOAT3(sinf(angle) * r, y, cosf(angle) * r); };
	if (m_Theme == Arena::ThemeRuins)
	{
		// 崩れた採掘場: 坑道の入口に木箱・樽・ツルハシ・ロープ・鎖
		PropModel::Draw("mv_prop_crate", at(2.2f, 16.0f, 0.0f), 0.3f, 1.0f);
		PropModel::Draw("fp_crate_wooden", at(2.3f, 16.4f, 0.0f), 1.2f, 1.1f);
		PropModel::Draw("fp_barrel", at(-2.2f, 15.9f, 0.0f), 0.0f, 1.1f);
		PropModel::Draw("kk_barrel_small_stack", at(-2.35f, 16.6f, 0.0f), 0.6f, 0.5f);
		PropModel::Draw("fp_pickaxe_bronze", XMMatrixRotationRollPitchYaw(0.0f, 0.0f, 0.5f) * XMMatrixTranslation(sinf(1.4f) * 15.6f, 0.45f, cosf(1.4f) * 15.6f));
		PropModel::Draw("fp_pickaxe_bronze", XMMatrixRotationRollPitchYaw(0.0f, 1.2f, -0.45f) * XMMatrixTranslation(sinf(-1.5f) * 15.4f, 0.45f, cosf(-1.5f) * 15.4f));
		PropModel::Draw("fp_rope_1", at(1.0f, 15.5f, 0.02f), 0.0f, 1.2f);
		PropModel::Draw("fp_chain_coil", at(-1.0f, 15.6f, 0.02f), 0.7f, 1.0f);
		PropModel::Draw("fp_bucket_wooden_1", at(2.6f, 15.3f, 0.0f), 0.0f, 1.2f);
		PropModel::Draw("kk_rubble_half", at(-2.8f, 19.5f, 0.0f), 1.0f, 0.6f);
		PropModel::Draw("kk_rubble_half", at(2.9f, 19.0f, 0.0f), -0.6f, 0.55f);
	}
	else if (m_Theme == Arena::ThemeForge)
	{
		// 古代遺跡の神殿: 崩れた石・旗・燭台・宝箱
		PropModel::Draw("kk_rubble_large", at(2.4f, 21.0f, 0.0f), 0.5f, 0.5f);
		PropModel::Draw("kk_rubble_half", at(-2.5f, 20.5f, 0.0f), -0.4f, 0.6f);
		for (int i = 0; i < 4; i++)
		{
			float a = 1.2f + i * 0.9f;
			PropModel::Draw("kk_banner_thin_red", at(a, 21.6f, 0.0f), a + XM_PI, 0.8f);
		}
		PropModel::Draw("kk_candle_triple", at(1.9f, 15.4f, 0.0f), 0.0f, 0.8f, XMFLOAT4(1, 1, 1, 1), XMFLOAT3(0.3f, 0.2f, 0.05f));
		PropModel::Draw("kk_candle_triple", at(-1.9f, 15.4f, 0.0f), 0.0f, 0.8f, XMFLOAT4(1, 1, 1, 1), XMFLOAT3(0.3f, 0.2f, 0.05f));
		PropModel::Draw("kk_chest_gold", at(XM_PI, 16.4f, 0.0f), 0.0f, 0.6f);
	}
}
