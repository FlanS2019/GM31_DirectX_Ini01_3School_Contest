// fieldMap.cpp
#include "main.h"
#include "fieldMap.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "propModel.h"
#include "fireFx.h"
#include "camera.h"
#include "goblin.h"
#include "loot.h"
#include "progress.h"
#include "world.h"
#include "breakable.h"
#include "quest.h"
#include <cmath>

const PropLayout* FieldMap::s_Active = nullptr;
float FieldMap::s_LidOpen[64] = {};
const char* FieldMap::s_NextFile = nullptr;
bool FieldMap::s_NextSky = true;

namespace
{
	const float kChestScale = 0.55f;
	// KayKit ‚Ì•ó” ‚Ì‚Ó‚½‚Ì’±”Ô(‰œ‚Ìã‚Ì‰)
	const float kHingeY = 0.60f;
	const float kHingeZ = 0.60f;
	const float kLidOpenAngle = 1.75f;
}

// ---------------------------------------------------------------------------
// ‹¤’Ê‚Ì“¹‹ï
// ---------------------------------------------------------------------------
void FieldMap::OpenChest(int id)
{
	if (id >= 0 && id < 64) s_LidOpen[id] = 0.0f;
}

void FieldMap::ResetChestAnims()
{
	for (int i = 0; i < 64; i++) s_LidOpen[i] = -1.0f;
}

void FieldMap::UpdateChestAnims(float dt)
{
	for (int i = 0; i < 64; i++)
	{
		if (s_LidOpen[i] >= 0.0f && s_LidOpen[i] < 5.0f) s_LidOpen[i] += dt;
	}
}

void FieldMap::DrawChests(const PropLayout& layout, float time)
{
	for (const PropLayout::Interact& it : layout.GetInteracts())
	{
		if (!Loot::IsChest(it.id)) continue;
		XMMATRIX place = XMMatrixRotationY(it.yaw) * XMMatrixTranslation(it.position.x, it.position.y, it.position.z);
		XMMATRIX scale = XMMatrixScaling(kChestScale, kChestScale, kChestScale);
		PropModel::Draw("kk_chest", scale * place);

		// ‚Ó‚½: ŠJ‚¯‚½” ‚Í‰œ‚Ì‰‚ğ²‚ÉŠJ‚­(ŠJ‚¯‚½uŠÔ‚Í‚Ï‚©‚Á‚Æ“®‚­)
		float open = 0.0f;
		if (Progress::IsLooted(it.id))
		{
			float t = (it.id < 64 && s_LidOpen[it.id] >= 0.0f) ? s_LidOpen[it.id] : 1.0f;
			float u = Combat::Saturate(t / 0.35f);
			open = kLidOpenAngle * (1.0f - (1.0f - u) * (1.0f - u)) + sinf(u * XM_PI) * 0.15f;
		}
		XMMATRIX lid = scale * XMMatrixTranslation(0.0f, -kHingeY * kChestScale, -kHingeZ * kChestScale) * XMMatrixRotationX(open)
			* XMMatrixTranslation(0.0f, kHingeY * kChestScale, kHingeZ * kChestScale) * place;
		PropModel::Draw("kk_chest_lid", lid);
	}

	// ‚Ü‚¾ŠJ‚¯‚Ä‚¢‚È‚¢•ó” ‚Ì‚Ü‚í‚è‚É¬‚³‚ÈŒõ(Œ©‚Â‚¯‚â‚·‚­)
	FireFx::Begin();
	int k = 0;
	for (const PropLayout::Interact& it : layout.GetInteracts())
	{
		if (!Loot::IsChest(it.id) || Progress::IsLooted(it.id)) continue;
		for (int i = 0; i < 3; i++)
		{
			float ph = time * 0.6f + i * 0.33f + k * 0.21f;
			float u = ph - floorf(ph);
			float a = (float)i * 2.1f + k;
			XMFLOAT3 p(it.position.x + sinf(a) * 0.35f, it.position.y + 0.4f + u * 0.9f, it.position.z + cosf(a) * 0.35f);
			float f = sinf(u * XM_PI) * 0.55f;
			FireFx::AddSprite(p, 0.16f, XMFLOAT3(1.0f * f, 0.85f * f, 0.40f * f));
		}
		k++;
	}
	FireFx::End();
}

void FieldMap::SpawnGoblins(const PropLayout& layout)
{
	for (const PropLayout::GoblinSpawn& g : layout.GetGoblins())
	{
		// 5 –Ø”  / 6 ’M: ‰ó‚¹‚é•¨(ƒSƒuƒŠƒ“‚Å‚Í‚È‚¢)B‹·ŠÔ‚Ì¢ŠE‚Å‚Í¯‹û‚ÌŒ‹»‚ªo‚é
		if (g.type == 5 || g.type == 6)
		{
			Breakable* b = Manager::AddGameObject<Breakable>();
			b->Setup(g.type == 5 ? Breakable::Kind::Crate : Breakable::Kind::Barrel, Vector3(g.x, 0.0f, g.z), g.yaw,
				World::GetHere() == World::RiftPlace ? 1 : 0);
			continue;
		}
		// •°‚«‰Î‚Ì‚»‚Î‚È‚çÀ‚Á‚Ä‹x‚ñ‚Å‚¢‚é
		bool sitting = false;
		for (const PropLayout::Fire& f : layout.GetFires())
		{
			float dx = f.position.x - g.x, dz = f.position.z - g.z;
			if (dx * dx + dz * dz < 3.0f * 3.0f) sitting = true;
		}
		// í—Ş: 0 Œ•m / 1 “ŠÎ•º / 2 ƒSƒuƒŠƒ“‰¤(XBˆê“x“|‚·‚Æ‚à‚¤o‚È‚¢) / 3 ‰e‚ÌŒ•m / 4 ‰e‚Ì“ŠÎ•º(‹·ŠÔ‚Ì¢ŠE)
		int rank = (g.type == 2) ? 1 : (g.type >= 3 ? 2 : 0);
		if (g.type == 2 && (Progress::IsLooted(Progress::FlagShardElite) || Progress::GetStory() < Progress::ToStage2)) continue;
		bool thrower = (g.type == 1 || g.type == 4);
		Goblin* goblin = Manager::AddGameObject<Goblin>();
		goblin->Setup(thrower ? Goblin::Type::Thrower : Goblin::Type::Swordsman, Vector3(g.x, 0.0f, g.z), g.yaw, sitting && g.type == 0);
		if (rank > 0) goblin->SetRank(rank);
	}
}

// ---------------------------------------------------------------------------
// XE‰Æ‚Ì’†‚Ì’n}
// ---------------------------------------------------------------------------
void FieldMap::Init()
{
	BlockMesh::Init();
	m_Layer = 1;
	m_Time = 0.0f;
	m_File = s_NextFile;
	m_Sky = s_NextSky;
	ResetChestAnims();

	if (m_File) m_Layout.Load(m_File);
	m_Colliders.clear();
	for (const PropLayout::Box& b : m_Layout.GetColliders()) m_Colliders.push_back({ b.minX, b.minZ, b.maxX, b.maxZ });
	Player::SetColliders(&m_Colliders);
	Camera::SetBlockers(&m_Layout.GetBlockers());
	Camera::SetFarClip(m_Sky ? kOutdoorFarClip : Camera::kFarClip);
	SetActiveLayout(&m_Layout);
	SpawnGoblins(m_Layout);
}

void FieldMap::Uninit()
{
	Player::SetColliders(nullptr);
	Camera::SetBlockers(nullptr);
	Camera::SetFarClip(Camera::kFarClip);
	if (s_Active == &m_Layout) SetActiveLayout(nullptr);
	m_Layout.Clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void FieldMap::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;
	UpdateChestAnims(dt);
	m_Layout.AddLights(m_Time);
}

void FieldMap::DrawSkyDome(const XMFLOAT3& eye)
{
	// ˆÈ‘O‚ÍŒ´“_‚ÉŒÅ’è‚µ‚½”¼Œa110‚Ì”¼‹…‚¾‚Á‚½‚Ì‚ÅA‘Œ´‚Ì“ì‚Ì’[‚©‚ç–k‚ğŒ©‚é‚Æ
	// ‹ó‚Ì‰œ‚ªƒJƒƒ‰‚Ì•`‰æ‹——£(160)‚ÌŠO‚Éo‚ÄA•‚¢ŒŠ(‘å‚«‚È•‚¢”¼‰~)‚ªŒ©‚¦‚Ä‚¢‚½B
	// ƒJƒƒ‰‚Ì^ã‚É’u‚¢‚Ä•`‰æ‹——£‚Ì“à‘¤‚Éû‚ßA[“x‚ğ‘‚©‚¸‚Éˆê”Ô‰œ‚É“\‚éB
	const float kRadius = 200.0f;   // •`‰æ‹——£(’¬EX‚Å‚Í 240)‚Ì“à‘¤
	Renderer::SetDepthEnable(false);
	PropModel::DrawUnlit("env_skydome", XMMatrixScaling(kRadius, kRadius, kRadius) * XMMatrixTranslation(eye.x, -12.0f, eye.z));
	Renderer::SetDepthEnable(true);
}

// ---------------------------------------------------------------------------
// — ƒ{ƒXE‹·ŠÔ‚Ì¢ŠE‚ÌŒõ(ŒÃ‚¢Õ’d‚ÌŒ‡•ĞE¯‚ÌÕ’d‚ÌŒ‹»E‹·ŠÔ‚Ì”à‚Ì‰Q)
// ---------------------------------------------------------------------------
void FieldMap::DrawSecretFx(const PropLayout& layout, float time)
{
	FireFx::Begin();
	// ‘fŞ‚ÌÌ‚ê‚éêŠ: ‚Ü‚¾Ì‚Á‚Ä‚¢‚È‚¯‚ê‚ÎA‚¿‚ç‚¿‚çŒõ‚é(“S = ò / —ì–Ø = á—tF / ¯‹û = Â”’)
	for (const PropLayout::Interact& it : layout.GetInteracts())
	{
		bool treasure = (it.id == Loot::TreasureId && Quest::GetState(Quest::Treasure) == Progress::QuestActive && !Progress::IsLooted(it.id));
		if (!treasure && (!Loot::IsGatherPoint(it.id) || Loot::IsGathered(it.id))) continue;
		int mat = Loot::GatherMaterial(it.id);
		XMFLOAT3 c = treasure ? XMFLOAT3(1.0f, 0.85f, 0.45f)
			: (mat == Progress::MatIron) ? XMFLOAT3(1.0f, 0.62f, 0.28f)
			: (mat == Progress::MatBark) ? XMFLOAT3(0.70f, 1.0f, 0.55f) : XMFLOAT3(0.55f, 0.85f, 1.0f);
		float baseY = (mat == Progress::MatBark) ? 1.2f : 0.5f;
		for (int k = 0; k < 4; k++)
		{
			// ‚«‚ç‚ß‚«‚ÍˆÊ’u‚ğ•Ï‚¦‚È‚ª‚çA’Z‚­Œõ‚Á‚Ä‚ÍÁ‚¦‚é
			float ph = time * 1.3f + k * 0.25f + it.id * 0.37f;
			float u = ph - floorf(ph);
			float seed = floorf(ph) * 1.7f + k * 2.3f;
			float a = it.yaw + sinf(seed) * 2.5f;
			float rr = 0.25f + 0.35f * (0.5f + 0.5f * sinf(seed * 1.3f));
			float y = baseY + 0.5f * (0.5f + 0.5f * cosf(seed * 0.9f)) + u * 0.25f;
			float f = sinf(u * XM_PI) * (treasure ? 0.45f : 0.75f);
			FireFx::AddSprite(XMFLOAT3(it.position.x + sinf(a) * rr, it.position.y + y, it.position.z + cosf(a) * rr), 0.16f + 0.08f * f,
				XMFLOAT3(c.x * f, c.y * f, c.z * f));
		}
	}
	// Õ’d‚Ì‚­‚Ú‚İ: W‚ß‚½Œ‡•Ğ(Œ‹»)‚Í–¾‚é‚­A‚Ü‚¾‚Ì•¨‚ÍˆÃ‚­Œõ‚é
	for (const PropLayout::Interact& it : layout.GetInteracts())
	{
		if (it.id != 34 && it.id != 38) continue;
		bool star = (it.id == 38);
		bool have[3];
		if (star) { have[0] = Progress::IsLooted(35); have[1] = Progress::IsLooted(36); have[2] = Progress::IsLooted(37); }
		else { have[0] = Progress::IsLooted(Progress::FlagKidReward); have[1] = Progress::IsLooted(Progress::FlagShardForest); have[2] = Progress::IsLooted(Progress::FlagShardElite); }
		int count = (have[0] ? 1 : 0) + (have[1] ? 1 : 0) + (have[2] ? 1 : 0);
		bool spent = star ? Progress::IsLooted(Progress::FlagRiftArmor) : Progress::HasVoidKey();
		for (int k = 0; k < 3; k++)
		{
			float a = it.yaw + (k - 1) * 0.9f;
			XMFLOAT3 p(it.position.x + sinf(a) * 0.55f, it.position.y + 1.25f, it.position.z + cosf(a) * 0.55f);
			float pulse = 0.75f + 0.25f * sinf(time * 3.0f + k * 2.0f);
			XMFLOAT3 c = star ? XMFLOAT3(0.55f, 0.85f, 1.0f) : XMFLOAT3(0.80f, 0.50f, 1.0f);
			float k2 = have[k] ? (spent ? 0.45f : 1.0f) * pulse : 0.12f;
			FireFx::AddSprite(p, have[k] ? 0.32f : 0.18f, XMFLOAT3(c.x * k2, c.y * k2, c.z * k2));
		}
		// O‚Â‚»‚ë‚Á‚½(‚Ü‚¾g‚Á‚Ä‚¢‚È‚¢): Õ’d‚©‚çŒõ‚Ì’Œ‚ª—§‚Â
		if (count >= 3 && !spent)
		{
			for (int i = 0; i < 10; i++)
			{
				float u = fmodf(time * 0.5f + i * 0.1f, 1.0f);
				float f = sinf(u * XM_PI) * 0.7f;
				FireFx::AddSprite(XMFLOAT3(it.position.x, it.position.y + 1.4f + u * 6.0f, it.position.z), 0.45f,
					XMFLOAT3(0.75f * f, 0.55f * f, 1.0f * f));
			}
		}
	}
	// ‹·ŠÔ‚Ì”à: X‚Å‚Í‹•‚ë‚ÌŒ®‚ğ‚Á‚Ä‚¢‚é‚¾‚¯ŠJ‚­B‹·ŠÔ‚Ì¢ŠE‚Å‚Í‹A‚è“¹‚Æ‚µ‚Ä‚¢‚Â‚àŠJ‚¢‚Ä‚¢‚é
	for (const PropLayout::Exit& e : layout.GetExits())
	{
		bool toRift = (e.place == World::RiftPlace);
		bool back = (e.spawn == 12);
		if (!(toRift && Progress::HasVoidKey()) && !back) continue;
		const float cy = 1.9f, r = 1.25f;
		for (int i = 0; i < 40; i++)
		{
			float a = (float)i / 40.0f * XM_2PI + time * 0.8f;
			float w = 0.6f + 0.4f * sinf(time * 4.0f + i * 0.7f);
			FireFx::AddSprite(XMFLOAT3(e.x + cosf(a) * r, cy + sinf(a) * r * 1.25f, e.z), 0.30f, XMFLOAT3(0.45f * w, 0.75f * w, 1.0f * w));
		}
		for (int i = 0; i < 24; i++)
		{
			float u = fmodf(time * 0.35f + i / 24.0f, 1.0f);
			float a = u * 9.0f + i;
			float rr = r * (1.0f - u);
			float f = (1.0f - u) * 0.8f;
			FireFx::AddSprite(XMFLOAT3(e.x + cosf(a) * rr, cy + sinf(a) * rr * 1.25f, e.z), 0.22f, XMFLOAT3(0.70f * f, 0.40f * f, 1.0f * f));
		}
		Renderer::AddPointLight(XMFLOAT3(e.x, cy, e.z - 0.8f), XMFLOAT3(0.6f, 0.7f, 1.4f), 8.0f);
	}
	FireFx::End();
}

void FieldMap::GetEye(XMFLOAT3& outEye, XMFLOAT3& outForward)
{
	outEye = XMFLOAT3(0.0f, 0.0f, 0.0f);
	outForward = XMFLOAT3(0.0f, 0.0f, 0.0f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;
	Vector3 p = camera->GetPosition();
	Vector3 f = camera->GetForward();
	outEye = XMFLOAT3(p.x, p.y, p.z);
	outForward = XMFLOAT3(f.x, f.y, f.z);
}

void FieldMap::Draw()
{
	BlockMesh::Begin();
	XMFLOAT3 eye, forward;
	GetEye(eye, forward);
	if (m_Sky) DrawSkyDome(eye);
	m_Layout.Draw(eye, forward);
	DrawChests(m_Layout, m_Time);
	DrawSecretFx(m_Layout, m_Time);

	FireFx::Begin();
	m_Layout.DrawFires(m_Time);
	m_Layout.DrawSparkles(m_Time);
	FireFx::End();
}
