#include "main.h"
#include "lightTube.h"
#include "renderer.h"
#include "modelRenderer.h"
#include "audio.h"
#include "soundManager.h"
#include <cstdlib>

namespace
{
	const float kFlickerMinInterval = 0.04f;
	const float kFlickerMaxInterval = 0.35f;

	const float kFlickerSEMinGap = 3.0f;

	float RandomRange(float lo, float hi)
	{
		return lo + (hi - lo) * (float(rand()) / float(RAND_MAX));
	}
}

void LightTube::Init()
{
	m_Scale = { 0.01f, 0.01f, 0.01f };

	ModelRenderer* modelRenderer = AddComponent<ModelRenderer>();
	modelRenderer->Load("model\\Tube_Obj\\Tube_Obj\\LightTube_LP.obj");

	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");
}

void LightTube::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }
	if (m_FlickerSE) { SoundManager::Unregister(m_FlickerSE); m_FlickerSE->Uninit(); }


	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer/Audio等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void LightTube::SetFlicker(bool flicker)
{
	m_FlickerActive = flicker;
	m_FlickerLastMs = 0;

	if (flicker && !m_FlickerSE)
	{
		m_FlickerSE = AddComponent<Audio>();
		m_FlickerSE->Load("audio\\SE\\Fluorescent_Light-Noise01-1(Crackle).mp3");
		SoundManager::RegisterSe(m_FlickerSE, 0.4f);
	}
}

void LightTube::Update()
{
	GameObject::Update();

	// STEP: FPS無制限設定でUpdate()の呼び出し間隔がブレても点滅速度が
	// 変わらないよう、1/60固定加算ではなく実測の経過時間を使う
	// (light.cppと同じ対応 -- SE再生のクールダウンにも同じdtを流用する)。
	DWORD nowMs = timeGetTime();
	float dt = (m_FlickerLastMs == 0) ? (1.0f / 60.0f) : (nowMs - m_FlickerLastMs) / 1000.0f;
	m_FlickerLastMs = nowMs;
	if (dt > 0.25f) dt = 0.25f; // 読み込み等で一時停止した直後の巻き戻し防止

	if (m_FlickerSECooldown > 0.0f)
	{
		m_FlickerSECooldown -= dt;
		if (m_FlickerSECooldown < 0.0f) m_FlickerSECooldown = 0.0f;
	}

	if (m_FlickerActive)
	{
		m_FlickerTimer += dt;

		if (m_FlickerTimer >= m_FlickerNextEventTime)
		{
			m_FlickerTimer = 0.0f;
			m_FlickerNextEventTime = RandomRange(kFlickerMinInterval, kFlickerMaxInterval);
			m_FlickerOn = !m_FlickerOn;

			if (m_FlickerSE && m_FlickerSECooldown <= 0.0f)
			{
				m_FlickerSE->Play(false);
				m_FlickerSECooldown = kFlickerSEMinGap;
			}
		}
	}
	else
	{
		m_FlickerOn = true;
	}

	if (m_FlickerOn)
	{
		Renderer::AddPointLight(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_LightColor, m_LightRange);
	}
}

void LightTube::Draw()
{
	if (m_FlickerActive && !m_FlickerOn)
		return;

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