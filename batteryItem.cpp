#include "main.h"
#include "batteryItem.h"
#include "renderer.h"
#include "modelRenderer.h"
#include "player.h"
#include "light.h"
#include "manager.h"
#include "interact.h" // STEP-fix(バグ報告2): ドアと同じ Interact::ShowWarning() で拾得メッセージを出す
#include <cstdio>

namespace
{
	const float kPickupRange = 1.2f; // Key::kPickupRangeと同じ値

	// STEP02: 1個拾うと何%回復するか。バランスは実際にプレイしながら
	// 調整する前提の仮値(仕様書6.3)。
	const float kRechargeAmount = 40.0f;
}

void BatteryItem::Init()
{
	// Key/Itemと同じ規模感(小さく、地面から少し浮かせる)。
	m_Scale = { 0.3f, 0.3f, 0.3f };
	m_Position.y = 1.0f;

	ModelRenderer* modelRenderer = AddComponent<ModelRenderer>();
	modelRenderer->Load("model\\Item_Battery.obj");

	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");
}

void BatteryItem::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }

	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void BatteryItem::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Rotation.y += 2.0f * dt; // Key/Itemと同じゆっくり回転

	Player* player = Manager::GetGameObject<Player>();
	Light* light = Manager::GetGameObject<Light>();
	if (player && light)
	{
		Vector3 direction = player->GetPosition() - m_Position;
		direction.y = 0.0f;
		if (direction.length() < kPickupRange)
		{
			light->AddBattery(kRechargeAmount);
			player->PlayPickupSE(); // Key::Update()と同じ拾得SEを流用

			// STEP-fix(バグ報告2): 「電池が少しわかりにくい見た目」-- 見た目側の
			// 改善(モデル差し替え等)は別途検討するとして、まずドアの
			// 「鍵がかかっている。」等と同じ仕組みで、拾った瞬間に
			// はっきりメッセージを出す。
			char message[64];
			sprintf_s(message, "電池を拾った(バッテリー+%d%%)", (int)kRechargeAmount);
			Interact::ShowWarning(message);

			SetDestroy(true);
		}
	}

	GameObject::Update();
}

void BatteryItem::Draw()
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
