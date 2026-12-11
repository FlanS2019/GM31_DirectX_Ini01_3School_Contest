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
#include <cmath>

const PropLayout* FieldMap::s_Active = nullptr;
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
		// 焚き火のそばなら座って休んでいる
		bool sitting = false;
		for (const PropLayout::Fire& f : layout.GetFires())
		{
			float dx = f.position.x - g.x, dz = f.position.z - g.z;
			if (dx * dx + dz * dz < 3.0f * 3.0f) sitting = true;
		}
		Goblin* goblin = Manager::AddGameObject<Goblin>();
		goblin->Setup(g.type == 1 ? Goblin::Type::Thrower : Goblin::Type::Swordsman, Vector3(g.x, 0.0f, g.z), g.yaw, sitting && g.type == 0);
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
	// 以前は原点に固定した半径110の半球だったので、草原の南の端から北を見ると
	// 空の奥がカメラの描画距離(160)の外に出て、黒い穴(大きな黒い半円)が見えていた。
	// カメラの真上に置いて描画距離の内側に収め、深度を書かずに一番奥に貼る。
	const float kRadius = 200.0f;   // 描画距離(町・森では 240)の内側
	Renderer::SetDepthEnable(false);
	PropModel::DrawUnlit("env_skydome", XMMatrixScaling(kRadius, kRadius, kRadius) * XMMatrixTranslation(eye.x, -12.0f, eye.z));
	Renderer::SetDepthEnable(true);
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

	FireFx::Begin();
	m_Layout.DrawFires(m_Time);
	m_Layout.DrawSparkles(m_Time);
	FireFx::End();
}
