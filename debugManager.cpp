#include "main.h"
#include "debugManager.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "renderer.h"
#include "camera.h"
#include "player.h"
#include "title.h"
#include "stageSelect.h"
#include "Game.h"
#include "underground.h"
#include "result.h"
#include <cstdio>
#include <cmath>

bool DebugManager::s_Open = false;
bool DebugManager::s_Used = false;

namespace
{
	// STEP08(仕様書13.2「シーン・進行」の一部): 基礎STEPでは即時シーン移動の
	// み。アイテム/電池/ホラーイベント/失敗復帰などの残りはSTEP09で追加する。
	const int kJumpCount = 5;
	const char* kJumpLabels[kJumpCount] =
	{
		"タイトルへ移動",
		"ステージ選択へ移動",
		"第一段階(廃墟)へ移動",
		"第二段階(地下)へ移動",
		"リザルトへ移動",
	};

	const float kPanelX = 24.0f;
	const float kPanelY = 24.0f;
	const float kPanelW = 460.0f;
	const float kRowH = 28.0f;
}

void DebugManager::Init()
{
	m_State = State::Closed;
	m_Selected = 0;
	m_JumpTarget = 0;
	m_Layer = 10;
}

void DebugManager::Open()
{
	m_State = State::Root;
	m_Selected = 0;
	s_Open = true;
	Input::SetMouseCaptureEnabled(false);
}

void DebugManager::Close()
{
	m_State = State::Closed;
	m_Selected = 0;
	s_Open = false;
	Input::SetMouseCaptureEnabled(true);
}

void DebugManager::ExecuteJump(int target)
{
	s_Used = true;
	switch (target)
	{
	case 0: Manager::ChangeScene<Title>(); break;
	case 1: Manager::ChangeScene<StageSelect>(); break;
	case 2: Manager::ChangeScene<Game>(); break;
	case 3: Manager::ChangeScene<Underground>(); break;
	case 4: Manager::ChangeScene<result>(); break;
	}
}

void DebugManager::Update()
{
#if _DEBUG
	if (m_State == State::Closed)
	{
		// STEP08: PauseMenuが開いている間はF1を無効にし、互いのマウス
		// キャプチャ制御がぶつからないようにする(pauseMenu.cpp側にも
		// 同様のガード(!DebugManager::IsOpen())を入れている)。
		if (Input::GetKeyTrigger(VK_F1) && !Manager::IsPaused())
		{
			Open();
		}
		return;
	}

	if (Input::GetKeyTrigger(VK_F1))
	{
		Close();
		return;
	}

	// STEP08: 開発用ツールのためキーボード操作のみ(マウスは非対応)。
	int itemCount = (m_State == State::Root) ? kJumpCount : 2;

	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		m_Selected = (m_Selected + itemCount - 1) % itemCount;
	}
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		m_Selected = (m_Selected + 1) % itemCount;
	}

	if (Input::GetKeyTrigger(VK_ESCAPE))
	{
		if (m_State == State::ConfirmJump)
		{
			m_State = State::Root;
			m_Selected = m_JumpTarget;
		}
		else
		{
			Close();
		}
		return;
	}

	if (Input::GetKeyTrigger(VK_RETURN))
	{
		if (m_State == State::Root)
		{
			// STEP08(仕様書13.3): シーン移動は破壊的操作のため確認を挟む。
			m_JumpTarget = m_Selected;
			m_State = State::ConfirmJump;
			m_Selected = 0; // 「いいえ」をデフォルト選択
		}
		else // ConfirmJump
		{
			if (m_Selected == 1) // はい
			{
				ExecuteJump(m_JumpTarget);
				Close();
			}
			else
			{
				m_State = State::Root;
				m_Selected = m_JumpTarget;
			}
		}
	}
#endif
}

void DebugManager::Draw()
{
#if _DEBUG
	// STEP08(仕様書13.3): デバッグ操作で一度でもシーンを移動したら、通常
	// プレイ記録と混同しないよう常に「DEBUG」を出し続ける(パネルが閉じて
	// いても表示したままにする)。
	if (s_Used)
	{
		Hud::Begin();
		Hud::DrawText("[DEBUG]", (float)SCREEN_WIDTH - 110.0f, 8.0f, 20.0f, false);
		Hud::End();
	}

	if (m_State == State::Closed) return;

	Hud::Begin();

	// STEP08(仕様書13.1): 通常HUDと区別できる半透明パネルを画面左側に表示する。
	Hud::DrawFilledRect(kPanelX, kPanelY, kPanelW, 360.0f, 0.05f, 0.05f, 0.08f, 0.82f);

	float y = kPanelY + 14.0f;
	Hud::DrawText("DEBUG MENU  [F1で閉じる]", kPanelX + 16.0f, y, 22.0f, false);
	y += 34.0f;

	// STEP08(仕様書13.2「情報表示」): FPS・座標・向き・カメラ方向。
	{
		char buf[128];
		sprintf_s(buf, "FPS: %.1f", Renderer::GetFps());
		Hud::DrawText(buf, kPanelX + 16.0f, y, 18.0f, false);
		y += 24.0f;

		Player* player = Manager::GetGameObject<Player>();
		if (player)
		{
			Vector3 pos = player->GetPosition();
			Vector3 rot = player->GetRotation();
			sprintf_s(buf, "座標: (%.1f, %.1f, %.1f)", pos.x, pos.y, pos.z);
			Hud::DrawText(buf, kPanelX + 16.0f, y, 18.0f, false);
			y += 24.0f;

			sprintf_s(buf, "向き(Y): %.1f°", rot.y * (180.0f / 3.14159265f));
			Hud::DrawText(buf, kPanelX + 16.0f, y, 18.0f, false);
			y += 24.0f;
		}

		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera)
		{
			Vector3 forward = camera->GetForward();
			sprintf_s(buf, "カメラ方向: (%.2f, %.2f, %.2f)", forward.x, forward.y, forward.z);
			Hud::DrawText(buf, kPanelX + 16.0f, y, 18.0f, false);
			y += 24.0f;
		}
	}

	y += 10.0f;

	if (m_State == State::Root)
	{
		Hud::DrawText("シーン移動:", kPanelX + 16.0f, y, 20.0f, false);
		y += 28.0f;

		for (int i = 0; i < kJumpCount; i++)
		{
			char buf[64];
			sprintf_s(buf, "%s%s", (i == m_Selected) ? "> " : "  ", kJumpLabels[i]);
			Hud::DrawText(buf, kPanelX + 16.0f, y, 20.0f, false);
			y += kRowH;
		}
	}
	else // ConfirmJump
	{
		char question[96];
		sprintf_s(question, "%sに移動しますか?", kJumpLabels[m_JumpTarget]);
		Hud::DrawText(question, kPanelX + 16.0f, y, 20.0f, false);
		y += 28.0f;

		const char* confirmLabels[2] = { "いいえ", "はい" };
		for (int i = 0; i < 2; i++)
		{
			char buf[32];
			sprintf_s(buf, "%s%s", (i == m_Selected) ? "> " : "  ", confirmLabels[i]);
			Hud::DrawText(buf, kPanelX + 16.0f, y, 20.0f, false);
			y += kRowH;
		}
	}

	Hud::End();
#endif
}
