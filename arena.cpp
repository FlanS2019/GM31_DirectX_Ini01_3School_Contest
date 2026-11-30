// arena.cpp
#include "main.h"
#include "arena.h"
#include "blockMesh.h"
#include "renderer.h"
#include <cmath>

namespace
{
	const float kTileSize = 2.0f;
	const float kFloorRadius = 22.0f;   // 石畳を敷く半径(カメラが外へ出ても床が見えるよう広め)
	const float kPillarSize = 1.4f;
	const float kPillarHeight = 7.5f;

	// 決まった乱数(毎回同じ見た目にするため、rand()は使わない)
	float Hash01(int x, int z)
	{
		unsigned int h = (unsigned int)(x * 73856093) ^ (unsigned int)(z * 19349663);
		h = (h ^ (h >> 13)) * 1274126177u;
		h = h ^ (h >> 16);
		return (float)(h & 0xFFFF) / 65535.0f;
	}

	XMFLOAT3 PillarPosition(int i)
	{
		float a = (float)i / (float)Arena::kPillarCount * XM_2PI + 0.18f;
		return XMFLOAT3(sinf(a) * Arena::kPillarRadius, 0.0f, cosf(a) * Arena::kPillarRadius);
	}

	bool PillarHasTorch(int i)
	{
		// 10本中6本(左右対称っぽく)
		return (i == 0 || i == 2 || i == 3 || i == 5 || i == 7 || i == 8);
	}
}

void Arena::Init()
{
	BlockMesh::Init();

	m_Tiles.clear();
	BuildFloor();
	BuildRim();
	BuildPillars();
	BuildBackdrop();
}

void Arena::Uninit()
{
	m_Tiles.clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void Arena::Update()
{
	m_Time += 1.0f / 60.0f;
}

void Arena::BuildFloor()
{
	int n = (int)(kFloorRadius / kTileSize) + 1;
	for (int z = -n; z <= n; z++)
	{
		for (int x = -n; x <= n; x++)
		{
			float cx = x * kTileSize;
			float cz = z * kTileSize;
			float dist = sqrtf(cx * cx + cz * cz);
			if (dist > kFloorRadius) continue;

			float h = Hash01(x, z);
			bool inner = dist < kPlayRadius;

			// 中央は明るめの石畳、外は暗め。市松模様+ばらつきで単調にしない
			float base = inner ? 0.42f : 0.27f;
			if (((x + z) & 1) == 0) base += 0.04f;
			base += (h - 0.5f) * 0.06f;

			float height = 0.20f + h * 0.04f; // ほんの少し段差をつけてブロック感を出す

			Tile t;
			t.center = XMFLOAT3(cx, -height * 0.5f + h * 0.02f, cz);
			t.size = XMFLOAT3(kTileSize - 0.06f, height, kTileSize - 0.06f);
			t.color = XMFLOAT4(base, base * 0.98f, base * 1.04f, 1.0f);
			m_Tiles.push_back(t);
		}
	}

	// 中央の紋章(少し色の違うブロックで円を描く)
	for (int i = 0; i < 24; i++)
	{
		float a = (float)i / 24.0f * XM_2PI;
		Tile t;
		t.center = XMFLOAT3(sinf(a) * 4.0f, 0.02f, cosf(a) * 4.0f);
		t.size = XMFLOAT3(0.6f, 0.06f, 0.6f);
		t.color = XMFLOAT4(0.55f, 0.45f, 0.30f, 1.0f);
		m_Tiles.push_back(t);
	}

	// 床の下に敷く大きな地面(タイルの隙間から黒い空が見えないように)
	Tile ground;
	ground.center = XMFLOAT3(0.0f, -0.5f, 0.0f);
	ground.size = XMFLOAT3(140.0f, 0.6f, 140.0f);
	ground.color = XMFLOAT4(0.12f, 0.12f, 0.14f, 1.0f);
	m_Tiles.push_back(ground);
}

void Arena::BuildRim()
{
	// 戦闘エリアの縁: 低い石のブロックを円周に並べる
	const int count = 56;
	for (int i = 0; i < count; i++)
	{
		float a = (float)i / (float)count * XM_2PI;
		float h = Hash01(i, 7);
		Tile t;
		t.center = XMFLOAT3(sinf(a) * kRimRadius, 0.25f + h * 0.1f, cosf(a) * kRimRadius);
		t.size = XMFLOAT3(1.5f, 0.5f + h * 0.2f, 1.5f);
		float c = 0.30f + h * 0.08f;
		t.color = XMFLOAT4(c, c, c * 1.05f, 1.0f);
		m_Tiles.push_back(t);
	}
}

void Arena::BuildPillars()
{
	for (int i = 0; i < kPillarCount; i++)
	{
		XMFLOAT3 p = PillarPosition(i);
		float h = Hash01(i, 3);

		// 土台
		Tile base;
		base.center = XMFLOAT3(p.x, 0.4f, p.z);
		base.size = XMFLOAT3(kPillarSize + 0.6f, 0.8f, kPillarSize + 0.6f);
		base.color = XMFLOAT4(0.26f, 0.25f, 0.27f, 1.0f);
		m_Tiles.push_back(base);

		// 柱本体(何本かは途中で折れている)
		float height = (i % 4 == 1) ? kPillarHeight * 0.45f : kPillarHeight;
		Tile body;
		body.center = XMFLOAT3(p.x, 0.8f + height * 0.5f, p.z);
		body.size = XMFLOAT3(kPillarSize, height, kPillarSize);
		float c = 0.36f + h * 0.06f;
		body.color = XMFLOAT4(c, c * 0.97f, c * 0.95f, 1.0f);
		m_Tiles.push_back(body);

		// 柱頭
		if (i % 4 != 1)
		{
			Tile cap;
			cap.center = XMFLOAT3(p.x, 0.8f + height + 0.25f, p.z);
			cap.size = XMFLOAT3(kPillarSize + 0.5f, 0.5f, kPillarSize + 0.5f);
			cap.color = XMFLOAT4(0.30f, 0.29f, 0.31f, 1.0f);
			m_Tiles.push_back(cap);
		}
		else
		{
			// 折れた柱の破片を足元に転がす
			Tile rubble;
			rubble.center = XMFLOAT3(p.x * 0.93f + 1.2f, 0.35f, p.z * 0.93f);
			rubble.size = XMFLOAT3(1.1f, 0.7f, 0.9f);
			rubble.color = XMFLOAT4(0.33f, 0.32f, 0.33f, 1.0f);
			m_Tiles.push_back(rubble);
		}
	}
}

void Arena::BuildBackdrop()
{
	// 遠景の崖(大きなブロックを不規則に積む)
	const int count = 28;
	for (int i = 0; i < count; i++)
	{
		float a = (float)i / (float)count * XM_2PI;
		float h = Hash01(i, 11);
		float r = 42.0f + h * 8.0f;
		float height = 10.0f + Hash01(i, 13) * 18.0f;

		Tile t;
		t.center = XMFLOAT3(sinf(a) * r, height * 0.5f - 1.0f, cosf(a) * r);
		t.size = XMFLOAT3(12.0f + h * 6.0f, height, 10.0f);
		float c = 0.14f + h * 0.05f;
		t.color = XMFLOAT4(c, c, c * 1.15f, 1.0f);
		m_Tiles.push_back(t);
	}
}

void Arena::Draw()
{
	BlockMesh::Begin();

	for (const Tile& t : m_Tiles)
	{
		XMMATRIX world = XMMatrixScaling(t.size.x, t.size.y, t.size.z) * XMMatrixTranslation(t.center.x, t.center.y, t.center.z);
		BlockMesh::Draw(world, t.color);
	}

	// 松明(炎は自己発光のブロック + 点光源)。点光源はここで登録すると
	// 次フレームのRenderer::Begin()で反映される(Updateで登録すると、
	// 1回の描画の間にUpdateが複数回走った時に重複登録されてしまうため)。
	int torchIndex = 0;
	for (int i = 0; i < kPillarCount; i++)
	{
		if (!PillarHasTorch(i)) continue;

		XMFLOAT3 p = PillarPosition(i);
		// 柱の内側(アリーナ中心側)に松明を付ける
		float len = sqrtf(p.x * p.x + p.z * p.z);
		float nx = -p.x / len;
		float nz = -p.z / len;
		XMFLOAT3 torch(p.x + nx * (kPillarSize * 0.5f + 0.25f), 3.4f, p.z + nz * (kPillarSize * 0.5f + 0.25f));

		float flicker = 0.85f + 0.15f * sinf(m_Time * 13.0f + i * 1.7f) * sinf(m_Time * 7.3f + i);

		BlockMesh::DrawBox(XMFLOAT3(torch.x, torch.y - 0.35f, torch.z), XMFLOAT3(0.18f, 0.6f, 0.18f), 0.0f, XMFLOAT4(0.25f, 0.16f, 0.08f, 1.0f));
		BlockMesh::DrawBox(XMFLOAT3(torch.x, torch.y + 0.08f, torch.z), XMFLOAT3(0.30f, 0.12f, 0.30f), 0.0f, XMFLOAT4(0.20f, 0.20f, 0.22f, 1.0f));
		BlockMesh::DrawBox(XMFLOAT3(torch.x, torch.y + 0.28f + flicker * 0.05f, torch.z), XMFLOAT3(0.22f, 0.30f * flicker, 0.22f), m_Time * 2.0f + i,
			XMFLOAT4(1.0f, 0.55f, 0.15f, 1.0f), XMFLOAT3(1.0f * flicker, 0.45f * flicker, 0.10f));
		BlockMesh::DrawBox(XMFLOAT3(torch.x, torch.y + 0.42f + flicker * 0.06f, torch.z), XMFLOAT3(0.12f, 0.18f * flicker, 0.12f), -m_Time * 3.0f + i,
			XMFLOAT4(1.0f, 0.9f, 0.5f, 1.0f), XMFLOAT3(1.0f, 0.85f, 0.4f));

		if (torchIndex < kTorchCount)
		{
			Renderer::AddPointLight(XMFLOAT3(torch.x, torch.y + 0.3f, torch.z), XMFLOAT3(1.6f * flicker, 0.85f * flicker, 0.35f * flicker), 11.0f);
			torchIndex++;
		}
	}
}

void Arena::ClampToArena(Vector3& pos, float radius)
{
	float limit = kPlayRadius - radius;
	float d = sqrtf(pos.x * pos.x + pos.z * pos.z);
	if (d > limit && d > 0.0001f)
	{
		float k = limit / d;
		pos.x *= k;
		pos.z *= k;
	}
}

void Arena::GetPillar(int index, Vector3& outCenter, float& outRadius)
{
	XMFLOAT3 p = PillarPosition(index);
	outCenter = Vector3(p.x, 0.0f, p.z);
	outRadius = kPillarSize * 0.75f;
}
