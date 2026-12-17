// propLayout.cpp
#include "main.h"
#include "propLayout.h"
#include "renderer.h"
#include "blockMesh.h"
#include "fireFx.h"
#include "manager.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace
{
	// 大きさごとの描く距離(軽量化: 遠くの小さな物は見えないので省く。大きな物は描画距離いっぱいまで)
	const float kTinyRadius = 0.6f;      // 草・花・小石
	const float kTinyDrawDistance = 36.0f;
	const float kSmallRadius = 1.2f;     // 茂み・木箱など
	const float kSmallDrawDistance = 55.0f;
	const float kMediumRadius = 4.0f;    // 岩・小さな木・柵
	const float kMediumDrawDistance = 125.0f;
	const int kMaxLayoutLights = 14;     // 配置ファイルの明かりは近い順にこの数まで(残りは扉の渦などの分)
	// 視野の円すいの半分の角度(縦の視野角 1.0rad・16:9 の対角は約48度。カメラの揺れの分だけ広めに)
	const float kConeCos = 0.559f;   // cos(56度)
	const float kConeSin = 0.829f;   // sin(56度)
}

void PropLayout::Clear()
{
	m_Items.clear();
	m_Colliders.clear();
	m_Fires.clear();
	m_Lamps.clear();
	m_Blockers.clear();
	m_Interacts.clear();
	m_Exits.clear();
	m_Goblins.clear();
	m_Sparkles.clear();
	m_Heights.clear();
}

float PropLayout::GetGroundHeight(float x, float z) const
{
	float y = 0.0f;
	for (const Height& h : m_Heights)
	{
		if (x < h.minX || x > h.maxX || z < h.minZ || z > h.maxZ) continue;
		float v = h.y0;
		if (h.axis == 1 && h.maxX > h.minX) v = h.y0 + (h.y1 - h.y0) * (x - h.minX) / (h.maxX - h.minX);
		else if (h.axis == 2 && h.maxZ > h.minZ) v = h.y0 + (h.y1 - h.y0) * (z - h.minZ) / (h.maxZ - h.minZ);
		if (v > y) y = v;
	}
	return y;
}

void PropLayout::AddItem(const char* name, const XMMATRIX& world, const XMFLOAT4& tint)
{
	const PropModel::Mesh* mesh = PropModel::Get(name);
	if (!mesh) return;

	Item item;
	item.mesh = mesh;
	XMStoreFloat4x4(&item.worldT, XMMatrixTranspose(world));
	item.tint = tint;
	// 遠くの小物を省くための大まかな中心と半径(外枠の8つの角を変換して求める)
	XMFLOAT3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
	for (int k = 0; k < 8; k++)
	{
		XMFLOAT3 c((k & 1) ? mesh->boundsMax.x : mesh->boundsMin.x, (k & 2) ? mesh->boundsMax.y : mesh->boundsMin.y, (k & 4) ? mesh->boundsMax.z : mesh->boundsMin.z);
		XMFLOAT3 w;
		XMStoreFloat3(&w, XMVector3TransformCoord(XMLoadFloat3(&c), world));
		lo.x = (w.x < lo.x) ? w.x : lo.x; lo.y = (w.y < lo.y) ? w.y : lo.y; lo.z = (w.z < lo.z) ? w.z : lo.z;
		hi.x = (w.x > hi.x) ? w.x : hi.x; hi.y = (w.y > hi.y) ? w.y : hi.y; hi.z = (w.z > hi.z) ? w.z : hi.z;
	}
	item.center = XMFLOAT3((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f);
	float ex = hi.x - lo.x, ey = hi.y - lo.y, ez = hi.z - lo.z;
	item.radius = 0.5f * sqrtf(ex * ex + ey * ey + ez * ez);
	m_Items.push_back(item);
}

bool PropLayout::Load(const char* path)
{
	Clear();
	FILE* file = fopen(path, "rt");
	if (!file) return false;

	char line[512];
	while (fgets(line, sizeof(line), file))
	{
		char* comment = strchr(line, '#');
		if (comment) *comment = '\0';

		char type = 0;
		if (sscanf(line, " %c", &type) != 1) continue;

		if (type == 'm')
		{
			char name[128] = {};
			float x, y, z, yaw, scale;
			float r = 1.0f, g = 1.0f, b = 1.0f;
			int n = sscanf(line, " m %127s %f %f %f %f %f %f %f %f", name, &x, &y, &z, &yaw, &scale, &r, &g, &b);
			if (n < 6) continue;
			AddItem(name, XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(yaw) * XMMatrixTranslation(x, y, z), XMFLOAT4(r, g, b, 1.0f));
		}
		else if (type == 'n')
		{
			char name[128] = {};
			float x, y, z, yaw, sx, sy, sz;
			float r = 1.0f, g = 1.0f, b = 1.0f;   // 色(省略できる)
			if (sscanf(line, " n %127s %f %f %f %f %f %f %f %f %f %f", name, &x, &y, &z, &yaw, &sx, &sy, &sz, &r, &g, &b) < 8) continue;
			AddItem(name, XMMatrixScaling(sx, sy, sz) * XMMatrixRotationY(yaw) * XMMatrixTranslation(x, y, z), XMFLOAT4(r, g, b, 1.0f));
		}
		else if (type == 'i')
		{
			Interact it;
			if (sscanf(line, " i %d %f %f %f %f %f", &it.id, &it.position.x, &it.position.y, &it.position.z, &it.yaw, &it.radius) == 6) m_Interacts.push_back(it);
		}
		else if (type == 'e')
		{
			Exit e;
			if (sscanf(line, " e %d %d %f %f %f", &e.place, &e.spawn, &e.x, &e.z, &e.radius) == 5) m_Exits.push_back(e);
		}
		else if (type == 'g')
		{
			GoblinSpawn g;
			if (sscanf(line, " g %d %f %f %f", &g.type, &g.x, &g.z, &g.yaw) == 4) m_Goblins.push_back(g);
		}
		else if (type == 's')
		{
			Sparkle sp;
			if (sscanf(line, " s %f %f %f %f %f %f %f", &sp.position.x, &sp.position.y, &sp.position.z, &sp.size,
				&sp.color.x, &sp.color.y, &sp.color.z) == 7) m_Sparkles.push_back(sp);
		}
		else if (type == 'c')
		{
			Box box;
			if (sscanf(line, " c %f %f %f %f", &box.minX, &box.minZ, &box.maxX, &box.maxZ) == 4) m_Colliders.push_back(box);
		}
		else if (type == 'f')
		{
			Fire fire;
			if (sscanf(line, " f %f %f %f %f", &fire.position.x, &fire.position.y, &fire.position.z, &fire.size) == 4) m_Fires.push_back(fire);
		}
		else if (type == 'l')
		{
			Lamp lamp;
			if (sscanf(line, " l %f %f %f %f %f %f %f", &lamp.position.x, &lamp.position.y, &lamp.position.z,
				&lamp.color.x, &lamp.color.y, &lamp.color.z, &lamp.range) == 7) m_Lamps.push_back(lamp);
		}
		else if (type == 'k')
		{
			Camera::Blocker b;
			if (sscanf(line, " k %f %f %f %f %f %f", &b.minX, &b.minY, &b.minZ, &b.maxX, &b.maxY, &b.maxZ) == 6) m_Blockers.push_back(b);
		}
		else if (type == 'h')
		{
			Height h{};
			if (sscanf(line, " h %f %f %f %f %f %f %d", &h.minX, &h.minZ, &h.maxX, &h.maxZ, &h.y0, &h.y1, &h.axis) == 7) m_Heights.push_back(h);
		}
	}
	fclose(file);
	// 同じモデルを並べておく(まとめて描けるように。描く順番は見た目に関係ない)
	std::stable_sort(m_Items.begin(), m_Items.end(), [](const Item& a, const Item& b) { return a.mesh < b.mesh; });
	return !m_Items.empty();
}

void PropLayout::Draw(const XMFLOAT3& eye, const XMFLOAT3& forward) const
{
	const bool cull = (forward.x != 0.0f || forward.y != 0.0f || forward.z != 0.0f);
	// 見える物だけを、同じモデルごとにまとめて描く
	static std::vector<const XMFLOAT4X4*> s_Worlds;
	static std::vector<const XMFLOAT4*> s_Tints;
	s_Worlds.clear();
	s_Tints.clear();
	const PropModel::Mesh* group = nullptr;
	auto flush = [&]()
	{
		if (group && !s_Worlds.empty()) PropModel::DrawMeshBatch(group, s_Worlds.data(), s_Tints.data(), (int)s_Worlds.size());
		s_Worlds.clear();
		s_Tints.clear();
	};
	for (const Item& item : m_Items)
	{
		float dx = item.center.x - eye.x;
		float dy = item.center.y - eye.y;
		float dz = item.center.z - eye.z;
		float flat2 = dx * dx + dz * dz;
		if (item.radius < kTinyRadius) { if (flat2 > kTinyDrawDistance * kTinyDrawDistance) continue; }
		else if (item.radius < kSmallRadius) { if (flat2 > kSmallDrawDistance * kSmallDrawDistance) continue; }
		else if (item.radius < kMediumRadius) { if (flat2 > kMediumDrawDistance * kMediumDrawDistance) continue; }
		if (cull)
		{
			// 球と円すい: 中心が円すいの面からどれだけ外にあるか(球の半径より外なら見えない)
			float along = dx * forward.x + dy * forward.y + dz * forward.z;
			float dist2 = flat2 + dy * dy;
			float perp2 = dist2 - along * along;
			float perp = (perp2 > 0.0f) ? sqrtf(perp2) : 0.0f;
			if (perp * kConeCos - along * kConeSin > item.radius) continue;
		}
		if (item.mesh != group)
		{
			flush();
			group = item.mesh;
		}
		s_Worlds.push_back(&item.worldT);
		s_Tints.push_back(&item.tint);
	}
	flush();
	BlockMesh::Begin();
}

void PropLayout::DrawFires(float time) const
{
	for (size_t i = 0; i < m_Fires.size(); i++)
	{
		FireFx::AddFlame(m_Fires[i].position, m_Fires[i].size, time, (int)i * 7 + 3);
	}
}

void PropLayout::DrawSparkles(float time) const
{
	for (size_t i = 0; i < m_Sparkles.size(); i++)
	{
		const Sparkle& s = m_Sparkles[i];
		float k = 0.75f + 0.25f * sinf(time * 3.1f + (float)i * 1.7f);
		FireFx::AddSprite(s.position, s.size, XMFLOAT3(s.color.x * k, s.color.y * k, s.color.z * k));
	}
}

void PropLayout::AddLights(float time) const
{
	// 点光源は16個まで。明かりの多い場所(交易都市など)では、カメラに近い明かりから選ぶ
	// (今までは配置ファイルの順で、後ろの明かりが点かないことがあった)
	static std::vector<std::pair<float, int>> s_Order;
	s_Order.clear();
	Camera* camera = Manager::GetGameObject<Camera>();
	Vector3 eye = camera ? camera->GetPosition() : Vector3(0.0f, 0.0f, 0.0f);
	for (size_t i = 0; i < m_Lamps.size(); i++)
	{
		const Lamp& l = m_Lamps[i];
		float dx = l.position.x - eye.x, dy = l.position.y - eye.y, dz = l.position.z - eye.z;
		float d = sqrtf(dx * dx + dy * dy + dz * dz) - l.range;   // 光が届く範囲の端までの距離
		s_Order.push_back(std::make_pair(camera ? d : (float)i, (int)i));
	}
	int count = (int)s_Order.size();
	if (count > kMaxLayoutLights)
	{
		std::partial_sort(s_Order.begin(), s_Order.begin() + kMaxLayoutLights, s_Order.end());
		count = kMaxLayoutLights;
	}
	for (int k = 0; k < count; k++)
	{
		const Lamp& l = m_Lamps[s_Order[k].second];
		float flicker = 0.92f + 0.08f * sinf(time * 9.0f + l.position.x * 3.1f + l.position.z);
		Renderer::AddPointLight(l.position, XMFLOAT3(l.color.x * flicker, l.color.y * flicker, l.color.z * flicker), l.range);
	}
}
