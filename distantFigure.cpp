#include "main.h"
#include "distantFigure.h"
#include "renderer.h"
#include "modelRenderer.h"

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
