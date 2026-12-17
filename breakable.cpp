// breakable.cpp
#include "main.h"
#include "breakable.h"
#include "manager.h"
#include "propModel.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "battleSound.h"
#include "progress.h"
#include "townUI.h"
#include "combat.h"
#include "Player.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace Combat;

std::vector<Breakable*> Breakable::s_List;

void Breakable::Setup(Kind kind, const Vector3& position, float yaw, int zone)
{
	m_Kind = kind;
	m_Position = position;
	m_Yaw = yaw;
	m_Zone = zone;
	m_Hp = (kind == Kind::Crate) ? 1 : 2;
	m_Broken = false;
	m_LastHitId = -1;
	m_Shake = 0.0f;
}

void Breakable::Init()
{
	m_Layer = 1;
	s_List.push_back(this);
}

void Breakable::Uninit()
{
	for (size_t i = 0; i < s_List.size(); i++)
	{
		if (s_List[i] == this) { s_List.erase(s_List.begin() + i); break; }
	}
	GameObject::Uninit();
}

void Breakable::Update()
{
	if (m_Shake > 0.0f) m_Shake -= 1.0f / 60.0f;
}

void Breakable::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	outA = Vector3(m_Position.x, 0.1f, m_Position.z);
	outB = Vector3(m_Position.x, 0.8f, m_Position.z);
	outRadius = HalfSize() + 0.15f;
}

bool Breakable::TakeHit(int hitId, const Vector3& from, bool heavy)
{
	if (m_Broken || hitId == m_LastHitId) return false;
	m_LastHitId = hitId;
	m_Hp -= heavy ? 2 : 1;
	m_Shake = 0.25f;
	EffectManager* effects = EffectManager::Get();
	if (effects) effects->SpawnColoredDebris(m_Position + Vector3(0.0f, 0.6f, 0.0f), 5, 0.5f, XMFLOAT4(0.55f, 0.38f, 0.22f, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f), 1.0f);
	BattleSound::PlayGlobal(BattleSe::Guard, RandomRange(0.75f, 0.85f), 0.5f);
	if (m_Hp <= 0) Break(from);
	return true;
}

void Breakable::Break(const Vector3& from)
{
	m_Broken = true;
	Vector3 c = m_Position + Vector3(0.0f, 0.45f, 0.0f);
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnColoredDebris(c, 16, 1.0f, XMFLOAT4(0.55f, 0.38f, 0.22f, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f), 1.0f);
		effects->SpawnColoredDebris(c, 8, 0.8f, XMFLOAT4(0.30f, 0.22f, 0.14f, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f), 1.0f);
		effects->SpawnDust(m_Position, 8, 0.6f);
	}
	BattleSound::PlayGlobal(BattleSe::HitHeavy, RandomRange(0.55f, 0.65f), 0.7f);

	// íÜêg: ÉãÅ[Éì(ïKÇ∏)ÅEëfçﬁ(35%)ÅEâÒïúñÚ(10%)
	char buf[64];
	int runes = 3 + rand() % 8;
	Progress::AddRunes(runes);
	sprintf_s(buf, "ÉãÅ[Éì +%d", runes);
	TownUI::PushItemNotice(buf);
	Player* player = Manager::GetGameObject<Player>();
	if (effects && player) effects->SpawnStream(c, player->GetPosition() + Vector3(0.0f, 1.1f, 0.0f), 5, SparkStyle::Parry, 0.45f);
	if (rand() % 100 < 35)
	{
		int mat = (m_Zone == 1) ? Progress::MatStardust : ((rand() % 2) ? Progress::MatIron : Progress::MatBark);
		Progress::AddMaterial(mat, 1);
		sprintf_s(buf, "%s Å~1", Progress::GetMaterialInfo(mat).name);
		TownUI::PushItemNotice(buf);
	}
	if (rand() % 100 < 10 && Progress::GetItemCount(Progress::Potion) < Progress::kMaxItems)
	{
		Progress::AddItem(Progress::Potion, 1);
		TownUI::PushItemNotice("âÒïúñÚ Å~1");
	}
	(void)from;
}

void Breakable::Draw()
{
	if (m_Broken) return;
	// í@Ç©ÇÍÇΩíºå„ÇÕè¨Ç≥Ç≠óhÇÍÇÈ
	float s = (m_Shake > 0.0f) ? sinf(m_Shake * 70.0f) * m_Shake * 0.35f : 0.0f;
	XMMATRIX tilt = XMMatrixRotationZ(s) * XMMatrixRotationX(s * 0.6f);
	XMMATRIX place = XMMatrixRotationY(m_Yaw) * XMMatrixTranslation(m_Position.x, m_Position.y, m_Position.z);
	if (m_Kind == Kind::Crate)
		PropModel::Draw("fp_crate_wooden", XMMatrixScaling(1.05f, 1.05f, 1.05f) * tilt * place);
	else
		PropModel::Draw("fp_barrel", XMMatrixScaling(1.1f, 1.1f, 1.1f) * tilt * place);
}

void Breakable::PushOut(Vector3& position, float radius)
{
	for (Breakable* b : s_List)
	{
		if (!b || b->m_Broken) continue;
		float h = b->HalfSize();
		float minX = b->m_Position.x - h, maxX = b->m_Position.x + h;
		float minZ = b->m_Position.z - h, maxZ = b->m_Position.z + h;
		float nx = (position.x < minX) ? minX : ((position.x > maxX) ? maxX : position.x);
		float nz = (position.z < minZ) ? minZ : ((position.z > maxZ) ? maxZ : position.z);
		float dx = position.x - nx, dz = position.z - nz;
		float d2 = dx * dx + dz * dz;
		if (d2 >= radius * radius) continue;
		if (d2 > 0.000001f)
		{
			float d = sqrtf(d2);
			position.x = nx + dx / d * radius;
			position.z = nz + dz / d * radius;
		}
		else
		{
			// íÜÇ…ì¸ÇËçûÇÒÇæ: íÜêSÇ©ÇÁäOÇ÷
			float ox = position.x - b->m_Position.x, oz = position.z - b->m_Position.z;
			if (fabsf(ox) > fabsf(oz)) position.x = (ox >= 0.0f) ? maxX + radius : minX - radius;
			else position.z = (oz >= 0.0f) ? maxZ + radius : minZ - radius;
		}
	}
}
