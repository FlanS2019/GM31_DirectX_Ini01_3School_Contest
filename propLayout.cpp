// propLayout.cpp
#include "main.h"
#include "propLayout.h"
#include "renderer.h"
#include "blockMesh.h"
#include "fireFx.h"
#include <cstdio>
#include <cstring>
#include <cmath>

namespace
{
	const float kSmallRadius = 1.2f;     // ‚±‚ê‚æ‚è¬‚³‚¢•¨‚Íu¬•¨v
	const float kSmallDrawDistance = 55.0f;
	// ‹–ì‚Ì‰~‚·‚¢‚Ì”¼•ª‚ÌŠp“x(c‚Ì‹–ìŠp 1.0radE16:9 ‚Ì‘ÎŠp‚Í–ñ48“xBƒJƒƒ‰‚Ì—h‚ê‚Ì•ª‚¾‚¯L‚ß‚É)
	const float kConeCos = 0.559f;   // cos(56“x)
	const float kConeSin = 0.829f;   // sin(56“x)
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
	XMStoreFloat4x4(&item.world, world);
	item.tint = tint;
	// ‰“‚­‚Ì¬•¨‚ğÈ‚­‚½‚ß‚Ì‘å‚Ü‚©‚È’†S‚Æ”¼Œa(ŠO˜g‚Ì8‚Â‚ÌŠp‚ğ•ÏŠ·‚µ‚Ä‹‚ß‚é)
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
			float r = 1.0f, g = 1.0f, b = 1.0f;   // F(È—ª‚Å‚«‚é)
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
	return !m_Items.empty();
}

void PropLayout::Draw(const XMFLOAT3& eye, const XMFLOAT3& forward) const
{
	const XMFLOAT3 noGlow(0.0f, 0.0f, 0.0f);
	const bool cull = (forward.x != 0.0f || forward.y != 0.0f || forward.z != 0.0f);
	for (const Item& item : m_Items)
	{
		float dx = item.center.x - eye.x;
		float dy = item.center.y - eye.y;
		float dz = item.center.z - eye.z;
		if (item.radius < kSmallRadius)
		{
			if (dx * dx + dz * dz > kSmallDrawDistance * kSmallDrawDistance) continue;
		}
		if (cull)
		{
			// ‹…‚Æ‰~‚·‚¢: ’†S‚ª‰~‚·‚¢‚Ì–Ê‚©‚ç‚Ç‚ê‚¾‚¯ŠO‚É‚ ‚é‚©(‹…‚Ì”¼Œa‚æ‚èŠO‚È‚çŒ©‚¦‚È‚¢)
			float along = dx * forward.x + dy * forward.y + dz * forward.z;
			float dist2 = dx * dx + dy * dy + dz * dz;
			float perp2 = dist2 - along * along;
			float perp = (perp2 > 0.0f) ? sqrtf(perp2) : 0.0f;
			if (perp * kConeCos - along * kConeSin > item.radius) continue;
		}
		PropModel::DrawMesh(item.mesh, XMLoadFloat4x4(&item.world), item.tint, noGlow);
	}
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
	for (size_t i = 0; i < m_Lamps.size(); i++)
	{
		const Lamp& l = m_Lamps[i];
		float flicker = 0.92f + 0.08f * sinf(time * 9.0f + l.position.x * 3.1f + l.position.z);
		Renderer::AddPointLight(l.position, XMFLOAT3(l.color.x * flicker, l.color.y * flicker, l.color.z * flicker), l.range);
	}
}
