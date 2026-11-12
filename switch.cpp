#include "main.h"
#include "switch.h"
#include "door.h"
#include "renderer.h"
#include "modelRenderer.h"
#include "player.h"
#include "manager.h"
#include "Input.h"
#include "interact.h"
#include <cassert>

void Switch::Init()
{
	m_Scale = { 0.5f, 0.4f, 0.5f };

	ModelRenderer* modelRenderer = AddComponent<ModelRenderer>();
	modelRenderer->Load("model\\Switch_Lever.obj");

	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");
}

void Switch::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }


	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer/Audio等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void Switch::Update()
{
	GameObject::Update();
}

void Switch::Interact()
{
	// STEP: SetTargetDoor()を呼び忘れると、CanInteract()はtrueのままで
	// 「E 操作」の表示は出続けるのに、ここでは毎回何もせず抜けてしまう
	// (過去に実際に起きたバグ -- Map.cpp STEP18のコメント参照)。
	// デバッグ版では即座に気づけるようassertで落とす。
	assert(m_TargetDoor && "Switch: SetTargetDoor() was never called -- E prompt would show forever but do nothing");

	if (m_Used || !m_TargetDoor) return;

	m_TargetDoor->Open();
	m_Used = true;

	Interact::ShowWarning("ガチャン！何かが開いたようだ…");
}

void Switch::Draw()
{
	Renderer::GetDeviceContext()->IASetInputLayout(m_VertexLayout);

	Renderer::GetDeviceContext()->VSSetShader(m_VertexShader, NULL, 0);
	Renderer::GetDeviceContext()->PSSetShader(m_PixelShader, NULL, 0);

	XMMATRIX world, scale, rot, trans;
	scale = XMMatrixScaling(m_Scale.x, m_Scale.y, m_Scale.z);
	rot = XMMatrixRotationRollPitchYaw(m_Rotation.x, m_Rotation.y, m_Rotation.z);
	trans = XMMatrixTranslation(m_Position.x, m_Position.y - m_Scale.y, m_Position.z);
	world = scale * rot * trans;

	Renderer::SetWorldMatrix(world);

	GameObject::Draw();
}
