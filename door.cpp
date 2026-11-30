#include "main.h"
#include "door.h"
#include "player.h"
#include "manager.h"
#include "Input.h"
#include "result.h"
#include "gameSettings.h" // STEP: SetStageCleared() moved here from result.cpp
#include "light.h" // STEP-Result(リザルト画面仕様書 STEP01): 懐中電灯残量を結果確定時に記録
#include "gameStats.h"
#include "interact.h"
#include "renderer.h"
#include "modelRenderer.h"
#include "audio.h"
#include "soundManager.h"

namespace
{
	const float kOpenSeconds = 1.0f;
	const float kOpenAngleDeg = 100.0f;

	// STEP01-fix(stage2) DEBUG
	const float kDebugKeyGrantRadius = 4.0f;    // matches Interact's own kMaxInteractDistance
	const float kDebugKeyGrantSeconds = 3.0f;

	const float kLeftHingeX = -0.4501f;
	const float kRightHingeX = 0.4048f;

	Vector3 RotateY(const Vector3& v, float yaw)
	{
		float c = cosf(yaw), s = sinf(yaw);
		return Vector3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
	}

	XMMATRIX BuildWorld(float yaw, const Vector3& position)
	{
		XMMATRIX rot = XMMatrixRotationRollPitchYaw(0.0f, yaw, 0.0f);
		XMMATRIX trans = XMMatrixTranslation(position.x, position.y, position.z);
		return rot * trans;
	}

	// STEP: 扉(LeafLeft/LeafRight)のローカル座標には、分割時に枠の中心を
	// 原点に揃えた都合上、蝶番(ヒンジ)位置ぶんのオフセットがすでに
	// 焼き込まれている。以前はBuildWorld()と同じ「回転してから平行移動」
	// だけで描いていたため、そのオフセットが二重にかかってしまい、
	// leafAngle=0(閉じているはず)の状態でも扉が本来の位置・向きから
	// 大きくズレて描画されていた -- これが「ドアが常に開いて見える」
	// 「開く方向がおかしい」の原因。
	// 正しい蝶番回転は「ヒンジをいったん原点に戻す平行移動 -> 追加角度
	// ぶん回転 -> 回転後のワールド上のヒンジ位置へ平行移動」の3段階。
	// こうすると leafAngle=0 のときはBuildWorld(baseYaw, basePos)と
	// ぴったり同じ変換になり(=枠と同じ平面に収まる=閉じて見える)、
	// leafAngle!=0 のときはヒンジを軸に正しく開閉するようになる。
	XMMATRIX BuildLeafWorld(float hingeLocalX, float baseYaw, float leafAngle, const Vector3& basePos)
	{
		XMMATRIX preTrans = XMMatrixTranslation(-hingeLocalX, 0.0f, 0.0f);
		XMMATRIX rot = XMMatrixRotationRollPitchYaw(0.0f, baseYaw + leafAngle, 0.0f);
		Vector3 hingeWorld = basePos + RotateY(Vector3(hingeLocalX, 0.0f, 0.0f), baseYaw);
		XMMATRIX postTrans = XMMatrixTranslation(hingeWorld.x, hingeWorld.y, hingeWorld.z);
		return preTrans * rot * postTrans;
	}
}

void Door::Init()
{
	Renderer::CreateVertexShader(&m_VertexShader, &m_VertexLayout, "shader\\unlitTextureVS.cso");
	Renderer::CreatePixelShader(&m_PixelShader, "shader\\unlitTexturePS.cso");

	m_FrameRenderer = AddComponent<ModelRenderer>();
	m_FrameRenderer->Load("model\\Door_VAR01\\Door_Frame.obj");

	m_LeftLeafRenderer = AddComponent<ModelRenderer>();
	m_LeftLeafRenderer->Load("model\\Door_VAR01\\Door_LeafLeft.obj");

	m_RightLeafRenderer = AddComponent<ModelRenderer>();
	m_RightLeafRenderer->Load("model\\Door_VAR01\\Door_LeafRight.obj");

	// STEP21: "ドアを開ける音"
	m_OpenSE = AddComponent<Audio>();
	m_OpenSE->Load("audio\\SE\\sei_ge_doa_open03.mp3");
	SoundManager::RegisterSe(m_OpenSE, 1.0f); // STEP24: 設定画面のSE音量スライダーを反映
}

void Door::Uninit()
{
	if (m_VertexLayout) { m_VertexLayout->Release(); m_VertexLayout = nullptr; }
	if (m_VertexShader) { m_VertexShader->Release(); m_VertexShader = nullptr; }
	if (m_PixelShader) { m_PixelShader->Release(); m_PixelShader = nullptr; }
	if (m_OpenSE) { SoundManager::Unregister(m_OpenSE); m_OpenSE->Uninit(); }


	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer/Audio等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void Door::Update()
{
	if (m_Open && m_OpenT < 1.0f)
	{
		m_OpenT += (1.0f / 60.0f) / kOpenSeconds;
		if (m_OpenT > 1.0f) m_OpenT = 1.0f;
	}

	if (m_IsExit && !m_ClearTriggered && m_OpenT >= 1.0f)
	{
		m_ClearTriggered = true;

		// STEP: 以前はresult::Init()側がどの扉から来たかに関係なく常に
		// SetStageCleared(0)を呼んでいた。扉の方で自分のステージ番号を
		// 記録するようにする(result.cppからは削除 -- 下記参照)。
		GameSettings::SetStageCleared(m_ExitStageIndex);

		// STEP-Result(リザルト画面仕様書 STEP01): LightはResultシーンに
		// 切り替わると他のGameObjectと一緒に破棄されるため、まだ生きている
		// 今のうちに残量を記録しておく。
		Light* light = Manager::GetGameObject<Light>();
		GameStats::RecordFinalBatteryPercent(light ? light->GetBatteryPercent() : 0.0f);
		GameStats::SetFinalLocation(m_ExitStageIndex == 0 ? "地上 - 廃墟の出口" : "地下 - 脱出口");
		GameStats::SetOutcomeFailed(false, nullptr);

		Manager::ChangeScene<result>(0.5f);
	}

	// STEP01(stage2)->rolled back: the map no longer has an underground
	// door -- entering Underground is moving to the Title's new Stage
	// Select screen instead (in progress). Underground.h/cpp, the debug F4
	// key in Underground::Update(), and interact.cpp's transition-message
	// draw are all left in place; only the door-triggered path is removed
	// here.

	// STEP01-fix(stage2) DEBUG: stand within kDebugKeyGrantRadius of any
	// locked door and hold R for kDebugKeyGrantSeconds to instantly get its
	// required key. Added so the underground door (key 4 -- the same
	// master key the finale exit needs) can be tested over and over
	// without redoing the item/ItemBox puzzle each time; works at any
	// locked door, not just this one. TEMPORARY debug convenience, not
	// spec content -- easy to strip later (this whole block, plus
	// m_DebugKeyHoldTime in door.h).
	// STEP: _DEBUGで囲んでいなかったため製品版でも有効なままだった
	// (しかも最終扉を含むどの施錠ドアでも効いてしまう -- 監査レポート参照)。
#if _DEBUG
	if (m_RequiredKeyId >= 0)
	{
		Player* player = Manager::GetGameObject<Player>();
		bool eligible = false;
		if (player && !player->HasKey(m_RequiredKeyId))
		{
			Vector3 delta = player->GetPosition() - GetPosition();
			if (delta.length() <= kDebugKeyGrantRadius && Input::GetKeyPress('R'))
			{
				eligible = true;
			}
		}

		if (eligible)
		{
			m_DebugKeyHoldTime += 1.0f / 60.0f;
			if (m_DebugKeyHoldTime >= kDebugKeyGrantSeconds)
			{
				player->AddKey(m_RequiredKeyId);
				Interact::ShowWarning("【デバッグ】鍵を入手した");
				m_DebugKeyHoldTime = 0.0f;
			}
		}
		else
		{
			m_DebugKeyHoldTime = 0.0f;
		}
	}
#endif
}

void Door::Draw()
{
	Renderer::GetDeviceContext()->IASetInputLayout(m_VertexLayout);
	Renderer::GetDeviceContext()->VSSetShader(m_VertexShader, NULL, 0);
	Renderer::GetDeviceContext()->PSSetShader(m_PixelShader, NULL, 0);

	Vector3 basePos(m_Position.x, 0.0f, m_Position.z);
	float baseYaw = m_Rotation.y;

	XMMATRIX frameWorld = BuildWorld(baseYaw, basePos);
	Renderer::SetWorldMatrix(frameWorld);
	m_FrameRenderer->Draw();

	// STEP: 開く方向がおかしいと言われたため、以前と符号を反転(奥に
	// 開く向きへ)。まだ逆だったら、この2行の符号をもう一度反転するだけ
	// で直る。
	float leafAngle = -(m_OpenT * (kOpenAngleDeg * (XM_PI / 180.0f)));

	XMMATRIX leftWorld = BuildLeafWorld(kLeftHingeX, baseYaw, leafAngle, basePos);
	Renderer::SetWorldMatrix(leftWorld);
	m_LeftLeafRenderer->Draw();

	XMMATRIX rightWorld = BuildLeafWorld(kRightHingeX, baseYaw, -leafAngle, basePos);
	Renderer::SetWorldMatrix(rightWorld);
	m_RightLeafRenderer->Draw();
}

const char* Door::GetInteractText()
{
	if (m_RequiredKeyId >= 0)
	{
		Player* player = Manager::GetGameObject<Player>();
		if (!(player && player->HasKey(m_RequiredKeyId)))
			return "E 調べる";
	}
	return "E 開ける";
}

void Door::Interact()
{
	Player* player = Manager::GetGameObject<Player>();

	if (m_RequiredKeyId >= 0)
	{
		if (!(player && player->HasKey(m_RequiredKeyId)))
		{
			Interact::ShowWarning("鍵がかかっている。");
			return;
		}
	}

	// STEP21: routed through Open() (below) instead of setting m_Open here
	// directly, so the open SE plays from ONE place shared with
	// Switch::Interact()'s direct Open() call -- see door.h's Open() comment.
	Open();

	// STEP14: hotbar "使ったら消える" request -- the key that unlocked this
	// door is spent now, so drop it from Player's inventory mask; the
	// hotbar in interact.cpp only draws ids HasKey() still returns true
	// for, so this makes the slot disappear the instant the door opens.
	if (m_RequiredKeyId >= 0 && player)
		player->RemoveKey(m_RequiredKeyId);
}

// STEP21: centralizes "door starts opening" so both a direct player
// interact (above) and Switch::Interact()'s direct call both get the SE,
// and neither path can fire it twice -- m_Open guards against a second
// call restarting the sound (e.g. if Interact() somehow ran again).
void Door::Open()
{
	if (m_Open) return;
	m_Open = true;
	if (m_OpenSE) m_OpenSE->Play(false);
}
