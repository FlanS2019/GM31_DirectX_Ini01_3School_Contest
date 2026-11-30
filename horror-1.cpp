#include "main.h"
#include "horror.h"
#include "audio.h"
#include "hud.h"
#include "light.h"
#include "manager.h"
#include "soundManager.h"
#include "gameSettings.h"
#include "player.h"
#include "distantFigure.h" // STEP-fix(ホラー追加) 
#include <cstdlib>

namespace
{
	const float kVignetteStrength = 0.55f;     // 常時の縁の暗さ(懐中電灯ON時)
	const float kVignetteStrengthDark = 0.8f;  // 懐中電灯OFF時はさらに濃く

	const float kAmbientMinInterval = 22.0f;
	const float kAmbientMaxInterval = 50.0f;

	const float kProximityScareRadius = 4.0f;

	const float kGlitchMinInterval = 35.0f;
	const float kGlitchMaxInterval = 70.0f;
	const float kGlitchPhaseDuration = 0.08f; // 1フェーズ(暗 or 明)の長さ
	const int   kGlitchTotalPhases = 5;       // 暗→明→暗→明→暗 のように交互に切り替わる回数

	float RandomRange(float lo, float hi)
	{
		return lo + (hi - lo) * (float(rand()) / float(RAND_MAX));
	}

	float HorrorIntensityScale() // ヴィネット/フラッシュの強さに掛ける
	{
		switch (GameSettings::GetHorrorIntensity())
		{
		case 0: return 0.7f;  // 弱
		case 2: return 1.35f; // 強
		default: return 1.0f; // 中
		}
	}

	float HorrorIntervalScale() // 不定期アンビエントSEの間隔に掛ける(小さいほど高頻度)
	{
		switch (GameSettings::GetHorrorIntensity())
		{
		case 0: return 1.6f;  // 弱: 間隔を伸ばす(控えめ)
		case 2: return 0.6f;  // 強: 間隔を縮める(頻繁)
		default: return 1.0f; // 中
		}
	}

	// STEP-fix(ホラー追加・仕様書外): 「特定の部屋で」の実装先として地下の
	// 発電機室(undergroundMap.cppのグリッドでcol1-3, row8-9 = 'G')を選んだ
	// (元々このコードでSpawnGridLightFixture(2, 8, false, false)として照明
	// 無しにしてある部屋で、停電演出と相性がいい)。GridCellCenter()自体は
	// undergroundMap.cppの無名namespace内に閉じているため、同じ式
	// (x=(col-9/2+0.5)*4, z=4.3+row*4+2)で部屋の範囲をここに直接計算する --
	// undergroundMap.cpp/hを変更せずに済む。
	const float kBlackoutDuration = 5.0f;

	bool InGeneratorRoom(const Vector3& pos)
	{
		return pos.x > -12.3f && pos.x < -3.7f && pos.z > 35.8f && pos.z < 44.8f;
	}

	// STEP-fix(発電機室の停電演出・わかりにくい対策): 以前はプレイヤーの
	// 向き(カメラ正面*10)を基準に人影を置いていたが、発電機室はcol1-3/
	// row8-9の3x2セル(東西12m x 南北8mほど)しかなく、プレイヤーがどちらを
	// 向いているかによって人影が部屋の壁の外や壁の裏側に出てしまい、ほぼ
	// 見えないことが多かった(監査ログで実際に計算して確認済み)。向きに
	// 依存しない、部屋の中に必ず収まる固定ワールド座標のルートに変更する --
	// 部屋の奥(西側、col1寄り)を南北に横切らせ、「視点の遠くを何かが通る」
	// という元の要望どおり、少し距離を置いた奥の方を通過させる。
	const float kBlackoutFigureDelay = 1.0f;    // 停電開始からすぐだと見落としやすいので、一拍溜めてから出す
	const float kBlackoutFigureDuration = 3.0f; // 横切るのにかける時間(5秒の停電の中で1→4秒あたり)
	const float kFigureCrossX = -14.0f;
	const float kFigureCrossStartZ = 37.0f;
	const float kFigureCrossEndZ = 43.5f;
	const float kFigureCrossY = 0.3f;
}

void Horror::Init()
{
	m_Heartbeat = AddComponent<Audio>();
	m_Heartbeat->Load("audio\\SE\\Heartbeat03-3(Slow-Loop).mp3");
	SoundManager::RegisterSe(m_Heartbeat, 1.0f); 

	// STEP: 以前はm_ScareSting(ジャンプスケア用)とm_AmbientLaugh(不定期の
	// 環境音)が同じzyosei1-warai1.mp3を共有していたため、ジャンプスケアの
	// 瞬間に鳴る音と不意に鳴る環境音が同じに聞こえてしまい、せっかくの
	// 驚かせ演出の効果が薄れていた(監査レポート参照)。元々このプロジェクト
	// に入っていて未使用だったHorror_Accent01-1(High).mp3を代わりに使う。
	m_ScareSting = AddComponent<Audio>();
	m_ScareSting->Load("audio\\SE\\Horror_Accent01-1(High).mp3");
	SoundManager::RegisterSe(m_ScareSting, 1.0f); 

	m_AmbientLaugh = AddComponent<Audio>();
	m_AmbientLaugh->Load("audio\\SE\\zyosei1-warai1.mp3");
	SoundManager::RegisterSe(m_AmbientLaugh, 1.0f); // 
	m_AmbientLaughTimer = RandomRange(kAmbientMinInterval, kAmbientMaxInterval) * HorrorIntervalScale(); //: 「ホラー演出の強さ」を反映

	m_DragSE = AddComponent<Audio>();
	m_DragSE->Load("audio\\SE\\sei_ge_hikizuru01.mp3");
	SoundManager::RegisterSe(m_DragSE, 1.0f); 
	m_DragTimer = RandomRange(kAmbientMinInterval, kAmbientMaxInterval) * HorrorIntervalScale(); 

	m_GlitchTimer = RandomRange(kGlitchMinInterval, kGlitchMaxInterval) * HorrorIntervalScale(); 
}

void Horror::Uninit()
{
	if (m_Heartbeat) { SoundManager::Unregister(m_Heartbeat); m_Heartbeat->Uninit(); }
	if (m_ScareSting) { SoundManager::Unregister(m_ScareSting); m_ScareSting->Uninit(); }
	if (m_AmbientLaugh) { SoundManager::Unregister(m_AmbientLaugh); m_AmbientLaugh->Uninit(); }
	if (m_DragSE) { SoundManager::Unregister(m_DragSE); m_DragSE->Uninit(); }


	// STEP: 基底クラスのUninit()を呼び、AddComponent()で
	// 追加したComponent(ModelRenderer/Audio等)の解放漏れを防ぐ。
	GameObject::Uninit();
}

void Horror::Update()
{
	Light* light = Manager::GetGameObject<Light>();
	bool wantHeartbeat = light && !light->IsFlashlightOn();

	if (wantHeartbeat && !m_HeartbeatPlaying)
	{
		m_Heartbeat->Play(true);
		m_HeartbeatPlaying = true;
	}
	else if (!wantHeartbeat && m_HeartbeatPlaying)
	{
		m_Heartbeat->Stop(); 
		m_HeartbeatPlaying = false;
	}

	if (m_FlashTimer > 0.0f)
	{
		m_FlashTimer -= 1.0f / 60.0f;
		if (m_FlashTimer < 0.0f) m_FlashTimer = 0.0f;
	}

	m_AmbientLaughTimer -= 1.0f / 60.0f;
	if (m_AmbientLaughTimer <= 0.0f)
	{
		if (m_AmbientLaugh) m_AmbientLaugh->Play(false);
		m_AmbientLaughTimer = RandomRange(kAmbientMinInterval, kAmbientMaxInterval) * HorrorIntervalScale(); 
	}

	m_DragTimer -= 1.0f / 60.0f;
	if (m_DragTimer <= 0.0f)
	{
		if (m_DragSE) m_DragSE->Play(false);
		m_DragTimer = RandomRange(kAmbientMinInterval, kAmbientMaxInterval) * HorrorIntervalScale(); 
	}

	CheckProximityScares(); 
	UpdateGlitchEvent();

	// STEP-fix(ホラー追加・仕様書外)
	CheckBlackoutTrigger();
	UpdateBlackoutEvent();

	GameObject::Update();
}

void Horror::TriggerJumpScare()
{
	if (m_ScareSting) m_ScareSting->Play(false);
	m_FlashTimer = m_FlashDuration;
}

void Horror::CheckProximityScares()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 pos = player->GetPosition();

	// STEP: (14,-12)/(14,4)はステージ1(廃墟)側のMap.cppの部屋"C"/"N"の
	// 座標で、地下(Underground)のグリッド座標空間には存在しない -- 地下で
	// 生成されたHorrorではこの判定自体を丸ごとスキップする(horror.h
	// m_IsUnderground参照)。
	if (m_IsUnderground) return;

	if (!m_ScaredRoomC)
	{
		float dx = pos.x - 14.0f;
		float dz = pos.z - (-12.0f);
		if (dx * dx + dz * dz <= kProximityScareRadius * kProximityScareRadius)
		{
			TriggerJumpScare();
			m_ScaredRoomC = true;
		}
	}

	if (!m_ScaredRoomN)
	{
		float dx = pos.x - 14.0f;
		float dz = pos.z - 4.0f;
		if (dx * dx + dz * dz <= kProximityScareRadius * kProximityScareRadius)
		{
			TriggerJumpScare();
			m_ScaredRoomN = true;
		}
	}
}

void Horror::UpdateGlitchEvent()
{
	if (!m_GlitchActive)
	{
		m_GlitchTimer -= 1.0f / 60.0f;
		if (m_GlitchTimer <= 0.0f)
		{
			m_GlitchActive = true;
			m_GlitchDarkPhase = true;
			m_GlitchPhasesRemaining = kGlitchTotalPhases;
			m_GlitchPhaseTimer = kGlitchPhaseDuration;

			Light* light = Manager::GetGameObject<Light>();
			if (light) light->StartFlicker();
		}
		return;
	}

	m_GlitchPhaseTimer -= 1.0f / 60.0f;
	if (m_GlitchPhaseTimer <= 0.0f)
	{
		m_GlitchPhasesRemaining--;
		if (m_GlitchPhasesRemaining <= 0)
		{
			m_GlitchActive = false;
			m_GlitchDarkPhase = false;

			Light* light = Manager::GetGameObject<Light>();
			if (light) light->StopFlicker();

			m_GlitchTimer = RandomRange(kGlitchMinInterval, kGlitchMaxInterval) * HorrorIntervalScale();
		}
		else
		{
			m_GlitchDarkPhase = !m_GlitchDarkPhase;
			m_GlitchPhaseTimer = kGlitchPhaseDuration;
		}
	}
}

// STEP-fix(ホラー追加・仕様書外): 仕様書には無いが、ユーザーからの追加要望
// (「特定の部屋で懐中電灯/電灯が消えて、視点の遠くを何かが通る演出」、
// その間は音楽無し・心拍のみ)。発電機室に入った最初の瞬間だけ発火する。
void Horror::CheckBlackoutTrigger()
{
	if (!m_IsUnderground) return; // 今回は地下の発電機室限定
	if (m_BlackoutTriggered || m_BlackoutActive) return;

	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	if (!InGeneratorRoom(player->GetPosition())) return;

	m_BlackoutTriggered = true;
	m_BlackoutActive = true;
	m_BlackoutTimer = kBlackoutDuration;
	m_BlackoutFigureSpawned = false;

	// 懐中電灯を強制消灯 -- Horror::Update()先頭のwantHeartbeat判定が
	// 「懐中電灯OFF中」を見て自動的に心拍ループを鳴らしてくれる(既存の
	// しくみをそのまま使うだけで、音楽無し・心拍のみの状態になる)。
	Light* light = Manager::GetGameObject<Light>();
	m_BlackoutPrevFlashlightOn = light && light->IsFlashlightOn();
	if (light) light->SetFlashlight(false);

	// STEP-fix(ホラー追加): 音楽も一切無しにする -- bgmPlayer.hには触れず、
	// SoundManager側の倍率(s_BgmDuck)だけでBGMを一時的に無音にする。
	SoundManager::SetBgmDuck(0.0f);

	// 人影(DistantFigure)自体はUpdateBlackoutEvent()側で、少し時間を置いて
	// から固定ルートに出す(kFigureCrossX等 -- 上の名前空間のコメント参照)。
}

void Horror::UpdateBlackoutEvent()
{
	if (!m_BlackoutActive) return;

	// 停電中はFキーでの再点灯を無効化する(毎フレーム強制的にOFFへ戻す --
	// Light.h/cppに新しいフラグを増やさず、ここだけで完結させるため)。
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetFlashlight(false);

	// STEP-fix(発電機室の停電演出・わかりにくい対策): 真っ暗になった瞬間
	// ではなくkFigureCrossDelay秒待ってから人影を出す(暗さに気づく時間を
	// 作ってから動かす方が、唐突に出すより気づきやすい)。経路は向きに依存
	// しない固定ワールド座標(上の名前空間のコメント参照)。
	float elapsed = kBlackoutDuration - m_BlackoutTimer;
	if (!m_BlackoutFigureSpawned && elapsed >= kBlackoutFigureDelay)
	{
		m_BlackoutFigureSpawned = true;

		Vector3 start(kFigureCrossX, kFigureCrossY, kFigureCrossStartZ);
		Vector3 end(kFigureCrossX, kFigureCrossY, kFigureCrossEndZ);

		DistantFigure* figure = Manager::AddGameObject<DistantFigure>();
		figure->SetPath(start, end, kBlackoutFigureDuration);
	}

	m_BlackoutTimer -= 1.0f / 60.0f;
	if (m_BlackoutTimer <= 0.0f)
	{
		m_BlackoutActive = false;

		// 停電前にONだった場合だけ元に戻す(プレイヤーが操作していた状態を
		// そのまま引き継ぐ)。
		if (light && m_BlackoutPrevFlashlightOn) light->SetFlashlight(true);

		SoundManager::SetBgmDuck(1.0f);
	}
}

void Horror::DrawScreenEffects()
{
	Light* light = Manager::GetGameObject<Light>();
	bool flashlightOn = light && light->IsFlashlightOn();

	// (strengthは不透明度そのものなので、1.0を超えると意味がない)。
	float vignette = (flashlightOn ? kVignetteStrength : kVignetteStrengthDark) * HorrorIntensityScale();
	if (vignette > 1.0f) vignette = 1.0f;
	Hud::DrawVignette(vignette);

	if (m_FlashTimer > 0.0f)
	{
		// m_FlashDuration -> 0へ線形にフェードアウトするだけの簡単な白フラッシュ。
		float alpha = m_FlashTimer / m_FlashDuration;
		float tint = alpha * 0.85f * HorrorIntensityScale();
		if (tint > 1.0f) tint = 1.0f;
		Hud::DrawFullScreenTint(1.0f, 1.0f, 1.0f, tint);
	}

	if (m_GlitchActive && m_GlitchDarkPhase)
	{
		// STEP: ヴィネット/フラッシュはHorrorIntensityScale()を掛けて
		// 「ホラー演出の強さ」設定に反応するのに、ここだけ0.92f固定で
		// 強度設定を無視していた(監査レポート参照)。揃える。
		float glitchAlpha = 0.92f * HorrorIntensityScale();
		if (glitchAlpha > 1.0f) glitchAlpha = 1.0f;
		Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, glitchAlpha);
	}
}
