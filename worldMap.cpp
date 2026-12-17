// worldMap.cpp
#include "main.h"
#include "worldMap.h"
#include "manager.h"
#include "hud.h"
#include "world.h"
#include "fieldMap.h"
#include "townMap.h"
#include "goblin.h"
#include "loot.h"
#include "progress.h"
#include "quest.h"
#include "dayNight.h"
#include <cmath>
#include <cstdio>
#include <cstring>

unsigned int WorldMap::s_Bits[72] = {};

namespace
{
	const float kCell = 4.0f;            // ます目の大きさ(m)
	const float kRevealRadius = 16.0f;   // 自分のまわりこの距離までを「歩いた」にする
}

const WorldMap::Area* WorldMap::FindArea(int place)
{
	// { 場所, 範囲, 名前, 列, 行, 始まり }
	static const Area kAreas[] =
	{
		{ World::TownPlace,   -48.0f, -108.0f, 48.0f, 28.0f, "最後の町・草原", 24, 34, 0 },
		{ World::ForestPlace, -32.0f, -48.0f, 32.0f, 48.0f, "深い森", 16, 24, 816 },
		{ World::CityPlace,   -44.0f, -32.0f, 44.0f, 32.0f, "交易都市リーベルト", 22, 16, 1200 },
		{ World::RiftPlace,   -48.0f, -16.0f, 48.0f, 52.0f, "狭間の世界", 24, 17, 1552 },
		{ World::CavePlace,   -8.0f, -12.0f, 8.0f, 12.0f, "森の隠し洞窟", 4, 6, 1960 },
	};
	for (const Area& a : kAreas) if (a.place == place) return &a;
	return nullptr;
}

bool WorldMap::HasMap(int place) { return FindArea(place) != nullptr; }

void WorldMap::Reset()
{
	memset(s_Bits, 0, sizeof(s_Bits));
	DayNight::Reset();
}

void WorldMap::Export(Snapshot& out)
{
	out = Snapshot{};
	out.valid = 1;
	out.hourMinutes = (int)(DayNight::GetHour() * 60.0f);
	memcpy(out.bits, s_Bits, sizeof(s_Bits));
}

void WorldMap::Import(const Snapshot& in)
{
	if (!in.valid)
	{
		// 古いセーブ: 地図はまっさら、時刻ははじめと同じ
		Reset();
		return;
	}
	memcpy(s_Bits, in.bits, sizeof(s_Bits));
	DayNight::SetHour((in.hourMinutes % (24 * 60) + 24 * 60) % (24 * 60) / 60.0f);
}

bool WorldMap::CellVisited(const Area& a, int cx, int cz)
{
	if (cx < 0 || cz < 0 || cx >= a.cols || cz >= a.rows) return false;
	int bit = a.offset + cz * a.cols + cx;
	return (s_Bits[bit >> 5] >> (bit & 31)) & 1u;
}

bool WorldMap::IsVisited(const Area& a, float x, float z)
{
	return CellVisited(a, (int)floorf((x - a.minX) / kCell), (int)floorf((z - a.minZ) / kCell));
}

void WorldMap::Update(int place, const Vector3& p)
{
	const Area* a = FindArea(place);
	if (!a) return;
	int c0 = (int)floorf((p.x - kRevealRadius - a->minX) / kCell), c1 = (int)floorf((p.x + kRevealRadius - a->minX) / kCell);
	int r0 = (int)floorf((p.z - kRevealRadius - a->minZ) / kCell), r1 = (int)floorf((p.z + kRevealRadius - a->minZ) / kCell);
	for (int r = r0; r <= r1; r++)
	{
		if (r < 0 || r >= a->rows) continue;
		for (int c = c0; c <= c1; c++)
		{
			if (c < 0 || c >= a->cols) continue;
			float x = a->minX + (c + 0.5f) * kCell, z = a->minZ + (r + 0.5f) * kCell;
			if ((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z) > kRevealRadius * kRevealRadius) continue;
			int bit = a->offset + r * a->cols + c;
			s_Bits[bit >> 5] |= 1u << (bit & 31);
		}
	}
}

// ---------------------------------------------------------------------------
// 描く(ミニマップと全体の地図で同じ物を描く。範囲の外は切り落とす)
// ---------------------------------------------------------------------------
void WorldMap::DrawLayers(const Area& a, int place, float cx, float cz, float scale, float left, float top, float width, float height,
	bool full, const Vector3& pp, float playerYaw, float time)
{
	const float viewMinX = cx - width * 0.5f / scale;
	const float viewMaxZ = cz + height * 0.5f / scale;
	auto sx = [&](float x) { return left + (x - viewMinX) * scale; };
	auto sy = [&](float z) { return top + (viewMaxZ - z) * scale; };
	auto inside = [&](float x, float y) { return x >= left && x <= left + width && y >= top && y <= top + height; };
	// 世界の箱を画面の箱にして、地図の枠で切り落として描く
	auto rect = [&](float x0, float z0, float x1, float z1, float r, float g, float b, float al)
	{
		float l = sx(x0), rr = sx(x1), t = sy(z1), bt = sy(z0);
		if (l < left) l = left;
		if (rr > left + width) rr = left + width;
		if (t < top) t = top;
		if (bt > top + height) bt = top + height;
		if (rr - l < 0.5f || bt - t < 0.5f) return;
		Hud::DrawFilledRect(l, t, rr - l, bt - t, r, g, b, al);
	};
	auto dot = [&](float x, float z, float rad, float r, float g, float b, float al)
	{
		float px = sx(x), py = sy(z);
		if (!inside(px, py)) return;
		Hud::DrawFilledEllipse(px, py, rad, rad, r, g, b, al);
	};

	// ---- 地面: 歩いたます目(横に続くます目はまとめて1つの四角に) ----
	XMFLOAT3 ground = (place == World::RiftPlace) ? XMFLOAT3(0.18f, 0.15f, 0.30f)
		: (place == World::ForestPlace) ? XMFLOAT3(0.17f, 0.24f, 0.16f)
		: (place == World::CavePlace) ? XMFLOAT3(0.22f, 0.20f, 0.18f) : XMFLOAT3(0.24f, 0.25f, 0.19f);
	int cMin = (int)floorf((viewMinX - a.minX) / kCell), cMax = (int)floorf((viewMinX + width / scale - a.minX) / kCell);
	int rMin = (int)floorf((viewMaxZ - height / scale - a.minZ) / kCell), rMax = (int)floorf((viewMaxZ - a.minZ) / kCell);
	if (cMin < 0) cMin = 0;
	if (rMin < 0) rMin = 0;
	if (cMax >= a.cols) cMax = a.cols - 1;
	if (rMax >= a.rows) rMax = a.rows - 1;
	for (int r = rMin; r <= rMax; r++)
	{
		int c = cMin;
		while (c <= cMax)
		{
			if (!CellVisited(a, c, r)) { c++; continue; }
			int start = c;
			while (c <= cMax && CellVisited(a, c, r)) c++;
			rect(a.minX + start * kCell, a.minZ + r * kCell, a.minX + c * kCell, a.minZ + (r + 1) * kCell, ground.x, ground.y, ground.z, 0.92f);
		}
	}

	const PropLayout* layout = FieldMap::GetActiveLayout();
	// ---- 建物・岩・川(当たりの箱)。木のような小さな物と、外周の大きな壁は描かない ----
	if (layout)
	{
		for (const PropLayout::Box& b : layout->GetColliders())
		{
			float w = b.maxX - b.minX, h = b.maxZ - b.minZ;
			if (w * h < 1.4f || w > 50.0f || h > 50.0f) continue;
			if (!IsVisited(a, (b.minX + b.maxX) * 0.5f, (b.minZ + b.maxZ) * 0.5f)) continue;
			rect(b.minX, b.minZ, b.maxX, b.maxZ, 0.55f, 0.52f, 0.47f, 0.95f);
		}
	}

	// ---- 店の人(話しかけられる人)・名前(全体の地図) ----
	TownMap* town = Manager::GetGameObject<TownMap>();
	if (town)
	{
		for (const TownMap::Npc& n : town->GetNpcs())
		{
			if (n.talkRadius <= 0.0f || !IsVisited(a, n.position.x, n.position.z)) continue;
			dot(n.position.x, n.position.z, full ? 5.0f : 3.5f, 0.45f, 0.80f, 1.0f, 1.0f);
		}
		if (full)
		{
			for (const TownMap::Label& l : town->GetLabels())
			{
				if (!IsVisited(a, l.position.x, l.position.z)) continue;
				float px = sx(l.position.x), py = sy(l.position.z);
				if (!inside(px, py)) continue;
				Hud::DrawTextColor(l.text, px, py - 26.0f, 20.0f, 1, 0.98f, 0.92f, 0.78f, 0.95f, 2);
			}
		}
	}

	if (layout)
	{
		// ---- 出入口(緑)。狭間の扉・隠し洞窟は開いてから ----
		for (const PropLayout::Exit& e : layout->GetExits())
		{
			if (e.place == World::RiftPlace && !Progress::HasVoidKey()) continue;
			if (e.place == World::CavePlace && !Progress::IsLooted(52)) continue;
			if (!IsVisited(a, e.x, e.z)) continue;
			dot(e.x, e.z, full ? 7.0f : 5.0f, 0.35f, 0.95f, 0.45f, 1.0f);
		}
		// ---- 宝箱(金)・素材(橙)・依頼の宝(全体の地図に「？」) ----
		for (const PropLayout::Interact& it : layout->GetInteracts())
		{
			float x = it.position.x, z = it.position.z;
			if (it.id == Loot::TreasureId)
			{
				if (!full || Quest::GetState(Quest::Treasure) != Progress::QuestActive) continue;
				float px = sx(x), py = sy(z);
				float pulse = 0.6f + 0.4f * sinf(time * 3.0f);
				Hud::DrawRingEllipse(px, py, 26.0f, 26.0f, 2.0f, 1.0f, 0.85f, 0.35f, pulse);
				Hud::DrawTextColor("？", px, py - 16.0f, 26.0f, 1, 1.0f, 0.85f, 0.35f, pulse, 2);
				continue;
			}
			if (!IsVisited(a, x, z)) continue;
			if (Loot::IsChest(it.id) && !Progress::IsLooted(it.id)) dot(x, z, full ? 5.5f : 4.0f, 1.0f, 0.82f, 0.30f, 1.0f);
			else if (Loot::IsGatherPoint(it.id) && !Loot::IsGathered(it.id)) dot(x, z, full ? 4.5f : 3.0f, 1.0f, 0.55f, 0.25f, 0.95f);
		}
	}

	// ---- ゴブリン(赤) ----
	for (Goblin* g : Manager::GetGameObjects<Goblin>())
	{
		if (!g || !g->IsAlive() || g->IsHidden()) continue;
		Vector3 p = g->GetPosition();
		dot(p.x, p.z, full ? 4.5f : 3.0f, g->GetRank() == 1 ? 1.0f : 0.95f, g->GetRank() == 1 ? 0.55f : 0.25f, 0.20f, 1.0f);
	}

	// ---- 自分(矢印。北が上) ----
	{
		float px = sx(pp.x), py = sy(pp.z);
		if (inside(px, py))
		{
			float dx = sinf(playerYaw), dy = -cosf(playerYaw);
			float ox = -dy, oy = dx;
			float s = full ? 13.0f : 9.0f;
			float xs[4] = { px + dx * s, px + ox * s * 0.62f - dx * s * 0.7f, px - dx * s * 0.35f, px - ox * s * 0.62f - dx * s * 0.7f };
			float ys[4] = { py + dy * s, py + oy * s * 0.62f - dy * s * 0.7f, py - dy * s * 0.35f, py - oy * s * 0.62f - dy * s * 0.7f };
			Hud::DrawFilledEllipse(px, py, s * 0.9f, s * 0.9f, 1.0f, 0.9f, 0.5f, 0.18f);
			Hud::DrawFilledPolygon(xs, ys, 4, 1.0f, 0.92f, 0.55f, 1.0f);
		}
	}
}

void WorldMap::DrawMini(int place, const Vector3& pp, float playerYaw)
{
	const Area* a = FindArea(place);
	if (!a) return;
	const float size = 280.0f;
	const float left = SCREEN_WIDTH - size - 40.0f, top = SCREEN_HEIGHT - size - 110.0f;
	const float scale = size / 72.0f;   // 72m 四方
	Hud::DrawFilledRect(left - 6.0f, top - 6.0f, size + 12.0f, size + 12.0f, 0.02f, 0.02f, 0.03f, 0.72f);
	DrawLayers(*a, place, pp.x, pp.z, scale, left, top, size, size, false, pp, playerYaw, 0.0f);
	Hud::DrawLine(left - 6.0f, top - 6.0f, left + size + 6.0f, top - 6.0f, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f);
	Hud::DrawLine(left - 6.0f, top + size + 6.0f, left + size + 6.0f, top + size + 6.0f, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f);
	Hud::DrawLine(left - 6.0f, top - 6.0f, left - 6.0f, top + size + 6.0f, 1.0f, 0.35f, 0.28f, 0.20f, 0.7f);
	Hud::DrawLine(left + size + 6.0f, top - 6.0f, left + size + 6.0f, top + size + 6.0f, 1.0f, 0.35f, 0.28f, 0.20f, 0.7f);
	Hud::DrawTextColor("N", left + size * 0.5f, top - 2.0f, 18.0f, 1, 0.95f, 0.85f, 0.60f, 0.9f, 0);
	// 場所の名前と時刻
	char buf[64];
	float h = DayNight::GetHour();
	if (DayNight::IsOutdoor(place)) sprintf_s(buf, "%s　%02d:%02d %s", a->name, (int)h, (int)((h - (int)h) * 60.0f), DayNight::PhaseName());
	else sprintf_s(buf, "%s", a->name);
	Hud::DrawTextColor(buf, left + size + 6.0f, top - 40.0f, 22.0f, 2, 0.92f, 0.88f, 0.80f, 0.95f, 2);
}

void WorldMap::DrawFull(int place, const Vector3& pp, float playerYaw, float time)
{
	const Area* a = FindArea(place);
	if (!a) return;
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.62f);
	const float maxW = 1400.0f, maxH = 820.0f;
	float aw = a->maxX - a->minX, ah = a->maxZ - a->minZ;
	float scale = maxW / aw;
	if (ah * scale > maxH) scale = maxH / ah;
	float width = aw * scale, height = ah * scale;
	float left = (SCREEN_WIDTH - width) * 0.5f, top = 150.0f + (maxH - height) * 0.5f;
	Hud::DrawFilledRect(left - 10.0f, top - 10.0f, width + 20.0f, height + 20.0f, 0.03f, 0.03f, 0.04f, 0.92f);
	DrawLayers(*a, place, (a->minX + a->maxX) * 0.5f, (a->minZ + a->maxZ) * 0.5f, scale, left, top, width, height, true, pp, playerYaw, time);
	Hud::DrawLine(left - 10.0f, top - 10.0f, left + width + 10.0f, top - 10.0f, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f);
	Hud::DrawLine(left - 10.0f, top + height + 10.0f, left + width + 10.0f, top + height + 10.0f, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f);

	// 見出し: 場所・歩いた割合・時刻
	int visited = 0;
	for (int r = 0; r < a->rows; r++) for (int c = 0; c < a->cols; c++) if (CellVisited(*a, c, r)) visited++;
	char buf[96];
	Hud::DrawTextColor(a->name, SCREEN_WIDTH * 0.5f, 60.0f, 44.0f, 1, 1.0f, 0.92f, 0.78f, 1.0f, 2);
	sprintf_s(buf, "歩いた所 %d%%", visited * 100 / (a->rows * a->cols));
	if (DayNight::IsOutdoor(place))
	{
		float h = DayNight::GetHour();
		char t[48];
		sprintf_s(t, "　　%02d:%02d %s", (int)h, (int)((h - (int)h) * 60.0f), DayNight::PhaseName());
		strcat_s(buf, t);
	}
	Hud::DrawTextColor(buf, SCREEN_WIDTH * 0.5f, 118.0f, 24.0f, 1, 0.80f, 0.85f, 0.95f, 0.95f, 2);
	// 凡例
	const float ly = SCREEN_HEIGHT - 100.0f;
	struct L { float r, g, b; const char* text; } legend[] =
	{
		{ 1.0f, 0.92f, 0.55f, "自分" }, { 0.35f, 0.95f, 0.45f, "出入口" }, { 1.0f, 0.82f, 0.30f, "宝箱" },
		{ 1.0f, 0.55f, 0.25f, "素材" }, { 0.45f, 0.80f, 1.0f, "町の人" }, { 0.95f, 0.25f, 0.20f, "ゴブリン" },
	};
	float x = SCREEN_WIDTH * 0.5f - 470.0f;
	for (const L& l : legend)
	{
		Hud::DrawFilledEllipse(x, ly + 14.0f, 7.0f, 7.0f, l.r, l.g, l.b, 1.0f);
		Hud::DrawTextColor(l.text, x + 16.0f, ly, 22.0f, 0, 0.85f, 0.82f, 0.76f, 0.95f, 2);
		x += 160.0f;
	}
	Hud::DrawTextColor("M・Esc 閉じる", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 56.0f, 22.0f, 1, 0.80f, 0.78f, 0.74f, 0.7f, 0);
}
