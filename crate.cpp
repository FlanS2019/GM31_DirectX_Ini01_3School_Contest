#include "main.h"
#include "crate.h"
#include "renderer.h"
#include "modelRenderer.h"

void Crate::Init()
{
	// See crate.h's comment -- already real-world scale, no conversion needed.
	m_Scale = { 1.0f, 1.0f, 1.0f };

	ModelRenderer* modelRenderer = AddComponent<ModelRenderer>();
	modelRenderer->Load("model\\Crate_2x.obj");

	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");
}

void Crate::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }


	// STEP: Šî’êƒNƒ‰ƒX‚ÌUninit()‚ðŒÄ‚ÑAAddComponent()‚Å
	// ’Ç‰Á‚µ‚½Component(ModelRenderer/Audio“™)‚Ì‰ð•ú˜R‚ê‚ð–h‚®B
	GameObject::Uninit();
}

void Crate::Draw()
{
	Renderer::GetDeviceContext()->IASetInputLayout(m_VertexLayout);

	Renderer::GetDeviceContext()->VSSetShader(m_VertexShader, NULL, 0);
	Renderer::GetDeviceContext()->PSSetShader(m_PixelShader, NULL, 0);

	// Same reasoning as Stool::Draw() -- the model's origin is already at
	// (or just above) its base, so m_Position is used directly with no
	// pivot shift.
	XMMATRIX world, scale, rot, trans;
	scale = XMMatrixScaling(m_Scale.x, m_Scale.y, m_Scale.z);
	rot = XMMatrixRotationRollPitchYaw(m_Rotation.x, m_Rotation.y, m_Rotation.z);
	trans = XMMatrixTranslation(m_Position.x, m_Position.y, m_Position.z);
	world = scale * rot * trans;

	Renderer::SetWorldMatrix(world);

	GameObject::Draw();
}
