// titleLogo.cpp
#include "main.h"
#include "titleLogo.h"
#include "titleMenu.h"
#include "titleAwaken.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "camera.h"
#include "Player.h"
#include "battleSound.h"
#include "combat.h"
#include <cmath>

using namespace Combat;

namespace
{
	// ---- 画面上の配置(ピクセル。1920x1080基準) ----
	const float kLeft = 112.0f;
	const float kTop = 64.0f;
	const float kCell = 15.0f;       // 1ブロックの大きさ(ピクセル)

	// ---- 専用カメラ ----
	const float kFov = 0.45f;
	// ロゴはシーンの点光源が届かないよう、ずっと上空(y=+600)に置いて描く
	const float kOriginY = 600.0f;

	// ---- タイムライン(titleMenu.cpp の kLogoStart / kHitTime と合わせる) ----
	const float kLogoStart = 0.5f;
	const float kHitTime = 2.0f;

	// 5x7のドット文字
	struct Glyph { char ch; const char* rows[7]; };
	const Glyph kGlyphs[] =
	{
		{ 'D', { "####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####." } },
		{ 'R', { "####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#" } },
		{ 'E', { "#####", "#....", "#....", "####.", "#....", "#....", "#####" } },
		{ 'A', { "..#..", ".#.#.", "#...#", "#####", "#...#", "#...#", "#...#" } }, // 刃先のように尖らせたA
		{ 'B', { "####.", "#...#", "#...#", "####.", "#...#", "#...#", "####." } },
		{ 'L', { "#....", "#....", "#....", "#....", "#....", "#....", "#####" } },
	};

	const Glyph* FindGlyph(char c)
	{
		for (const Glyph& g : kGlyphs) if (g.ch == c) return &g;
		return nullptr;
	}

	// 位置から決まる疑似乱数(毎回同じ形になるように)
	float Hash(int x, int y, int salt)
	{
		unsigned int h = (unsigned int)(x * 73856093) ^ (unsigned int)(y * 19349663) ^ (unsigned int)(salt * 83492791);
		h ^= h >> 13;
		h *= 0x5bd1e995;
		h ^= h >> 15;
		return (float)(h & 0xffff) / 65535.0f;
	}

	float Smooth(float t) { return SmoothStep01(Saturate(t)); }

	// ---- ロゴ斬り(ネタ演出)のタイムライン(秒) ----
	const float kGagCut = 0.20f;      // 主人公の振り下ろしが「画面に届いた」瞬間
	const float kGagRebuild = 3.0f;   // ブロックが降ってきて組み直し始める
	const float kGagEnd = 4.9f;
	const float kGagGravity = 70.0f;  // ブロック/秒^2(1ブロック=15ピクセル)

	// 斬る線: ロゴの中央を、左下から右上へ少し傾けて通る
	const float kCutSlope = 0.18f;

	// ばね(減衰振動)で上から落ちて収まる: y(t) = A * e^(-ζωt) * cos(ω_d t)
	float SpringDrop(float local)
	{
		const float A = 7.0f;
		const float omega = 17.0f;
		const float zeta = 0.42f;
		float wd = omega * sqrtf(1.0f - zeta * zeta);
		return A * expf(-zeta * omega * local) * cosf(wd * local);
	}

	// ピクセル座標 → ロゴ空間(カメラの正面の平面 z=0 の上)
	float HalfHeight() { return 540.0f / kCell; }                       // 画面の縦半分に入るブロック数
	float CameraDistance() { return HalfHeight() / tanf(kFov * 0.5f); }
}

void TitleLogo::Init()
{
	BlockMesh::Init();
	m_Layer = 8; // 3Dのシーン(エフェクト・霧)を描き終えた後、文字やメニュー(レイヤー10)の前
	Build();
}

void TitleLogo::Uninit()
{
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void TitleLogo::Build()
{
	m_Blocks.clear();
	const char* word = "DREADBLADE";
	const int letters = 10;
	const int glyphW = 5;
	const int totalCols = letters * glyphW + (letters - 1);

	auto toLogo = [&](float col, float row) -> Vector3
	{
		float px = kLeft + kCell * (col + 0.5f);
		float py = kTop + kCell * (row + 0.5f);
		return Vector3((px - 960.0f) / kCell, (540.0f - py) / kCell + kOriginY, 0.0f);
	};

	for (int li = 0; li < letters; li++)
	{
		const Glyph* g = FindGlyph(word[li]);
		if (!g) continue;
		bool dread = (li < 5);
		int colBase = li * (glyphW + 1);
		for (int row = 0; row < 7; row++)
		{
			for (int c = 0; c < glyphW; c++)
			{
				if (g->rows[row][c] != '#') continue;
				int col = colBase + c;
				Block b;
				b.home = toLogo((float)col, (float)row);
				b.home.z = (Hash(col, row, 1) - 0.5f) * 0.28f; // 奥行きを少しだけ不ぞろいに
				float worn = Hash(col, row, 2);
				float s = (worn < 0.07f) ? 0.78f : 0.93f;      // ところどころ欠けて小さいブロック
				b.size = XMFLOAT3(s, s, 0.93f + Hash(col, row, 3) * 0.25f);
				float v = (Hash(col, row, 4) - 0.5f) * 0.06f;
				if (dread)
				{
					// 焼けた黒鉄。ごく一部だけ、内側が赤くくすぶる
					b.color = XMFLOAT4(0.17f + v, 0.155f + v, 0.16f + v, 1.0f);
					float hot = Hash(col, row, 5);
					b.ember = (hot < 0.10f) ? XMFLOAT3(0.28f, 0.05f, 0.0f) : XMFLOAT3(0.0f, 0.0f, 0.0f);
				}
				else
				{
					// 鋼
					b.color = XMFLOAT4(0.44f + v, 0.45f + v, 0.48f + v, 1.0f);
					b.ember = XMFLOAT3(0.0f, 0.0f, 0.0f);
				}
				// 左の文字から順に落ちてくる(少しばらつかせる)
				b.start = kLogoStart + (float)col / (float)totalCols * 1.0f + Hash(col, row, 6) * 0.12f;
				b.sword = false;
				b.phase = Hash(col, row, 7) * XM_2PI;
				m_Blocks.push_back(b);
			}
		}
	}

	// ---- 文字の下に寝かせた大剣(柄が左、切っ先が右) ----
	const float swordRow = 8.6f;
	const XMFLOAT4 grip(0.22f, 0.13f, 0.08f, 1.0f);
	const XMFLOAT4 bronze(0.42f, 0.30f, 0.15f, 1.0f);
	const XMFLOAT4 steel(0.50f, 0.51f, 0.55f, 1.0f);
	auto addSword = [&](float col, float row, const XMFLOAT3& size, const XMFLOAT4& color)
	{
		Block b;
		b.home = toLogo(col, row);
		b.home.z = 0.25f; // 文字より少し奥
		b.size = size;
		b.color = color;
		b.ember = XMFLOAT3(0.0f, 0.0f, 0.0f);
		b.start = kHitTime - 0.30f;
		b.sword = true;
		b.phase = 0.0f;
		m_Blocks.push_back(b);
	};
	addSword(-1.4f, swordRow, XMFLOAT3(0.9f, 0.9f, 0.9f), bronze);              // 柄頭
	for (int i = 0; i < 4; i++) addSword(-0.4f + i, swordRow, XMFLOAT3(1.0f, 0.55f, 0.55f), grip); // 柄
	for (int r = -1; r <= 1; r++) addSword(3.6f, swordRow + r, XMFLOAT3(0.8f, 1.0f, 0.8f), bronze); // 鍔
	for (int i = 0; i < totalCols - 6; i++) addSword(4.6f + i, swordRow, XMFLOAT3(1.0f, 0.62f, 0.35f), steel); // 刀身
	// 切っ先: 45度回したブロックは描画時に作れないので、小さくしたブロック2つで尖らせる
	addSword(4.6f + (totalCols - 6) - 0.1f, swordRow, XMFLOAT3(0.7f, 0.42f, 0.3f), steel);
	addSword(4.6f + (totalCols - 6) + 0.45f, swordRow, XMFLOAT3(0.45f, 0.22f, 0.25f), steel);

	// 回転の中心(ロゴ全体の中央)
	Vector3 lo(1e9f, 1e9f, 0.0f);
	Vector3 hi(-1e9f, -1e9f, 0.0f);
	for (const Block& b : m_Blocks)
	{
		if (b.home.x < lo.x) lo.x = b.home.x;
		if (b.home.y < lo.y) lo.y = b.home.y;
		if (b.home.x > hi.x) hi.x = b.home.x;
		if (b.home.y > hi.y) hi.y = b.home.y;
	}
	m_Center = (lo + hi) * 0.5f;
	m_MinX = lo.x;
	m_MaxX = hi.x;
}

// ---------------------------------------------------------------------------
// ネタ演出: ロゴ斬り
// ---------------------------------------------------------------------------
bool TitleLogo::HitTest(int mx, int my) const
{
	return mx >= 100 && mx <= 1010 && my >= 55 && my <= 225;
}

bool TitleLogo::StartGag()
{
	if (m_GagTime >= 0.0f) return false;
	m_GagTime = 0.0f;
	m_GagCutDone = false;
	m_GagSound = 0;
	for (Block& b : m_Blocks)
	{
		b.off = Vector3(0.0f, 0.0f, 0.0f);
		b.vel = Vector3(0.0f, 0.0f, 0.0f);
		b.rot = 0.0f;
		b.rotVel = 0.0f;
		b.loose = false;
	}
	BattleSound::PlayGlobal(BattleSe::SwingHeavy, 1.25f, 0.9f);
	return true;
}

void TitleLogo::BeginCut()
{
	Vector3 dir(1.0f, kCutSlope, 0.0f);
	dir.normalize();
	Vector3 c = m_Center + Vector3(0.0f, -0.5f, 0.0f);
	for (Block& b : m_Blocks)
	{
		Vector3 rel = b.home - c;
		b.upper = (dir.x * rel.y - dir.y * rel.x) > 0.0f;
		if (b.upper)
		{
			// 上半分: 斬られた面に沿って滑り出し、そのまま落ちる
			b.loose = true;
			b.vel = dir * RandomRange(4.0f, 7.0f) + Vector3(0.0f, 1.0f, 0.0f);
			b.rotVel = RandomRange(-4.0f, 4.0f);
		}
		else
		{
			// 下半分: しばらく震えてから、左から順に崩れる
			b.loose = false;
			float u = (m_MaxX > m_MinX) ? (b.home.x - m_MinX) / (m_MaxX - m_MinX) : 0.0f;
			b.fallTime = 1.35f + u * 0.5f + RandomRange(0.0f, 0.12f);
		}
	}
}

void TitleLogo::UpdateGag(float dt)
{
	float g = m_GagTime;
	Player* player = Manager::GetGameObject<Player>();

	// 主人公: 画面(こちら側)に向かって振り下ろす
	if (player)
	{
		if (g < 0.10f) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Raise, g), 30.0f);
		else if (g < kGagCut + 0.05f) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Slash, (g - 0.10f) / (kGagCut - 0.05f)), 60.0f);
		else if (g < 1.6f) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Finish, 0.0f), 12.0f);
		else if (g < 2.4f) player->SetTitleScript(true, Player::GetActPose(Player::ActPose::Planted, 0.0f), 6.0f);
		else player->SetTitleScript(false, Player::GetActPose(Player::ActPose::Planted, 0.0f), 14.0f);
	}

	if (!m_GagCutDone && g >= kGagCut)
	{
		m_GagCutDone = true;
		BeginCut();
		BattleSound::PlayGlobal(BattleSe::Guard, 1.5f, 0.8f);
		BattleSound::PlayGlobal(BattleSe::Hit, 1.2f, 0.7f);
		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera) camera->AddShake(0.12f, 0.25f);
	}

	// 効果音(落ちる・崩れる・組み直す)
	if (m_GagSound == 0 && g >= 0.85f) { m_GagSound = 1; BattleSound::PlayGlobal(BattleSe::Impact, 1.6f, 0.35f); }
	if (m_GagSound == 1 && g >= 1.40f) { m_GagSound = 2; BattleSound::PlayGlobal(BattleSe::Impact, 1.3f, 0.5f); }
	if (m_GagSound == 2 && g >= 1.75f) { m_GagSound = 3; BattleSound::PlayGlobal(BattleSe::Impact, 1.1f, 0.4f); }
	if (m_GagSound >= 3 && m_GagSound < 9 && g >= kGagRebuild + 0.15f * (m_GagSound - 3))
	{
		m_GagSound++;
		BattleSound::PlayGlobal(BattleSe::Guard, 2.2f, 0.18f); // カタカタと積み直す音
	}
	if (m_GagSound == 9 && g >= kGagRebuild + 1.35f) { m_GagSound = 10; BattleSound::PlayGlobal(BattleSe::Guard, 0.62f, 0.8f); }

	// 落下(重力のみの簡単な運動)
	if (m_GagCutDone && g < kGagRebuild)
	{
		for (Block& b : m_Blocks)
		{
			if (!b.loose)
			{
				if (b.upper || g < b.fallTime) continue;
				b.loose = true;
				b.vel = Vector3(RandomRange(-3.0f, 3.0f), RandomRange(1.0f, 5.0f), RandomRange(-2.0f, 0.0f));
				b.rotVel = RandomRange(-5.0f, 5.0f);
			}
			// 上半分は斬られた直後の一瞬だけ、重力なしで滑る
			if (!(b.upper && g < kGagCut + 0.18f)) b.vel.y -= kGagGravity * dt;
			b.off += b.vel * dt;
			b.rot += b.rotVel * dt;
		}
	}
}

void TitleLogo::Update()
{
	if (m_GagTime < 0.0f) return;
	const float dt = 1.0f / 60.0f;
	m_GagTime += dt;
	UpdateGag(dt);
	if (m_GagTime >= kGagEnd)
	{
		m_GagTime = -1.0f;
		Player* player = Manager::GetGameObject<Player>();
		if (player) player->SetTitleScript(false, Player::GetActPose(Player::ActPose::Planted, 0.0f), 14.0f);
	}
}

void TitleLogo::Draw()
{
	TitleMenu* menu = Manager::GetGameObject<TitleMenu>();
	if (!menu || m_Blocks.empty()) return;
	float t = menu->GetTime();
	if (t < kLogoStart) return;

	TitleAwaken* awaken = Manager::GetGameObject<TitleAwaken>();
	float alpha = 1.0f - (awaken ? awaken->GetUiHide() : 0.0f);
	if (menu->IsStarting()) alpha *= 1.0f - Saturate(menu->GetStartTimer() / 0.3f);
	if (alpha <= 0.01f) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();

	// シーンの奥行きは使わない(ロゴは常に手前)。深度だけ消してから描く
	{
		ID3D11RenderTargetView* rtv = nullptr;
		ID3D11DepthStencilView* dsv = nullptr;
		context->OMGetRenderTargets(1, &rtv, &dsv);
		if (dsv)
		{
			context->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
			dsv->Release();
		}
		if (rtv) rtv->Release();
	}

	// 専用カメラ: 画面の中央を正面から見る。ロゴは左上にあるので少し斜めから見える
	float dist = CameraDistance();
	XMMATRIX view = XMMatrixLookAtLH(XMVectorSet(0.0f, kOriginY, -dist, 1.0f), XMVectorSet(0.0f, kOriginY, 0.0f, 1.0f), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
	XMMATRIX proj = XMMatrixPerspectiveFovLH(kFov, (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, dist * 0.5f, dist * 1.5f);
	Renderer::SetViewMatrix(view);
	Renderer::SetProjectionMatrix(proj);

	// 専用の照明: 左上の手前から。暗い面も文字の形が読める程度の環境光
	LIGHT saved = Renderer::GetLight();
	LIGHT light{};
	light.Enable = TRUE;
	light.IsSpot = FALSE;
	XMVECTOR dir = XMVector3Normalize(XMVectorSet(0.50f, -0.62f, 0.60f, 0.0f));
	XMStoreFloat4(&light.Direction, dir);
	light.Diffuse = XMFLOAT4(1.05f, 0.96f, 0.88f, 1.0f);
	light.Ambient = XMFLOAT4(0.20f, 0.18f, 0.20f, 1.0f);
	Renderer::SetLight(light);
	Renderer::SetATCEnable(false);
	Renderer::SetDepthEnable(true);

	// 全体のゆっくりした傾き(立体だと分かる程度)
	float sway = t - kHitTime;
	if (sway < 0.0f) sway = 0.0f;
	float yaw = 0.07f * sinf(sway * 0.33f);
	float pitch = 0.035f * sinf(sway * 0.25f + 1.0f);
	XMMATRIX tilt = XMMatrixTranslation(-m_Center.x, -m_Center.y, -m_Center.z)
		* XMMatrixRotationRollPitchYaw(pitch, yaw, 0.0f)
		* XMMatrixTranslation(m_Center.x, m_Center.y, m_Center.z);

	// 完成の瞬間の小さな揺れ
	float jolt = 0.0f;
	if (t > kHitTime && t < kHitTime + 0.4f) jolt = sinf((t - kHitTime) * 60.0f) * 0.12f * (1.0f - (t - kHitTime) / 0.4f);

	// 横切る光(控えめ)
	float shineT = (t - menu->GetShineStart()) / 1.1f;
	float shineX = -1e9f;
	if (shineT >= 0.0f && shineT <= 1.0f) shineX = (m_Center.x - 36.0f) + 72.0f * Smooth(shineT);

	BlockMesh::Begin();
	for (const Block& b : m_Blocks)
	{
		float local = t - b.start;
		float g = m_GagTime;
		if (g >= kGagRebuild)
		{
			// ネタ演出の組み直し: 起動時と同じ順番・同じばねで、もう一度降ってくる
			local = g - (kGagRebuild + (b.start - kLogoStart) * 0.8f);
		}
		if (local < 0.0f) continue;

		Vector3 p = b.home;
		float spin = 0.0f;
		float tumble = 0.0f;
		if (g >= kGagCut && g < kGagRebuild)
		{
			// ロゴ斬り: 落下中のずれと回転。崩れる前の下半分は小刻みに震える
			p += b.off;
			tumble = b.rot;
			if (!b.loose && !b.upper)
			{
				float shake = (g < b.fallTime) ? Saturate((g - kGagCut) / 0.3f) * 0.07f : 0.0f;
				p.x += sinf(g * 70.0f + b.phase * 5.0f) * shake;
				p.y += cosf(g * 63.0f + b.phase * 3.0f) * shake;
			}
			if (p.y < kOriginY - 60.0f) continue; // 画面の外へ落ちきった
		}
		else if (b.sword)
		{
			// 大剣: 左から滑り込む(イーズアウト)
			float u = Saturate(local / 0.30f);
			float e = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
			p.x -= (1.0f - e) * 70.0f;
		}
		else
		{
			// 文字: 上から落ちてきて、バネ(減衰振動)で弾んで収まる
			p.y += SpringDrop(local);
			spin = 0.6f * expf(-8.0f * local) * sinf(b.phase);
		}
		p.x += jolt;

		XMFLOAT3 emission = b.ember;
		if (b.ember.x > 0.0f)
		{
			float glow = 0.6f + 0.4f * sinf(t * 1.3f + b.phase);
			emission = XMFLOAT3(b.ember.x * glow, b.ember.y * glow, 0.0f);
		}
		if (shineX > -1e8f)
		{
			float d = fabsf(p.x - shineX + (p.y - m_Center.y) * 0.6f);
			float k = (d < 4.0f) ? (1.0f - d / 4.0f) : 0.0f;
			k *= sinf(Saturate(shineT) * XM_PI) * 0.35f;
			emission = XMFLOAT3(emission.x + k, emission.y + k * 0.92f, emission.z + k * 0.82f);
		}

		XMMATRIX world = XMMatrixScaling(b.size.x, b.size.y, b.size.z)
			* XMMatrixRotationRollPitchYaw(spin * 0.5f + tumble * 0.3f, spin + tumble * 0.6f, spin * 0.3f + tumble)
			* XMMatrixTranslation(p.x, p.y, p.z)
			* tilt;
		XMFLOAT4 color(b.color.x, b.color.y, b.color.z, alpha);
		BlockMesh::Draw(world, color, emission);
	}

	// ロゴ斬りの剣閃: 斬る線に沿って一瞬で伸び、細くなって消える白い光
	if (m_GagTime >= kGagCut - 0.05f && m_GagTime < kGagCut + 0.35f)
	{
		float g = m_GagTime - (kGagCut - 0.05f);
		float grow = Saturate(g / 0.06f);
		float fade = 1.0f - Saturate((g - 0.06f) / 0.34f);
		Vector3 dir(1.0f, kCutSlope, 0.0f);
		dir.normalize();
		Vector3 c = m_Center + Vector3(0.0f, -0.5f, -1.5f);
		float len = 90.0f * grow;
		Vector3 start = c - dir * 45.0f;
		Vector3 mid = start + dir * (len * 0.5f);
		XMMATRIX world = XMMatrixScaling(len, 0.45f * fade + 0.05f, 0.2f)
			* XMMatrixRotationZ(atan2f(dir.y, dir.x))
			* XMMatrixTranslation(mid.x, mid.y, mid.z);
		BlockMesh::Draw(world, XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), XMFLOAT3(3.0f * fade, 2.8f * fade, 2.5f * fade));
	}

	// シーンのカメラと照明に戻す
	Renderer::SetLight(saved);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->Draw();
}
