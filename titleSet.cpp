// titleSet.cpp
#include "main.h"
#include "titleSet.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "light.h"
#include "Player.h"
#include "boss.h"
#include "battleSound.h"
#include "combat.h"
#include "titleAwaken.h"
#include "propModel.h"
#include "fireFx.h"
#include <cmath>

using namespace Combat;

namespace
{
	const int kMaxEmbers = 70;

	const XMFLOAT4 kStoneDark(0.20f, 0.19f, 0.21f, 1.0f);
	const XMFLOAT4 kStone(0.25f, 0.24f, 0.26f, 1.0f);
	const XMFLOAT3 kNoGlow(0.0f, 0.0f, 0.0f);

	XMFLOAT3 Scale3(const XMFLOAT3& c, float k) { return XMFLOAT3(c.x * k, c.y * k, c.z * k); }

	// ブロック用の暗い石の色を、テクスチャに掛ける色に直す
	const float kModelGain = 2.6f;
}

void TitleSet::AddProp(const XMFLOAT3& center, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission, const char* model)
{
	Prop p;
	p.center = center;
	p.size = size;
	p.color = color;
	p.emission = emission;
	p.mesh = model ? PropModel::Get(model) : nullptr;
	if (p.mesh) p.color = XMFLOAT4(color.x * kModelGain, color.y * kModelGain, color.z * kModelGain, color.w);
	m_Props.push_back(p);
}

void TitleSet::Init()
{
	BlockMesh::Init();
	m_Layer = 2; // キャラクター(レイヤー1)の後: 霧を半透明で重ねるため

	m_Props.clear();
	BuildGate();
	BuildDais();

	// 霧の層(奥ほど濃い)
	m_Fog.clear();
	for (int i = 0; i < 6; i++)
	{
		FogLayer f;
		float z = 12.0f + i * 2.8f;
		f.center = XMFLOAT3(RandomRange(-4.0f, 4.0f), 1.0f + 0.25f * i, z);
		f.size = XMFLOAT3(70.0f, 2.8f + 0.5f * i, 0.3f);
		f.alpha = 0.06f + 0.012f * i;
		f.drift = RandomRange(0.15f, 0.35f) * ((i % 2 == 0) ? 1.0f : -1.0f);
		m_Fog.push_back(f);
	}

	m_Embers.clear();
	for (int i = 0; i < kMaxEmbers; i++) SpawnEmber(true);

	m_Time = 0.0f;
	m_NextLightning = RandomRange(4.0f, 6.0f);
	m_LightningTime = -1.0f;
}

void TitleSet::Uninit()
{
	m_Props.clear();
	m_Embers.clear();
	m_Fog.clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

// ---------------------------------------------------------------------------
// 奥の巨大な門
// ---------------------------------------------------------------------------
void TitleSet::BuildGate()
{
	const float z = kGateZ;
	for (int side = -1; side <= 1; side += 2)
	{
		float x = 5.6f * side;
		AddProp(XMFLOAT3(x, 6.5f, z), XMFLOAT3(3.2f, 13.0f, 3.2f), kStoneDark, kNoGlow, "kk_pillar");
		AddProp(XMFLOAT3(x, 0.4f, z), XMFLOAT3(3.9f, 0.8f, 3.9f), kStone, kNoGlow, "kk_floor_foundation_allsides");
		AddProp(XMFLOAT3(x, 13.3f, z), XMFLOAT3(3.9f, 0.6f, 3.9f), kStone, kNoGlow, "kk_floor_foundation_allsides");
		// 塔の上の角(左右で高さを変えて非対称に)
		float spike = (side < 0) ? 2.2f : 1.4f;
		AddProp(XMFLOAT3(x - 1.2f, 13.6f + spike * 0.5f, z - 1.2f), XMFLOAT3(0.5f, spike, 0.5f), kStoneDark, kNoGlow, "kk_column");
		AddProp(XMFLOAT3(x + 1.2f, 13.6f + spike * 0.35f, z - 1.2f), XMFLOAT3(0.5f, spike * 0.7f, 0.5f), kStoneDark, kNoGlow, "kk_column");
		// 塔の正面の古い紋様(かすかに赤く光る)
		for (int k = 0; k < 4; k++)
		{
			AddProp(XMFLOAT3(x, 3.0f + k * 2.2f, z - 1.62f), XMFLOAT3(0.5f, 0.5f, 0.05f),
				XMFLOAT4(0.30f, 0.08f, 0.05f, 1.0f), XMFLOAT3(0.30f, 0.05f, 0.02f));
		}
	}
	// 梁・アーチ
	AddProp(XMFLOAT3(0.0f, 13.0f, z), XMFLOAT3(14.6f, 2.2f, 3.4f), XMFLOAT4(0.22f, 0.21f, 0.23f, 1.0f), kNoGlow, "kk_wall");
	AddProp(XMFLOAT3(0.0f, 11.6f, z), XMFLOAT3(8.4f, 0.8f, 3.0f), kStone, kNoGlow, "kk_floor_foundation_allsides");
	// 閉ざされた扉(石の壁でふさがれている)と鉄の帯
	AddProp(XMFLOAT3(0.0f, 5.6f, z + 0.6f), XMFLOAT3(8.0f, 11.2f, 0.6f), XMFLOAT4(0.09f, 0.08f, 0.09f, 1.0f), kNoGlow, "kk_wall");
	for (int k = 0; k < 3; k++)
	{
		AddProp(XMFLOAT3(0.0f, 2.5f + k * 3.0f, z + 0.25f), XMFLOAT3(8.2f, 0.35f, 0.2f), XMFLOAT4(0.15f, 0.14f, 0.15f, 1.0f), kNoGlow);
	}
}

// ---------------------------------------------------------------------------
// ボスが立つ三段の祭壇とかがり火の台
// ---------------------------------------------------------------------------
void TitleSet::BuildDais()
{
	const float x = kDaisX;
	const float z = kDaisZ;
	AddProp(XMFLOAT3(x, 0.175f, z), XMFLOAT3(7.6f, 0.35f, 5.6f), kStone, kNoGlow, "kk_floor_foundation_allsides");
	AddProp(XMFLOAT3(x, 0.525f, z + 0.2f), XMFLOAT3(6.0f, 0.35f, 4.4f), XMFLOAT4(0.23f, 0.22f, 0.24f, 1.0f), kNoGlow, "kk_floor_foundation_allsides");
	AddProp(XMFLOAT3(x, 0.85f, z + 0.3f), XMFLOAT3(4.6f, 0.30f, 3.4f), kStoneDark, kNoGlow, "kk_floor_foundation_allsides");

	// 段の縁の赤い線(ごく控えめに)
	const XMFLOAT4 trim(0.35f, 0.08f, 0.04f, 1.0f);
	const XMFLOAT3 trimGlow(0.40f, 0.07f, 0.02f);
	AddProp(XMFLOAT3(x, 0.36f, z - 2.8f), XMFLOAT3(7.6f, 0.03f, 0.05f), trim, trimGlow);
	AddProp(XMFLOAT3(x, 0.71f, z - 2.0f), XMFLOAT3(6.0f, 0.03f, 0.05f), trim, trimGlow);
	AddProp(XMFLOAT3(x, 1.01f, z - 1.4f), XMFLOAT3(4.6f, 0.03f, 0.05f), trim, trimGlow);

	// かがり火の台(石の柱の上に鉄の鉢)
	for (int side = -1; side <= 1; side += 2)
	{
		float bx = x + 3.0f * side;
		float bz = z - 1.6f;
		AddProp(XMFLOAT3(bx, 0.95f, bz), XMFLOAT3(0.32f, 1.2f, 0.32f), XMFLOAT4(0.20f, 0.19f, 0.20f, 1.0f), kNoGlow, "kk_column");
		AddProp(XMFLOAT3(bx, 1.72f, bz), XMFLOAT3(0.95f, 0.50f, 0.95f), XMFLOAT4(0.22f, 0.20f, 0.19f, 1.0f), kNoGlow, "fp_cauldron");
	}
}

// ---------------------------------------------------------------------------
void TitleSet::SpawnEmber(bool anywhere)
{
	if ((int)m_Embers.size() >= kMaxEmbers) return;
	Ember e;
	e.position = Vector3(RandomRange(-9.0f, 9.0f), anywhere ? RandomRange(0.0f, 6.0f) : RandomRange(-0.2f, 0.8f), RandomRange(-7.0f, 14.0f));
	e.velocity = Vector3(RandomRange(-0.25f, 0.25f), RandomRange(0.25f, 0.8f), RandomRange(-0.15f, 0.15f));
	e.maxLife = RandomRange(5.0f, 9.0f);
	e.life = anywhere ? RandomRange(1.0f, e.maxLife) : e.maxLife;
	// 手前(カメラの近く)の粒は少し大きく
	e.size = (e.position.z < -4.0f) ? RandomRange(0.05f, 0.10f) : RandomRange(0.035f, 0.07f);
	e.phase = RandomRange(0.0f, XM_2PI);
	m_Embers.push_back(e);
}

void TitleSet::UpdateLightning(float dt)
{
	Light* light = Manager::GetGameObject<Light>();

	if (m_LightningTime < 0.0f)
	{
		if (!m_AutoLightning) return;
		// 覚醒の一閃の最中は雷を鳴らさない(光らせすぎない)
		TitleAwaken* awaken = Manager::GetGameObject<TitleAwaken>();
		if (awaken && awaken->IsActive()) return;
		m_NextLightning -= dt;
		if (m_NextLightning <= 0.0f)
		{
			m_LightningTime = 0.0f;
			m_SecondFlashDone = false;
			m_ThunderDone = false;
			m_LightningX = RandomRange(18.0f, 36.0f) * ((rand() % 2 == 0) ? 1.0f : -1.0f);
			if (light) light->Flash(0.55f, 0.45f, XMFLOAT3(0.75f, 0.80f, 1.0f));
		}
		return;
	}

	m_LightningTime += dt;
	if (!m_SecondFlashDone && m_LightningTime >= 0.14f)
	{
		m_SecondFlashDone = true;
		if (light) light->Flash(0.30f, 0.35f, XMFLOAT3(0.75f, 0.80f, 1.0f));
	}
	if (!m_ThunderDone && m_LightningTime >= 0.6f)
	{
		m_ThunderDone = true;
		BattleSound::PlayGlobal(BattleSe::Impact, 0.42f, 0.28f); // 遠い雷鳴
	}
	if (m_LightningTime >= 1.2f)
	{
		m_LightningTime = -1.0f;
		m_NextLightning = RandomRange(11.0f, 18.0f); // 控えめに
	}
}

void TitleSet::TriggerLightning(float x)
{
	m_LightningTime = 0.0f;
	m_SecondFlashDone = false;
	m_ThunderDone = false;
	m_LightningX = x;
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->Flash(0.55f, 0.45f, XMFLOAT3(0.75f, 0.80f, 1.0f));
}

void TitleSet::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;

	// 火の粉: ゆらゆら漂いながら昇って消える
	for (size_t i = 0; i < m_Embers.size(); )
	{
		Ember& e = m_Embers[i];
		e.life -= dt;
		if (e.life <= 0.0f || e.position.y > 8.0f)
		{
			m_Embers[i] = m_Embers.back();
			m_Embers.pop_back();
			continue;
		}
		e.position += e.velocity * dt;
		e.position.x += sinf(m_Time * 1.3f + e.phase) * 0.25f * dt;
		i++;
	}
	while ((int)m_Embers.size() < kMaxEmbers) SpawnEmber(false);

	// 霧はゆっくり横へ流れる
	for (FogLayer& f : m_Fog)
	{
		f.center.x += f.drift * dt;
		if (f.center.x > 8.0f) f.drift = -fabsf(f.drift);
		if (f.center.x < -8.0f) f.drift = fabsf(f.drift);
	}

	UpdateLightning(dt);
}

// ---------------------------------------------------------------------------
void TitleSet::Draw()
{
	BlockMesh::Begin();

	// ---- 門・祭壇 ----
	for (const Prop& p : m_Props)
	{
		XMMATRIX position = XMMatrixTranslation(p.center.x, p.center.y, p.center.z);
		if (p.mesh)
		{
			PropModel::DrawMesh(p.mesh, PropModel::FitMatrix(p.mesh, p.size) * position, p.color, p.emission);
			BlockMesh::Begin();
			continue;
		}
		BlockMesh::Draw(XMMatrixScaling(p.size.x, p.size.y, p.size.z) * position, p.color, p.emission);
	}

	// 扉の裂け目から漏れる赤い光(ゆっくり脈打つ)
	float crack = 0.6f + 0.4f * sinf(m_Time * 1.1f);
	BlockMesh::DrawBox(XMFLOAT3(0.0f, 5.2f, kGateZ + 0.22f), XMFLOAT3(0.14f, 9.0f, 0.08f), 0.0f,
		XMFLOAT4(0.5f, 0.1f, 0.05f, 1.0f), XMFLOAT3(1.0f * crack, 0.22f * crack, 0.06f * crack));

	// ---- かがり火の明かり(炎そのものは最後に光の粒で重ねる) ----
	for (int side = -1; side <= 1; side += 2)
	{
		float bx = kDaisX + 3.0f * side;
		float bz = kDaisZ - 1.6f;
		float flicker = 0.85f + 0.15f * sinf(m_Time * 11.0f + side * 1.3f) * sinf(m_Time * 6.7f + side);
		Renderer::AddPointLight(XMFLOAT3(bx, 2.3f, bz), XMFLOAT3(1.8f * flicker, 0.80f * flicker, 0.30f * flicker), 7.5f);
	}

	// ---- 床の紋章: 二重の円がゆっくり逆向きに回りながら明滅 ----
	{
		float pulse = (0.45f + 0.55f * (0.5f + 0.5f * sinf(m_Time * 0.9f))) * m_EmblemBoost;
		XMFLOAT4 col(0.30f, 0.07f, 0.04f, 1.0f);
		XMFLOAT3 glow(0.85f * pulse, 0.25f * pulse, 0.07f * pulse);

		const int outer = 36;
		float rot = m_Time * 0.06f;
		for (int i = 0; i < outer; i++)
		{
			float a = (float)i / (float)outer * XM_2PI + rot;
			BlockMesh::DrawBox(XMFLOAT3(sinf(a) * 4.3f, 0.07f, cosf(a) * 4.3f), XMFLOAT3(0.55f, 0.04f, 0.12f), a, col, glow);
		}
		// 内側の紋様は titleFx.cpp のモーフィング(円 ⇔ 剣の紋章)
		Renderer::AddPointLight(XMFLOAT3(0.0f, 0.6f, 0.0f), XMFLOAT3(0.9f * pulse, 0.28f * pulse, 0.08f * pulse), 6.0f);
	}

	// ---- リムライト(背後から輪郭を照らす)と手前からの弱い補助光 ----
	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		Vector3 p = player->GetPosition();
		Renderer::AddPointLight(XMFLOAT3(p.x + 0.7f, 1.7f, p.z + 1.3f), XMFLOAT3(1.7f, 0.75f, 0.30f), 4.5f);
		Renderer::AddPointLight(XMFLOAT3(p.x - 1.8f, 1.9f, p.z - 2.4f), XMFLOAT3(0.30f, 0.34f, 0.48f), 7.0f);
	}
	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss)
	{
		Vector3 b = boss->GetPosition();
		Renderer::AddPointLight(XMFLOAT3(b.x, b.y + 3.4f, b.z + 2.2f), XMFLOAT3(1.8f, 0.50f, 0.20f), 7.0f);
	}

	// ---- 遠雷の光の柱 ----
	if (m_LightningTime >= 0.0f && m_LightningTime < 0.35f)
	{
		float k = (m_LightningTime < 0.14f) ? (1.0f - m_LightningTime / 0.14f) : (1.0f - (m_LightningTime - 0.14f) / 0.21f) * 0.7f;
		if (k < 0.0f) k = 0.0f;
		BlockMesh::DrawBox(XMFLOAT3(m_LightningX, 30.0f, 70.0f), XMFLOAT3(0.8f, 70.0f, 0.8f), 0.0f,
			XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), XMFLOAT3(1.3f * k, 1.4f * k, 1.7f * k));
		BlockMesh::DrawBox(XMFLOAT3(m_LightningX + 1.5f, 42.0f, 70.0f), XMFLOAT3(0.4f, 22.0f, 0.4f), 0.4f,
			XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), XMFLOAT3(1.0f * k, 1.1f * k, 1.4f * k));
	}

	// ---- かがり火の炎と、漂う火の粉(光の粒) ----
	FireFx::Begin();
	for (int side = -1; side <= 1; side += 2)
	{
		FireFx::AddFlame(XMFLOAT3(kDaisX + 3.0f * side, 1.86f, kDaisZ - 1.6f), 1.0f, m_Time, side + 5);
	}
	for (const Ember& e : m_Embers)
	{
		float t = e.life / e.maxLife; // 1→0
		float fade = (t > 0.85f) ? (1.0f - t) / 0.15f : ((t < 0.3f) ? t / 0.3f : 1.0f);
		float twinkle = 0.75f + 0.25f * sinf(m_Time * 9.0f + e.phase * 3.0f);
		float k = fade * twinkle;
		FireFx::AddSprite(XMFLOAT3(e.position.x, e.position.y, e.position.z), e.size * 2.6f, XMFLOAT3(1.0f * k, 0.45f * k, 0.12f * k));
	}
	FireFx::End();

	// ---- 霧(半透明・最後に重ねる) ----
	Renderer::SetATCEnable(false); // 通常のアルファブレンド
	for (const FogLayer& f : m_Fog)
	{
		XMMATRIX world = XMMatrixScaling(f.size.x, f.size.y, f.size.z) * XMMatrixTranslation(f.center.x, f.center.y, f.center.z);
		BlockMesh::Draw(world, XMFLOAT4(0.0f, 0.0f, 0.0f, f.alpha), XMFLOAT3(0.16f, 0.14f, 0.18f));
	}
}
