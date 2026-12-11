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
	const float kSmallRadius = 1.2f;     // Ç±ÇÍÇÊÇËè¨Ç≥Ç¢ï®ÇÕÅuè¨ï®Åv
	const float kSmallDrawDistance = 42.0f;
}

void PropLayout::Clear()
{
	m_Items.clear();
	m_Colliders.clear();
	m_Fires.clear();
	m_Lamps.clear();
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
			const PropModel::Mesh* mesh = PropModel::Get(name);
			if (!mesh) continue;

			Item item;
			item.mesh = mesh;
			XMStoreFloat4x4(&item.world, XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(yaw) * XMMatrixTranslation(x, y, z));
			item.tint = XMFLOAT4(r, g, b, 1.0f);
			float ex = (mesh->boundsMax.x - mesh->boundsMin.x) * scale;
			float ey = (mesh->boundsMax.y - mesh->boundsMin.y) * scale;
			float ez = (mesh->boundsMax.z - mesh->boundsMin.z) * scale;
			item.center = XMFLOAT3(x, y + ey * 0.5f, z);
			item.radius = 0.5f * sqrtf(ex * ex + ey * ey + ez * ez);
			m_Items.push_back(item);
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
	}
	fclose(file);
	return !m_Items.empty();
}

void PropLayout::Draw(const XMFLOAT3& eye) const
{
	const XMFLOAT3 noGlow(0.0f, 0.0f, 0.0f);
	for (const Item& item : m_Items)
	{
		if (item.radius < kSmallRadius)
		{
			float dx = item.center.x - eye.x;
			float dz = item.center.z - eye.z;
			if (dx * dx + dz * dz > kSmallDrawDistance * kSmallDrawDistance) continue;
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

void PropLayout::AddLights(float time) const
{
	for (size_t i = 0; i < m_Lamps.size(); i++)
	{
		const Lamp& l = m_Lamps[i];
		float flicker = 0.92f + 0.08f * sinf(time * 9.0f + l.position.x * 3.1f + l.position.z);
		Renderer::AddPointLight(l.position, XMFLOAT3(l.color.x * flicker, l.color.y * flicker, l.color.z * flicker), l.range);
	}
}
