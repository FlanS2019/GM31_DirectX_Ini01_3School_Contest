#include "main.h"
#include "Input.h"

BYTE Input::m_OldKeyState[256] = {};
BYTE Input::m_PrevKeyState[256] = {};

float Input::m_MouseDeltaX = 0.0f;
float Input::m_MouseDeltaY = 0.0f;
bool Input::m_MouseCaptureEnabled = false;

int Input::m_MouseX = 0;
int Input::m_MouseY = 0;
bool Input::m_MouseLeftDown = false;
bool Input::m_MouseLeftDownPrev = false;
bool Input::m_MouseRightDown = false;
bool Input::m_MouseRightDownPrev = false;

void Input::Init()
{

	memset(m_OldKeyState, 0, 256);
	memset(m_PrevKeyState, 0, 256);

	m_MouseCaptureEnabled = false;
}
void Input::Uninit()
{
	ShowCursor(TRUE); 
}
void Input::SetMouseCaptureEnabled(bool enabled)
{
	if (enabled == m_MouseCaptureEnabled) return;
	m_MouseCaptureEnabled = enabled;

	HWND hwnd = GetWindow();

	if (enabled)
	{
		RECT rect;
		GetClientRect(hwnd, &rect);
		POINT center = { (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
		ClientToScreen(hwnd, &center);
		SetCursorPos(center.x, center.y);

		ShowCursor(FALSE);
	}
	else
	{
		ShowCursor(TRUE);
	}

	m_MouseDeltaX = 0.0f;
	m_MouseDeltaY = 0.0f;
}
void Input::Update()
{
	memcpy(m_PrevKeyState, m_OldKeyState, 256);
	GetKeyboardState(m_OldKeyState);

	{
		HWND hwnd = GetWindow();

		POINT p;
		GetCursorPos(&p);
		ScreenToClient(hwnd, &p);

		// STEP: フルスクリーン時はウィンドウがモニターの実解像度まで
		// 広がるが、D3D11のレンダリング/UIの当たり判定は常にSCREEN_WIDTH x
		// SCREEN_HEIGHT(1920x1080)の論理座標で行われている(スワップチェーン
		// 自体はリサイズされず、表示時に引き伸ばされているだけ -- renderer.cpp
		// 参照)。実クライアント領域のサイズで正規化してから論理座標へ変換
		// することで、モニター解像度に関係なくマウスの当たり判定を
		// 見た目の位置と一致させる(ウィンドウモードではクライアント領域が
		// 元々1920x1080なので、この変換は実質倍率1.0で影響なし)。
		RECT clientRect{};
		GetClientRect(hwnd, &clientRect);
		int clientW = clientRect.right - clientRect.left;
		int clientH = clientRect.bottom - clientRect.top;

		if (clientW > 0 && clientH > 0)
		{
			m_MouseX = (int)((long long)p.x * SCREEN_WIDTH / clientW);
			m_MouseY = (int)((long long)p.y * SCREEN_HEIGHT / clientH);
		}
		else
		{
			m_MouseX = p.x;
			m_MouseY = p.y;
		}

		m_MouseLeftDownPrev = m_MouseLeftDown;
		m_MouseLeftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

		m_MouseRightDownPrev = m_MouseRightDown;
		m_MouseRightDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	}

	if (!m_MouseCaptureEnabled)
	{
		m_MouseDeltaX = 0.0f;
		m_MouseDeltaY = 0.0f;
		return;
	}

	HWND hwnd = GetWindow();
	RECT rect;
	GetClientRect(hwnd, &rect);
	POINT center = { (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
	ClientToScreen(hwnd, &center);

	POINT curPos;
	GetCursorPos(&curPos);

	m_MouseDeltaX = (float)(curPos.x - center.x);
	m_MouseDeltaY = (float)(curPos.y - center.y);

	SetCursorPos(center.x, center.y);
}
bool Input::GetKeyPress(BYTE KeyCode)
{
	return (m_OldKeyState[KeyCode] & 0x80) != 0;
}
bool Input::GetKeyTrigger(BYTE KeyCode)
{
	return ((m_OldKeyState[KeyCode] & 0x80) != 0) && ((m_PrevKeyState[KeyCode] & 0x80) == 0);
}