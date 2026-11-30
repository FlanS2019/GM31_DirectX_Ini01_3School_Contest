// blockMesh.cpp
#include "main.h"
#include "renderer.h"
#include "blockMesh.h"

int BlockMesh::s_RefCount = 0;
ID3D11Buffer* BlockMesh::s_VertexBuffer = nullptr;
ID3D11Buffer* BlockMesh::s_IndexBuffer = nullptr;
ID3D11VertexShader* BlockMesh::s_VertexShader = nullptr;
ID3D11PixelShader* BlockMesh::s_PixelShader = nullptr;
ID3D11InputLayout* BlockMesh::s_VertexLayout = nullptr;

void BlockMesh::Init()
{
	s_RefCount++;
	if (s_RefCount > 1) return; // 既に作成済み

	// 6面 x 4頂点(面ごとに法線を分けて、ブロックの角をくっきり見せる)
	const XMFLOAT3 normals[6] =
	{
		XMFLOAT3(0.0f, 0.0f, -1.0f), // 前(-Z)
		XMFLOAT3(0.0f, 0.0f,  1.0f), // 後(+Z)
		XMFLOAT3(-1.0f, 0.0f, 0.0f), // 左
		XMFLOAT3(1.0f, 0.0f, 0.0f),  // 右
		XMFLOAT3(0.0f, 1.0f, 0.0f),  // 上
		XMFLOAT3(0.0f, -1.0f, 0.0f), // 下
	};

	VERTEX_3D vertex[24];
	unsigned short index[36];

	for (int face = 0; face < 6; face++)
	{
		XMVECTOR n = XMLoadFloat3(&normals[face]);
		// 面に垂直な2軸を作る
		XMVECTOR up = (face >= 4) ? XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f) : XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
		XMVECTOR side = XMVector3Normalize(XMVector3Cross(up, n));
		up = XMVector3Normalize(XMVector3Cross(n, side));

		XMVECTOR center = XMVectorScale(n, 0.5f);
		XMVECTOR s = XMVectorScale(side, 0.5f);
		XMVECTOR u = XMVectorScale(up, 0.5f);

		XMVECTOR corners[4] =
		{
			XMVectorSubtract(XMVectorAdd(center, u), s),
			XMVectorAdd(XMVectorAdd(center, u), s),
			XMVectorSubtract(XMVectorSubtract(center, u), s),
			XMVectorAdd(XMVectorSubtract(center, u), s),
		};
		const XMFLOAT2 uvs[4] = { XMFLOAT2(0, 0), XMFLOAT2(1, 0), XMFLOAT2(0, 1), XMFLOAT2(1, 1) };

		for (int i = 0; i < 4; i++)
		{
			VERTEX_3D& v = vertex[face * 4 + i];
			XMStoreFloat3(&v.Position, corners[i]);
			v.Normal = normals[face];
			v.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
			v.TexCoord = uvs[i];
		}

		unsigned short base = (unsigned short)(face * 4);
		index[face * 6 + 0] = base + 0;
		index[face * 6 + 1] = base + 1;
		index[face * 6 + 2] = base + 2;
		index[face * 6 + 3] = base + 2;
		index[face * 6 + 4] = base + 1;
		index[face * 6 + 5] = base + 3;
	}

	{
		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(VERTEX_3D) * 24;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA sd{};
		sd.pSysMem = vertex;
		Renderer::GetDevice()->CreateBuffer(&bd, &sd, &s_VertexBuffer);
	}
	{
		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(unsigned short) * 36;
		bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA sd{};
		sd.pSysMem = index;
		Renderer::GetDevice()->CreateBuffer(&bd, &sd, &s_IndexBuffer);
	}

	Renderer::CreateVertexShader(&s_VertexShader, &s_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&s_PixelShader, "shader\\unlitTexturePS.cso");
}

void BlockMesh::Uninit()
{
	if (s_RefCount <= 0) return;
	s_RefCount--;
	if (s_RefCount > 0) return;

	if (s_VertexBuffer) { s_VertexBuffer->Release(); s_VertexBuffer = nullptr; }
	if (s_IndexBuffer) { s_IndexBuffer->Release(); s_IndexBuffer = nullptr; }
	if (s_VertexLayout) { s_VertexLayout->Release(); s_VertexLayout = nullptr; }
	if (s_VertexShader) { s_VertexShader->Release(); s_VertexShader = nullptr; }
	if (s_PixelShader) { s_PixelShader->Release(); s_PixelShader = nullptr; }
}

void BlockMesh::Begin()
{
	if (!s_VertexBuffer) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetInputLayout(s_VertexLayout);
	context->VSSetShader(s_VertexShader, NULL, 0);
	context->PSSetShader(s_PixelShader, NULL, 0);

	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &s_VertexBuffer, &stride, &offset);
	context->IASetIndexBuffer(s_IndexBuffer, DXGI_FORMAT_R16_UINT, 0);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void BlockMesh::Draw(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT3& emission)
{
	if (!s_VertexBuffer) return;

	Renderer::SetWorldMatrix(world);

	MATERIAL material{};
	material.Diffuse = color;
	material.Ambient = color;
	material.Emission = XMFLOAT4(emission.x, emission.y, emission.z, 0.0f);
	material.TextureEnable = FALSE;
	Renderer::SetMaterial(material);

	Renderer::GetDeviceContext()->DrawIndexed(36, 0, 0);
}

void BlockMesh::DrawBox(const XMFLOAT3& center, const XMFLOAT3& size, float yaw, const XMFLOAT4& color, const XMFLOAT3& emission)
{
	XMMATRIX world = XMMatrixScaling(size.x, size.y, size.z)
		* XMMatrixRotationY(yaw)
		* XMMatrixTranslation(center.x, center.y, center.z);
	Draw(world, color, emission);
}
