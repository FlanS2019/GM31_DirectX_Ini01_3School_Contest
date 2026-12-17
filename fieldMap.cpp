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
#include "effectManager.h"
#include "battleSound.h"
#include "dayNight.h"
#include <cmath>

const PropLayout* FieldMap::s_Active = nullptr;
FieldMap* FieldMap::s_Instance = nullptr;
float FieldMap::s_LidOpen[64] = {};
const char* FieldMap::s_NextFile = nullptr;
bool FieldMap::s_NextSky = true;

namespace
{
	const float kChestScale = 0.55f;
	// KayKit の宝箱のふたの蝶番(奥の上の縁)
	const float kHingeY = 0.60f;
	const float kHingeZ = 0.60f;
	const float kLidOpenAngle = 1.75f;

	// ---- 森のギミック ----
	const float kLogLength = 4.6f;       // 倒木の長さ(根元を軸に回して、すき間を開ける)
	const float kLogSwing = XM_PIDIV2;   // 開くと向きが +90度
	const float kLogTime = 1.3f;
	const float kGateTime = 2.6f;        // 岩戸が沈む時間
	const float kGateSink = 3.0f;
	const float kLeverTime = 0.5f;
	const float kBridgeTime = 0.8f;
	const Player::Collider kNoCollider = { 10000.0f, 10000.0f, 10000.1f, 10000.1f };   // 遠くへ追いやった当たり(無いのと同じ)

	float EaseOut(float t) { t = Combat::Saturate(t); return 1.0f - (1.0f - t) * (1.0f - t); }

	// 線分を太らせた箱(軸にそろえる)
	Player::Collider SegmentBox(float x0, float z0, float x1, float z1, float r)
	{
		return { fminf(x0, x1) - r, fminf(z0, z1) - r, fmaxf(x0, x1) + r, fmaxf(z0, z1) + r };
	}
	// 向き yaw の長方形(進む向き u に half_u、横 v に half_v)を囲む箱
	Player::Collider RectBox(float cx, float cz, float yaw, float halfU, float halfV)
	{
		float ux = sinf(yaw), uz = cosf(yaw), vx = cosf(yaw), vz = -sinf(yaw);
		float ex = fabsf(ux) * halfU + fabsf(vx) * halfV;
		float ez = fabsf(uz) * halfU + fabsf(vz) * halfV;
		return { cx - ex, cz - ez, cx + ex, cz + ez };
	}
	XMMATRIX Place(float x, float y, float z, float yaw) { return XMMatrixRotationY(yaw) * XMMatrixTranslation(x, y, z); }
	void Box(const XMMATRIX& local, const XMMATRIX& place, float sx, float sy, float sz, const XMFLOAT4& tint)
	{
		// kk_box_small(1m の箱。底が y=0)を引き伸ばして描く
		PropModel::Draw("kk_box_small", XMMatrixScaling(sx, sy, sz) * local * place, tint);
	}
}

// ---------------------------------------------------------------------------
// 共通の道具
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

		// ふた: 開けた箱は奥の縁を軸に開く(開けた瞬間はぱかっと動く)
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

	// まだ開けていない宝箱のまわりに小さな光(見つけやすく)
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
		// 5 木箱 / 6 樽: 壊せる物(ゴブリンではない)。狭間の世界では星屑の結晶が出る
		if (g.type == 5 || g.type == 6)
		{
			Breakable* b = Manager::AddGameObject<Breakable>();
			b->Setup(g.type == 5 ? Breakable::Kind::Crate : Breakable::Kind::Barrel, Vector3(g.x, 0.0f, g.z), g.yaw,
				World::GetHere() == World::RiftPlace ? 1 : 0);
			continue;
		}
		// 焚き火のそばなら座って休んでいる
		bool sitting = false;
		for (const PropLayout::Fire& f : layout.GetFires())
		{
			float dx = f.position.x - g.x, dz = f.position.z - g.z;
			if (dx * dx + dz * dz < 3.0f * 3.0f) sitting = true;
		}
		// 種類: 0 剣士 / 1 投石兵 / 2 ゴブリン王(森。一度倒すともう出ない) / 3 影の剣士 / 4 影の投石兵(狭間の世界)
		//       7 見回りの剣士 / 8 見回りの投石兵(向きの方へ10m先と行き来) / 9 待ち伏せの剣士(茂みに隠れている)
		int rank = (g.type == 2) ? 1 : ((g.type == 3 || g.type == 4) ? 2 : 0);
		if (g.type == 2 && (Progress::IsLooted(Progress::FlagShardElite) || Progress::GetStory() < Progress::ToStage2)) continue;
		bool thrower = (g.type == 1 || g.type == 4 || g.type == 8);
		Goblin* goblin = Manager::AddGameObject<Goblin>();
		goblin->Setup(thrower ? Goblin::Type::Thrower : Goblin::Type::Swordsman, Vector3(g.x, 0.0f, g.z), g.yaw, sitting && g.type == 0);
		if (rank > 0) goblin->SetRank(rank);
		if (g.type == 7 || g.type == 8) goblin->SetPatrol(10.0f);
		if (g.type == 9) goblin->SetAmbush();
	}
}

// ---------------------------------------------------------------------------
// 森・家の中の地図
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
	s_Instance = this;
	InitGimmicks();
}

void FieldMap::Uninit()
{
	Player::SetColliders(nullptr);
	Camera::SetBlockers(nullptr);
	Camera::SetFarClip(Camera::kFarClip);
	if (s_Active == &m_Layout) SetActiveLayout(nullptr);
	if (s_Instance == this) s_Instance = nullptr;
	m_Gimmicks.clear();
	m_Layout.Clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void FieldMap::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;
	UpdateChestAnims(dt);
	UpdateGimmicks(dt);
	m_Layout.AddLights(m_Time);
}

void FieldMap::DrawSkyDome(const XMFLOAT3& eye)
{
	// 以前は原点に固定した半径110の半球だったので、草原の南の端から北を見ると
	// 空の奥がカメラの描画距離(160)の外に出て、黒い穴(大きな黒い半円)が見えていた。
	// カメラの真上に置いて描画距離の内側に収め、深度を書かずに一番奥に貼る。
	const float kRadius = 200.0f;   // 描画距離(町・森では 240)の内側
	Renderer::SetDepthEnable(false);
	PropModel::DrawUnlit("env_skydome", XMMatrixScaling(kRadius, kRadius, kRadius) * XMMatrixTranslation(eye.x, -12.0f, eye.z), DayNight::SkyTint());
	Renderer::SetDepthEnable(true);
	DayNight::DrawStars(eye);   // 夜は星と月
}

// ---------------------------------------------------------------------------
// 裏ボス・狭間の世界の光(古い祭壇の欠片・星の祭壇の結晶・狭間の扉の渦)
// ---------------------------------------------------------------------------
void FieldMap::DrawSecretFx(const PropLayout& layout, float time)
{
	FireFx::Begin();
	// 素材の採れる場所: まだ採っていなければ、ちらちら光る(鉄 = 橙 / 霊木 = 若葉色 / 星屑 = 青白)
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
			// きらめきは位置を変えながら、短く光っては消える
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
	// 祭壇のくぼみ: 集めた欠片(結晶)は明るく、まだの物は暗く光る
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
		// 三つそろった(まだ使っていない): 祭壇から光の柱が立つ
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
	// 狭間の扉: 森では虚ろの鍵を持っている時だけ開く。狭間の世界では帰り道としていつも開いている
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
	DrawGimmicks();
	DrawChests(m_Layout, m_Time);
	DrawSecretFx(m_Layout, m_Time);

	FireFx::Begin();
	m_Layout.DrawFires(m_Time);
	m_Layout.DrawSparkles(m_Time);
	FireFx::End();
}

// ---------------------------------------------------------------------------
// 森のギミック(追加改修・最終強化指示書 4-1章: 倒木・壊れた橋・スイッチと隠し洞窟)
// ---------------------------------------------------------------------------
void FieldMap::InitGimmicks()
{
	m_Gimmicks.clear();
	for (const PropLayout::Interact& it : m_Layout.GetInteracts())
	{
		if (it.id < 50 || it.id > 53) continue;
		Gimmick g;
		g.id = it.id;
		g.pos = it.position;
		g.yaw = it.yaw;
		// 岩戸(53)はレバー(52)を引くと開く
		g.open = Progress::IsLooted(it.id == 53 ? 52 : it.id);
		g.anim = g.open ? 1.0f : 0.0f;
		g.collider = (int)m_Colliders.size();
		m_Colliders.push_back(kNoCollider);
		m_Gimmicks.push_back(g);
		SetGimmickCollider(m_Gimmicks.back());
	}
	// 当たりを足したので、もう一度渡す(vector の場所が変わっているかもしれない)
	Player::SetColliders(&m_Colliders);
}

void FieldMap::SetGimmickCollider(const Gimmick& g)
{
	if (g.collider < 0 || g.collider >= (int)m_Colliders.size()) return;
	Player::Collider c = kNoCollider;
	switch (g.id)
	{
	case 50:
	{
		// 倒木: 閉じている間はすき間をふさぐ / 開けたら回した先
		float a = g.open ? g.yaw + kLogSwing : g.yaw;
		float px = g.pos.x - sinf(g.yaw) * kLogLength * 0.5f, pz = g.pos.z - cosf(g.yaw) * kLogLength * 0.5f;
		c = SegmentBox(px, pz, px + sinf(a) * kLogLength, pz + cosf(a) * kLogLength, 0.45f);
		break;
	}
	case 51:
		// 壊れた橋: 直すまでは渡れない
		if (!g.open) c = RectBox(g.pos.x, g.pos.z, g.yaw, 0.95f, 1.0f);
		break;
	case 52:
		c = RectBox(g.pos.x, g.pos.z, g.yaw, 0.3f, 0.35f);
		break;
	case 53:
		if (!g.open) c = RectBox(g.pos.x, g.pos.z, g.yaw, 0.35f, 1.4f);
		break;
	}
	m_Colliders[g.collider] = c;
}

void FieldMap::StartGimmick(int id)
{
	FieldMap* self = s_Instance;
	if (!self) return;
	EffectManager* effects = EffectManager::Get();
	for (Gimmick& g : self->m_Gimmicks)
	{
		bool hit = (g.id == id) || (id == 52 && g.id == 53);
		if (!hit || g.open) continue;
		g.open = true;
		g.anim = 0.0f;
		self->SetGimmickCollider(g);
		Vector3 at(g.pos.x, 0.0f, g.pos.z);
		if (g.id == 50)
		{
			if (effects) effects->SpawnDust(at, 10, 1.2f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.6f, 0.6f);
		}
		else if (g.id == 51)
		{
			if (effects) effects->SpawnColoredFlash(at + Vector3(0.0f, 0.4f, 0.0f), 1.4f, XMFLOAT3(1.0f, 0.8f, 0.5f), 0.4f);
			BattleSound::PlayGlobal(BattleSe::Guard, 1.1f, 0.6f);
		}
		else if (g.id == 53)
		{
			// 岩戸が沈み始める: 地響き
			if (effects) effects->SpawnDust(at, 18, 1.6f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 0.8f);
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.25f, 1.2f);
		}
	}
}

void FieldMap::UpdateGimmicks(float dt)
{
	EffectManager* effects = EffectManager::Get();
	for (Gimmick& g : m_Gimmicks)
	{
		if (!g.open || g.anim >= 1.0f) continue;
		float time = (g.id == 50) ? kLogTime : (g.id == 53) ? kGateTime : (g.id == 52) ? kLeverTime : kBridgeTime;
		float before = g.anim;
		g.anim = Combat::Saturate(g.anim + dt / time);
		if (g.id == 50 && before < 1.0f && g.anim >= 1.0f)
		{
			// 倒木が倒れ込む: どすん
			float a = g.yaw + kLogSwing;
			float px = g.pos.x - sinf(g.yaw) * kLogLength * 0.5f, pz = g.pos.z - cosf(g.yaw) * kLogLength * 0.5f;
			if (effects) effects->SpawnDust(Vector3(px + sinf(a) * kLogLength * 0.6f, 0.0f, pz + cosf(a) * kLogLength * 0.6f), 12, 1.0f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.7f, 0.7f);
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.12f, 0.3f);
		}
		if (g.id == 53 && effects && fmodf(g.anim * 10.0f, 1.0f) < dt / time * 10.0f)
		{
			// 沈んでいる間、足元から砂ぼこり
			effects->SpawnDust(Vector3(g.pos.x + sinf(g.yaw) * 0.5f, 0.0f, g.pos.z + cosf(g.yaw) * 0.5f), 4, 1.2f);
		}
	}
}

void FieldMap::DrawGimmicks() const
{
	const XMFLOAT4 wood(0.55f, 0.40f, 0.26f, 1.0f);
	const XMFLOAT4 darkWood(0.36f, 0.25f, 0.16f, 1.0f);
	const XMFLOAT4 stone(0.52f, 0.50f, 0.47f, 1.0f);
	for (const Gimmick& g : m_Gimmicks)
	{
		switch (g.id)
		{
		case 50:
		{
			// 倒木: 根元を軸に回る(閉じている時はすき間に横たわる)
			float a = g.yaw + kLogSwing * EaseOut(g.anim);
			float px = g.pos.x - sinf(g.yaw) * kLogLength * 0.5f, pz = g.pos.z - cosf(g.yaw) * kLogLength * 0.5f;
			float dx = sinf(a), dz = cosf(a);
			float psi = atan2f(dz, -dx);
			float lift = 0.30f + sinf(EaseOut(g.anim) * XM_PI) * 0.12f;   // 動かしている間は少し浮く(引きずる感じ)
			PropModel::Draw("nt_deadtree_2", XMMatrixScaling(0.42f, 0.42f, 0.42f) * XMMatrixRotationZ(XM_PIDIV2) * XMMatrixRotationY(psi)
				* XMMatrixTranslation(px, lift, pz), XMFLOAT4(0.80f, 0.72f, 0.62f, 1.0f));
			break;
		}
		case 51:
		{
			// 橋: 板(進む向きに9枚)・手すり・柱。壊れている間は真ん中の板が無く、1枚は川に落ちている
			XMMATRIX place = Place(g.pos.x, 0.0f, g.pos.z, g.yaw);
			float fade = g.open ? EaseOut(g.anim) : 0.0f;
			for (int k = 0; k < 9; k++)
			{
				bool missing = (k >= 3 && k <= 5);
				float s = -1.6f + k * 0.4f;
				if (missing && !g.open) continue;
				float y = (missing ? (fade - 1.0f) * 0.6f : 0.0f) + 0.02f;
				XMMATRIX local = XMMatrixTranslation(0.0f, y, s);
				Box(local, place, 1.9f, 0.08f, 0.34f, (k % 2) ? wood : XMFLOAT4(0.60f, 0.45f, 0.30f, 1.0f));
			}
			if (!g.open)
			{
				// 川に落ちて斜めになった板
				Box(XMMatrixRotationX(0.35f) * XMMatrixRotationY(0.4f) * XMMatrixTranslation(0.3f, -0.05f, 0.25f), place, 1.6f, 0.08f, 0.34f, darkWood);
			}
			for (int side = -1; side <= 1; side += 2)
			{
				// 柱
				for (int end = -1; end <= 1; end += 2)
					Box(XMMatrixTranslation(side * 0.98f, 0.0f, end * 1.85f), place, 0.14f, 0.75f, 0.14f, darkWood);
				// 手すり(壊れている間は片側が途中で折れている)
				if (g.open || side < 0) Box(XMMatrixTranslation(side * 0.98f, 0.62f, 0.0f), place, 0.10f, 0.10f, 3.8f, wood);
				else
				{
					Box(XMMatrixTranslation(side * 0.98f, 0.62f, -1.35f), place, 0.10f, 0.10f, 1.1f, wood);
					Box(XMMatrixRotationX(-0.5f) * XMMatrixTranslation(side * 0.98f, 0.45f, 1.45f), place, 0.10f, 0.10f, 0.9f, wood);
				}
			}
			break;
		}
		case 52:
		{
			// 古いレバー: 石の台と、前へ倒れていた取っ手が奥へ倒れる
			XMMATRIX place = Place(g.pos.x, 0.0f, g.pos.z, g.yaw);
			Box(XMMatrixIdentity(), place, 0.5f, 0.55f, 0.4f, stone);
			float ang = -0.65f + 1.3f * EaseOut(g.open ? g.anim : 0.0f);
			XMMATRIX arm = XMMatrixRotationX(ang) * XMMatrixTranslation(0.0f, 0.5f, 0.0f);
			Box(arm, place, 0.08f, 0.85f, 0.08f, darkWood);
			Box(XMMatrixTranslation(0.0f, 0.8f, 0.0f) * arm, place, 0.16f, 0.16f, 0.16f, XMFLOAT4(0.55f, 0.45f, 0.30f, 1.0f));
			break;
		}
		case 53:
		{
			// 岩戸: レバーを引くと地面へ沈む。奥は暗い洞窟の入口
			XMMATRIX place = Place(g.pos.x, 0.0f, g.pos.z, g.yaw);
			Box(XMMatrixTranslation(0.0f, 0.0f, -0.55f), place, 2.6f, 2.7f, 0.1f, XMFLOAT4(0.02f, 0.02f, 0.025f, 1.0f));
			float sink = kGateSink * (g.open ? EaseOut(g.anim) : 0.0f);
			if (sink < kGateSink - 0.01f)
			{
				PropModel::Draw("kk_wall", XMMatrixScaling(0.7f, 0.7f, 0.7f) * place * XMMatrixTranslation(0.0f, -sink, 0.0f), XMFLOAT4(0.62f, 0.64f, 0.56f, 1.0f));
			}
			break;
		}
		}
	}
}
