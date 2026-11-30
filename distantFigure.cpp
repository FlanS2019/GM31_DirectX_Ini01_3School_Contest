#include "main.h"
#include "distantFigure.h"
#include "renderer.h"
#include "modelRenderer.h"
#include <cmath>

void DistantFigure::Init()
{
	m_Scale = { 1.0f, 1.0f, 1.0f }; // Player.cppと同じ既定スケール

	ModelRenderer* modelRenderer = AddComponent<ModelRenderer>();
	modelRenderer->Load("model\\player.obj"); // 専用アセットが無いため既存モデルを流用(遠目の人影として使う)

	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");
}

void DistantFigure::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }

	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void DistantFigure::Update()
{
	// STEP-fix(発電機室の停電演出・わかりにくい対策): 停電中は懐中電灯も
	// 周囲の照明も無いため、この人影自体が見えないまま通り過ぎてしまって
	// いた。LightTube::Update()と同じRenderer::AddPointLight()で、人影自身に
	// ほのかな冷たい光を持たせる(周囲を照らすほど強くはしない -- あくまで
	// 「何かがそこにいる」のが分かる程度のうっすらとした自己発光)。
	// STEP-fix(ラウンド4: 怖さ追加): 一定の明るさだと単なる照明に見えて
	// しまうので、sin波2本を重ねて明滅させ「不安定な光」の気配を足す。
	float flicker = 3.2f + sinf(m_Life * 23.0f) * 1.1f + sinf(m_Life * 7.0f) * 0.5f;
	if (flicker < 1.0f) flicker = 1.0f;
	Renderer::AddPointLight(XMFLOAT3(m_Position.x, m_Position.y + 1.0f, m_Position.z), XMFLOAT3(0.55f, 0.65f, 0.75f), flicker);

	m_Life += 1.0f / 60.0f;

	float t = (m_Duration > 0.0f) ? (m_Life / m_Duration) : 1.0f;
	if (t > 1.0f) t = 1.0f;

	m_Position.x = m_StartPos.x + (m_EndPos.x - m_StartPos.x) * t;
	m_Position.y = m_StartPos.y + (m_EndPos.y - m_StartPos.y) * t;
	m_Position.z = m_StartPos.z + (m_EndPos.z - m_StartPos.z) * t;

	if (m_Life >= m_Duration)
	{
		SetDestroy(true);
	}

	GameObject::Update();
}

void DistantFigure::Draw()
{
	Renderer::GetDeviceContext()->IASetInputLayout(m_VertexLayout);

	Renderer::GetDeviceContext()->VSSetShader(m_VertexShader, NULL, 0);
	Renderer::GetDeviceContext()->PSSetShader(m_PixelShader, NULL, 0);

	XMMATRIX world, scale, rot, trans;
	scale = XMMatrixScaling(m_Scale.x, m_Scale.y, m_Scale.z);
	rot = XMMatrixRotationRollPitchYaw(m_Rotation.x, m_Rotation.y, m_Rotation.z);
	trans = XMMatrixTranslation(m_Position.x, m_Position.y, m_Position.z);
	world = scale * rot * trans;

	Renderer::SetWorldMatrix(world);

	GameObject::Draw();
}
