// rift.cpp
#include "main.h"
#include "rift.h"
#include "manager.h"
#include "Input.h"
#include "renderer.h"
#include "blockMesh.h"
#include "light.h"
#include "arena.h"
#include "Player.h"
#include "camera.h"
#include "effectManager.h"
#include "battleSound.h"
#include "menuSound.h"
#include "settingsScreen.h"
#include "pauseMenu.h"
#include "gameTime.h"
#include "subtitle.h"
#include "fieldMap.h"
#include "townUI.h"
#include "world.h"
#include "areaSound.h"
#include "progress.h"
#include <cmath>

namespace
{
	float Hash01(int a, int b)
	{
		unsigned int h = (unsigned int)(a * 73856093) ^ (unsigned int)(b * 19349663);
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
		return (float)(h & 0xFFFF) / 65535.0f;
	}
	XMFLOAT3 SphereDir(float u, float v)
	{
		float z = u * 2.0f - 1.0f;
		float a = v * XM_2PI;
		float r = sqrtf(1.0f - z * z);
		return XMFLOAT3(r * cosf(a), z, r * sinf(a));
	}
	// •‚¢‰Q‚ÌˆÊ’u(–k‚Ì‹ó‚Ì‚‚¢‚Æ‚±‚ë)
	const XMFLOAT3 kHole(-30.0f, 55.0f, 120.0f);
}

// ===========================================================================
void Rift::Init()
{
	World::SetHere(World::RiftPlace);   // ƒZ[ƒu‚µ‚½‚ÉÄŠJ‚·‚éêŠ
	GameTime::Reset();
	Arena::SetTown(true);   // ƒAƒŠ[ƒi‚Í–³‚¢(ƒJƒƒ‰‚Ì’Œ‚æ‚¯‚ğ‚µ‚È‚¢)

	// ¯–¾‚©‚è: Â”’‚¢Œõ‚ÆA‡‚Ì[‚¢‰e
	Light* light = Manager::AddGameObject<Light>();
	light->SetDirection(XMFLOAT4(0.35f, -0.75f, 0.45f, 0.0f));
	light->SetDiffuse(XMFLOAT4(0.70f, 0.78f, 1.00f, 1.0f));
	light->SetAmbient(XMFLOAT4(0.26f, 0.22f, 0.40f, 1.0f));

	Manager::AddGameObject<RiftSky>();
	FieldMap::Prepare("model\\layout\\rift.txt", false);   // ‹ó‚Ìƒh[ƒ€‚Í•`‚©‚È‚¢(¯‚Ì‹ó‚Í RiftSky)
	Manager::AddGameObject<FieldMap>();
	Camera::SetFarClip(FieldMap::kOutdoorFarClip);

	Vector3 spawn(0.0f, 0.0f, -11.0f);
	float yaw = 0.0f;
	World::TakeSpawn(spawn, yaw);
	Player* player = Manager::AddGameObject<Player>();
	player->SetFieldMode(true);
	player->SetTownMode(false);
	player->SetPosition(spawn);
	player->SetYaw(yaw);

	Camera* camera = Manager::AddGameObject<Camera>();
	camera->SetMode(Camera::Mode::Battle);
	camera->SetLockOn(false);
	camera->SetFollowYaw(yaw);

	Manager::AddGameObject<EffectManager>();
	Manager::AddGameObject<BattleSound>();
	Manager::AddGameObject<MenuSound>();
	Manager::AddGameObject<TownUI>();
	// Ã‚©‚Å•s‰¸‚È‹È‚ÆA’á‚¢‚¤‚È‚è(‰¹Œ¹‚ª–³‚¯‚ê‚Î–Â‚ç‚È‚¢)
	Manager::AddGameObject<AreaSound>()->Setup("abandoned_hospital", 0.55f, "Fluorescent_Light-Noise01-5", 0.12f);
	Manager::AddGameObject<SettingsScreen>();
	Manager::AddGameObject<PauseMenu>();

	bool first = !Progress::IsDiscovered(3);
	Progress::MarkDiscovered(3);
	TownUI::ShowAreaTitle("‹·ŠÔ‚Ì¢ŠE", first ? "‚Ì—¬‚ê‚©‚ç‚±‚Ú‚ê—‚¿‚½êŠ" : nullptr);

	Input::SetMouseCaptureEnabled(true);
}

void Rift::Uninit()
{
	Arena::SetTown(false);
	PauseMenu::SetBlocked(false);
	Subtitle::Clear();
	Input::SetMouseCaptureEnabled(false);
	GameTime::Reset();
}

void Rift::Update()
{
	if (Manager::IsPaused()) return;
	GameTime::Update();
}

// ===========================================================================
// ‹ó
// ===========================================================================
void RiftSky::Init()
{
	BlockMesh::Init();
	m_Layer = 0;   // ˆê”Ô‰œ(•‚“‡‚âl‚æ‚èæ‚É•`‚­)
}

void RiftSky::Uninit()
{
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void RiftSky::Draw()
{
	XMFLOAT3 eye, forward;
	FieldMap::GetEye(eye, forward);
	const float t = m_Time;

	// ---- 1) ¯‰_(”¼“§–¾E[“x‚È‚µ)BƒJƒƒ‰‚É‚Â‚¢‚Ä“®‚­ ----
	Renderer::SetDepthEnable(false);
	Renderer::SetATCEnable(false);
	BlockMesh::Begin();
	const XMFLOAT3 colors[4] = { XMFLOAT3(0.55f, 0.18f, 0.85f), XMFLOAT3(0.15f, 0.40f, 0.95f), XMFLOAT3(0.85f, 0.20f, 0.55f), XMFLOAT3(0.20f, 0.70f, 0.85f) };
	for (int c = 0; c < 4; c++)
	{
		XMFLOAT3 dir = SphereDir(0.45f + Hash01(c, 1) * 0.5f, Hash01(c, 2));
		for (int i = 0; i < 9; i++)
		{
			XMFLOAT3 o = SphereDir(Hash01(c * 17 + i, 3), Hash01(c * 17 + i, 4));
			float r = 4.0f + Hash01(c * 17 + i, 5) * 13.0f;
			XMFLOAT3 p(eye.x + dir.x * 150.0f + o.x * r, eye.y + dir.y * 150.0f + o.y * r, eye.z + dir.z * 150.0f + o.z * r);
			float s = 9.0f + Hash01(c * 17 + i, 6) * 10.0f;
			XMMATRIX w = XMMatrixScaling(s, s * 0.6f, s) * XMMatrixRotationRollPitchYaw(Hash01(c, i) * 3.0f, Hash01(i, c) * 3.0f + t * 0.004f, 0.0f)
				* XMMatrixTranslation(p.x, p.y, p.z);
			float k = 0.7f + Hash01(c * 17 + i, 7) * 0.8f;
			BlockMesh::Draw(w, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.10f + Hash01(c * 17 + i, 8) * 0.10f), XMFLOAT3(colors[c].x * k, colors[c].y * k, colors[c].z * k));
		}
	}
	// •‚¢‰Q‚ÌŒõ‚Ìò
	for (int k = 0; k < 3; k++)
	{
		float s = 30.0f + k * 14.0f;
		XMMATRIX w = XMMatrixScaling(s, s, s) * XMMatrixRotationRollPitchYaw(0.6f * k + t * 0.04f, 0.9f * k, 0.3f * k)
			* XMMatrixTranslation(eye.x + kHole.x, kHole.y, eye.z + kHole.z);
		BlockMesh::Draw(w, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.16f - k * 0.04f), XMFLOAT3(0.55f, 0.25f, 1.1f));
	}
	Renderer::SetDepthEnable(true);

	// ---- 2) ¯(‚Ü‚½‚½‚­¬‚³‚ÈŒõ) ----
	BlockMesh::Begin();
	for (int i = 0; i < 320; i++)
	{
		XMFLOAT3 d = SphereDir(Hash01(i, 11), Hash01(i, 12));
		float r = 170.0f + Hash01(i, 13) * 30.0f;
		float big = Hash01(i, 14);
		float s = 0.35f + big * big * 1.0f;
		float tw = 0.6f + 0.4f * sinf(t * (1.0f + Hash01(i, 15) * 3.0f) + i);
		float c = Hash01(i, 16);
		XMFLOAT3 col = (c < 0.5f) ? XMFLOAT3(1.0f, 1.0f, 1.0f) : (c < 0.8f) ? XMFLOAT3(0.65f, 0.80f, 1.0f) : XMFLOAT3(0.90f, 0.65f, 1.0f);
		XMMATRIX w = XMMatrixScaling(s, s, s) * XMMatrixRotationRollPitchYaw(0.6f, (float)i, 0.3f)
			* XMMatrixTranslation(eye.x + d.x * r, eye.y + d.y * r, eye.z + d.z * r);
		BlockMesh::Draw(w, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), XMFLOAT3(col.x * tw * 1.4f, col.y * tw * 1.4f, col.z * tw * 1.4f));
	}

	// ---- 3) •‚¢‰Q: ^‚Á•‚ÈŠj‚ÆA‰ñ‚éŒõ‚Ì‰~”Õ ----
	{
		XMFLOAT3 c(eye.x + kHole.x, kHole.y, eye.z + kHole.z);
		for (int k = 0; k < 3; k++)
		{
			XMMATRIX w = XMMatrixScaling(13.0f, 13.0f, 13.0f) * XMMatrixRotationRollPitchYaw(0.7f * k, 0.5f * k + t * 0.05f, 0.4f * k)
				* XMMatrixTranslation(c.x, c.y, c.z);
			BlockMesh::Draw(w, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
		}
		XMMATRIX frame = XMMatrixRotationRollPitchYaw(1.15f, 0.0f, 0.25f) * XMMatrixTranslation(c.x, c.y, c.z);
		const int n = 120;
		for (int i = 0; i < n; i++)
		{
			float h = Hash01(i, 21);
			float r = 15.0f + h * 16.0f;
			float speed = 0.35f * (31.0f - r) / 16.0f + 0.05f;
			float a = (float)i / (float)n * XM_2PI + t * speed;
			float s = 1.0f + Hash01(i, 22) * 1.6f;
			float hot = 1.0f - (r - 15.0f) / 16.0f;   // “à‘¤‚Ù‚Ç”’‚­”M‚¢
			XMFLOAT3 e(0.55f + 0.9f * hot, 0.30f + 0.8f * hot, 1.10f + 0.4f * hot);
			XMMATRIX w = XMMatrixScaling(s, s * 0.35f, s) * XMMatrixRotationY(a * 2.0f)
				* XMMatrixTranslation(sinf(a) * r, (Hash01(i, 23) - 0.5f) * 1.2f, cosf(a) * r) * frame;
			BlockMesh::Draw(w, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), e);
		}
	}

	// ---- 4) ‰“‚­‚ğ•Y‚¤Šâ‚Ì‚©‚¯‚ç ----
	for (int i = 0; i < 40; i++)
	{
		float a = Hash01(i, 31) * XM_2PI + t * (0.01f + Hash01(i, 32) * 0.02f);
		float r = 70.0f + Hash01(i, 33) * 60.0f;
		float y = -40.0f + Hash01(i, 34) * 70.0f + sinf(t * 0.3f + i) * 1.5f;
		float s = 1.0f + Hash01(i, 35) * 3.5f;
		XMMATRIX w = XMMatrixScaling(s, s * 0.8f, s * 1.1f) * XMMatrixRotationRollPitchYaw(t * 0.2f + i, t * 0.15f, (float)i)
			* XMMatrixTranslation(sinf(a) * r, y, cosf(a) * r);
		BlockMesh::Draw(w, XMFLOAT4(0.16f, 0.13f, 0.22f, 1.0f), XMFLOAT3(0.02f, 0.01f, 0.05f));
	}
}
