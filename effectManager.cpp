// effectManager.cpp
#include "main.h"
#include "effectManager.h"
#include "renderer.h"
#include "manager.h"
#include "blockMesh.h"
#include "gameTime.h"
#include "combat.h"
#include "Player.h"
#include "boss.h"
#include "minion.h"
#include <cmath>

using namespace Combat;

bool EffectManager::s_BlobShadows = true;

namespace
{
	const int kRingSegments = 64;
	const int kDiscSegments = 32;
	const int kTrailSubdivide = 4;     // サンプル間をCatmull-Romで何分割するか
	const int kMaxSparks = 600;
	const int kMaxDebris = 160;
	const int kMaxDust = 120;
	const int kMaxFlashLights = 3;     // 点光源の上限16のうち、閃光に使ってよい数

	XMMATRIX BasisFromDirection(const Vector3& dir)
	{
		Vector3 z = dir;
		z.normalize();
		Vector3 up = (fabsf(z.y) > 0.95f) ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
		Vector3 x = Vector3::cross(up, z);
		x.normalize();
		Vector3 y = Vector3::cross(z, x);
		return XMMATRIX(
			x.x, x.y, x.z, 0.0f,
			y.x, y.y, y.z, 0.0f,
			z.x, z.y, z.z, 0.0f,
			0.0f, 0.0f, 0.0f, 1.0f);
	}

	Vector3 CatmullRom(const Vector3& p0, const Vector3& p1, const Vector3& p2, const Vector3& p3, float t)
	{
		float t2 = t * t;
		float t3 = t2 * t;
		return (p1 * 2.0f
			+ (p2 - p0) * t
			+ (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2
			+ (p1 * 3.0f - p0 - p2 * 3.0f + p3) * t3) * 0.5f;
	}

	Vector3 RandomUnit()
	{
		Vector3 v(RandomRange(-1.0f, 1.0f), RandomRange(-1.0f, 1.0f), RandomRange(-1.0f, 1.0f));
		if (v.length() < 0.001f) v = Vector3(0.0f, 1.0f, 0.0f);
		v.normalize();
		return v;
	}

	XMFLOAT3 Lerp3(const XMFLOAT3& a, const XMFLOAT3& b, float t)
	{
		return XMFLOAT3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
	}
}

// ---------------------------------------------------------------------------
// SlashTrail
// ---------------------------------------------------------------------------
void SlashTrail::AddSample(const Vector3& base, const Vector3& tip, float time)
{
	if (m_Count > 0)
	{
		float last = m_Samples[m_Count - 1].time;
		if (time - last < 0.0005f) return;       // ヒットストップ中など、時間が進んでいない時は追加しない
		if (time - last > 0.10f) m_Count = 0;    // 前の振りとつながらないように
	}

	if (m_Count >= kMaxSamples)
	{
		for (int i = 1; i < kMaxSamples; i++) m_Samples[i - 1] = m_Samples[i];
		m_Count = kMaxSamples - 1;
	}

	m_Samples[m_Count].base = base;
	m_Samples[m_Count].tip = tip;
	m_Samples[m_Count].time = time;
	m_Count++;
}

void SlashTrail::RemoveOld(float now)
{
	int firstAlive = 0;
	while (firstAlive < m_Count && (now - m_Samples[firstAlive].time) > m_Life)
	{
		firstAlive++;
	}
	if (firstAlive == 0) return;

	for (int i = firstAlive; i < m_Count; i++) m_Samples[i - firstAlive] = m_Samples[i];
	m_Count -= firstAlive;
}

// ---------------------------------------------------------------------------
// EffectManager
// ---------------------------------------------------------------------------
EffectManager* EffectManager::Get()
{
	return Manager::GetGameObject<EffectManager>();
}

void EffectManager::Init()
{
	m_Layer = 3; // 不透明物(レイヤー1)の後に描く
	m_BossTrail.SetStyle(XMFLOAT3(1.0f, 0.25f, 0.12f), 1.0f, 0.16f);
	BlockMesh::Init();
	CreateMeshes();

	D3D11_BLEND_DESC desc{};
	desc.AlphaToCoverageEnable = FALSE;
	desc.IndependentBlendEnable = FALSE;
	desc.RenderTarget[0].BlendEnable = TRUE;
	desc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	desc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	desc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	desc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	desc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	desc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	Renderer::GetDevice()->CreateBlendState(&desc, &m_AdditiveBlend);

	m_Sparks.reserve(kMaxSparks);
	m_Debris.reserve(kMaxDebris);
	m_Dust.reserve(kMaxDust);
}

void EffectManager::Uninit()
{
	if (m_AdditiveBlend) { m_AdditiveBlend->Release(); m_AdditiveBlend = nullptr; }
	if (m_RingBuffer) { m_RingBuffer->Release(); m_RingBuffer = nullptr; }
	if (m_ThinRingBuffer) { m_ThinRingBuffer->Release(); m_ThinRingBuffer = nullptr; }
	if (m_DiscBuffer) { m_DiscBuffer->Release(); m_DiscBuffer = nullptr; }
	if (m_TrailBuffer) { m_TrailBuffer->Release(); m_TrailBuffer = nullptr; }
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void EffectManager::CreateMeshes()
{
	// 単位リング: 内側半径0.72～外側1.0。外周ほど明るく(衝撃波の先頭が光る)
	{
		std::vector<VERTEX_3D> v;
		for (int i = 0; i <= kRingSegments; i++)
		{
			float a = (float)i / (float)kRingSegments * XM_2PI;
			float s = sinf(a);
			float c = cosf(a);

			VERTEX_3D outer{};
			outer.Position = XMFLOAT3(s, 0.0f, c);
			outer.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			outer.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
			outer.TexCoord = XMFLOAT2(0.0f, 0.0f);

			VERTEX_3D inner{};
			inner.Position = XMFLOAT3(s * 0.72f, 0.0f, c * 0.72f);
			inner.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			inner.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 0.0f);
			inner.TexCoord = XMFLOAT2(0.0f, 0.0f);

			v.push_back(outer);
			v.push_back(inner);
		}
		m_RingVertexCount = (int)v.size();

		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(VERTEX_3D) * m_RingVertexCount;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA sd{};
		sd.pSysMem = v.data();
		Renderer::GetDevice()->CreateBuffer(&bd, &sd, &m_RingBuffer);

		// 細いリング: 内側半径0.93(頂点数は同じなので m_RingVertexCount を共用)
		for (int i = 0; i < (int)v.size(); i += 2)
		{
			VERTEX_3D& inner = v[i + 1];
			inner.Position.x = v[i].Position.x * 0.93f;
			inner.Position.z = v[i].Position.z * 0.93f;
			inner.Diffuse.w = 0.15f;
		}
		sd.pSysMem = v.data();
		Renderer::GetDevice()->CreateBuffer(&bd, &sd, &m_ThinRingBuffer);
	}

	// 単位円盤: 中心が濃く、ふちで透明になる(丸影)
	{
		std::vector<VERTEX_3D> v;
		for (int i = 0; i < kDiscSegments; i++)
		{
			float a0 = (float)i / (float)kDiscSegments * XM_2PI;
			float a1 = (float)(i + 1) / (float)kDiscSegments * XM_2PI;

			VERTEX_3D center{};
			center.Position = XMFLOAT3(0.0f, 0.0f, 0.0f);
			center.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			center.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);

			VERTEX_3D e0{};
			e0.Position = XMFLOAT3(sinf(a0), 0.0f, cosf(a0));
			e0.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			e0.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 0.0f);

			VERTEX_3D e1{};
			e1.Position = XMFLOAT3(sinf(a1), 0.0f, cosf(a1));
			e1.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			e1.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 0.0f);

			v.push_back(center);
			v.push_back(e0);
			v.push_back(e1);
		}
		m_DiscVertexCount = (int)v.size();

		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(VERTEX_3D) * m_DiscVertexCount;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA sd{};
		sd.pSysMem = v.data();
		Renderer::GetDevice()->CreateBuffer(&bd, &sd, &m_DiscBuffer);
	}

	// 斬撃軌跡用の動的バッファ
	{
		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DYNAMIC;
		bd.ByteWidth = sizeof(VERTEX_3D) * kTrailMaxVertices;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		Renderer::GetDevice()->CreateBuffer(&bd, nullptr, &m_TrailBuffer);
	}
}

// ---------------------------------------------------------------------------
// 生成
// ---------------------------------------------------------------------------
void EffectManager::SpawnHitSparks(const Vector3& position, const Vector3& direction, int count, bool heavy)
{
	SpawnSparks(position, direction, count, heavy ? SparkStyle::Heavy : SparkStyle::Normal);
}

void EffectManager::SpawnSparks(const Vector3& position, const Vector3& direction, int count, SparkStyle style, float speedScale)
{
	bool heavy = (style != SparkStyle::Normal);
	Vector3 dir = direction;
	if (dir.length() < 0.001f) dir = Vector3(0.0f, 1.0f, 0.0f);
	dir.normalize();

	for (int i = 0; i < count && (int)m_Sparks.size() < kMaxSparks; i++)
	{
		// 攻撃方向を中心にした円錐へ飛ばす(仕様書12.1「攻撃方向に飛び散る」)
		Vector3 spread = RandomUnit() * (heavy ? 0.85f : 0.65f);
		Vector3 v = dir + spread + Vector3(0.0f, RandomRange(0.1f, 0.6f), 0.0f);
		v.normalize();

		Spark s;
		s.position = position + RandomUnit() * 0.05f;
		s.velocity = v * (RandomRange(heavy ? 9.0f : 7.0f, heavy ? 22.0f : 16.0f) * speedScale);
		s.maxLife = RandomRange(0.18f, heavy ? 0.55f : 0.40f);
		s.life = s.maxLife;
		s.width = RandomRange(0.025f, heavy ? 0.06f : 0.045f);
		s.lengthScale = RandomRange(0.8f, 1.4f);
		s.style = style;
		s.gravity = 1.0f;
		s.drag = 2.5f;
		m_Sparks.push_back(s);
	}
}

void EffectManager::SpawnImpactFlash(const Vector3& position, float size, bool heavy)
{
	Flash f;
	f.position = position;
	f.size = size;
	f.maxLife = heavy ? 0.16f : 0.10f;
	f.life = f.maxLife;
	f.color = heavy ? XMFLOAT3(1.0f, 0.78f, 0.45f) : XMFLOAT3(1.0f, 0.95f, 0.8f);
	f.spin = RandomRange(0.0f, XM_PI);
	m_Flashes.push_back(f);
}

void EffectManager::SpawnColoredFlash(const Vector3& position, float size, const XMFLOAT3& color, float life)
{
	Flash f;
	f.position = position;
	f.size = size;
	f.maxLife = life;
	f.life = life;
	f.color = color;
	f.spin = RandomRange(0.0f, XM_PI);
	m_Flashes.push_back(f);
}

void EffectManager::SpawnEmbers(const Vector3& center, int count, float radius, SparkStyle style)
{
	for (int i = 0; i < count && (int)m_Sparks.size() < kMaxSparks; i++)
	{
		Spark s;
		s.position = center + RandomUnit() * RandomRange(0.0f, radius);
		s.velocity = Vector3(RandomRange(-0.6f, 0.6f), RandomRange(1.0f, 2.8f), RandomRange(-0.6f, 0.6f));
		s.maxLife = RandomRange(0.6f, 1.3f);
		s.life = s.maxLife;
		s.width = RandomRange(0.03f, 0.06f);
		s.lengthScale = RandomRange(1.5f, 2.5f);
		s.style = style;
		s.gravity = -0.12f;
		s.drag = 0.8f;
		m_Sparks.push_back(s);
	}
}

void EffectManager::SpawnConverge(const Vector3& target, int count, float radius, SparkStyle style)
{
	for (int i = 0; i < count && (int)m_Sparks.size() < kMaxSparks; i++)
	{
		Spark s;
		s.maxLife = RandomRange(0.25f, 0.45f);
		s.life = s.maxLife;
		s.position = target + RandomUnit() * RandomRange(radius * 0.6f, radius);
		s.velocity = (target - s.position) * (1.0f / s.maxLife);
		s.width = RandomRange(0.03f, 0.05f);
		s.lengthScale = RandomRange(1.0f, 1.6f);
		s.style = style;
		s.gravity = 0.0f;
		s.drag = 0.0f;
		m_Sparks.push_back(s);
	}
}

void EffectManager::SpawnDangerRing(const Vector3& center, float speed, float maxRadius, const XMFLOAT3& color)
{
	Ring r;
	r.center = Vector3(center.x, 0.06f, center.z);
	r.maxRadius = maxRadius;
	r.speed = speed;
	r.maxLife = maxRadius / speed;
	r.life = r.maxLife;
	r.color = color;
	r.linear = true;
	m_Rings.push_back(r);
}

void EffectManager::SpawnTargetMarker(const Vector3& center, float radius, float life, const XMFLOAT3& color)
{
	Ring r;
	r.center = Vector3(center.x, 0.07f, center.z);
	r.maxRadius = radius;
	r.speed = 0.0f;
	r.maxLife = (life > 0.05f) ? life : 0.05f;
	r.life = r.maxLife;
	r.color = color;
	r.linear = false;
	r.marker = true;
	m_Rings.push_back(r);
}

void EffectManager::SpawnAfterImage(const BlockCharacter& model, const XMFLOAT3& color, float life)
{
	if (m_AfterImages.size() >= 24) return;
	AfterImage a;
	a.model = model;
	a.color = color;
	a.life = life;
	a.maxLife = life;
	m_AfterImages.push_back(a);
}

void EffectManager::SpawnShockwave(const Vector3& groundPosition, float radius, bool heavy)
{
	Vector3 c(groundPosition.x, 0.05f, groundPosition.z);

	Ring r;
	r.center = c;
	r.maxRadius = radius;
	r.maxLife = heavy ? 0.55f : 0.45f;
	r.life = r.maxLife;
	r.color = heavy ? XMFLOAT3(1.0f, 0.72f, 0.38f) : XMFLOAT3(0.75f, 0.88f, 1.0f);
	r.linear = false;
	r.speed = 0.0f;
	m_Rings.push_back(r);

	// 内側にもう1本、速く消えるリング
	Ring r2 = r;
	r2.maxRadius = radius * 0.55f;
	r2.maxLife = r.maxLife * 0.6f;
	r2.life = r2.maxLife;
	r2.color = XMFLOAT3(1.0f, 1.0f, 1.0f);
	m_Rings.push_back(r2);

	SpawnDebris(c, heavy ? 22 : 14, heavy ? 1.3f : 1.0f);
	SpawnDust(c, heavy ? 18 : 12, radius * 0.35f);
}

void EffectManager::SpawnDebris(const Vector3& position, int count, float power)
{
	for (int i = 0; i < count && (int)m_Debris.size() < kMaxDebris; i++)
	{
		float a = RandomRange(0.0f, XM_2PI);
		float horizontal = RandomRange(2.0f, 6.0f) * power;

		Debris d;
		d.position = position + Vector3(sinf(a) * 0.4f, 0.1f, cosf(a) * 0.4f);
		d.velocity = Vector3(sinf(a) * horizontal, RandomRange(4.0f, 9.0f) * power, cosf(a) * horizontal);
		d.rotation = Vector3(RandomRange(0.0f, XM_2PI), RandomRange(0.0f, XM_2PI), RandomRange(0.0f, XM_2PI));
		d.spin = Vector3(RandomRange(-12.0f, 12.0f), RandomRange(-12.0f, 12.0f), RandomRange(-12.0f, 12.0f));
		d.size = RandomRange(0.10f, 0.28f);
		d.maxLife = RandomRange(1.0f, 1.8f);
		d.life = d.maxLife;
		float g = RandomRange(0.30f, 0.48f);
		d.color = XMFLOAT4(g, g * 0.97f, g * 0.95f, 1.0f);
		d.emission = XMFLOAT3(0.0f, 0.0f, 0.0f);
		d.gravity = 1.0f;
		m_Debris.push_back(d);
	}
}

void EffectManager::SpawnColoredDebris(const Vector3& position, int count, float power, const XMFLOAT4& color, const XMFLOAT3& emission, float gravity)
{
	for (int i = 0; i < count && (int)m_Debris.size() < kMaxDebris; i++)
	{
		Vector3 dir = RandomUnit();
		if (gravity > 0.0f) dir.y = fabsf(dir.y) + 0.3f;

		Debris d;
		d.position = position + dir * 0.2f;
		d.velocity = dir * (RandomRange(3.0f, 8.0f) * power);
		d.rotation = Vector3(RandomRange(0.0f, XM_2PI), RandomRange(0.0f, XM_2PI), RandomRange(0.0f, XM_2PI));
		d.spin = Vector3(RandomRange(-10.0f, 10.0f), RandomRange(-10.0f, 10.0f), RandomRange(-10.0f, 10.0f));
		d.size = RandomRange(0.10f, 0.26f);
		d.maxLife = RandomRange(0.8f, 1.5f);
		d.life = d.maxLife;
		float k = RandomRange(0.8f, 1.15f);
		d.color = XMFLOAT4(color.x * k, color.y * k, color.z * k, 1.0f);
		d.emission = emission;
		d.gravity = gravity;
		m_Debris.push_back(d);
	}
}

void EffectManager::SpawnStream(const Vector3& from, const Vector3& to, int count, SparkStyle style, float travelTime)
{
	if (travelTime < 0.05f) travelTime = 0.05f;
	for (int i = 0; i < count && (int)m_Sparks.size() < kMaxSparks; i++)
	{
		Spark s;
		s.maxLife = travelTime * RandomRange(0.9f, 1.1f);
		s.life = s.maxLife;
		s.position = from + RandomUnit() * 0.15f;
		s.velocity = (to - s.position) * (1.0f / s.maxLife);
		s.width = RandomRange(0.035f, 0.06f);
		s.lengthScale = RandomRange(1.2f, 2.0f);
		s.style = style;
		s.gravity = 0.0f;
		s.drag = 0.0f;
		m_Sparks.push_back(s);
	}
}

void EffectManager::SpawnDust(const Vector3& position, int count, float spread)
{
	for (int i = 0; i < count && (int)m_Dust.size() < kMaxDust; i++)
	{
		float a = RandomRange(0.0f, XM_2PI);
		float r = RandomRange(0.0f, spread);

		Dust d;
		d.position = Vector3(position.x + sinf(a) * r, 0.15f, position.z + cosf(a) * r);
		d.velocity = Vector3(sinf(a) * RandomRange(1.0f, 3.5f), RandomRange(0.4f, 1.4f), cosf(a) * RandomRange(1.0f, 3.5f));
		d.size = RandomRange(0.25f, 0.55f);
		d.maxLife = RandomRange(0.45f, 0.8f);
		d.life = d.maxLife;
		m_Dust.push_back(d);
	}
}

void EffectManager::SpawnDamageNumber(const Vector3& position, int value, bool heavy)
{
	DamageNumber n;
	n.position = position + Vector3(RandomRange(-0.3f, 0.3f), 0.0f, RandomRange(-0.3f, 0.3f));
	n.value = value;
	n.maxLife = 0.9f;
	n.life = n.maxLife;
	n.heavy = heavy;
	n.heal = false;
	m_DamageNumbers.push_back(n);
}

void EffectManager::SpawnHealNumber(const Vector3& position, int value)
{
	DamageNumber n;
	n.position = position + Vector3(RandomRange(-0.5f, 0.5f), 0.0f, RandomRange(-0.5f, 0.5f));
	n.value = value;
	n.maxLife = 1.1f;
	n.life = n.maxLife;
	n.heavy = false;
	n.heal = true;
	m_DamageNumbers.push_back(n);
}

// ---------------------------------------------------------------------------
// 更新
// ---------------------------------------------------------------------------
void EffectManager::Update()
{
	float dt = GameTime::Dt();

	for (size_t i = 0; i < m_Sparks.size(); )
	{
		Spark& s = m_Sparks[i];
		s.life -= dt;
		if (s.life <= 0.0f)
		{
			m_Sparks[i] = m_Sparks.back();
			m_Sparks.pop_back();
			continue;
		}
		s.velocity.y -= 16.0f * s.gravity * dt;
		s.velocity = s.velocity * (1.0f - Saturate(s.drag * dt));
		s.position += s.velocity * dt;
		if (s.gravity > 0.0f && s.position.y < 0.03f && s.velocity.y < 0.0f)
		{
			s.position.y = 0.03f;
			s.velocity.y = -s.velocity.y * 0.35f;
			s.velocity.x *= 0.6f;
			s.velocity.z *= 0.6f;
		}
		i++;
	}

	for (size_t i = 0; i < m_Debris.size(); )
	{
		Debris& d = m_Debris[i];
		d.life -= dt;
		if (d.life <= 0.0f)
		{
			m_Debris[i] = m_Debris.back();
			m_Debris.pop_back();
			continue;
		}
		d.velocity.y -= 22.0f * d.gravity * dt;
		if (d.gravity <= 0.0f) d.velocity = d.velocity * (1.0f - Saturate(1.5f * dt));
		d.position += d.velocity * dt;
		d.rotation += d.spin * dt;
		float floorY = d.size * 0.5f;
		if (d.gravity > 0.0f && d.position.y < floorY)
		{
			d.position.y = floorY;
			if (d.velocity.y < 0.0f) d.velocity.y = -d.velocity.y * 0.3f;
			d.velocity.x *= 0.7f;
			d.velocity.z *= 0.7f;
			d.spin = d.spin * 0.6f;
		}
		i++;
	}

	for (size_t i = 0; i < m_Dust.size(); )
	{
		Dust& d = m_Dust[i];
		d.life -= dt;
		if (d.life <= 0.0f)
		{
			m_Dust[i] = m_Dust.back();
			m_Dust.pop_back();
			continue;
		}
		d.position += d.velocity * dt;
		d.velocity = d.velocity * (1.0f - Saturate(3.0f * dt));
		d.size += 0.9f * dt;
		i++;
	}

	for (size_t i = 0; i < m_Rings.size(); )
	{
		m_Rings[i].life -= dt;
		if (m_Rings[i].life <= 0.0f)
		{
			m_Rings[i] = m_Rings.back();
			m_Rings.pop_back();
			continue;
		}
		i++;
	}

	for (size_t i = 0; i < m_Flashes.size(); )
	{
		// 閃光はヒットストップ中も少しずつ進める(止まりすぎると「白い板」に見えるため)
		m_Flashes[i].life -= (dt > 0.0f ? dt : 0.0f) + GameTime::RealDt() * 0.15f;
		if (m_Flashes[i].life <= 0.0f)
		{
			m_Flashes[i] = m_Flashes.back();
			m_Flashes.pop_back();
			continue;
		}
		i++;
	}

	for (size_t i = 0; i < m_DamageNumbers.size(); )
	{
		DamageNumber& n = m_DamageNumbers[i];
		n.life -= GameTime::RealDt();
		if (n.life <= 0.0f)
		{
			m_DamageNumbers.erase(m_DamageNumbers.begin() + i);
			continue;
		}
		n.position.y += 1.1f * GameTime::RealDt();
		i++;
	}

	for (size_t i = 0; i < m_AfterImages.size(); )
	{
		// 残像は実時間で消す(スロー中も「置いていかれる」感じを保つ)
		m_AfterImages[i].life -= GameTime::RealDt();
		if (m_AfterImages[i].life <= 0.0f)
		{
			m_AfterImages.erase(m_AfterImages.begin() + i);
			continue;
		}
		i++;
	}

	m_PlayerTrail.RemoveOld(GameTime::Total());
	m_BossTrail.RemoveOld(GameTime::Total());
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void EffectManager::BindCustomBuffer(ID3D11Buffer* buffer, D3D11_PRIMITIVE_TOPOLOGY topology)
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetInputLayout(BlockMesh::GetVertexLayout());
	context->VSSetShader(BlockMesh::GetVertexShader(), NULL, 0);
	context->PSSetShader(BlockMesh::GetPixelShader(), NULL, 0);
	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &buffer, &stride, &offset);
	context->IASetPrimitiveTopology(topology);
}

void EffectManager::DrawRing(const Vector3& center, float radius, const XMFLOAT4& color, bool thin)
{
	BindCustomBuffer(thin ? m_ThinRingBuffer : m_RingBuffer, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Renderer::SetWorldMatrix(XMMatrixScaling(radius, 1.0f, radius) * XMMatrixTranslation(center.x, center.y, center.z));
	MATERIAL m{};
	m.Diffuse = color;
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	Renderer::GetDeviceContext()->Draw(m_RingVertexCount, 0);
}

void EffectManager::DrawDisc(const Vector3& center, float radius, const XMFLOAT4& color)
{
	BindCustomBuffer(m_DiscBuffer, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	Renderer::SetWorldMatrix(XMMatrixScaling(radius, 1.0f, radius) * XMMatrixTranslation(center.x, center.y, center.z));
	MATERIAL m{};
	m.Diffuse = color;
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	Renderer::GetDeviceContext()->Draw(m_DiscVertexCount, 0);
}

void EffectManager::DrawTrail(const SlashTrail& trail, float innerT, float outerT, float innerAlpha, float outerAlpha, const XMFLOAT3& color)
{
	int count = trail.GetCount();
	if (count < 2 || !m_TrailBuffer) return;

	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(Renderer::GetDeviceContext()->Map(m_TrailBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;

	VERTEX_3D* v = (VERTEX_3D*)mapped.pData;
	int written = 0;
	float now = GameTime::Total();
	float life = trail.GetLife();
	float intensity = trail.GetIntensity();

	for (int i = 0; i < count - 1; i++)
	{
		const SlashTrail::Sample& s0 = trail.GetSample(i > 0 ? i - 1 : i);
		const SlashTrail::Sample& s1 = trail.GetSample(i);
		const SlashTrail::Sample& s2 = trail.GetSample(i + 1);
		const SlashTrail::Sample& s3 = trail.GetSample(i + 2 < count ? i + 2 : i + 1);

		int steps = (i == count - 2) ? kTrailSubdivide + 1 : kTrailSubdivide;
		for (int k = 0; k < steps; k++)
		{
			if (written + 2 > kTrailMaxVertices) break;

			float t = (float)k / (float)kTrailSubdivide;
			Vector3 base = CatmullRom(s0.base, s1.base, s2.base, s3.base, t);
			Vector3 tip = CatmullRom(s0.tip, s1.tip, s2.tip, s3.tip, t);
			float time = s1.time + (s2.time - s1.time) * t;

			float fade = 1.0f - Saturate((now - time) / life);
			fade = fade * fade * intensity;

			Vector3 inner = base + (tip - base) * innerT;
			Vector3 outer = base + (tip - base) * outerT;

			VERTEX_3D& a = v[written++];
			a.Position = XMFLOAT3(inner.x, inner.y, inner.z);
			a.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			a.Diffuse = XMFLOAT4(color.x, color.y, color.z, innerAlpha * fade);
			a.TexCoord = XMFLOAT2(0.0f, 0.0f);

			VERTEX_3D& b = v[written++];
			b.Position = XMFLOAT3(outer.x, outer.y, outer.z);
			b.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			b.Diffuse = XMFLOAT4(color.x, color.y, color.z, outerAlpha * fade);
			b.TexCoord = XMFLOAT2(0.0f, 0.0f);
		}
	}

	Renderer::GetDeviceContext()->Unmap(m_TrailBuffer, 0);
	if (written < 4) return;

	BindCustomBuffer(m_TrailBuffer, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Renderer::SetWorldMatrix(XMMatrixIdentity());
	MATERIAL m{};
	m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	Renderer::GetDeviceContext()->Draw(written, 0);
}

void EffectManager::Draw()
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();

	// ---- 1) 飛び散る石(不透明・ライティングあり) ----
	BlockMesh::Begin();
	for (const Debris& d : m_Debris)
	{
		float shrink = Saturate(d.life / 0.3f); // 消える直前に縮む
		float s = d.size * shrink;
		XMMATRIX world = XMMatrixScaling(s, s, s)
			* XMMatrixRotationRollPitchYaw(d.rotation.x, d.rotation.y, d.rotation.z)
			* XMMatrixTranslation(d.position.x, d.position.y, d.position.z);
		BlockMesh::Draw(world, d.color, d.emission);
	}

	// ---- ここから先はライティング無し・深度書き込み無し ----
	LIGHT savedLight = Renderer::GetLight();
	LIGHT unlit{};
	Renderer::SetLight(unlit);
	Renderer::SetDepthEnable(false);
	Renderer::SetATCEnable(false); // 通常のアルファブレンド

	// ---- 2) 足元の丸影 ----
	if (s_BlobShadows)
	{
		Player* player = Manager::GetGameObject<Player>();
		if (player)
		{
			Vector3 p = player->GetPosition();
			DrawDisc(Vector3(p.x, 0.035f, p.z), 0.75f, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.55f));
		}
		Boss* boss = Manager::GetGameObject<Boss>();
		if (boss)
		{
			Vector3 p = boss->GetPosition();
			// 跳び上がっている間は影が小さく薄くなる
			float k = 1.0f - Saturate(boss->GetJumpHeight() / 8.0f) * 0.6f;
			DrawDisc(Vector3(p.x, p.y + 0.035f, p.z), 1.6f * k, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.6f * k)); // タイトル画面では祭壇の上
		}
		std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
		for (Minion* m : minions)
		{
			if (!m->IsAlive()) continue;
			Vector3 p = m->GetPosition();
			DrawDisc(Vector3(p.x, 0.035f, p.z), 0.6f, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.5f));
		}
	}

	// ---- 3) 砂ぼこり(半透明の灰色ブロック) ----
	BlockMesh::Begin();
	for (const Dust& d : m_Dust)
	{
		float t = d.life / d.maxLife;
		XMMATRIX world = XMMatrixScaling(d.size, d.size, d.size)
			* XMMatrixRotationY(d.size * 3.0f)
			* XMMatrixTranslation(d.position.x, d.position.y, d.position.z);
		BlockMesh::Draw(world, XMFLOAT4(0.55f, 0.53f, 0.50f, 0.45f * t));
	}

	// ---- 4) 加算合成: 衝撃波・斬撃・火花・閃光 ----
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	context->OMSetBlendState(m_AdditiveBlend, blendFactor, 0xffffffff);

	for (const Ring& r : m_Rings)
	{
		float t = 1.0f - r.life / r.maxLife; // 0→1
		if (r.marker)
		{
			// 着地点の予告: 外側から縮んでくるリング + 範囲を示す点滅リング
			float closing = r.maxRadius * (1.0f + 1.6f * (1.0f - t) * (1.0f - t));
			float blink = 0.55f + 0.45f * sinf(t * 40.0f);
			DrawRing(r.center, closing, XMFLOAT4(r.color.x, r.color.y, r.color.z, 0.9f), true);
			DrawRing(r.center, r.maxRadius, XMFLOAT4(r.color.x, r.color.y, r.color.z, 1.2f * blink), true);
			DrawRing(r.center, r.maxRadius * 0.98f, XMFLOAT4(r.color.x, r.color.y, r.color.z, 0.25f * blink), false);
			continue;
		}
		if (r.linear)
		{
			// 一定速度で広がる(当たり判定と同じ位置)。消える直前まではっきり見せる
			float radius = r.speed * (r.maxLife - r.life);
			float alpha = 1.0f - SmoothStep01((t - 0.75f) / 0.25f);
			DrawRing(r.center, radius, XMFLOAT4(r.color.x, r.color.y, r.color.z, alpha * 1.6f), true);
			DrawRing(r.center, radius, XMFLOAT4(r.color.x, r.color.y, r.color.z, alpha * 0.35f), false);
			continue;
		}
		float radius = 0.3f + (r.maxRadius - 0.3f) * EaseOutCubic(t);
		float alpha = (1.0f - t) * (1.0f - t);
		DrawRing(r.center, radius, XMFLOAT4(r.color.x, r.color.y, r.color.z, alpha * 1.4f));
	}

	// 斬撃の軌跡: 刃全体の淡い帯 + 刃先寄りの明るい帯
	{
		const XMFLOAT3& c = m_PlayerTrail.GetColor();
		DrawTrail(m_PlayerTrail, 0.05f, 1.05f, 0.0f, 0.55f, c);
		DrawTrail(m_PlayerTrail, 0.55f, 1.08f, 0.0f, 1.0f, Lerp3(c, XMFLOAT3(1.0f, 1.0f, 1.0f), 0.6f));
	}
	{
		const XMFLOAT3& c = m_BossTrail.GetColor();
		DrawTrail(m_BossTrail, 0.10f, 1.03f, 0.0f, 0.45f, c);
		DrawTrail(m_BossTrail, 0.60f, 1.05f, 0.0f, 0.8f, Lerp3(c, XMFLOAT3(1.0f, 0.8f, 0.6f), 0.4f));
	}

	// 回避の残像
	for (const AfterImage& a : m_AfterImages)
	{
		float t = a.life / a.maxLife; // 1→0
		a.model.DrawGhost(XMFLOAT4(a.color.x, a.color.y, a.color.z, 0.45f * t * t));
	}

	BlockMesh::Begin();
	for (const Spark& s : m_Sparks)
	{
		float t = s.life / s.maxLife; // 1→0
		// 白→黄→オレンジ→赤と冷えていく
		XMFLOAT3 hot(1.0f, 1.0f, 0.85f);
		XMFLOAT3 mid(1.0f, 0.62f, 0.15f);
		XMFLOAT3 cold(0.9f, 0.18f, 0.05f);
		switch (s.style)
		{
		case SparkStyle::Heavy:
			hot = XMFLOAT3(1.0f, 0.95f, 0.75f);
			break;
		case SparkStyle::Parry:
			hot = XMFLOAT3(1.0f, 1.0f, 1.0f);
			mid = XMFLOAT3(0.55f, 0.82f, 1.0f);
			cold = XMFLOAT3(0.20f, 0.40f, 1.0f);
			break;
		case SparkStyle::Damage:
			hot = XMFLOAT3(1.0f, 0.90f, 0.90f);
			mid = XMFLOAT3(1.0f, 0.30f, 0.20f);
			cold = XMFLOAT3(0.60f, 0.05f, 0.05f);
			break;
		case SparkStyle::Heal:
			hot = XMFLOAT3(0.90f, 1.0f, 0.90f);
			mid = XMFLOAT3(0.30f, 1.0f, 0.45f);
			cold = XMFLOAT3(0.05f, 0.55f, 0.15f);
			break;
		case SparkStyle::Void:
			hot = XMFLOAT3(1.0f, 0.90f, 1.0f);
			mid = XMFLOAT3(0.75f, 0.35f, 1.0f);
			cold = XMFLOAT3(0.35f, 0.05f, 0.65f);
			break;
		default:
			break;
		}
		XMFLOAT3 col = (t > 0.5f) ? Lerp3(mid, hot, (t - 0.5f) * 2.0f) : Lerp3(cold, mid, t * 2.0f);

		float speed = s.velocity.length();
		float length = Clamp(speed * 0.03f, 0.06f, 0.65f) * s.lengthScale;
		XMMATRIX world = XMMatrixScaling(s.width, s.width, length)
			* BasisFromDirection(s.velocity)
			* XMMatrixTranslation(s.position.x, s.position.y, s.position.z);
		BlockMesh::Draw(world, XMFLOAT4(col.x, col.y, col.z, Saturate(t * 1.6f)));
	}

	int flashLights = 0;
	for (const Flash& f : m_Flashes)
	{
		float t = 1.0f - f.life / f.maxLife; // 0→1
		float scale = f.size * (0.4f + 0.9f * EaseOutCubic(t));
		float alpha = 1.0f - t;

		// 十字に交差する細長いブロック(光の筋)+ 中心の明るいブロック
		for (int k = 0; k < 3; k++)
		{
			XMMATRIX world = XMMatrixScaling(scale * 0.10f, scale * 0.10f, scale * 1.6f)
				* XMMatrixRotationRollPitchYaw(f.spin + k * 1.05f, f.spin * 0.7f + k * 2.1f, 0.0f)
				* XMMatrixTranslation(f.position.x, f.position.y, f.position.z);
			BlockMesh::Draw(world, XMFLOAT4(f.color.x, f.color.y, f.color.z, alpha));
		}
		XMMATRIX core = XMMatrixScaling(scale * 0.35f, scale * 0.35f, scale * 0.35f)
			* XMMatrixRotationRollPitchYaw(f.spin, f.spin, f.spin)
			* XMMatrixTranslation(f.position.x, f.position.y, f.position.z);
		BlockMesh::Draw(core, XMFLOAT4(1.0f, 1.0f, 1.0f, alpha));

		if (flashLights < kMaxFlashLights)
		{
			Renderer::AddPointLight(XMFLOAT3(f.position.x, f.position.y, f.position.z),
				XMFLOAT3(f.color.x * 3.0f * alpha, f.color.y * 3.0f * alpha, f.color.z * 3.0f * alpha), 6.0f);
			flashLights++;
		}
	}

	// ---- 元に戻す ----
	Renderer::SetATCEnable(false);
	Renderer::SetDepthEnable(true);
	Renderer::SetLight(savedLight);
}
