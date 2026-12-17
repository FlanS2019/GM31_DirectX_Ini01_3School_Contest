//manager.cpp
#include "main.h"
#include "manager.h"
#include "renderer.h"
#include "hud.h" // デバッグ用のFPS表示で使用
#include "Input.h"
#include "camera.h"
#include "gameObject.h"
#include "gameSettings.h"
#include "splash.h" // STEP40
#include "title.h"  // DREADBLADE: 起動直後はタイトル画面
#include "propModel.h"
#include "fireFx.h"
#include "loadingScreen.h" // DREADBLADE: ロード画面
#include <cmath> // STEP51: tanf/atanf for the culling cone

namespace
{
	const float kCullRadius = 4.0f;
	const float kCullBehindMargin = 4.0f; // extra world units behind the camera plane still treated as "in view"
	const float kCullHalfFovMargin = 0.35f; // radians (~20 degrees) of slack added on top of the real half-FOV

	float CullHalfFovTan()
	{
		float halfFovY = Camera::kFovY * 0.5f;
		float halfFovXReal = atanf(tanf(halfFovY) * ((float)SCREEN_WIDTH / (float)SCREEN_HEIGHT));
		return tanf(halfFovXReal + kCullHalfFovMargin);
	}

	bool IsOutsideViewCone(Vector3 objectPosition, Vector3 cameraPosition, Vector3 cameraForward)
	{
		Vector3 toObject = objectPosition - cameraPosition;

		float forwardDist = Vector3::dot(toObject, cameraForward);

		// well behind the camera -- never visible
		if (forwardDist < -(kCullRadius + kCullBehindMargin))
			return true;

		// beyond the far clip plane -- the GPU wouldn't draw it either way
		if (forwardDist > Camera::kFarClip + kCullRadius)
			return true;

		float dist2 = Vector3::dot(toObject, toObject);

		// camera is inside (or right next to) the object's bounding sphere -- always draw
		if (dist2 <= kCullRadius * kCullRadius)
			return false;

		// lateral offset from the forward axis (Pythagoras on the orthogonal forward/lateral split)
		float lateral2 = dist2 - forwardDist * forwardDist;
		if (lateral2 < 0.0f) lateral2 = 0.0f; // guard against float error when forwardDist ~= sqrt(dist2)

		float allowedLateral = forwardDist * CullHalfFovTan() + kCullRadius;

		return lateral2 > allowedLateral * allowedLateral;
	}
}

std::list<GameObject*> Manager::g_GameObject;//リストを使用する場合は、配列ではなくリストを宣言する必要があります。
Scene* Manager::m_Scene = nullptr;
Scene* Manager::m_NextScene = nullptr;
float Manager::m_ChangeTime = 0.0f;
float Manager::m_ChangeTotalTime = 0.0f; // STEP37
float Manager::m_FadeInTimer = 0.0f;     // STEP37
float Manager::m_FadeInDuration = 0.0f;  // STEP37
bool Manager::m_Paused = false;

// STEP08(仕様書13.3): デバッグパネルを開いている間はPauseMenuと同じように
// ゲームロジックを完全に止める(m_PausedとのOR)。DebugManager自体は
// m_Pausedを書き換えない(PauseMenuとの状態衝突を避ける)。
bool Manager::IsPaused()
{
	// BLOCK BREAKER: 旧作のDebugManagerは削除したので、ポーズメニューの状態だけを見る
	return m_Paused;
}

void Manager::Init()
{
	// STEP24: アプリ起動時に一度だけ -- settings.iniの読み込みを試みる。
	// まだLight/Audioは何も存在しない段階なので、値を保持するだけでよい
	// (各システムへの反映は、それぞれが生成されるタイミングで自分から
	// GameSettingsを読みに行く -- light.cpp Light::Init()等参照)。
	GameSettings::Init();

	Renderer::Init();
	Input::Init();
	// STEP40: 起動直後はいきなりTitleではなく、制作者ロゴスプラッシュ(Splash)を持つ。
	// SplashはSplashLogo::Update()内で自分でChangeScene<Title>()を呼ぶ(splashLogo.cpp参照)。
	// DREADBLADE(学内コンテスト): 起動して最初のシーンがタイトル画面になるように、起動ロゴは使わない。
	// オープニングはタイトル画面のループの中で流す(titleMenu.cpp)。
	ChangeScene<Title>();
}

void Manager::Uninit()
{
	// STEP24: 追加仕様書13項「設定値はアプリ終了時にファイルへ保存」。
	GameSettings::Save();

	if(m_Scene != nullptr)
	{
		m_Scene->Uninit();
		delete m_Scene;
	}

	for(GameObject* gameObject : g_GameObject)
	{
		gameObject->Uninit();
		delete gameObject;
	}
	g_GameObject.clear();
	PropModel::ReleaseAll(); // DREADBLADE: 置物の3Dモデル
	FireFx::Release();       // DREADBLADE: 炎・光の粒
	Renderer::Uninit();
	Input::Uninit();
}

void Manager::Update()
{
	float dt = 1.0f / 60.0f;

	Input::Update();

	// DREADBLADE: ロード画面。出ている間はシーンも物も止める(読み込みはロード画面が出きってから)
	if (LoadingScreen::IsActive() || LoadingScreen::IsRequested()) LoadingScreen::Update(dt);
	if (LoadingScreen::IsActive())
	{
		if (LoadingScreen::WantsLoad())
		{
			if (m_NextScene != nullptr) SwapScene(true);
			LoadingScreen::OnLoaded();
		}
		if (LoadingScreen::BlocksGame()) return;
	}

	if (m_Scene != nullptr)
	{
		m_Scene->Update();
	}

	// アクティブなオブジェクトのみ更新
	// STEP24: ポーズ中(m_Paused)はUpdatesWhilePaused()がtrueのオブジェクト
	// (PauseMenu/SettingsScreen自身)だけを動かし、それ以外(Player/Camera/
	// Horrorのアンビエントタイマー等)は完全に止める -- 追加仕様書19項
	// 「ポーズ中はゲームロジックが進行しないよう、Update呼び出しを確実に
	// 止める」に対応。
	for (GameObject* gameObject : g_GameObject)
	{
		if (gameObject->GetActive() && (!IsPaused() || gameObject->UpdatesWhilePaused()))
		{
			gameObject->Update();
		}
	}

	// Destroy対象削除
	for (auto it = g_GameObject.begin(); it != g_GameObject.end(); )
	{
		if ((*it)->IsDestroy())
		{
			(*it)->Uninit();
			delete (*it);
			it = g_GameObject.erase(it);
		}
		else
		{
			++it;
		}
	}

	if (m_NextScene != nullptr && !LoadingScreen::IsActive())
	{
		m_ChangeTime -= dt;

		if (m_ChangeTime < 0.0f)
		{
			// DREADBLADE: ロード画面を頼まれていれば、まずそれを出しきってから読み込む
			if (LoadingScreen::IsRequested()) LoadingScreen::Start();
			else SwapScene(false);
		}
	}
	else if (m_FadeInTimer > 0.0f)
	{
		m_FadeInTimer -= dt;
		if (m_FadeInTimer < 0.0f) m_FadeInTimer = 0.0f;
	}

	// 頼まれたのにシーンが切り替わらなかった(切り替え中だった等): 取り消す
	if (LoadingScreen::IsRequested() && m_NextScene == nullptr && !LoadingScreen::IsActive()) LoadingScreen::CancelRequest();
}

void Manager::SwapScene(bool loading)
{
	{
		{
			if (m_Scene != nullptr)
			{
				m_Scene->Uninit();
				delete m_Scene;
			}

			for (GameObject* gameObject : g_GameObject)
			{
				gameObject->Uninit();
				delete gameObject;
			}

			g_GameObject.clear();

			// STEP24: シーンが変わった直後にポーズ状態を持ち越さない安全策
			// (通常はPauseMenu::Update()の「タイトルへ戻る」自身が
			// SetPaused(false)してからChangeSceneするが、念のための保険)。
			m_Paused = false;

			// STEP37: 切り替えた瞬間は画面が真っ黒(フェードアウト完了)の
			// はずなので、ここからm_ChangeTotalTime秒かけて元に戻す
			// (フェードイン)。合計時間はこの時点でスナップショットして
			// おき、フェードイン中に別のChangeScene<T>()が呼ばれて
			// m_ChangeTotalTimeが上書きされても影響を受けないようにする。
			m_FadeInDuration = loading ? 0.0f : m_ChangeTotalTime;
			m_FadeInTimer = loading ? 0.0f : m_ChangeTotalTime;   // ロード画面の時は、ロード画面が消えていくのがフェードイン

			m_Scene = m_NextScene;
			m_Scene->Init();

			m_NextScene = nullptr;
		}
	}
}

float Manager::GetFadeAlpha()
{
	// フェードアウト中(次のシーンへ切り替わる前): 0(素通し)→1(真っ黒)
	if (m_NextScene != nullptr)
	{
		if (m_ChangeTotalTime <= 0.0001f) return 0.0f; // Time=0指定は「フェード無しの瞬時切り替え」のまま
		float t = 1.0f - (m_ChangeTime / m_ChangeTotalTime);
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		return t;
	}

	// フェードイン中(切り替わった直後): 1(真っ黒)→0(素通し)
	if (m_FadeInTimer > 0.0f && m_FadeInDuration > 0.0001f)
	{
		float t = m_FadeInTimer / m_FadeInDuration;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		return t;
	}

	return 0.0f;
}

void Manager::Draw()
{
	Renderer::Begin();

	// DREADBLADE: ロード画面が画面を覆いきっている間は、後ろのシーンを描かない
	const float loadingAlpha = LoadingScreen::GetAlpha(GetFadeAlpha());
	if (loadingAlpha >= 0.999f)
	{
		Renderer::BlitSceneToBackBuffer();
		Hud::Begin();
		LoadingScreen::Draw(1.0f);
		Hud::End();
		Renderer::End();
		return;
	}

	Camera* camera = GetGameObject<Camera>();

	// STEP51: declared here (not inside the `if (camera)` below) so the
	// culling test in the layer loop further down -- which is outside that
	// block -- can still read the camera's position/forward from this frame.
	Vector3 forward;
	Vector3 position;

	if (camera)
	{
		camera->Draw();

		forward = camera->GetForward();
		position = camera->GetPosition();

		for (GameObject* gameObject : g_GameObject)
		{
			gameObject->CalCameraZ(position, forward);
		}

		// Zソート
		g_GameObject.sort([](GameObject* a, GameObject* b)
			{
				return a->GetCameraZ() > b->GetCameraZ();
			});
	}

	for (int layer = 0; layer <= 10; layer++)
	{
		if (layer == 10)
		{
			// STEP48: layer 10 is Hud/TitleMenu/PauseMenu/SettingsScreen/etc --
			// all Direct2D, drawn straight onto the real backbuffer, always at
			// native window resolution. Everything below (layers 0-9: the 3D
			// scene + Polygon2D) has been drawing into the offscreen scene
			// target at the internal render resolution instead; stretch it
			// onto the real backbuffer now, right before layer 10 starts, so
			// the UI/text drawn after this is never softened by the upscale.
			Renderer::BlitSceneToBackBuffer();
		}

		for (GameObject* gameObject : g_GameObject)
		{
			if (gameObject->GetLayer() == layer &&
				gameObject->GetActive())
			{
				// STEP51: skip the Draw() call entirely for objects the
				// culling test can prove aren't visible. Layer 10 (Direct2D
				// UI) is never culled -- it isn't camera/world-space at all.
				if (camera && layer != 10 && gameObject->IsCullable() &&
					IsOutsideViewCone(gameObject->GetPosition(), position, forward))
				{
					continue;
				}

				gameObject->Draw();
			}
		}
	}

	// STEP07(仕様書7): 設定の「FPS表示」がONのときのみ画面左上にFPSを表示する。
	// DREADBLADE(タイトル画面仕様書9章): FPS表示はデバッグビルドだけ(設定でON/OFF)。
	// 通常プレイ版(Release)では設定に関わらず表示しない。
	// 他のHud/メニュー描画がすべて終わった後、Renderer::End()の直前に描くことで
	// 常に最前面に乗る。
#if _DEBUG
	bool showFps = GameSettings::GetShowFps();
#else
	bool showFps = false;
#endif
	// DREADBLADE: ロード画面(出てくる途中・消えていく途中は、シーンの上に重ねる)
	if (loadingAlpha > 0.0f)
	{
		Hud::Begin();
		LoadingScreen::Draw(loadingAlpha);
		Hud::End();
	}

	if (showFps)
	{
		char fpsBuf[32];
		sprintf_s(fpsBuf, "FPS: %.1f", Renderer::GetFps());
		Hud::Begin();
		Hud::DrawText(fpsBuf, 12.0f, 8.0f, 20.0f, false);
		Hud::End();
	}

	Renderer::End();
}