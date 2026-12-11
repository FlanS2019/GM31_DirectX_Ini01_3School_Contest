// fireFx.cpp
#include "main.h"
#include "fireFx.h"
#include "renderer.h"
#include "blockMesh.h"
#include "manager.h"
#include "camera.h"
#include <cmath>

ID3D11Buffer* FireFx::s_VertexBuffer = nullptr;
ID3D11ShaderResourceView* FireFx::s_Texture = nullptr;
ID3D11BlendState* FireFx::s_AddBlend = nullptr;
ID3D11DepthStencilState* FireFx::s_DepthRead = nullptr;
std::vector<VERTEX_3D> FireFx::s_Vertices;
XMFLOAT3 FireFx::s_Right(1.0f, 0.0f, 0.0f);
XMFLOAT3 FireFx::s_Up(0.0f, 1.0f, 0.0f);

namespace
{
	const int kMaxSprites = 2048;            // 一度に描ける粒の数(超えたら分けて描く)
	const int kVerticesPerSprite = 6;
	const int kTextureSize = 64;

	float Frac(float v) { return v - floorf(v); }

	XMFLOAT3 Lerp3(const XMFLOAT3& a, const XMFLOAT3& b, float t)
	{
		return XMFLOAT3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
	}
}

void FireFx::CreateResources()
{
	ID3D11Device* device = Renderer::GetDevice();

	// 書き換えできる頂点バッファ
	D3D11_BUFFER_DESC bd{};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(VERTEX_3D) * kMaxSprites * kVerticesPerSprite;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&bd, NULL, &s_VertexBuffer);

	// 丸くぼやけた光のテクスチャ(白。アルファが中心ほど濃い)をその場で作る
	std::vector<unsigned char> pixels(kTextureSize * kTextureSize * 4);
	for (int y = 0; y < kTextureSize; y++)
	{
		for (int x = 0; x < kTextureSize; x++)
		{
			float u = ((float)x + 0.5f) / kTextureSize * 2.0f - 1.0f;
			float v = ((float)y + 0.5f) / kTextureSize * 2.0f - 1.0f;
			float r2 = u * u + v * v;
			float a = 1.0f - r2;
			if (a < 0.0f) a = 0.0f;
			a = a * a;
			unsigned char* p = &pixels[(y * kTextureSize + x) * 4];
			p[0] = p[1] = p[2] = 255;
			p[3] = (unsigned char)(a * 255.0f);
		}
	}
	D3D11_TEXTURE2D_DESC td{};
	td.Width = kTextureSize;
	td.Height = kTextureSize;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_IMMUTABLE;
	td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_SUBRESOURCE_DATA sd{};
	sd.pSysMem = pixels.data();
	sd.SysMemPitch = kTextureSize * 4;
	ID3D11Texture2D* texture = nullptr;
	if (SUCCEEDED(device->CreateTexture2D(&td, &sd, &texture)))
	{
		device->CreateShaderResourceView(texture, NULL, &s_Texture);
		texture->Release();
	}

	// 加算合成(重なるほど明るくなる)
	D3D11_BLEND_DESC blend{};
	blend.RenderTarget[0].BlendEnable = TRUE;
	blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blend.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	device->CreateBlendState(&blend, &s_AddBlend);

	// 奥行きは見るが書き込まない(手前の物には隠れ、粒どうしは隠し合わない)
	D3D11_DEPTH_STENCIL_DESC depth{};
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depth.StencilEnable = FALSE;
	device->CreateDepthStencilState(&depth, &s_DepthRead);
}

void FireFx::Begin()
{
	if (!s_VertexBuffer) CreateResources();
	s_Vertices.clear();

	// カメラの右と上(板をカメラに向けるため)
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		XMFLOAT4X4 view;
		XMStoreFloat4x4(&view, camera->GetViewMatrix());
		s_Right = XMFLOAT3(view._11, view._21, view._31);
		s_Up = XMFLOAT3(view._12, view._22, view._32);
	}
	else
	{
		s_Right = XMFLOAT3(1.0f, 0.0f, 0.0f);
		s_Up = XMFLOAT3(0.0f, 1.0f, 0.0f);
	}
}

void FireFx::AddSprite(const XMFLOAT3& position, float size, const XMFLOAT3& color)
{
	float h = size * 0.5f;
	XMFLOAT3 r(s_Right.x * h, s_Right.y * h, s_Right.z * h);
	XMFLOAT3 u(s_Up.x * h, s_Up.y * h, s_Up.z * h);
	const XMFLOAT3 corner[4] =
	{
		XMFLOAT3(position.x - r.x + u.x, position.y - r.y + u.y, position.z - r.z + u.z),
		XMFLOAT3(position.x + r.x + u.x, position.y + r.y + u.y, position.z + r.z + u.z),
		XMFLOAT3(position.x - r.x - u.x, position.y - r.y - u.y, position.z - r.z - u.z),
		XMFLOAT3(position.x + r.x - u.x, position.y + r.y - u.y, position.z + r.z - u.z),
	};
	const XMFLOAT2 uv[4] = { XMFLOAT2(0.0f, 0.0f), XMFLOAT2(1.0f, 0.0f), XMFLOAT2(0.0f, 1.0f), XMFLOAT2(1.0f, 1.0f) };
	const int order[6] = { 0, 1, 2, 2, 1, 3 };
	for (int k = 0; k < 6; k++)
	{
		VERTEX_3D v{};
		v.Position = corner[order[k]];
		v.Normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
		v.Diffuse = XMFLOAT4(color.x, color.y, color.z, 1.0f);
		v.TexCoord = uv[order[k]];
		s_Vertices.push_back(v);
	}
}

void FireFx::AddFlame(const XMFLOAT3& base, float size, float time, int seed, float strength)
{
	if (strength <= 0.0f || size <= 0.0f) return;
	const float s = size;
	const float rate = 1.6f / sqrtf(s < 0.25f ? 0.25f : s); // 大きい炎ほどゆっくり昇る
	const float flicker = 0.85f + 0.15f * sinf(time * 11.0f + seed * 1.7f) * sinf(time * 6.3f + seed);

	// 根元のぼんやりした光
	AddSprite(XMFLOAT3(base.x, base.y + s * 0.30f, base.z), s * 1.7f, XMFLOAT3(0.42f * strength * flicker, 0.16f * strength * flicker, 0.05f * strength * flicker));

	// 炎の舌: 根元で生まれ、昇りながら小さく赤くなって消える
	const int tongues = 8;
	const XMFLOAT3 young(1.00f, 0.80f, 0.38f), mid(1.00f, 0.42f, 0.10f), old(0.50f, 0.09f, 0.03f);
	for (int i = 0; i < tongues; i++)
	{
		float p = Frac(time * rate + (float)i / tongues + seed * 0.618f);
		float sway = sinf(time * 6.0f + i * 1.7f + seed) * 0.10f * s * p;
		float sway2 = cosf(time * 5.1f + i * 2.3f + seed * 0.5f) * 0.10f * s * p;
		XMFLOAT3 pos(base.x + sway, base.y + p * s * 0.95f, base.z + sway2);
		float w = s * (0.46f * (1.0f - p) + 0.08f);
		XMFLOAT3 c = (p < 0.35f) ? Lerp3(young, mid, p / 0.35f) : Lerp3(mid, old, (p - 0.35f) / 0.65f);
		float k = powf(1.0f - p, 1.3f) * 0.75f * strength;
		AddSprite(pos, w, XMFLOAT3(c.x * k, c.y * k, c.z * k));
	}

	// 芯の白っぽい光
	AddSprite(XMFLOAT3(base.x, base.y + s * 0.14f, base.z), s * 0.38f, XMFLOAT3(0.9f * strength * flicker, 0.75f * strength * flicker, 0.45f * strength * flicker));

	// 火の粉: ときどき高く舞い上がる
	for (int k = 0; k < 2; k++)
	{
		float p = Frac(time * 0.45f + k * 0.5f + seed * 0.31f);
		float a = seed * 3.1f + k * 2.0f + p * 4.0f;
		XMFLOAT3 pos(base.x + sinf(a) * 0.3f * s * p, base.y + p * 2.2f * s, base.z + cosf(a) * 0.3f * s * p);
		float fade = (1.0f - p) * strength;
		AddSprite(pos, 0.05f * s + 0.03f, XMFLOAT3(1.0f * fade, 0.50f * fade, 0.15f * fade));
	}
}

void FireFx::End()
{
	if (s_Vertices.empty() || !s_VertexBuffer || !s_Texture) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	LIGHT savedLight = Renderer::GetLight();
	LIGHT unlit{};
	Renderer::SetLight(unlit);

	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	context->OMSetBlendState(s_AddBlend, blendFactor, 0xffffffff);
	context->OMSetDepthStencilState(s_DepthRead, 0);

	context->IASetInputLayout(BlockMesh::GetVertexLayout());
	context->VSSetShader(BlockMesh::GetVertexShader(), NULL, 0);
	context->PSSetShader(BlockMesh::GetPixelShader(), NULL, 0);
	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &s_VertexBuffer, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->PSSetShaderResources(0, 1, &s_Texture);
	Renderer::SetWorldMatrix(XMMatrixIdentity());

	MATERIAL m{};
	m.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m.Ambient = m.Diffuse;
	m.TextureEnable = TRUE;
	Renderer::SetMaterial(m);

	// 頂点バッファに入りきらない分は何回かに分けて描く
	const size_t capacity = (size_t)kMaxSprites * kVerticesPerSprite;
	for (size_t start = 0; start < s_Vertices.size(); start += capacity)
	{
		size_t count = s_Vertices.size() - start;
		if (count > capacity) count = capacity;
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (FAILED(context->Map(s_VertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) break;
		memcpy(mapped.pData, &s_Vertices[start], sizeof(VERTEX_3D) * count);
		context->Unmap(s_VertexBuffer, 0);
		context->Draw((UINT)count, 0);
	}
	s_Vertices.clear();

	// 元に戻す
	Renderer::SetATCEnable(false); // 通常のアルファブレンド
	Renderer::SetDepthEnable(true);
	Renderer::SetLight(savedLight);
	BlockMesh::Begin();
}

void FireFx::Release()
{
	if (s_VertexBuffer) { s_VertexBuffer->Release(); s_VertexBuffer = nullptr; }
	if (s_Texture) { s_Texture->Release(); s_Texture = nullptr; }
	if (s_AddBlend) { s_AddBlend->Release(); s_AddBlend = nullptr; }
	if (s_DepthRead) { s_DepthRead->Release(); s_DepthRead = nullptr; }
	s_Vertices.clear();
	s_Vertices.shrink_to_fit();
}
