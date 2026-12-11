// titleAwaken.cpp
#include "main.h"
#include "titleAwaken.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "blockCharacter.h"
#include "light.h"
#include "camera.h"
#include "Player.h"
#include "boss.h"
#include "titleFx.h"
#include "effectManager.h"
#include "battleSound.h"
#include "gameTime.h"
#include "combat.h"
#include <cmath>

using namespace Combat;

namespace
{
	const int kMaxVertices = 1024;

	// ---- タイムライン(秒) ----
	const float kChargeStart = 0.30f;  // 亀裂が胸から広がり始める
	const float kBurst = 1.45f;        // 覚醒の瞬間(兜・マントが現れる)
	const float kTurnStart = 2.35f;    // ボスの方へ向き直る
	const float kTurnEnd = 2.80f;
	const float kRaise = 2.70f;        // 大剣を振りかぶり、光の刃が伸びる
	const float kSlash = 3.90f;        // 振り下ろし
	const float kHit = 4.08f;          // 光の刃がボスを斬る
	const float kCalm = 5.40f;         // 覚醒が解け始める
	const float kCalmEnd = 6.20f;
	const float kEnd = 6.90f;

	const float kBladeExtend = 9.5f;   // 光の刃が剣先からさらに伸びる長さ

	// ---- マント ----
	const int kCapeCols = 7;
	const int kCapeRows = 11;
	const float kCapeWidth = 0.58f;
	const float kCapeLength = 1.30f;

	float Smooth(float t) { return SmoothStep01(Saturate(t)); }

	float LerpAngle(float a, float b, float t)
	{
		float d = b - a;
		while (d > XM_PI) d -= XM_2PI;
		while (d < -XM_PI) d += XM_2PI;
		return a + d * t;
	}

	Vector3 LerpV(const Vector3& a, const Vector3& b, float t) { return a + (b - a) * t; }

	// 3本の軸(列ベクトルの向きと長さ)と中心から箱の行列を作る(DirectXMathは行ベクトルなので行に並べる)
	XMMATRIX AxisBox(const Vector3& x, const Vector3& y, const Vector3& z, const Vector3& center)
	{
		return XMMatrixSet(
			x.x, x.y, x.z, 0.0f,
			y.x, y.y, y.z, 0.0f,
			z.x, z.y, z.z, 0.0f,
			center.x, center.y, center.z, 1.0f);
	}

	// 熱の色: 白熱 → 橙 → 暗い赤
	XMFLOAT3 HeatColor(float h)
	{
		h = Saturate(h);
		return XMFLOAT3(2.6f * h, 1.3f * h * h, 0.55f * h * h * h);
	}
}

// ===========================================================================
void TitleAwaken::Init()
{
	BlockMesh::Init();
	m_Layer = 1;
	m_Active = false;

	ID3D11Device* device = Renderer::GetDevice();

	D3D11_BUFFER_DESC bd{};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(VERTEX_3D) * kMaxVertices;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&bd, nullptr, &m_DynamicBuffer);

	D3D11_BLEND_DESC blend{};
	blend.RenderTarget[0].BlendEnable = TRUE;
	blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blend.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	device->CreateBlendState(&blend, &m_AdditiveBlend);

	D3D11_DEPTH_STENCIL_DESC nw{};
	nw.DepthEnable = TRUE;
	nw.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	nw.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	nw.StencilEnable = FALSE;
	device->CreateDepthStencilState(&nw, &m_NoWriteState);
}

void TitleAwaken::Uninit()
{
	if (m_Active) Finish();
	if (m_DynamicBuffer) { m_DynamicBuffer->Release(); m_DynamicBuffer = nullptr; }
	if (m_AdditiveBlend) { m_AdditiveBlend->Release(); m_AdditiveBlend = nullptr; }
	if (m_NoWriteState) { m_NoWriteState->Release(); m_NoWriteState = nullptr; }
	BlockMesh::Uninit();
	GameObject::Uninit();
}

// ---------------------------------------------------------------------------
// 開始・終了
// ---------------------------------------------------------------------------
bool TitleAwaken::Trigger()
{
	if (m_Active) return false;
	Player* player = Manager::GetGameObject<Player>();
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!player || !boss) return false;
	Begin();
	return true;
}

void TitleAwaken::Begin()
{
	Player* player = Manager::GetGameObject<Player>();
	Boss* boss = Manager::GetGameObject<Boss>();

	m_Active = true;
	m_Time = 0.0f;
	m_Step = 0;
	m_Awaken = 0.0f;
	m_BladeGrow = 0.0f;
	m_Heat = 0.0f;
	m_PillarTime = -1.0f;
	m_FlashWhite = 0.0f;
	m_FlashRed = 0.0f;
	m_EmberTimer = 0.0f;
	m_RumbleTimer = 0.0f;
	m_Trail.clear();
	m_Rocks.clear();
	m_Rings.clear();
	m_Cleave.points.clear();
	m_Cape.active = false;

	m_PlayerPos = player->GetPosition();
	m_BossPos = boss->GetPosition();
	m_StartYaw = player->GetYaw();
	player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Crouch, 0.0f), 8.0f);

	// 景色を暗く赤くして、主人公に視線を集める
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetOverrideMood(true, 0.70f, XMFLOAT3(1.0f, 0.45f, 0.35f));

	BuildFissures();
	BattleSound::PlayGlobal(BattleSe::Ultimate, 0.75f, 0.75f);
}

void TitleAwaken::Finish()
{
	m_Active = false;
	m_Awaken = 0.0f;
	m_Cape.active = false;
	m_Rocks.clear();
	m_Trail.clear();
	m_Heat = 0.0f;
	m_PillarTime = -1.0f;

	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		player->SetTitleScript(false, Player::GetActPose(Player::ActPose::Planted, 0.0f), 14.0f);
		player->SetAwaken(0.0f);
		player->SetYaw(m_StartYaw);
	}
	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss) boss->SetTitleImpact(0.0f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->SetShowcaseOverride(Vector3(0, 0, 0), Vector3(0, 0, 1), 0.0f, 0.0f);
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetOverrideMood(false);
	TitleFx* fx = Manager::GetGameObject<TitleFx>();
	if (fx) fx->SetWindBoost(0.0f);
}

float TitleAwaken::GetUiHide() const
{
	if (!m_Active) return 0.0f;
	if (m_Time < 0.4f) return Smooth(m_Time / 0.4f);
	if (m_Time > kEnd - 0.7f) return 1.0f - Smooth((m_Time - (kEnd - 0.7f)) / 0.7f);
	return 1.0f;
}

float TitleAwaken::GetLetterbox() const
{
	if (!m_Active) return 0.0f;
	if (m_Time < 0.6f) return Smooth(m_Time / 0.6f);
	if (m_Time > kEnd - 0.9f) return 1.0f - Smooth((m_Time - (kEnd - 0.9f)) / 0.8f);
	return 1.0f;
}

Vector3 TitleAwaken::ToBoss() const
{
	Vector3 d(m_BossPos.x - m_PlayerPos.x, 0.0f, m_BossPos.z - m_PlayerPos.z);
	if (d.length() < 0.001f) d = Vector3(0.0f, 0.0f, 1.0f);
	d.normalize();
	return d;
}

float TitleAwaken::BossYaw() const
{
	Vector3 d = ToBoss();
	return atan2f(d.x, d.z);
}

// ---------------------------------------------------------------------------
// 床の亀裂(パラメトリックな折れ線)
// ---------------------------------------------------------------------------
void TitleAwaken::BuildFissures()
{
	m_Rings.clear();
	const int count = 9;
	for (int i = 0; i < count; i++)
	{
		Fissure f;
		float a = (float)i / (float)count * XM_2PI + RandomRange(-0.2f, 0.2f);
		float len = RandomRange(2.0f, 3.6f);
		Vector3 dir(sinf(a), 0.0f, cosf(a));
		Vector3 side(dir.z, 0.0f, -dir.x);
		const int pts = 6;
		for (int k = 0; k < pts; k++)
		{
			float r = 0.45f + len * (float)k / (float)(pts - 1);
			float jitter = (k == 0) ? 0.0f : RandomRange(-0.16f, 0.16f);
			Vector3 p = m_PlayerPos + dir * r + side * jitter;
			p.y = 0.045f;
			f.points.push_back(p);
		}
		f.startTime = kRaise + 0.05f * i;
		f.growTime = 0.55f;
		m_Rings.push_back(f);
	}

	// 主人公からボスの足元へ、一直線に床を裂く
	m_Cleave.points.clear();
	Vector3 tb = ToBoss();
	Vector3 side(tb.z, 0.0f, -tb.x);
	Vector3 from = m_PlayerPos + tb * 1.0f;
	Vector3 to = m_BossPos - tb * 2.6f;
	Vector3 span(to.x - from.x, 0.0f, to.z - from.z);
	int pts = (int)(span.length() / 0.55f) + 2;
	for (int k = 0; k < pts; k++)
	{
		float u = (float)k / (float)(pts - 1);
		Vector3 p = from + span * u + side * ((k == 0 || k == pts - 1) ? 0.0f : RandomRange(-0.14f, 0.14f));
		p.y = 0.05f;
		m_Cleave.points.push_back(p);
	}
	m_Cleave.startTime = kHit - 0.02f;
	m_Cleave.growTime = 0.22f;
}

// ---------------------------------------------------------------------------
// 浮き上がる瓦礫
// ---------------------------------------------------------------------------
void TitleAwaken::SpawnRocks()
{
	m_Rocks.clear();
	for (int i = 0; i < 18; i++)
	{
		Rock r;
		float a = RandomRange(0.0f, XM_2PI);
		float d = RandomRange(1.3f, 4.2f);
		r.base = m_PlayerPos + Vector3(sinf(a) * d, 0.05f, cosf(a) * d);
		r.pos = r.base;
		r.vel = Vector3(0.0f, 0.0f, 0.0f);
		r.size = RandomRange(0.10f, 0.30f);
		r.spin = RandomRange(-2.0f, 2.0f);
		r.rise = RandomRange(0.6f, 2.8f);
		r.delay = RandomRange(0.0f, 0.6f);
		r.flying = false;
		m_Rocks.push_back(r);
	}
}

void TitleAwaken::UpdateRocks(float dt)
{
	for (Rock& r : m_Rocks)
	{
		if (r.flying)
		{
			r.vel.y -= 14.0f * dt;
			r.pos += r.vel * dt;
			if (r.pos.y < r.size * 0.5f)
			{
				r.pos.y = r.size * 0.5f;
				r.vel = Vector3(r.vel.x * 0.4f, -r.vel.y * 0.25f, r.vel.z * 0.4f);
			}
			continue;
		}
		// 溜めの間: ゆっくり浮き上がって漂う(イーズアウト + 上下のゆらぎ)
		float u = Smooth((m_Time - kRaise - r.delay) / 1.0f);
		float bob = sinf(m_Time * 2.3f + r.spin * 3.0f) * 0.08f * u;
		r.pos = r.base + Vector3(0.0f, r.rise * u + bob, 0.0f);
	}
}

// ---------------------------------------------------------------------------
// マント: 質点とバネ。上端は背中(胴体のローカル座標)に留めるので、体と一緒に動く
// ---------------------------------------------------------------------------
void TitleAwaken::SpawnCape()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	Cape& c = m_Cape;
	c.cols = kCapeCols;
	c.rows = kCapeRows;
	c.pos.resize(c.cols * c.rows);
	c.prev.resize(c.cols * c.rows);

	const float top = BlockCharacter::kBodyHeight - 0.03f;
	const float back = -BlockCharacter::kBodyDepth * 0.5f - 0.04f;
	Vector3 fwd = FromXM(player->GetBodyPoint(XMFLOAT3(0.0f, top, 1.0f))) - FromXM(player->GetBodyPoint(XMFLOAT3(0.0f, top, 0.0f)));
	fwd.y = 0.0f;
	if (fwd.length() < 0.001f) fwd = Vector3(0.0f, 0.0f, 1.0f);
	fwd.normalize();

	float sy = kCapeLength / (float)(c.rows - 1);
	for (int k = 0; k < c.cols; k++)
	{
		float x = -kCapeWidth * 0.5f + kCapeWidth * (float)k / (float)(c.cols - 1);
		Vector3 pin = FromXM(player->GetBodyPoint(XMFLOAT3(x, top, back)));
		for (int r = 0; r < c.rows; r++)
		{
			int i = r * c.cols + k;
			Vector3 p = pin + Vector3(0.0f, -sy * r, 0.0f) - fwd * (0.03f * r);
			c.pos[i] = p;
			// 覚醒の衝撃で後ろへ大きくはためくように、初速を持たせる(Verletなので前の位置をずらす)
			float kick = (float)r / (float)(c.rows - 1);
			c.prev[i] = p - (fwd * -0.16f + Vector3(0.0f, 0.07f, 0.0f)) * kick;
		}
	}

	c.springs.clear();
	auto add = [&](int r0, int k0, int r1, int k1)
	{
		if (r1 < 0 || r1 >= c.rows || k1 < 0 || k1 >= c.cols) return;
		int a = r0 * c.cols + k0;
		int b = r1 * c.cols + k1;
		Vector3 d = c.pos[b] - c.pos[a];
		c.springs.push_back({ a, b, d.length() });
	};
	for (int r = 0; r < c.rows; r++)
	{
		for (int k = 0; k < c.cols; k++)
		{
			add(r, k, r, k + 1);     // 構造
			add(r, k, r + 1, k);
			add(r, k, r + 1, k + 1); // せん断
			add(r, k, r + 1, k - 1);
			add(r, k, r + 2, k);     // 曲げ
		}
	}
	c.active = true;
}

void TitleAwaken::UpdateCape(float dt)
{
	Cape& c = m_Cape;
	if (!c.active) return;
	Player* player = Manager::GetGameObject<Player>();
	if (!player) { c.active = false; return; }

	const float top = BlockCharacter::kBodyHeight - 0.03f;
	const float back = -BlockCharacter::kBodyDepth * 0.5f - 0.04f;
	Vector3 fwd = FromXM(player->GetBodyPoint(XMFLOAT3(0.0f, 0.4f, 1.0f))) - FromXM(player->GetBodyPoint(XMFLOAT3(0.0f, 0.4f, 0.0f)));
	if (fwd.length() < 0.001f) fwd = Vector3(0.0f, 0.0f, 1.0f);
	fwd.normalize();
	Vector3 backPoint = FromXM(player->GetBodyPoint(XMFLOAT3(0.0f, 0.4f, back + 0.01f)));

	std::vector<Vector3> pins(c.cols);
	for (int k = 0; k < c.cols; k++)
	{
		float x = -kCapeWidth * 0.5f + kCapeWidth * (float)k / (float)(c.cols - 1);
		pins[k] = FromXM(player->GetBodyPoint(XMFLOAT3(x, top, back)));
	}

	// 風: 覚醒の気が背中から後ろ上へ吹き出す + 時間で揺らぐ
	float aura = 0.6f + 0.8f * m_Awaken + ((m_Time > kRaise && m_Time < kHit + 0.5f) ? 1.6f : 0.0f);
	const Vector3 gravity(0.0f, -9.8f, 0.0f);
	for (int r = 1; r < c.rows; r++)
	{
		for (int k = 0; k < c.cols; k++)
		{
			int i = r * c.cols + k;
			float ripple = 0.55f + 0.45f * sinf(m_Time * 7.0f + r * 0.7f + k * 0.5f);
			Vector3 wind = (fwd * -3.2f + Vector3(0.0f, 2.0f, 0.0f)) * (aura * ripple)
				+ Vector3(sinf(m_Time * 2.1f + k), 0.0f, cosf(m_Time * 1.7f + r)) * 0.6f;
			Vector3 accel = gravity + wind * ((float)r / (float)c.rows);
			Vector3 p = c.pos[i];
			Vector3 v = (p - c.prev[i]) * 0.97f;
			c.prev[i] = p;
			c.pos[i] = p + v + accel * (dt * dt);
		}
	}
	for (int k = 0; k < c.cols; k++) c.pos[k] = pins[k];

	for (int it = 0; it < 5; it++)
	{
		for (const Cape::Spring& s : c.springs)
		{
			Vector3 d = c.pos[s.b] - c.pos[s.a];
			float len = d.length();
			if (len < 0.0001f) continue;
			float diff = (len - s.rest) / len;
			bool pinA = (s.a < c.cols);
			bool pinB = (s.b < c.cols);
			if (pinA && pinB) continue;
			if (pinA) c.pos[s.b] -= d * diff;
			else if (pinB) c.pos[s.a] += d * diff;
			else
			{
				c.pos[s.a] += d * (diff * 0.5f);
				c.pos[s.b] -= d * (diff * 0.5f);
			}
		}
		// 体を突き抜けないよう、背中の面より前へは出さない。床より下にも行かない
		for (int i = c.cols; i < (int)c.pos.size(); i++)
		{
			Vector3 rel = c.pos[i] - backPoint;
			float d = rel.x * fwd.x + rel.y * fwd.y + rel.z * fwd.z;
			if (d > 0.0f) c.pos[i] -= fwd * d;
			if (c.pos[i].y < 0.03f) c.pos[i].y = 0.03f;
		}
		for (int k = 0; k < c.cols; k++) c.pos[k] = pins[k];
	}
}

void TitleAwaken::BreakCape()
{
	if (!m_Cape.active) return;
	// 覚醒が解けると、マントは火の粉になって散る
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		for (size_t i = 0; i < m_Cape.pos.size(); i += 3)
		{
			effects->SpawnEmbers(m_Cape.pos[i], 1, 0.08f, SparkStyle::Damage);
		}
	}
	m_Cape.active = false;
}

// ---------------------------------------------------------------------------
// 更新
// ---------------------------------------------------------------------------
void TitleAwaken::Update()
{
	// 同じレイヤーの中で最後に描かれるよう(加算の光が奥の物に上書きされないよう)、カメラの位置に置いておく
	Camera* cam = Manager::GetGameObject<Camera>();
	if (cam) SetPosition(cam->GetPosition());

	if (m_FlashWhite > 0.0f) m_FlashWhite -= 3.2f / 60.0f;
	if (m_FlashRed > 0.0f) m_FlashRed -= 1.4f / 60.0f;
	if (!m_Active) return;

	// ゲーム時間で進める(命中のヒットストップで本当に止まる)
	float dt = GameTime::Dt();
	m_Time += dt;
	UpdateTimeline(dt);
	if (!m_Active) return;
	UpdateCape(dt);
	UpdateRocks(dt);
	UpdateCamera();
}

void TitleAwaken::UpdateTimeline(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	Boss* boss = Manager::GetGameObject<Boss>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	Light* light = Manager::GetGameObject<Light>();
	TitleFx* fx = Manager::GetGameObject<TitleFx>();
	if (!player || !boss)
	{
		Finish();
		return;
	}
	float t = m_Time;

	// ---- ポーズ ----
	if (t < kBurst) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Crouch, t), t < 0.25f ? 8.0f : 10.0f);
	else if (t < kRaise) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Roar, t), 22.0f);
	else if (t < kSlash) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Raise, t), 9.0f);
	else if (t < kHit) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Slash, (t - kSlash) / (kHit - kSlash)), 60.0f);
	else if (t < kCalm + 0.2f) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Finish, 0.0f), 12.0f);
	else player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Planted, 0.0f), 5.0f);

	// ---- 向き: 正面(カメラ側) → ボスへ向き直る → 元に戻る ----
	float yaw = m_StartYaw;
	if (t >= kTurnStart && t < kCalm + 0.2f) yaw = LerpAngle(m_StartYaw, BossYaw(), Smooth((t - kTurnStart) / (kTurnEnd - kTurnStart)));
	else if (t >= kCalm + 0.2f) yaw = LerpAngle(BossYaw(), m_StartYaw, Smooth((t - (kCalm + 0.2f)) / 0.6f));
	player->SetYaw(yaw);

	// ---- 覚醒度 ----
	float prevAwaken = m_Awaken;
	if (t < kChargeStart) m_Awaken = 0.0f;
	else if (t < kBurst) m_Awaken = 0.45f * Smooth((t - kChargeStart) / (kBurst - kChargeStart));
	else if (t < kBurst + 0.15f) m_Awaken = 0.45f + 0.55f * Smooth((t - kBurst) / 0.15f);
	else if (t < kCalm) m_Awaken = 1.0f;
	else m_Awaken = 1.0f - Smooth((t - kCalm) / (kCalmEnd - kCalm));
	player->SetAwaken(m_Awaken);
	if (prevAwaken >= 0.5f && m_Awaken < 0.5f)
	{
		BreakCape();
		if (effects) effects->SpawnColoredFlash(FromXM(player->GetChestPosition()), 1.0f, XMFLOAT3(1.0f, 0.35f, 0.12f), 0.25f);
		BattleSound::PlayGlobal(BattleSe::Guard, 1.4f, 0.25f);
	}

	Vector3 chest = FromXM(player->GetChestPosition());

	// ---- 溜め: 火の粉が胸へ集まり、地鳴りがする ----
	m_EmberTimer -= dt;
	m_RumbleTimer -= dt;
	if (t > kChargeStart && t < kBurst)
	{
		if (m_EmberTimer <= 0.0f && effects)
		{
			m_EmberTimer = 0.05f;
			effects->SpawnConverge(chest, 3, 2.4f, SparkStyle::Damage);
		}
		if (m_RumbleTimer <= 0.0f)
		{
			m_RumbleTimer = 0.38f;
			BattleSound::PlayGlobal(BattleSe::Impact, 0.35f, 0.22f);
			if (camera) camera->AddShake(0.05f + 0.06f * (t / kBurst), 0.35f);
		}
	}

	// ---- 覚醒の瞬間 ----
	if (m_Step == 0 && t >= kBurst)
	{
		m_Step = 1;
		SpawnCape();
		m_FlashRed = 0.45f;
		GameTime::HitStop(0.08f);
		if (effects)
		{
			effects->SpawnShockwave(Vector3(m_PlayerPos.x, 0.05f, m_PlayerPos.z), 5.0f, true);
			effects->SpawnEmbers(chest, 40, 1.2f, SparkStyle::Damage);
			effects->SpawnColoredFlash(chest, 2.2f, XMFLOAT3(1.0f, 0.30f, 0.10f), 0.35f);
			effects->SpawnDust(Vector3(m_PlayerPos.x, 0.1f, m_PlayerPos.z), 14, 2.0f);
		}
		if (camera)
		{
			camera->AddShake(0.35f, 0.5f);
			camera->AddFovKick(0.10f);
		}
		if (light) light->Flash(0.6f, 0.45f, XMFLOAT3(1.0f, 0.30f, 0.12f));
		BattleSound::PlayGlobal(BattleSe::Impact, 0.6f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Guard, 0.5f, 0.7f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.0f, 0.8f);
	}
	// 覚醒中: 体から火の粉が立ちのぼる
	if (t > kBurst && t < kCalm && m_EmberTimer <= 0.0f && effects)
	{
		m_EmberTimer = 0.06f;
		effects->SpawnEmbers(chest, 2, 0.6f, SparkStyle::Damage);
	}

	// ---- 振りかぶり: 光の刃が伸び、床が割れ、瓦礫が浮く ----
	if (m_Step == 1 && t >= kRaise)
	{
		m_Step = 2;
		SpawnRocks();
		BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.5f, 0.8f);
	}
	if (t >= kRaise && t < kHit)
	{
		m_BladeGrow = Smooth((t - kRaise - 0.1f) / 0.9f);
		m_Heat = 0.75f * Smooth((t - kRaise) / 0.8f);
		if (fx) fx->SetWindBoost(Smooth((t - kRaise) / 0.6f));
		if (m_RumbleTimer <= 0.0f)
		{
			m_RumbleTimer = 0.22f;
			BattleSound::PlayGlobal(BattleSe::Impact, 0.4f, 0.28f);
			if (camera) camera->AddShake(0.08f, 0.25f);
		}
	}

	// 光の刃の位置(剣の根元 → 剣先からさらに伸ばした所)
	{
		Vector3 base = FromXM(player->GetBladeBase());
		Vector3 tip = FromXM(player->GetBladeTip());
		Vector3 dir = tip - base;
		if (dir.length() < 0.001f) dir = Vector3(0.0f, 1.0f, 0.0f);
		dir.normalize();
		float flicker = 1.0f + 0.03f * sinf(m_Time * 47.0f);
		m_BladeBase = base + dir * 0.25f;
		m_BladeEnd = tip + dir * (kBladeExtend * m_BladeGrow * flicker);
		if (m_BladeGrow > 0.05f && (rand() % 3) == 0 && effects && t < kHit)
		{
			effects->SpawnConverge((m_BladeBase + m_BladeEnd) * 0.5f, 2, 3.0f, SparkStyle::Heavy);
		}
	}

	// ---- 振り下ろし ----
	if (m_Step == 2 && t >= kSlash)
	{
		m_Step = 3;
		BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.7f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Dodge, 0.6f, 0.8f);
	}
	if (t >= kSlash - 0.05f && t < kHit + 0.15f)
	{
		TrailSample s;
		s.base = m_BladeBase;
		s.tip = m_BladeEnd;
		s.time = m_Time;
		m_Trail.push_back(s);
	}
	while (!m_Trail.empty() && m_Time - m_Trail.front().time > 0.40f) m_Trail.erase(m_Trail.begin());

	// ---- 命中 ----
	if (m_Step == 3 && t >= kHit)
	{
		m_Step = 4;
		m_PillarTime = 0.0f;
		m_FlashWhite = 0.70f;
		m_Heat = 1.0f;
		GameTime::HitStop(0.16f, 0.02f);
		Vector3 bossChest = FromXM(boss->GetChestPosition());
		Vector3 bossFeet(m_BossPos.x, m_BossPos.y + 0.05f, m_BossPos.z);
		if (effects)
		{
			effects->SpawnShockwave(bossFeet, 7.0f, true);
			effects->SpawnShockwave(Vector3(m_PlayerPos.x, 0.05f, m_PlayerPos.z), 4.0f, true);
			effects->SpawnEmbers(bossChest, 80, 2.0f, SparkStyle::Damage);
			effects->SpawnHitSparks(bossChest, ToBoss(), 40, true);
			effects->SpawnColoredFlash(bossChest, 4.0f, XMFLOAT3(1.0f, 0.55f, 0.30f), 0.4f);
			effects->SpawnDebris(bossFeet, 24, 1.6f);
		}
		if (camera)
		{
			camera->AddShake(0.75f, 0.7f);
			camera->AddFovKick(-0.08f);
		}
		if (light) light->Flash(1.0f, 0.6f, XMFLOAT3(1.0f, 0.70f, 0.50f));
		BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::HitHeavy, 0.7f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Guard, 0.4f, 0.7f);
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.8f, 0.8f);

		// 浮いていた瓦礫は外へ吹き飛ぶ
		for (Rock& r : m_Rocks)
		{
			Vector3 out(r.pos.x - m_PlayerPos.x, 0.0f, r.pos.z - m_PlayerPos.z);
			if (out.length() < 0.001f) out = Vector3(1.0f, 0.0f, 0.0f);
			out.normalize();
			r.vel = out * RandomRange(5.0f, 9.0f) + Vector3(0.0f, RandomRange(2.0f, 5.0f), 0.0f);
			r.flying = true;
		}
	}
	if (m_Step >= 4)
	{
		float after = t - kHit;
		m_PillarTime = after;
		m_BladeGrow = 1.0f - Smooth(after / 0.45f);       // 光の刃はほどけて消える
		m_Heat = 1.0f - Saturate(after / 2.8f);            // 床の亀裂は冷えていく
		if (fx) fx->SetWindBoost(1.0f - Smooth(after / 1.4f));
		boss->SetTitleImpact(expf(-after * 2.2f));
		if (m_Step == 4 && after > 0.6f)
		{
			m_Step = 5;
			if (light) light->SetOverrideMood(false);
		}
	}

	// ---- 光源: 胸の赤い光 / 光の刃 / ボスに立つ光の柱 ----
	if (m_Awaken > 0.01f)
	{
		float k = m_Awaken * (0.8f + 0.2f * sinf(m_Time * 9.0f));
		Renderer::AddPointLight(XMFLOAT3(chest.x, chest.y, chest.z), XMFLOAT3(2.2f * k, 0.45f * k, 0.12f * k), 5.0f);
	}
	if (m_BladeGrow > 0.01f)
	{
		Vector3 mid = (m_BladeBase + m_BladeEnd) * 0.5f;
		Renderer::AddPointLight(XMFLOAT3(mid.x, mid.y, mid.z), XMFLOAT3(2.6f * m_BladeGrow, 0.6f * m_BladeGrow, 0.15f * m_BladeGrow), 10.0f);
	}
	if (m_PillarTime >= 0.0f && m_PillarTime < 1.6f)
	{
		float k = 1.0f - m_PillarTime / 1.6f;
		Renderer::AddPointLight(XMFLOAT3(m_BossPos.x, m_BossPos.y + 3.0f, m_BossPos.z - 1.5f), XMFLOAT3(3.0f * k, 1.6f * k, 0.8f * k), 14.0f);
	}

	if (t >= kEnd) Finish();
}

// ---------------------------------------------------------------------------
// カメラ: 正面の寄り → 見上げる構図 → 肩越しにボスを狙う → 元の経路へ戻る
// ---------------------------------------------------------------------------
void TitleAwaken::UpdateCamera()
{
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;
	float t = m_Time;

	Vector3 f(sinf(m_StartYaw), 0.0f, cosf(m_StartYaw));
	Vector3 r(f.z, 0.0f, -f.x);
	Vector3 tb = ToBoss();
	Vector3 rb(tb.z, 0.0f, -tb.x);
	const Vector3& p = m_PlayerPos;

	// 1) 正面から胸元へ寄る
	Vector3 pos1 = p + f * 2.9f + r * 0.7f + Vector3(0.0f, 1.15f, 0.0f);
	Vector3 tgt1 = p + Vector3(0.0f, 1.1f, 0.0f);
	// 2) 覚醒: 低い位置から見上げる
	Vector3 pos2 = p + f * 2.6f + r * -0.4f + Vector3(0.0f, 0.35f, 0.0f);
	Vector3 tgt2 = p + Vector3(0.0f, 1.7f, 0.0f);
	// 3) 肩越しにボスを狙う(光の刃が画面を縦に貫く)
	Vector3 pos3 = p - tb * 3.8f + rb * 1.5f + Vector3(0.0f, 2.2f, 0.0f);
	Vector3 tgt3 = m_BossPos + Vector3(0.0f, 2.6f, 0.0f);

	Vector3 pos;
	Vector3 tgt;
	float fov;
	if (t < kBurst)
	{
		pos = pos1; tgt = tgt1; fov = -0.12f;
	}
	else if (t < kTurnStart)
	{
		float u = Smooth((t - kBurst) / 0.35f);
		pos = LerpV(pos1, pos2, u); tgt = LerpV(tgt1, tgt2, u); fov = -0.12f + 0.10f * u;
	}
	else
	{
		float u = Smooth((t - kTurnStart) / 0.7f);
		pos = LerpV(pos2, pos3, u); tgt = LerpV(tgt2, tgt3, u); fov = -0.02f + 0.17f * u;
	}

	float weight = Smooth(t / 0.6f);
	if (t > kHit + 0.9f) weight *= 1.0f - Smooth((t - (kHit + 0.9f)) / 1.4f);
	camera->SetShowcaseOverride(pos, tgt, weight, fov);
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void TitleAwaken::BindBuffer(D3D11_PRIMITIVE_TOPOLOGY topology)
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetInputLayout(BlockMesh::GetVertexLayout());
	context->VSSetShader(BlockMesh::GetVertexShader(), NULL, 0);
	context->PSSetShader(BlockMesh::GetPixelShader(), NULL, 0);
	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &m_DynamicBuffer, &stride, &offset);
	context->IASetPrimitiveTopology(topology);
}

void TitleAwaken::SetAdditive(bool on)
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (on)
	{
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		context->OMSetBlendState(m_AdditiveBlend, blendFactor, 0xffffffff);
		context->OMSetDepthStencilState(m_NoWriteState, 0);
	}
	else
	{
		Renderer::SetATCEnable(false);
		Renderer::SetDepthEnable(true);
	}
}

void TitleAwaken::DrawCape()
{
	const Cape& c = m_Cape;
	if (!c.active || !m_DynamicBuffer) return;

	std::vector<Vector3> normals(c.pos.size());
	for (int r = 0; r < c.rows; r++)
	{
		for (int k = 0; k < c.cols; k++)
		{
			int l = r * c.cols + (k > 0 ? k - 1 : k);
			int rr = r * c.cols + (k < c.cols - 1 ? k + 1 : k);
			int u = (r > 0 ? r - 1 : r) * c.cols + k;
			int d = (r < c.rows - 1 ? r + 1 : r) * c.cols + k;
			Vector3 n = Vector3::cross(c.pos[rr] - c.pos[l], c.pos[d] - c.pos[u]);
			if (n.length() < 0.0001f) n = Vector3(0.0f, 1.0f, 0.0f);
			n.normalize();
			if (n.y < -0.2f) n = n * -1.0f;
			normals[r * c.cols + k] = n;
		}
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(Renderer::GetDeviceContext()->Map(m_DynamicBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	VERTEX_3D* v = (VERTEX_3D*)mapped.pData;
	int written = 0;
	auto put = [&](int r, int k)
	{
		int i = r * c.cols + k;
		float vv = (float)r / (float)(c.rows - 1);
		VERTEX_3D& o = v[written++];
		o.Position = XMFLOAT3(c.pos[i].x, c.pos[i].y, c.pos[i].z);
		o.Normal = XMFLOAT3(normals[i].x, normals[i].y, normals[i].z);
		// 上は黒に近い深紅、裾ほど赤く(裾は焦げて火がくすぶる色)
		o.Diffuse = XMFLOAT4(0.10f + 0.30f * vv * vv, 0.015f + 0.02f * vv, 0.02f, 1.0f);
		o.TexCoord = XMFLOAT2(0.0f, 0.0f);
	};
	for (int r = 0; r < c.rows - 1 && written + 6 <= kMaxVertices; r++)
	{
		for (int k = 0; k < c.cols - 1 && written + 6 <= kMaxVertices; k++)
		{
			put(r, k); put(r, k + 1); put(r + 1, k);
			put(r + 1, k); put(r, k + 1); put(r + 1, k + 1);
		}
	}
	Renderer::GetDeviceContext()->Unmap(m_DynamicBuffer, 0);

	BindBuffer(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	Renderer::SetWorldMatrix(XMMatrixIdentity());
	MATERIAL m{};
	m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m.Emission = XMFLOAT4(0.05f * m_Awaken, 0.005f * m_Awaken, 0.0f, 0.0f);
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	Renderer::GetDeviceContext()->Draw(written, 0);

	// 裾のくすぶる火(加算の小さな光)
	BlockMesh::Begin();
	SetAdditive(true);
	int last = (c.rows - 1) * c.cols;
	for (int k = 0; k < c.cols; k++)
	{
		const Vector3& p = c.pos[last + k];
		float flick = 0.6f + 0.4f * sinf(m_Time * 13.0f + k * 1.7f);
		BlockMesh::DrawBox(XMFLOAT3(p.x, p.y, p.z), XMFLOAT3(0.07f, 0.07f, 0.07f), m_Time * 2.0f + k,
			XMFLOAT4(1.0f, 0.35f, 0.08f, 0.8f * flick * m_Awaken), XMFLOAT3(1.2f * flick * m_Awaken, 0.25f * flick * m_Awaken, 0.0f));
	}
	SetAdditive(false);
}

void TitleAwaken::DrawBlade()
{
	if (m_BladeGrow <= 0.01f) return;

	Vector3 span = m_BladeEnd - m_BladeBase;
	float length = span.length();
	if (length < 0.01f) return;
	Vector3 dir = span * (1.0f / length);
	Vector3 tb = ToBoss();
	Vector3 side = Vector3::cross(dir, tb);
	if (side.length() < 0.1f) side = Vector3::cross(dir, Vector3(0.0f, 1.0f, 0.0f));
	side.normalize();
	Vector3 normal = Vector3::cross(side, dir);
	normal.normalize();

	const int segments = 10;
	float g = m_BladeGrow;
	float pulse = 1.0f + 0.08f * sinf(m_Time * 31.0f);

	// 刃の形: 根元から先へ、最後の3区画で細くして切っ先を作る
	auto widthAt = [&](int i) -> float
	{
		if (i < segments - 3) return 1.0f;
		return (float)(segments - i) / 3.0f * 0.85f;
	};

	BlockMesh::Begin();

	// 芯(不透明・強く発光)
	for (int i = 0; i < segments; i++)
	{
		float a0 = (float)i / segments;
		float a1 = (float)(i + 1) / segments;
		Vector3 center = m_BladeBase + span * ((a0 + a1) * 0.5f);
		float w = 0.20f * widthAt(i) * g;
		XMMATRIX world = AxisBox(side * w, dir * (length * (a1 - a0) + 0.01f), normal * 0.05f, center);
		BlockMesh::Draw(world, XMFLOAT4(0.15f, 0.03f, 0.02f, 1.0f), XMFLOAT3(3.0f * g, 0.75f * g, 0.25f * g));
	}

	// 外側の光(加算で3層)
	SetAdditive(true);
	const float shellWidth[3] = { 0.55f, 1.05f, 1.9f };
	const float shellAlpha[3] = { 0.42f, 0.20f, 0.09f };
	for (int s = 0; s < 3; s++)
	{
		for (int i = 0; i < segments; i++)
		{
			float a0 = (float)i / segments;
			float a1 = (float)(i + 1) / segments;
			Vector3 center = m_BladeBase + span * ((a0 + a1) * 0.5f);
			float w = shellWidth[s] * widthAt(i) * g * pulse;
			XMMATRIX world = AxisBox(side * w, dir * (length * (a1 - a0) + 0.01f), normal * (0.06f + 0.10f * s), center);
			BlockMesh::Draw(world, XMFLOAT4(1.0f, 0.28f, 0.08f, shellAlpha[s] * g), XMFLOAT3(0.0f, 0.0f, 0.0f));
		}
	}
	SetAdditive(false);
}

void TitleAwaken::DrawTrail()
{
	if (m_Trail.size() < 2 || !m_DynamicBuffer) return;

	D3D11_MAPPED_SUBRESOURCE mapped;
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (FAILED(context->Map(m_DynamicBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	VERTEX_3D* v = (VERTEX_3D*)mapped.pData;
	int written = 0;
	for (const TrailSample& s : m_Trail)
	{
		if (written + 2 > kMaxVertices) break;
		float age = Saturate((m_Time - s.time) / 0.40f);
		float a = (1.0f - age) * (1.0f - age);
		XMFLOAT4 c(1.0f, 0.35f + 0.3f * (1.0f - age), 0.12f, 0.75f * a);
		VERTEX_3D& v0 = v[written++];
		v0.Position = XMFLOAT3(s.base.x, s.base.y, s.base.z);
		v0.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
		v0.Diffuse = XMFLOAT4(c.x, c.y, c.z, c.w * 0.3f);
		v0.TexCoord = XMFLOAT2(0.0f, 0.0f);
		VERTEX_3D& v1 = v[written++];
		v1.Position = XMFLOAT3(s.tip.x, s.tip.y, s.tip.z);
		v1.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
		v1.Diffuse = c;
		v1.TexCoord = XMFLOAT2(0.0f, 0.0f);
	}
	context->Unmap(m_DynamicBuffer, 0);

	BindBuffer(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Renderer::SetWorldMatrix(XMMatrixIdentity());
	MATERIAL m{};
	m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	SetAdditive(true);
	context->Draw(written, 0);
	SetAdditive(false);
}

void TitleAwaken::DrawFissure(const Fissure& f, float width)
{
	if (f.points.size() < 2 || m_Heat <= 0.01f) return;
	float grow = Saturate((m_Time - f.startTime) / f.growTime);
	if (grow <= 0.0f) return;

	int segs = (int)f.points.size() - 1;
	float reach = grow * segs;
	XMFLOAT3 heat = HeatColor(m_Heat);

	for (int pass = 0; pass < 2; pass++)
	{
		if (pass == 1) SetAdditive(true);
		for (int i = 0; i < segs; i++)
		{
			float part = Saturate(reach - (float)i);
			if (part <= 0.0f) break;
			Vector3 a = f.points[i];
			Vector3 b = a + (f.points[i + 1] - a) * part;
			Vector3 d = b - a;
			float len = sqrtf(d.x * d.x + d.z * d.z);
			if (len < 0.001f) continue;
			float yaw = atan2f(-d.z, d.x);
			// 根元ほど太い
			float w = width * (1.0f - 0.5f * (float)i / (float)segs);
			XMMATRIX world;
			if (pass == 0)
			{
				world = XMMatrixScaling(len + 0.02f, 0.03f, w) * XMMatrixRotationY(yaw) * XMMatrixTranslation((a.x + b.x) * 0.5f, a.y, (a.z + b.z) * 0.5f);
				BlockMesh::Draw(world, XMFLOAT4(0.04f, 0.02f, 0.02f, 1.0f), heat);
			}
			else
			{
				world = XMMatrixScaling(len + 0.1f, 0.02f, w * 5.0f) * XMMatrixRotationY(yaw) * XMMatrixTranslation((a.x + b.x) * 0.5f, a.y + 0.01f, (a.z + b.z) * 0.5f);
				BlockMesh::Draw(world, XMFLOAT4(1.0f, 0.30f, 0.08f, 0.22f * m_Heat), XMFLOAT3(0.0f, 0.0f, 0.0f));
			}
		}
	}
	SetAdditive(false);
}

void TitleAwaken::DrawGroundRing()
{
	if (m_Awaken <= 0.01f || m_Time > kCalmEnd || !m_DynamicBuffer) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(context->Map(m_DynamicBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	VERTEX_3D* v = (VERTEX_3D*)mapped.pData;
	int written = 0;
	const int n = 64;
	float radius = 1.0f + 0.25f * m_Awaken + 0.06f * sinf(m_Time * 6.0f);
	float width = 0.10f + 0.12f * m_Awaken;
	float a = 0.8f * m_Awaken;
	for (int i = 0; i <= n; i++)
	{
		// 円をパラメトリックに: (r cosθ, r sinθ)。半径は少し波打たせる
		float th = (float)i / (float)n * XM_2PI;
		float wave = 1.0f + 0.05f * sinf(th * 5.0f + m_Time * 3.0f);
		Vector3 dirv(cosf(th), 0.0f, sinf(th));
		Vector3 in = m_PlayerPos + dirv * (radius * wave - width);
		Vector3 out = m_PlayerPos + dirv * (radius * wave + width);
		VERTEX_3D& v0 = v[written++];
		v0.Position = XMFLOAT3(in.x, 0.06f, in.z);
		v0.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
		v0.Diffuse = XMFLOAT4(1.0f, 0.25f, 0.06f, a);
		v0.TexCoord = XMFLOAT2(0.0f, 0.0f);
		VERTEX_3D& v1 = v[written++];
		v1.Position = XMFLOAT3(out.x, 0.06f, out.z);
		v1.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
		v1.Diffuse = XMFLOAT4(1.0f, 0.25f, 0.06f, 0.0f);
		v1.TexCoord = XMFLOAT2(0.0f, 0.0f);
	}
	context->Unmap(m_DynamicBuffer, 0);

	BindBuffer(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Renderer::SetWorldMatrix(XMMatrixIdentity());
	MATERIAL m{};
	m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	SetAdditive(true);
	context->Draw(written, 0);
	SetAdditive(false);
}

void TitleAwaken::DrawPillar()
{
	if (m_PillarTime < 0.0f || m_PillarTime > 1.6f) return;
	float t = m_PillarTime;
	float r = 0.6f + 2.2f * EaseOutCubic(Saturate(t / 0.3f));
	float a = (1.0f - t / 1.6f);
	a *= a;
	float h = 44.0f;
	Vector3 c(m_BossPos.x, m_BossPos.y + h * 0.5f - 0.5f, m_BossPos.z);

	BlockMesh::Begin();
	SetAdditive(true);
	for (int k = 0; k < 3; k++)
	{
		float yaw = k * (XM_PI / 6.0f) + t * 0.8f;
		BlockMesh::DrawBox(XMFLOAT3(c.x, c.y, c.z), XMFLOAT3(r, h, r), yaw, XMFLOAT4(1.0f, 0.40f, 0.12f, 0.30f * a));
	}
	BlockMesh::DrawBox(XMFLOAT3(c.x, c.y, c.z), XMFLOAT3(r * 0.28f, h, r * 0.28f), t * 2.0f, XMFLOAT4(1.0f, 0.90f, 0.75f, 0.85f * a));
	SetAdditive(false);
}

void TitleAwaken::DrawRocks()
{
	if (m_Rocks.empty()) return;
	float fade = 1.0f - Saturate((m_Time - kCalm) / 0.8f);
	if (fade <= 0.0f) return;
	BlockMesh::Begin();
	for (const Rock& r : m_Rocks)
	{
		float s = r.size * fade;
		float spin = m_Time * r.spin;
		XMMATRIX world = XMMatrixScaling(s, s, s) * XMMatrixRotationRollPitchYaw(spin * 0.7f, spin, spin * 0.4f)
			* XMMatrixTranslation(r.pos.x, r.pos.y, r.pos.z);
		// 下側が赤く照らされた石
		BlockMesh::Draw(world, XMFLOAT4(0.24f, 0.22f, 0.21f, 1.0f), XMFLOAT3(0.20f * m_Heat, 0.04f * m_Heat, 0.0f));
	}
}

void TitleAwaken::Draw()
{
	if (!m_Active) return;

	LIGHT saved = Renderer::GetLight();

	DrawRocks();
	DrawCape();

	// ここから下は自分で光るもの(照明を切る)
	LIGHT unlit{};
	Renderer::SetLight(unlit);
	BlockMesh::Begin();
	for (const Fissure& f : m_Rings) DrawFissure(f, 0.08f);
	DrawFissure(m_Cleave, 0.16f);
	DrawGroundRing();
	DrawBlade();
	DrawTrail();
	DrawPillar();
	Renderer::SetLight(saved);
	Renderer::SetATCEnable(false);
	Renderer::SetDepthEnable(true);
}
