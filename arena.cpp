// arena.cpp
#include "main.h"
#include "arena.h"
#include "blockMesh.h"
#include "renderer.h"
#include "manager.h"
#include "gameTime.h"
#include "light.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "battleHud.h"
#include "combat.h"
#include "fireFx.h"
#include <cmath>

using namespace Combat;

bool Arena::s_Space = false;
bool Arena::s_Town = false;
int Arena::s_Theme = Arena::ThemeSeal;
float Arena::s_SpaceFade = 0.0f;
float Arena::s_PlayRadius = Arena::kPlayRadius;
float Arena::s_Size = 1.0f;

namespace
{
	const float kTileSize = 2.0f;
	const float kFloorRadius = 22.0f;   // 石畳を敷く半径(カメラが外へ出ても床が見えるよう広め)
	const float kPillarSize = 1.4f;
	const float kPillarHeight = 7.5f;

	// 宇宙への転移
	const float kSwitchDelay = 0.45f;   // 地鳴りが始まってから閃光(=宇宙へ)まで
	const float kFadeDuration = 2.5f;   // 星空が現れるまで
	const float kRadiusGrow = 1.5f;     // 動ける範囲が広がるまで

	// 宇宙の光(太陽の方向から照らす)
	const XMFLOAT4 kSpaceLightDir(0.70f, -0.50f, 0.52f, 0.0f);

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
		return XMFLOAT3(sinf(a) * (Arena::kPillarRadius * Arena::GetSize()), 0.0f, cosf(a) * (Arena::kPillarRadius * Arena::GetSize()));
	}

	bool PillarHasTorch(int i)
	{
		// 10本中6本(左右対称っぽく)
		return (i == 0 || i == 2 || i == 3 || i == 5 || i == 7 || i == 8);
	}

	// 球面上の一様な方向(u,v: 0..1)
	Vector3 SphereDir(float u, float v)
	{
		float z = u * 2.0f - 1.0f;
		float r = sqrtf(1.0f - z * z);
		float phi = v * XM_2PI;
		return Vector3(r * cosf(phi), z, r * sinf(phi));
	}

	Vector3 Normalized(const Vector3& v)
	{
		Vector3 n = v;
		n.normalize();
		return n;
	}

	// 惑星・月・太陽の位置
	Vector3 PlanetCenter() { return Normalized(Vector3(0.55f, 0.20f, 0.80f)) * 108.0f; }
	Vector3 MoonCenter() { return Normalized(Vector3(-0.80f, 0.38f, 0.45f)) * 96.0f; }
	Vector3 SunCenter() { return Normalized(Vector3(-kSpaceLightDir.x, -kSpaceLightDir.y, -kSpaceLightDir.z)) * 122.0f; }

	XMFLOAT3 Scale3(const XMFLOAT3& c, float k) { return XMFLOAT3(c.x * k, c.y * k, c.z * k); }

	// ブロック用の色を、テクスチャに掛ける色に直す(テクスチャ自体が中くらいの明るさなので持ち上げる)
	XMFLOAT4 ModelTint(const XMFLOAT4& c, float gain) { return XMFLOAT4(c.x * gain, c.y * gain, c.z * gain, c.w); }

	const PropModel::Mesh* RockMesh(int i)
	{
		static const char* names[3] = { "nt_rock_medium_1", "nt_rock_medium_2", "nt_rock_medium_3" };
		return PropModel::Get(names[((i % 3) + 3) % 3]);
	}

	// テーマごとの色味(石の色に掛ける)
	XMFLOAT4 Tint(const XMFLOAT4& c, int theme, bool floor)
	{
		switch (theme)
		{
		case Arena::ThemeRuins:
			// 夕暮れに焼けた砂岩
			return XMFLOAT4(c.x * 1.08f, c.y * 0.96f, c.z * 0.80f, c.w);
		case Arena::ThemeForge:
			// 黒鉄の床・すすけた壁
			if (floor) return XMFLOAT4(c.x * 0.55f, c.y * 0.50f, c.z * 0.47f, c.w);
			return XMFLOAT4(c.x * 0.62f, c.y * 0.50f, c.z * 0.45f, c.w);
		case Arena::ThemeVoid:
			// 虚無の祭壇: 紫がかった黒い石
			if (floor) return XMFLOAT4(c.x * 0.62f, c.y * 0.55f, c.z * 0.90f, c.w);
			return XMFLOAT4(c.x * 0.50f, c.y * 0.42f, c.z * 0.72f, c.w);
		default:
			return c;
		}
	}
}

bool Arena::PillarActive(int index)
{
	if (s_Theme == ThemeSeal) return true;
	XMFLOAT3 p = PillarPosition(index);
	return !(p.z > 15.0f && fabsf(p.x) < 8.0f);
}

void Arena::Init()
{
	BlockMesh::Init();
	m_Layer = 0; // 宇宙の背景を一番奥に描くため、他の3D物体より先に描く

	// 封印の間(ラスボス戦)は広い闘技場にする(追加改修・最終強化指示書 7章)。床・縁・柱・浮島・動ける範囲がまとめて広がる
	s_Size = (s_Theme == ThemeSeal || s_Theme == ThemeVoid) ? 1.5f : 1.0f;
	s_Space = false;
	s_SpaceFade = 0.0f;
	s_PlayRadius = (Arena::kPlayRadius * Arena::GetSize());
	m_TransitionTime = -1.0f;
	m_Switched = false;

	m_Tiles.clear();
	m_Falling.clear();
	BuildFloor();
	BuildRim();
	BuildPillars();
	BuildBackdrop();
	BuildSpace();

	if (s_Theme == ThemeVoid)
	{
		// 虚無の祭壇: 最初から星の海に浮かぶ浮島(崩れる演出は無し)
		std::vector<Tile> island;
		for (const Tile& t : m_Tiles) if (t.island) island.push_back(t);
		m_Tiles.swap(island);
		m_Switched = true;
		s_Space = true;
		m_TransitionTime = 100.0f;   // 転移はとっくに終わったことにする(星空も結界もすぐ見える)
		s_SpaceFade = 1.0f;
		s_PlayRadius = Arena::kSpacePlayRadius * Arena::GetSize();
	}
}

void Arena::Uninit()
{
	m_Tiles.clear();
	m_Falling.clear();
	m_Stars.clear();
	m_Nebula.clear();
	m_Underside.clear();
	m_Asteroids.clear();
	s_Space = false;
	s_SpaceFade = 0.0f;
	s_PlayRadius = (Arena::kPlayRadius * Arena::GetSize());
	BlockMesh::Uninit();
	GameObject::Uninit();
}

// ---------------------------------------------------------------------------
// 通常の闘技場
// ---------------------------------------------------------------------------
void Arena::BuildFloor()
{
	int n = (int)((kFloorRadius * Arena::GetSize()) / (kTileSize * Arena::GetSize())) + 1;
	for (int z = -n; z <= n; z++)
	{
		for (int x = -n; x <= n; x++)
		{
			float cx = x * (kTileSize * Arena::GetSize());
			float cz = z * (kTileSize * Arena::GetSize());
			float dist = sqrtf(cx * cx + cz * cz);
			if (dist > (kFloorRadius * Arena::GetSize())) continue;

			float h = Hash01(x, z);
			bool inner = dist < (Arena::kPlayRadius * Arena::GetSize());

			// 中央は明るめの石畳、外は暗め。市松模様+ばらつきで単調にしない
			float base = inner ? 0.42f : 0.27f;
			if (((x + z) & 1) == 0) base += 0.04f;
			base += (h - 0.5f) * 0.06f;

			float height = 0.20f + h * 0.04f; // ほんの少し段差をつけてブロック感を出す

			Tile t;
			t.center = XMFLOAT3(cx, -height * 0.5f + h * 0.02f, cz);
			t.size = XMFLOAT3((kTileSize * Arena::GetSize()) - 0.06f, height, (kTileSize * Arena::GetSize()) - 0.06f);
			t.color = Tint(XMFLOAT4(base, base * 0.98f, base * 1.04f, 1.0f), s_Theme, true);
			if (s_Theme == ThemeForge && inner && ((x * 3 + z * 5) & 7) == 0)
			{
				// 鍛冶場: ところどころ焼けた鉄板
				t.color = XMFLOAT4(0.30f, 0.17f, 0.10f, 1.0f);
			}
			t.island = (dist <= (Arena::kIslandRadius * Arena::GetSize()));
			t.kind = 0;
			// 石畳のモデル(中は不揃いな石、外は四角い石)。向きをばらして繰り返しを目立たなくする
			t.mesh = PropModel::Get(inner ? "mv_floor_unevenbrick" : "mv_floor_brick");
			t.size.x = t.size.z = (kTileSize * Arena::GetSize()) + 0.01f; // モデルの石畳は隙間なく敷き詰める
			t.yaw = (float)((int)(h * 4.0f) % 4) * XM_PIDIV2;
			t.color = ModelTint(t.color, 2.1f);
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
		t.color = XMFLOAT4(1.15f, 0.95f, 0.70f, 1.0f);
		t.island = true;
		t.kind = 0;
		t.mesh = PropModel::Get("nt_rockpath_square_small_1");
		t.yaw = a;
		m_Tiles.push_back(t);
	}

	// 床の下に敷く大きな地面(タイルの隙間から黒い空が見えないように)
	Tile ground;
	ground.center = XMFLOAT3(0.0f, -0.5f, 0.0f);
	ground.size = XMFLOAT3(140.0f, 0.6f, 140.0f);
	ground.color = Tint(XMFLOAT4(0.12f, 0.12f, 0.14f, 1.0f), s_Theme, true);
	ground.island = false;
	ground.kind = 4;
	ground.mesh = PropModel::Get("env_ground_dirt");
	ground.color = ModelTint(ground.color, 3.6f);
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
		t.center = XMFLOAT3(sinf(a) * (Arena::kRimRadius * Arena::GetSize()), 0.25f + h * 0.1f, cosf(a) * (Arena::kRimRadius * Arena::GetSize()));
		t.size = XMFLOAT3(1.5f * Arena::GetSize(), 0.5f + h * 0.2f, 1.5f * Arena::GetSize()); // 広い闘技場でも縁がとぎれないように
		float c = 0.30f + h * 0.08f;
		t.color = Tint(XMFLOAT4(c, c, c * 1.05f, 1.0f), s_Theme, false);
		t.island = false;
		t.kind = 1;
		t.mesh = RockMesh(i);
		t.yaw = a + h * 3.0f;
		t.color = ModelTint(t.color, 2.3f);
		m_Tiles.push_back(t);
	}
}

void Arena::BuildPillars()
{
	for (int i = 0; i < kPillarCount; i++)
	{
		if (!PillarActive(i)) continue;
		XMFLOAT3 p = PillarPosition(i);
		float h = Hash01(i, 3);

		// 土台
		Tile base;
		base.center = XMFLOAT3(p.x, 0.4f, p.z);
		base.size = XMFLOAT3(kPillarSize + 0.6f, 0.8f, kPillarSize + 0.6f);
		base.color = Tint(XMFLOAT4(0.26f, 0.25f, 0.27f, 1.0f), s_Theme, false);
		base.island = false;
		base.kind = 2;
		base.mesh = PropModel::Get("kk_floor_foundation_allsides");
		base.color = ModelTint(base.color, 2.4f);
		m_Tiles.push_back(base);

		// 柱本体(何本かは途中で折れている)
		float height = (i % 4 == 1) ? kPillarHeight * 0.45f : kPillarHeight;
		if (s_Theme == ThemeRuins) height = kPillarHeight * (0.30f + 0.55f * Hash01(i, 21)); // ほとんどが折れている
		if (s_Theme == ThemeForge) height = kPillarHeight * 1.5f;                            // 煙突のように高い
		Tile body;
		body.center = XMFLOAT3(p.x, 0.8f + height * 0.5f, p.z);
		body.size = XMFLOAT3(kPillarSize, height, kPillarSize);
		float c = 0.36f + h * 0.06f;
		body.color = Tint(XMFLOAT4(c, c * 0.97f, c * 0.95f, 1.0f), s_Theme, false);
		body.island = false;
		body.kind = 2;
		body.mesh = PropModel::Get("kk_pillar");
		body.yaw = (float)i * 0.63f;
		body.color = ModelTint(body.color, 2.2f);
		m_Tiles.push_back(body);

		// 柱頭
		if (i % 4 != 1 && s_Theme != ThemeRuins)
		{
			Tile cap;
			cap.center = XMFLOAT3(p.x, 0.8f + height + 0.25f, p.z);
			cap.size = XMFLOAT3(kPillarSize + 0.5f, 0.5f, kPillarSize + 0.5f);
			cap.color = Tint(XMFLOAT4(0.30f, 0.29f, 0.31f, 1.0f), s_Theme, false);
			cap.island = false;
			cap.kind = 2;
			cap.mesh = PropModel::Get("kk_floor_foundation_allsides");
			cap.color = ModelTint(cap.color, 2.4f);
			m_Tiles.push_back(cap);
		}
		else
		{
			// 折れた柱の破片を足元に転がす
			Tile rubble;
			rubble.center = XMFLOAT3(p.x * 0.93f + 1.2f, 0.35f, p.z * 0.93f);
			rubble.size = XMFLOAT3(1.1f, 0.7f, 0.9f);
			rubble.color = Tint(XMFLOAT4(0.33f, 0.32f, 0.33f, 1.0f), s_Theme, false);
			rubble.island = false;
			rubble.kind = 2;
			rubble.mesh = PropModel::Get("kk_rubble_large");
			rubble.yaw = h * XM_2PI;
			rubble.color = ModelTint(rubble.color, 2.2f);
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
		if (s_Theme == ThemeRuins) t.color = XMFLOAT4(c * 1.25f, c * 1.0f, c * 0.85f, 1.0f);
		if (s_Theme == ThemeForge) t.color = XMFLOAT4(c * 1.15f, c * 0.65f, c * 0.55f, 1.0f);
		t.island = false;
		t.kind = 3;
		t.mesh = RockMesh(i);
		t.yaw = Hash01(i, 17) * XM_2PI;
		t.color = ModelTint(t.color, 3.0f);
		m_Tiles.push_back(t);
	}
}

// ---------------------------------------------------------------------------
// 宇宙(フェーズ2)
// ---------------------------------------------------------------------------
void Arena::BuildSpace()
{
	m_Stars.clear();
	m_Nebula.clear();
	m_Underside.clear();
	m_Asteroids.clear();

	// 星: 全方向に散らす(浮島の下も宇宙)
	const int starCount = 360;
	for (int i = 0; i < starCount; i++)
	{
		Vector3 d = SphereDir(Hash01(i, 101), Hash01(i, 102));
		float r = 96.0f + Hash01(i, 103) * 28.0f;
		Star s;
		s.position = XMFLOAT3(d.x * r, d.y * r, d.z * r);
		float big = Hash01(i, 104);
		s.size = 0.30f + big * big * 0.85f;
		float c = Hash01(i, 105);
		if (c < 0.55f) s.color = XMFLOAT3(1.0f, 1.0f, 1.0f);
		else if (c < 0.78f) s.color = XMFLOAT3(0.65f, 0.80f, 1.0f);
		else if (c < 0.93f) s.color = XMFLOAT3(1.0f, 0.90f, 0.65f);
		else s.color = XMFLOAT3(1.0f, 0.60f, 0.55f);
		s.phase = Hash01(i, 106) * XM_2PI;
		s.rate = 1.0f + Hash01(i, 107) * 3.0f;
		m_Stars.push_back(s);
	}

	// 星雲: 半透明の大きなブロックの塊
	XMFLOAT3 nebulaColors[5] =
	{
		XMFLOAT3(0.55f, 0.15f, 0.75f),
		XMFLOAT3(0.15f, 0.35f, 0.85f),
		XMFLOAT3(0.80f, 0.20f, 0.45f),
		XMFLOAT3(0.10f, 0.60f, 0.70f),
		XMFLOAT3(0.45f, 0.20f, 0.85f),
	};
	if (s_Theme == ThemeVoid)
	{
		// 虚無の祭壇: 深い紫と青白い星雲
		nebulaColors[0] = XMFLOAT3(0.60f, 0.10f, 0.95f);
		nebulaColors[1] = XMFLOAT3(0.25f, 0.45f, 1.00f);
		nebulaColors[2] = XMFLOAT3(0.75f, 0.20f, 0.80f);
		nebulaColors[3] = XMFLOAT3(0.30f, 0.75f, 0.95f);
		nebulaColors[4] = XMFLOAT3(0.40f, 0.10f, 0.70f);
	}
	const Vector3 nebulaDirs[5] =
	{
		Vector3(-0.30f, 0.45f, 0.85f),
		Vector3(0.90f, 0.10f, -0.40f),
		Vector3(-0.85f, -0.25f, -0.45f),
		Vector3(0.20f, -0.55f, -0.80f),
		Vector3(-0.10f, 0.85f, -0.50f),
	};
	for (int c = 0; c < 5; c++)
	{
		Vector3 center = Normalized(nebulaDirs[c]) * 128.0f;
		for (int i = 0; i < 10; i++)
		{
			Vector3 offset = SphereDir(Hash01(c * 31 + i, 201), Hash01(c * 31 + i, 202)) * (4.0f + Hash01(c * 31 + i, 203) * 14.0f);
			SkyBox b;
			b.position = XMFLOAT3(center.x + offset.x, center.y + offset.y, center.z + offset.z);
			float s = 8.0f + Hash01(c * 31 + i, 204) * 9.0f;
			b.size = XMFLOAT3(s, s * (0.6f + Hash01(c * 31 + i, 205) * 0.5f), s);
			b.rotation = XMFLOAT3(Hash01(c, i) * XM_PI, Hash01(i, c) * XM_PI, Hash01(c + 7, i + 3) * XM_PI);
			float a = 0.10f + Hash01(c * 31 + i, 206) * 0.12f;
			b.color = XMFLOAT4(0.0f, 0.0f, 0.0f, a);
			float k = 0.8f + Hash01(c * 31 + i, 207) * 0.9f;
			b.emission = Scale3(nebulaColors[c], k);
			m_Nebula.push_back(b);
		}
	}

	// 浮島の裏側: 下へ行くほど細くなる岩の層(外側の輪だけ並べる)
	const float cell = 3.4f;
	for (int layer = 0; layer < 6; layer++)
	{
		float radius = (Arena::kIslandRadius * Arena::GetSize()) * (1.0f - 0.15f * (float)(layer + 1)) + 1.0f;
		float inner = radius - 5.2f;
		float height = 1.7f;
		float y = -0.25f - height * 0.5f - (float)layer * 1.55f;
		int n = (int)(radius / cell) + 1;
		for (int z = -n; z <= n; z++)
		{
			for (int x = -n; x <= n; x++)
			{
				float cx = x * cell;
				float cz = z * cell;
				float dist = sqrtf(cx * cx + cz * cz);
				if (dist > radius || (dist < inner && layer < 5)) continue;

				float h = Hash01(x * 7 + layer, z * 5 - layer);
				SkyBox b;
				b.position = XMFLOAT3(cx, y - h * 0.5f, cz);
				b.size = XMFLOAT3(cell + 0.1f, height + h * 0.8f, cell + 0.1f);
				b.rotation = XMFLOAT3(0.0f, 0.0f, 0.0f);
				float c = 0.20f + h * 0.08f - layer * 0.015f;
				b.color = XMFLOAT4(c * 1.05f, c * 0.92f, c * 0.85f, 1.0f);
				b.emission = XMFLOAT3(0.0f, 0.0f, 0.0f);
				b.mesh = RockMesh(x + z * 3 + layer);
				b.rotation = XMFLOAT3(0.0f, h * XM_2PI, 0.0f);
				b.color = ModelTint(b.color, 2.6f);
				m_Underside.push_back(b);
			}
		}
	}
	// 底からぶら下がる光る結晶
	for (int i = 0; i < 14; i++)
	{
		float a = Hash01(i, 301) * XM_2PI;
		float r = 2.0f + Hash01(i, 302) * 9.0f;
		float len = 1.5f + Hash01(i, 303) * 3.0f;
		float depth = -2.0f - (1.0f - r / 12.0f) * 7.5f;
		SkyBox b;
		b.position = XMFLOAT3(sinf(a) * r, depth - len * 0.5f, cosf(a) * r);
		b.size = XMFLOAT3(0.45f, len, 0.45f);
		b.rotation = XMFLOAT3(Hash01(i, 304) * 0.4f - 0.2f, a, Hash01(i, 305) * 0.4f - 0.2f);
		bool cyan = (i % 2 == 0);
		b.color = cyan ? XMFLOAT4(0.30f, 0.80f, 1.0f, 1.0f) : XMFLOAT4(0.70f, 0.35f, 1.0f, 1.0f);
		b.emission = cyan ? XMFLOAT3(0.20f, 0.65f, 0.95f) : XMFLOAT3(0.55f, 0.20f, 0.95f);
		m_Underside.push_back(b);
	}

	// 小惑星: 浮島の周りをゆっくり回る岩
	for (int i = 0; i < 38; i++)
	{
		Asteroid a;
		float distK = Hash01(i, 401);
		a.radius = 27.0f + distK * 45.0f;
		a.angle = Hash01(i, 402) * XM_2PI;
		a.speed = (0.015f + Hash01(i, 403) * 0.04f) * ((i % 3 == 0) ? -1.0f : 1.0f);
		a.height = -22.0f + Hash01(i, 404) * 36.0f;
		a.size = 0.8f + distK * 2.2f + Hash01(i, 405) * 1.2f;
		a.spin = 0.2f + Hash01(i, 406) * 0.8f;
		a.phase = Hash01(i, 407) * XM_2PI;
		float c = 0.22f + Hash01(i, 408) * 0.12f;
		a.color = ModelTint(XMFLOAT4(c, c * 0.9f, c * 1.05f, 1.0f), 2.6f);
		a.mesh = RockMesh(i);
		m_Asteroids.push_back(a);
	}
}

void Arena::BeginSpaceTransition()
{
	if (m_TransitionTime >= 0.0f) return;
	m_TransitionTime = 0.0f;
	BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 1.0f);
}

void Arena::SwitchToSpace()
{
	m_Switched = true;
	s_Space = true;

	// 浮島以外は崩れて宇宙へ散っていく
	std::vector<Tile> island;
	island.reserve(m_Tiles.size());
	for (size_t i = 0; i < m_Tiles.size(); i++)
	{
		const Tile& t = m_Tiles[i];
		if (t.island)
		{
			island.push_back(t);
			continue;
		}
		if (t.kind == 4) continue; // 地面の板はそのまま消す(閃光で見えない)

		Vector3 c(t.center.x, t.center.y, t.center.z);
		Vector3 out(c.x, 0.0f, c.z);
		if (out.length() < 0.01f) out = Vector3(1.0f, 0.0f, 0.0f);
		out.normalize();

		float h = Hash01((int)i, 501);
		Falling f;
		f.center = c;
		f.size = t.size;
		f.color = t.color;
		f.rotation = Vector3(0.0f, 0.0f, 0.0f);
		f.mesh = t.mesh;
		f.yaw = t.yaw;
		switch (t.kind)
		{
		case 3: // 遠くの崖: ゆっくり沈んでいく
			f.velocity = out * (1.0f + h * 2.0f) + Vector3(0.0f, -(4.0f + h * 5.0f), 0.0f);
			f.spin = Vector3(h * 0.3f - 0.15f, 0.0f, Hash01((int)i, 502) * 0.3f - 0.15f);
			f.maxLife = 9.0f;
			break;
		case 2: // 柱: 外側へ倒れながら落ちる
			f.velocity = out * (2.0f + h * 3.0f) + Vector3(0.0f, -(1.0f + h * 3.0f), 0.0f);
			f.spin = Vector3(out.z * (0.6f + h), 0.0f, -out.x * (0.6f + h));
			f.maxLife = 7.0f + h * 2.0f;
			break;
		default: // 床・縁: 外側へ飛び散りながら落ちる
			f.velocity = out * (1.5f + h * 4.0f) + Vector3(0.0f, -(1.0f + h * 6.0f), 0.0f);
			f.spin = Vector3(Hash01((int)i, 503) * 2.0f - 1.0f, Hash01((int)i, 504) * 2.0f - 1.0f, Hash01((int)i, 505) * 2.0f - 1.0f);
			f.maxLife = 5.0f + h * 3.0f;
			break;
		}
		f.life = f.maxLife;
		m_Falling.push_back(f);
	}
	m_Tiles.swap(island);

	// 光: 太陽の方向から照らす・宇宙らしい紫がかった環境光
	Light* light = Manager::GetGameObject<Light>();
	if (light)
	{
		light->SetDirection(kSpaceLightDir);
		light->SetDiffuse(XMFLOAT4(1.0f, 0.93f, 0.86f, 1.0f));
		light->SetAmbient(XMFLOAT4(0.30f, 0.27f, 0.42f, 1.0f));
		light->SetBaseMood(0.30f, XMFLOAT3(1.0f, 0.65f, 0.82f));
	}

	BattleHud::FlashScreen(1.0f, 1.0f, 1.0f, 0.95f);
	BattleSound::PlayGlobal(BattleSe::Impact, 0.40f, 1.2f);
	BattleSound::PlayGlobal(BattleSe::Ultimate, 0.55f, 0.7f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.45f, 0.6f);
		camera->AddFovKick(0.10f);
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		for (int i = 0; i < 12; i++)
		{
			float a = (float)i / 12.0f * XM_2PI;
			effects->SpawnDust(Vector3(sinf(a) * (Arena::kIslandRadius * Arena::GetSize()), 0.0f, cosf(a) * (Arena::kIslandRadius * Arena::GetSize())), 3, 1.2f);
		}
	}
	BattleHud::ShowNotice("宇宙へ転移", 1.4f);
}

void Arena::Update()
{
	const float realDt = 1.0f / 60.0f;
	m_Time += realDt;

	if (m_TransitionTime >= 0.0f)
	{
		m_TransitionTime += realDt;

		if (!m_Switched)
		{
			// 地鳴り: 外側から砂ぼこりが上がる
			EffectManager* effects = EffectManager::Get();
			if (effects && ((int)(m_Time * 60.0f) % 4) == 0)
			{
				float a = RandomRange(0.0f, XM_2PI);
				effects->SpawnDust(Vector3(sinf(a) * (Arena::kRimRadius * Arena::GetSize()), 0.0f, cosf(a) * (Arena::kRimRadius * Arena::GetSize())), 2, 0.8f);
			}
			if (m_TransitionTime >= kSwitchDelay) SwitchToSpace();
		}
		else
		{
			float t = m_TransitionTime - kSwitchDelay;
			s_SpaceFade = Saturate(t / kFadeDuration);
			s_PlayRadius = (Arena::kPlayRadius * Arena::GetSize()) + ((Arena::kSpacePlayRadius * Arena::GetSize()) - (Arena::kPlayRadius * Arena::GetSize())) * SmoothStep01(t / kRadiusGrow);
		}
	}

	// 崩れたブロック(ゲーム時間で動く: ヒットストップ・スローにも合わせる)
	float dt = GameTime::Dt();
	for (size_t i = 0; i < m_Falling.size(); )
	{
		Falling& f = m_Falling[i];
		f.life -= dt;
		if (f.life <= 0.0f)
		{
			m_Falling[i] = m_Falling.back();
			m_Falling.pop_back();
			continue;
		}
		f.velocity.y -= 1.2f * dt; // 宇宙なのでほんの少しだけ沈んでいく
		f.center += f.velocity * dt;
		f.rotation += f.spin * dt;
		i++;
	}
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void Arena::DrawSpaceSky()
{
	float fade = s_SpaceFade;
	if (fade <= 0.0f) return;

	// ---- 1) 星雲と太陽の光の暈(半透明・深度なし = 一番奥) ----
	Renderer::SetDepthEnable(false);
	Renderer::SetATCEnable(false); // 通常のアルファブレンド
	BlockMesh::Begin();
	for (const SkyBox& b : m_Nebula)
	{
		XMMATRIX world = XMMatrixScaling(b.size.x, b.size.y, b.size.z)
			* XMMatrixRotationRollPitchYaw(b.rotation.x, b.rotation.y + m_Time * 0.004f, b.rotation.z)
			* XMMatrixTranslation(b.position.x, b.position.y, b.position.z);
		BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, b.color.w * fade), Scale3(b.emission, fade));
	}
	const bool voidSky = (s_Theme == ThemeVoid);
	Vector3 sun = SunCenter();
	for (int k = 0; k < 3 && !voidSky; k++)
	{
		float s = 15.0f + k * 9.0f;
		XMMATRIX world = XMMatrixScaling(s, s, s)
			* XMMatrixRotationRollPitchYaw(0.6f * k + m_Time * 0.05f, 0.9f * k, 0.3f * k)
			* XMMatrixTranslation(sun.x, sun.y, sun.z);
		BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, (0.22f - k * 0.06f) * fade), XMFLOAT3(2.0f * fade, 1.5f * fade, 0.9f * fade));
	}
	Renderer::SetDepthEnable(true);

	// ---- 2) 星(発光だけで光る小さなブロック) ----
	BlockMesh::Begin();
	for (const Star& s : m_Stars)
	{
		float twinkle = 0.65f + 0.35f * sinf(m_Time * s.rate + s.phase);
		float k = fade * twinkle * 1.4f;
		XMMATRIX world = XMMatrixScaling(s.size, s.size, s.size)
			* XMMatrixRotationRollPitchYaw(0.6f, s.phase, 0.3f)
			* XMMatrixTranslation(s.position.x, s.position.y, s.position.z);
		BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), Scale3(s.color, k));
	}

	// ---- 虚無の祭壇: 太陽と惑星の代わりに、黒い渦と回る光の円盤 ----
	if (voidSky)
	{
		Vector3 c = Normalized(Vector3(-0.35f, 0.42f, 0.84f)) * 112.0f;
		Renderer::SetDepthEnable(false);
		Renderer::SetATCEnable(false);
		for (int k = 0; k < 3; k++)
		{
			float s = 26.0f + k * 12.0f;
			XMMATRIX world = XMMatrixScaling(s, s, s) * XMMatrixRotationRollPitchYaw(0.6f * k + m_Time * 0.04f, 0.9f * k, 0.3f * k)
				* XMMatrixTranslation(c.x, c.y, c.z);
			BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, (0.18f - k * 0.05f) * fade), XMFLOAT3(0.60f * fade, 0.28f * fade, 1.2f * fade));
		}
		Renderer::SetDepthEnable(true);
		BlockMesh::Begin();
		for (int k = 0; k < 3; k++)
		{
			XMMATRIX world = XMMatrixScaling(12.0f, 12.0f, 12.0f) * XMMatrixRotationRollPitchYaw(0.7f * k, 0.5f * k + m_Time * 0.05f, 0.4f * k)
				* XMMatrixTranslation(c.x, c.y, c.z);
			BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
		}
		XMMATRIX frame = XMMatrixRotationRollPitchYaw(1.15f, 0.0f, 0.25f) * XMMatrixTranslation(c.x, c.y, c.z);
		for (int i = 0; i < 110; i++)
		{
			float h = Hash01(i, 701);
			float r = 14.0f + h * 15.0f;
			float a = (float)i / 110.0f * XM_2PI + m_Time * (0.06f + 0.30f * (1.0f - h));
			float s = 1.0f + Hash01(i, 702) * 1.5f;
			float hot = 1.0f - h;
			XMMATRIX world = XMMatrixScaling(s, s * 0.35f, s) * XMMatrixRotationY(a * 2.0f)
				* XMMatrixTranslation(sinf(a) * r, (Hash01(i, 703) - 0.5f) * 1.2f, cosf(a) * r) * frame;
			BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f),
				XMFLOAT3((0.55f + 0.9f * hot) * fade, (0.30f + 0.8f * hot) * fade, (1.1f + 0.4f * hot) * fade));
		}
	}

	// ---- 3) 太陽 ----
	if (!voidSky)
	{
		XMMATRIX world = XMMatrixScaling(9.0f, 9.0f, 9.0f)
			* XMMatrixRotationRollPitchYaw(0.5f, m_Time * 0.1f, 0.4f)
			* XMMatrixTranslation(sun.x, sun.y, sun.z);
		BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), XMFLOAT3(2.2f * fade, 1.9f * fade, 1.3f * fade));
	}

	// ---- 4) ブロックの惑星(リング付き)と月 ----
	if (!voidSky)
	{
		Vector3 c = PlanetCenter();
		XMMATRIX planetRot = XMMatrixRotationY(m_Time * 0.03f) * XMMatrixRotationRollPitchYaw(0.35f, 0.4f, 0.25f);
		XMMATRIX toWorld = planetRot * XMMatrixTranslation(c.x, c.y, c.z);

		const float size = 30.0f;
		XMFLOAT4 ocean(0.16f * fade, 0.36f * fade, 0.70f * fade, 1.0f);
		BlockMesh::Draw(XMMatrixScaling(size, size, size) * toWorld, ocean, XMFLOAT3(0.02f * fade, 0.05f * fade, 0.12f * fade));

		// 大陸(面から少しだけ盛り上がった緑のブロック)と極の氷
		struct Patch { float x, y, z, sx, sy, sz; int type; };
		const Patch patches[] =
		{
			{  15.4f,  4.0f,  3.0f, 1.2f, 12.0f, 10.0f, 0 },
			{  15.4f, -6.0f, -7.0f, 1.2f,  7.0f,  9.0f, 0 },
			{ -15.4f,  2.0f, -4.0f, 1.2f, 14.0f,  8.0f, 0 },
			{   5.0f, -3.0f, 15.4f, 11.0f, 9.0f,  1.2f, 0 },
			{  -8.0f,  6.0f, -15.4f, 9.0f, 8.0f,  1.2f, 0 },
			{   0.0f, 15.4f,  0.0f, 16.0f, 1.2f, 14.0f, 1 },
			{   0.0f, -15.4f, 0.0f, 12.0f, 1.2f, 12.0f, 1 },
			{  -6.0f,  8.0f, 15.4f, 8.0f, 6.0f,  1.2f, 0 },
		};
		for (const Patch& p : patches)
		{
			XMFLOAT4 col = (p.type == 1) ? XMFLOAT4(0.85f * fade, 0.90f * fade, 0.95f * fade, 1.0f)
				: XMFLOAT4(0.24f * fade, 0.55f * fade, 0.28f * fade, 1.0f);
			XMMATRIX world = XMMatrixScaling(p.sx, p.sy, p.sz) * XMMatrixTranslation(p.x, p.y, p.z) * toWorld;
			BlockMesh::Draw(world, col, XMFLOAT3(0.01f * fade, 0.02f * fade, 0.02f * fade));
		}

		// 輪
		XMMATRIX ringFrame = XMMatrixRotationRollPitchYaw(0.45f, 0.0f, 0.2f) * XMMatrixTranslation(c.x, c.y, c.z);
		const int ringCount = 56;
		for (int i = 0; i < ringCount; i++)
		{
			float a = (float)i / (float)ringCount * XM_2PI + m_Time * 0.02f;
			float r = 27.0f + Hash01(i, 601) * 3.0f;
			float s = 1.2f + Hash01(i, 602) * 1.4f;
			XMMATRIX world = XMMatrixScaling(s, s * 0.4f, s)
				* XMMatrixRotationY(a * 3.0f)
				* XMMatrixTranslation(sinf(a) * r, 0.0f, cosf(a) * r) * ringFrame;
			float k = 0.55f + Hash01(i, 603) * 0.25f;
			BlockMesh::Draw(world, XMFLOAT4(0.80f * k * fade, 0.70f * k * fade, 0.55f * k * fade, 1.0f), XMFLOAT3(0.10f * fade, 0.08f * fade, 0.05f * fade));
		}

		Vector3 m = MoonCenter();
		XMMATRIX moon = XMMatrixScaling(7.0f, 7.0f, 7.0f)
			* XMMatrixRotationRollPitchYaw(0.3f, m_Time * 0.05f, 0.2f)
			* XMMatrixTranslation(m.x, m.y, m.z);
		BlockMesh::Draw(moon, XMFLOAT4(0.55f * fade, 0.50f * fade, 0.52f * fade, 1.0f), XMFLOAT3(0.05f * fade, 0.03f * fade, 0.04f * fade));
	}

	// ---- 5) 小惑星 ----
	for (const Asteroid& a : m_Asteroids)
	{
		float ang = a.angle + m_Time * a.speed;
		float y = a.height + sinf(m_Time * 0.3f + a.phase) * 1.2f;
		XMMATRIX spin = XMMatrixRotationRollPitchYaw(m_Time * a.spin + a.phase, m_Time * a.spin * 0.7f, a.phase)
			* XMMatrixTranslation(sinf(ang) * a.radius, y, cosf(ang) * a.radius);
		XMFLOAT3 size(a.size * 1.4f, a.size * 1.1f, a.size * 1.3f);
		if (a.mesh) PropModel::DrawMesh(a.mesh, PropModel::FitMatrix(a.mesh, size) * spin, XMFLOAT4(a.color.x * fade, a.color.y * fade, a.color.z * fade, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f));
	}
	BlockMesh::Begin();
}

void Arena::DrawIsland()
{
	float fade = s_SpaceFade;

	// 浮島の裏側の岩と結晶
	for (const SkyBox& b : m_Underside)
	{
		XMMATRIX world = XMMatrixScaling(b.size.x, b.size.y, b.size.z)
			* XMMatrixRotationRollPitchYaw(b.rotation.x, b.rotation.y, b.rotation.z)
			* XMMatrixTranslation(b.position.x, b.position.y, b.position.z);
		float pulse = 0.75f + 0.25f * sinf(m_Time * 2.0f + b.position.x);
		if (b.mesh)
		{
			XMMATRIX placed = XMMatrixRotationRollPitchYaw(b.rotation.x, b.rotation.y, b.rotation.z) * XMMatrixTranslation(b.position.x, b.position.y, b.position.z);
			PropModel::DrawMesh(b.mesh, PropModel::FitMatrix(b.mesh, b.size) * placed, b.color, XMFLOAT3(0.0f, 0.0f, 0.0f));
			BlockMesh::Begin();
		}
		else
		{
			BlockMesh::Draw(world, b.color, Scale3(b.emission, pulse));
		}
	}

	// 縁の光の結界(ここから先へは出られない)
	const int segments = 72;
	float r = (Arena::kIslandRadius * Arena::GetSize()) - 0.35f;
	for (int i = 0; i < segments; i++)
	{
		float a = (float)i / (float)segments * XM_2PI;
		float wave = 0.5f + 0.5f * sinf(m_Time * 3.0f - a * 4.0f);
		float k = (0.45f + 0.9f * wave) * fade;
		// 結界の色: ふつうは青、虚無の祭壇は紫
		const bool v = (s_Theme == ThemeVoid);
		XMFLOAT4 bc = v ? XMFLOAT4(0.55f, 0.25f, 0.90f, 1.0f) : XMFLOAT4(0.20f, 0.55f, 0.90f, 1.0f);
		XMFLOAT3 be = v ? XMFLOAT3(0.75f * k, 0.35f * k, 1.0f * k) : XMFLOAT3(0.25f * k, 0.70f * k, 1.0f * k);
		BlockMesh::DrawBox(XMFLOAT3(sinf(a) * r, 0.06f, cosf(a) * r), XMFLOAT3(1.45f, 0.08f, 0.10f), a, bc, be);
		if (i % 6 == 0)
		{
			float h = 0.8f + 0.4f * wave;
			BlockMesh::DrawBox(XMFLOAT3(sinf(a) * r, h * 0.5f, cosf(a) * r), XMFLOAT3(0.10f, h, 0.10f), a, bc,
				XMFLOAT3(be.x * 1.1f, be.y * 1.1f, be.z));
		}
	}

	// 結界の明かり(点光源は4つだけ)
	for (int i = 0; i < 4; i++)
	{
		float a = (float)i / 4.0f * XM_2PI + XM_PIDIV4;
		float flicker = 0.85f + 0.15f * sinf(m_Time * 2.5f + i);
		Renderer::AddPointLight(XMFLOAT3(sinf(a) * (r - 0.5f), 0.8f, cosf(a) * (r - 0.5f)),
			XMFLOAT3(0.35f * flicker * fade, 0.75f * flicker * fade, 1.2f * flicker * fade), 9.0f);
	}

	// 崩れて散っていくブロック
	for (const Falling& f : m_Falling)
	{
		float shrink = Saturate(f.life / 1.5f);
		XMMATRIX placed = XMMatrixRotationRollPitchYaw(f.rotation.x, f.rotation.y, f.rotation.z)
			* XMMatrixTranslation(f.center.x, f.center.y, f.center.z);
		XMFLOAT3 size(f.size.x * shrink, f.size.y * shrink, f.size.z * shrink);
		if (f.mesh)
		{
			PropModel::DrawMesh(f.mesh, PropModel::FitMatrix(f.mesh, size) * XMMatrixRotationY(f.yaw) * placed, f.color, XMFLOAT3(0.0f, 0.0f, 0.0f));
			BlockMesh::Begin();
		}
		else
		{
			BlockMesh::Draw(XMMatrixScaling(size.x, size.y, size.z) * placed, f.color);
		}
	}
}

void Arena::Draw()
{
	if (s_Space) DrawSpaceSky();

	BlockMesh::Begin();

	// 地鳴り中は外側のブロックが震える
	float quake = 0.0f;
	if (m_TransitionTime >= 0.0f && !m_Switched) quake = 0.10f * Saturate(m_TransitionTime / kSwitchDelay);

	bool blockReady = true;
	for (size_t i = 0; i < m_Tiles.size(); i++)
	{
		const Tile& t = m_Tiles[i];
		float ox = 0.0f, oy = 0.0f, oz = 0.0f;
		if (quake > 0.0f && !t.island && t.kind != 4)
		{
			float ph = (float)i * 1.7f;
			ox = sinf(m_Time * 47.0f + ph) * quake;
			oy = sinf(m_Time * 53.0f + ph * 1.3f) * quake * 0.6f;
			oz = sinf(m_Time * 41.0f + ph * 0.7f) * quake;
		}
		XMMATRIX position = XMMatrixTranslation(t.center.x + ox, t.center.y + oy, t.center.z + oz);
		if (t.mesh)
		{
			DrawPiece(t.mesh, t.size, XMMatrixRotationY(t.yaw) * position, t.color, blockReady);
			continue;
		}
		if (!blockReady)
		{
			BlockMesh::Begin();
			blockReady = true;
		}
		BlockMesh::Draw(XMMatrixScaling(t.size.x, t.size.y, t.size.z) * position, t.color);
	}
	if (!blockReady) BlockMesh::Begin();

	if (s_Space)
	{
		DrawIsland();
		return;
	}

	// 松明(壁掛けの松明のモデル + 炎の粒 + 点光源)。点光源はここで登録すると
	// 次フレームのRenderer::Begin()で反映される(Updateで登録すると、
	// 1回の描画の間にUpdateが複数回走った時に重複登録されてしまうため)。
	int torchIndex = 0;
	FireFx::Begin();
	for (int i = 0; i < kPillarCount; i++)
	{
		if (!PillarHasTorch(i) || !PillarActive(i)) continue;

		XMFLOAT3 p = PillarPosition(i);
		// 柱の内側(アリーナ中心側)に松明を付ける
		float len = sqrtf(p.x * p.x + p.z * p.z);
		float nx = -p.x / len;
		float nz = -p.z / len;
		DrawTorch(XMFLOAT3(p.x + nx * kPillarSize * 0.5f, 3.0f, p.z + nz * kPillarSize * 0.5f), nx, nz, torchIndex < kTorchCount ? i : -1);
		torchIndex++;
	}
	FireFx::End();
}

void Arena::DrawPiece(const PropModel::Mesh* mesh, const XMFLOAT3& size, const XMMATRIX& rotationAndPosition, const XMFLOAT4& color, bool& blockReady)
{
	PropModel::DrawMesh(mesh, PropModel::FitMatrix(mesh, size) * rotationAndPosition, color, XMFLOAT3(0.0f, 0.0f, 0.0f));
	blockReady = false; // 次にブロックを描く前に BlockMesh::Begin() が要る
}

void Arena::DrawTorch(const XMFLOAT3& wallPoint, float nx, float nz, int index)
{
	// 松明のモデルは -Z 側へ突き出している。突き出す向きを (nx, nz) に合わせる
	const float scale = 1.3f;
	float yaw = atan2f(-nx, -nz);
	PropModel::Draw("kk_torch_mounted", wallPoint, yaw, scale);

	XMFLOAT3 flame(wallPoint.x + nx * 0.38f * scale, wallPoint.y + 0.72f * scale, wallPoint.z + nz * 0.38f * scale);
	int seed = (index >= 0) ? index : 99;
	FireFx::AddFlame(flame, 0.55f, m_Time, seed);

	if (index >= 0)
	{
		float flicker = 0.85f + 0.15f * sinf(m_Time * 13.0f + seed * 1.7f) * sinf(m_Time * 7.3f + seed);
		Renderer::AddPointLight(XMFLOAT3(flame.x, flame.y + 0.3f, flame.z), XMFLOAT3(1.6f * flicker, 0.85f * flicker, 0.35f * flicker), 11.0f);
	}
}

void Arena::ClampToArena(Vector3& pos, float radius)
{
	float limit = s_PlayRadius - radius;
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
	if (!PillarActive(index))
	{
		outCenter = Vector3(1000.0f, 0.0f, 1000.0f); // 置いていない柱はカメラの柱よけの対象外
		outRadius = 0.0f;
		return;
	}
	XMFLOAT3 p = PillarPosition(index);
	outCenter = Vector3(p.x, 0.0f, p.z);
	outRadius = kPillarSize * 0.75f;
}
