// titleFx.cpp
#include "main.h"
#include "titleFx.h"
#include "manager.h"
#include "renderer.h"
#include "blockMesh.h"
#include "light.h"
#include "Player.h"
#include "boss.h"
#include "effectManager.h"
#include "combat.h"
#include <cmath>

using namespace Combat;

namespace
{
	const int kMaxVertices = 1024;

	// ---- 布 ----
	const int kClothCols = 9;
	const int kClothRows = 18;
	const int kClothIterations = 6;   // バネの拘束を解く回数
	const float kClothDamping = 0.985f;

	// ---- モーフィング ----
	const int kMorphPoints = 160;
	const float kMorphY = 0.08f;

	// ---- 光の粒 ----
	const int kMaxWisps = 28;

	XMFLOAT4 Mix4(const XMFLOAT4& a, const XMFLOAT4& b, float t)
	{
		return XMFLOAT4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
	}

	// 閉じた折れ線を、弧長で等間隔に count 点へ再標本化する(モーフィングの頂点数をそろえる)
	std::vector<Vector3> Resample(const std::vector<Vector3>& poly, int count)
	{
		std::vector<float> acc(poly.size() + 1, 0.0f);
		for (size_t i = 0; i < poly.size(); i++)
		{
			Vector3 d = poly[(i + 1) % poly.size()] - poly[i];
			acc[i + 1] = acc[i] + d.length();
		}
		float total = acc.back();
		std::vector<Vector3> out;
		out.reserve(count);
		size_t seg = 0;
		for (int k = 0; k < count; k++)
		{
			float s = total * (float)k / (float)count;
			while (seg + 1 < acc.size() - 1 && acc[seg + 1] < s) seg++;
			float len = acc[seg + 1] - acc[seg];
			float u = (len > 0.0001f) ? (s - acc[seg]) / len : 0.0f;
			Vector3 a = poly[seg];
			Vector3 b = poly[(seg + 1) % poly.size()];
			out.push_back(a + (b - a) * u);
		}
		return out;
	}

	// 垂れ幕の模様(深紅の地に金の縁取りと剣の紋章)。u,v は 0..1
	XMFLOAT4 BannerColor(float u, float v)
	{
		const XMFLOAT4 crimson(0.42f, 0.05f, 0.04f, 1.0f);
		const XMFLOAT4 gold(0.80f, 0.58f, 0.18f, 1.0f);
		if (u < 0.08f || u > 0.92f || v < 0.06f) return gold;
		if (v > 0.90f) return XMFLOAT4(0.28f, 0.03f, 0.03f, 1.0f);
		float du = u - 0.5f;
		if (fabsf(du) < 0.07f && v > 0.24f && v < 0.74f) return gold;                // 刀身
		if (fabsf(v - 0.34f) < 0.035f && fabsf(du) < 0.24f) return gold;           // 鍔
		float ring = sqrtf(du * du + (v - 0.46f) * (v - 0.46f) * 0.30f);
		if (fabsf(ring - 0.26f) < 0.035f) return gold;                              // 輪
		return crimson;
	}
}

// ===========================================================================
void TitleFx::Init()
{
	BlockMesh::Init();
	m_Layer = 1;
	m_Time = 0.0f;

	// 門の梁の前に吊るした2枚の垂れ幕(titleSet.cpp の門: z=16.8, 梁の前面 z≒15.1)
	InitCloth(m_Cloth[0], Vector3(-4.6f, 13.4f, 14.9f), 2.4f, 7.0f, kClothCols, kClothRows);
	InitCloth(m_Cloth[1], Vector3(2.2f, 13.4f, 14.9f), 2.4f, 7.0f, kClothCols, kClothRows);
	// 落ち着くまで少し進めておく(最初の数フレームで大きく揺れないように)
	for (int i = 0; i < 90; i++)
	{
		UpdateCloth(m_Cloth[0], 1.0f / 60.0f, 0.0f);
		UpdateCloth(m_Cloth[1], 1.0f / 60.0f, 1.7f);
	}

	BuildShapes();
	m_Wisps.clear();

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

	// ステンシルシャドウ: ステンシル値が0の所にだけ描き、描いたら+1する
	// → 同じピクセルに2回目の影は描かれない(重なっても影が二重に濃くならない)
	D3D11_DEPTH_STENCIL_DESC ds{};
	ds.DepthEnable = TRUE;
	ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	ds.StencilEnable = TRUE;
	ds.StencilReadMask = 0xFF;
	ds.StencilWriteMask = 0xFF;
	ds.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
	ds.FrontFace.StencilPassOp = D3D11_STENCIL_OP_INCR_SAT;
	ds.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	ds.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;
	ds.BackFace = ds.FrontFace;
	device->CreateDepthStencilState(&ds, &m_ShadowState);

	D3D11_DEPTH_STENCIL_DESC nw{};
	nw.DepthEnable = TRUE;
	nw.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	nw.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	nw.StencilEnable = FALSE;
	device->CreateDepthStencilState(&nw, &m_NoWriteState);

	// 足元の丸影の代わりにステンシルシャドウを使う
	EffectManager::SetBlobShadows(false);
}

void TitleFx::Uninit()
{
	EffectManager::SetBlobShadows(true);
	if (m_DynamicBuffer) { m_DynamicBuffer->Release(); m_DynamicBuffer = nullptr; }
	if (m_AdditiveBlend) { m_AdditiveBlend->Release(); m_AdditiveBlend = nullptr; }
	if (m_ShadowState) { m_ShadowState->Release(); m_ShadowState = nullptr; }
	if (m_NoWriteState) { m_NoWriteState->Release(); m_NoWriteState = nullptr; }
	BlockMesh::Uninit();
	GameObject::Uninit();
}

// ---------------------------------------------------------------------------
// 布: 質点とバネ
// ---------------------------------------------------------------------------
void TitleFx::InitCloth(Cloth& c, const Vector3& topLeft, float width, float length, int cols, int rows)
{
	c.cols = cols;
	c.rows = rows;
	c.spacingX = width / (float)(cols - 1);
	c.spacingY = length / (float)(rows - 1);
	c.pos.resize(cols * rows);
	c.prev.resize(cols * rows);
	c.pin.resize(cols);
	for (int r = 0; r < rows; r++)
	{
		for (int k = 0; k < cols; k++)
		{
			Vector3 p = topLeft + Vector3(k * c.spacingX, -r * c.spacingY, 0.0f);
			c.pos[r * cols + k] = p;
			c.prev[r * cols + k] = p;
			if (r == 0) c.pin[k] = p;
		}
	}

	c.springs.clear();
	auto add = [&](int r0, int k0, int r1, int k1)
	{
		if (r1 < 0 || r1 >= rows || k1 < 0 || k1 >= cols) return;
		int a = r0 * cols + k0;
		int b = r1 * cols + k1;
		Vector3 d = c.pos[b] - c.pos[a];
		c.springs.push_back({ a, b, d.length() });
	};
	for (int r = 0; r < rows; r++)
	{
		for (int k = 0; k < cols; k++)
		{
			add(r, k, r, k + 1);     // 構造バネ(横)
			add(r, k, r + 1, k);     // 構造バネ(縦)
			add(r, k, r + 1, k + 1); // せん断バネ
			add(r, k, r + 1, k - 1);
			add(r, k, r, k + 2);     // 曲げバネ(1つ飛ばし)
			add(r, k, r + 2, k);
		}
	}
}

void TitleFx::UpdateCloth(Cloth& c, float dt, float windPhase)
{
	const Vector3 gravity(0.0f, -9.8f, 0.0f);
	float t = m_Time + windPhase;
	// 突風: ゆっくりした強弱 + 速い揺らぎ
	float gust = 2.2f + 1.6f * sinf(t * 0.7f) + 0.9f * sinf(t * 1.9f + 1.3f);
	gust += m_WindBoost * (9.0f + 4.0f * sinf(t * 6.3f)); // 覚醒演出: 主人公の方へ吸い寄せる風

	for (int r = 1; r < c.rows; r++)
	{
		for (int k = 0; k < c.cols; k++)
		{
			int i = r * c.cols + k;
			float ripple = 0.6f + 0.4f * sinf(t * 3.1f + r * 0.45f + k * 0.35f);
			Vector3 wind(0.6f * sinf(t * 0.5f), 0.0f, -gust * ripple);
			Vector3 accel = gravity + wind * (0.4f + 0.6f * (float)r / (float)c.rows);

			// Verlet積分(速度を位置の差で持つ)
			Vector3 p = c.pos[i];
			Vector3 v = (p - c.prev[i]) * kClothDamping;
			c.prev[i] = p;
			c.pos[i] = p + v + accel * (dt * dt);
		}
	}
	for (int k = 0; k < c.cols; k++) c.pos[k] = c.pin[k]; // 上の段は棒に固定

	// バネ(距離拘束)を何回か解く
	for (int it = 0; it < kClothIterations; it++)
	{
		for (const Cloth::Spring& s : c.springs)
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
		for (int k = 0; k < c.cols; k++) c.pos[k] = c.pin[k];
	}
}

// ---------------------------------------------------------------------------
// モーフィングの2つの形(円 / 剣の紋章)
// ---------------------------------------------------------------------------
void TitleFx::BuildShapes()
{
	m_ShapeCircle.clear();
	for (int i = 0; i < kMorphPoints; i++)
	{
		float a = (float)i / (float)kMorphPoints * XM_2PI;
		m_ShapeCircle.push_back(Vector3(sinf(a) * 3.0f, kMorphY, cosf(a) * 3.0f));
	}

	// 剣の輪郭(上から見て、切っ先=奥(+Z)のボスの方を向く)。切っ先から時計回り
	const float outline[][2] =
	{
		{ 0.0f, 2.9f }, { 0.32f, 2.35f }, { 0.32f, 0.35f }, { 1.35f, 0.35f }, { 1.35f, 0.0f },
		{ 0.22f, 0.0f }, { 0.22f, -1.55f }, { 0.5f, -1.75f }, { 0.5f, -2.2f }, { 0.0f, -2.55f },
		{ -0.5f, -2.2f }, { -0.5f, -1.75f }, { -0.22f, -1.55f }, { -0.22f, 0.0f }, { -1.35f, 0.0f },
		{ -1.35f, 0.35f }, { -0.32f, 0.35f }, { -0.32f, 2.35f },
	};
	std::vector<Vector3> poly;
	for (const auto& p : outline) poly.push_back(Vector3(p[0], kMorphY, p[1]));
	m_ShapeSword = Resample(poly, kMorphPoints);
}

// ---------------------------------------------------------------------------
// 光の粒: 3次ベジェ曲線 + らせん
// ---------------------------------------------------------------------------
Vector3 TitleFx::EvalWisp(const Wisp& w, float t) const
{
	float u = 1.0f - t;
	Vector3 b = w.p0 * (u * u * u) + w.p1 * (3.0f * u * u * t) + w.p2 * (3.0f * u * t * t) + w.p3 * (t * t * t);

	// 接線(ベジェの微分)に垂直な方向へ、らせん状にずらす(終点に近づくほど細く)
	Vector3 tan = (w.p1 - w.p0) * (3.0f * u * u) + (w.p2 - w.p1) * (6.0f * u * t) + (w.p3 - w.p2) * (3.0f * t * t);
	if (tan.length() < 0.0001f) return b;
	tan.normalize();
	Vector3 side = Vector3::cross(tan, Vector3(0.0f, 1.0f, 0.0f));
	if (side.length() < 0.0001f) side = Vector3(1.0f, 0.0f, 0.0f);
	side.normalize();
	Vector3 up = Vector3::cross(side, tan);
	float theta = t * XM_2PI * 2.0f + w.phase;
	return b + (side * cosf(theta) + up * sinf(theta)) * (w.radius * (1.0f - t));
}

// ===========================================================================
void TitleFx::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;

	UpdateCloth(m_Cloth[0], dt, 0.0f);
	UpdateCloth(m_Cloth[1], dt, 1.7f);

	// 光の粒: 床の紋章から主人公の剣へ
	Player* player = Manager::GetGameObject<Player>();
	Vector3 tip = player ? FromXM(player->GetBladeTip()) : Vector3(1.8f, 1.6f, -3.0f);
	m_WispTimer -= dt;
	if (m_WispTimer <= 0.0f && (int)m_Wisps.size() < ((m_WindBoost > 0.1f) ? kMaxWisps : 10))
	{
		m_WispTimer = (m_WindBoost > 0.1f) ? 0.07f : 0.35f; // 溜めの間は光の粒が剣へどんどん集まる
		float a = RandomRange(0.0f, XM_2PI);
		Wisp w;
		w.p0 = Vector3(sinf(a) * 4.3f, 0.15f, cosf(a) * 4.3f);
		w.p1 = w.p0 + Vector3(0.0f, 2.2f, 0.0f);
		w.p3 = tip;
		w.p2 = (w.p0 + tip) * 0.5f + Vector3(0.0f, 2.6f, 0.0f);
		w.t = 0.0f;
		w.speed = 1.0f / RandomRange(1.8f, 2.4f);
		w.phase = RandomRange(0.0f, XM_2PI);
		w.radius = RandomRange(0.25f, 0.5f);
		m_Wisps.push_back(w);
	}
	for (size_t i = 0; i < m_Wisps.size(); )
	{
		Wisp& w = m_Wisps[i];
		w.p3 = tip; // 剣は動くので終点を追いかける
		w.t += w.speed * dt;
		if (w.t >= 1.0f)
		{
			EffectManager* effects = EffectManager::Get();
			if (effects && (rand() % 3) == 0) effects->SpawnColoredFlash(tip, 0.45f, XMFLOAT3(1.0f, 0.8f, 0.45f), 0.15f);
			m_Wisps[i] = m_Wisps.back();
			m_Wisps.pop_back();
			continue;
		}
		i++;
	}
}

// ---------------------------------------------------------------------------
// 描画
// ---------------------------------------------------------------------------
void TitleFx::BindBuffer(D3D11_PRIMITIVE_TOPOLOGY topology)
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

void TitleFx::DrawShadows()
{
	Light* light = Manager::GetGameObject<Light>();
	XMFLOAT4 dir = light ? light->GetDirection() : XMFLOAT4(0.15f, -0.55f, -0.80f, 0.0f);

	// 平行光源のシャドウ行列(光源の位置 = 光の向きの逆、w=0)。床(y=0.03)へ投影する
	XMVECTOR plane = XMVectorSet(0.0f, 1.0f, 0.0f, -0.03f);
	XMVECTOR lightPos = XMVectorSet(-dir.x, -dir.y, -dir.z, 0.0f);
	XMMATRIX shadow = XMMatrixShadow(plane, lightPos);

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	LIGHT saved = Renderer::GetLight();
	LIGHT unlit{};
	Renderer::SetLight(unlit);
	Renderer::SetATCEnable(false); // 通常のアルファブレンド
	context->OMSetDepthStencilState(m_ShadowState, 0);

	const XMFLOAT4 color(0.0f, 0.0f, 0.02f, 0.55f);
	Player* player = Manager::GetGameObject<Player>();
	if (player) player->DrawProjectedShadow(shadow, color);
	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss) boss->DrawProjectedShadow(shadow, color);

	Renderer::SetDepthEnable(true);
	Renderer::SetLight(saved);
}

void TitleFx::DrawCloth(const Cloth& c)
{
	if (!m_DynamicBuffer) return;

	// 頂点の法線(隣の点から求める)。光が奥から来るので、法線は奥向きにそろえる(布が透けて光る見え方)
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
			if (n.length() < 0.0001f) n = Vector3(0.0f, 0.0f, 1.0f);
			n.normalize();
			if (n.z < 0.0f) n = n * -1.0f;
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
		VERTEX_3D& o = v[written++];
		o.Position = XMFLOAT3(c.pos[i].x, c.pos[i].y, c.pos[i].z);
		o.Normal = XMFLOAT3(normals[i].x, normals[i].y, normals[i].z);
		o.Diffuse = BannerColor((float)k / (float)(c.cols - 1), (float)r / (float)(c.rows - 1));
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
	m.Emission = XMFLOAT4(0.05f, 0.015f, 0.01f, 0.0f);
	m.TextureEnable = FALSE;
	Renderer::SetMaterial(m);
	Renderer::GetDeviceContext()->Draw(written, 0);

	// 吊るし棒と飾り
	BlockMesh::Begin();
	const XMFLOAT4 brass(0.55f, 0.42f, 0.18f, 1.0f);
	float width = c.spacingX * (c.cols - 1);
	Vector3 left = c.pin[0];
	BlockMesh::DrawBox(XMFLOAT3(left.x + width * 0.5f, left.y + 0.08f, left.z), XMFLOAT3(width + 0.5f, 0.12f, 0.12f), 0.0f, brass);
	BlockMesh::DrawBox(XMFLOAT3(left.x - 0.25f, left.y + 0.08f, left.z), XMFLOAT3(0.2f, 0.2f, 0.2f), 0.6f, brass);
	BlockMesh::DrawBox(XMFLOAT3(left.x + width + 0.25f, left.y + 0.08f, left.z), XMFLOAT3(0.2f, 0.2f, 0.2f), 0.6f, brass);
}

void TitleFx::DrawMorph()
{
	if (!m_DynamicBuffer || m_ShapeCircle.empty()) return;

	// 円(3秒)→ 変形(2秒)→ 剣(3秒)→ 変形(2秒)… をくり返す
	float cycle = fmodf(m_Time, 10.0f);
	float w;
	if (cycle < 3.0f) w = 0.0f;
	else if (cycle < 5.0f) w = SmoothStep01((cycle - 3.0f) / 2.0f);
	else if (cycle < 8.0f) w = 1.0f;
	else w = 1.0f - SmoothStep01((cycle - 8.0f) / 2.0f);

	const XMFLOAT4 red(1.0f, 0.25f, 0.08f, 1.0f);
	const XMFLOAT4 gold(1.0f, 0.72f, 0.30f, 1.0f);
	XMFLOAT4 color = Mix4(red, gold, w);
	float pulse = 0.75f + 0.25f * sinf(m_Time * 2.2f);

	// 頂点のモーフィング: 同じ番号の頂点どうしを補間
	std::vector<Vector3> pts(kMorphPoints);
	for (int i = 0; i < kMorphPoints; i++) pts[i] = m_ShapeCircle[i] + (m_ShapeSword[i] - m_ShapeCircle[i]) * w;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	LIGHT saved = Renderer::GetLight();
	LIGHT unlit{};
	Renderer::SetLight(unlit);
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	context->OMSetBlendState(m_AdditiveBlend, blendFactor, 0xffffffff);
	context->OMSetDepthStencilState(m_NoWriteState, 0);

	// 太くて薄い光 → 細くて明るい線 の2回描く
	const float widths[2] = { 0.32f, 0.07f };
	const float alphas[2] = { 0.30f, 1.0f };
	for (int pass = 0; pass < 2; pass++)
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (FAILED(context->Map(m_DynamicBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) break;
		VERTEX_3D* v = (VERTEX_3D*)mapped.pData;
		int written = 0;
		for (int k = 0; k <= kMorphPoints && written + 2 <= kMaxVertices; k++)
		{
			int i = k % kMorphPoints;
			Vector3 prev = pts[(i + kMorphPoints - 1) % kMorphPoints];
			Vector3 next = pts[(i + 1) % kMorphPoints];
			Vector3 tan = next - prev;
			tan.y = 0.0f;
			if (tan.length() < 0.0001f) tan = Vector3(1.0f, 0.0f, 0.0f);
			tan.normalize();
			Vector3 n(tan.z, 0.0f, -tan.x);
			Vector3 a = pts[i] - n * widths[pass];
			Vector3 b = pts[i] + n * widths[pass];
			XMFLOAT4 c(color.x * pulse, color.y * pulse, color.z * pulse, alphas[pass]);
			VERTEX_3D& va = v[written++];
			va.Position = XMFLOAT3(a.x, a.y, a.z);
			va.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			va.Diffuse = c;
			va.TexCoord = XMFLOAT2(0.0f, 0.0f);
			VERTEX_3D& vb = v[written++];
			vb.Position = XMFLOAT3(b.x, b.y, b.z);
			vb.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			vb.Diffuse = c;
			vb.TexCoord = XMFLOAT2(0.0f, 0.0f);
		}
		context->Unmap(m_DynamicBuffer, 0);

		BindBuffer(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		Renderer::SetWorldMatrix(XMMatrixIdentity());
		MATERIAL m{};
		m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		m.TextureEnable = FALSE;
		Renderer::SetMaterial(m);
		context->Draw(written, 0);
	}

	Renderer::SetATCEnable(false);
	Renderer::SetDepthEnable(true);
	Renderer::SetLight(saved);
}

void TitleFx::DrawWisps()
{
	BlockMesh::Begin();
	for (const Wisp& w : m_Wisps)
	{
		// 先頭 + 曲線に沿った短い尾
		for (int k = 0; k < 7; k++)
		{
			float t = w.t - k * 0.025f;
			if (t < 0.0f) break;
			Vector3 p = EvalWisp(w, t);
			float fade = 1.0f - (float)k / 7.0f;
			float appear = Saturate(w.t / 0.1f);
			float size = (0.08f - k * 0.008f) * appear;
			XMFLOAT3 glow(1.0f * fade, 0.70f * fade, 0.32f * fade);
			BlockMesh::DrawBox(XMFLOAT3(p.x, p.y, p.z), XMFLOAT3(size, size, size), m_Time * 3.0f + k,
				XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f), glow);
		}
	}
}

void TitleFx::Draw()
{
	DrawShadows();
	DrawMorph();
	DrawCloth(m_Cloth[0]);
	DrawCloth(m_Cloth[1]);
	DrawWisps();
}
