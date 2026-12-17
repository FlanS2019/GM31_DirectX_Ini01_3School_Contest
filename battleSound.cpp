// battleSound.cpp
#include "main.h"
#include "battleSound.h"
#include "areaSound.h"
#include "battle.h"
#include "audio.h"
#include "manager.h"
#include "soundManager.h"
#include "gameSettings.h"
#include "gameFlow.h"

namespace
{
	struct SeEntry
	{
		const char* primary;   // 専用ファイル(置けば自動でこちらが使われる)
		const char* fallback;  // 既存ファイル(仮の音)
		float volume;
	};

	// ※ fallback は今プロジェクトに入っている音で代用している仮の音。
	//   剣らしい音にしたい時は primary の名前でファイルを置くだけでOK。
	const SeEntry kSeTable[(int)BattleSe::Count] =
	{
		{ "audio\\SE\\bb_swing.mp3",       "audio\\SE\\hito_ge_aru_sposhu01.mp3",   0.55f }, // Swing
		{ "audio\\SE\\bb_swing_heavy.mp3", "audio\\SE\\hito_ge_aru_sposhu01.mp3",   0.75f }, // SwingHeavy
		{ "audio\\SE\\bb_hit.mp3",         "audio\\SE\\maou_se_battle05.mp3",       0.80f }, // Hit
		{ "audio\\SE\\bb_hit_heavy.mp3",   "audio\\SE\\maou_se_battle05.mp3",       1.00f }, // HitHeavy
		{ "audio\\SE\\bb_impact.mp3",      "audio\\SE\\Horror_Accent01-2(Low).mp3", 0.90f }, // Impact
		{ "audio\\SE\\bb_flinch.mp3",      "audio\\SE\\maou_se_battle05.mp3",       0.60f }, // BossFlinch
		{ "audio\\SE\\bb_guard.mp3",       "audio\\SE\\maou_se_battle05.mp3",       0.85f }, // Guard
		{ "audio\\SE\\bb_parry.mp3",       "audio\\SE\\maou_se_battle05.mp3",       1.00f }, // Parry
		{ "audio\\SE\\bb_dodge.mp3",       "audio\\SE\\hito_ge_aru_sposhu01.mp3",   0.45f }, // Dodge
		{ "audio\\SE\\bb_player_hit.mp3",  "audio\\SE\\maou_se_battle05.mp3",       0.90f }, // PlayerHit
		{ "audio\\SE\\bb_boss_swing.mp3",  "audio\\SE\\hito_ge_aru_sposhu01.mp3",   0.80f }, // BossSwing
		{ "audio\\SE\\bb_roar.mp3",        "audio\\SE\\Horror_Accent06-1(Long).mp3", 1.00f }, // Roar
		{ "audio\\SE\\bb_ultimate.mp3",    "audio\\SE\\Horror_Accent01-1(High).mp3", 0.90f }, // Ultimate
	};

	const char* ResolvePath(const char* primary, const char* fallback)
	{
		if (primary && BattleSound::FileExists(primary)) return primary;
		if (fallback && BattleSound::FileExists(fallback)) return fallback;
		return nullptr;
	}
}

bool BattleSound::FileExists(const char* path)
{
	DWORD attr = GetFileAttributesA(path);
	return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

void BattleSound::Init()
{
	for (int se = 0; se < (int)BattleSe::Count; se++)
	{
		const SeEntry& e = kSeTable[se];
		m_BaseVolume[se] = e.volume;
		m_Next[se] = 0;

		const char* path = ResolvePath(e.primary, e.fallback);
		for (int v = 0; v < kVoicesPerSe; v++)
		{
			m_Voices[se][v] = nullptr;
			if (!path) continue;

			Audio* audio = AddComponent<Audio>();
			audio->Load(path);
			m_Voices[se][v] = audio;
		}
	}
}

void BattleSound::Uninit()
{
	// Audio は Component なので GameObject::Uninit() が解放する
	GameObject::Uninit();
}

void BattleSound::Play(BattleSe se, float pitch, float volume)
{
	int index = (int)se;
	if (index < 0 || index >= (int)BattleSe::Count) return;

	Audio* audio = m_Voices[index][m_Next[index]];
	m_Next[index] = (m_Next[index] + 1) % kVoicesPerSe;
	if (!audio) return;

	audio->SetVolume(m_BaseVolume[index] * volume * GameSettings::GetSeVolume());
	audio->SetPitch(pitch);
	audio->Play(false);
}

void BattleSound::PlayGlobal(BattleSe se, float pitch, float volume)
{
	BattleSound* sound = Manager::GetGameObject<BattleSound>();
	if (sound) sound->Play(se, pitch, volume);
}

// ---------------------------------------------------------------------------
void BattleBgm::Init()
{
	const char* stagePath = "audio\\BGM\\stage1.mp3";
	if (GameFlow::GetStage() == GameFlow::Area2) stagePath = "audio\\BGM\\stage2.mp3";
	else if (GameFlow::GetStage() == GameFlow::Final) stagePath = "audio\\BGM\\final_boss.mp3";

	const char* path = ResolvePath(stagePath, "audio\\BGM\\battle.mp3");
	if (Battle::IsSecret())
	{
		// 裏ボス戦: 「降臨せし破滅の象徴」(名前の一部で探す。無ければラスボスの曲)
		static char secretPath[MAX_PATH];
		if (AreaSound::FindFile("audio\\BGM", "降臨せし破滅", secretPath, MAX_PATH)) path = secretPath;
	}
	if (!path) path = ResolvePath("audio\\BGM\\bgm.wav", nullptr);
	if (!path) return;

	m_Bgm = AddComponent<Audio>();
	m_Bgm->Load(path);
	SoundManager::RegisterBgm(m_Bgm, 0.8f);
	m_Bgm->Play(true);
}

void BattleBgm::ChangeTrack(const char* path)
{
	BattleBgm* bgm = Manager::GetGameObject<BattleBgm>();
	if (!bgm || !path || !BattleSound::FileExists(path)) return;
	bgm->m_NextPath = path;
	bgm->m_FadeState = 1;
	bgm->m_FadeTime = 0.0f;
}

void BattleBgm::Update()
{
	if (m_FadeState == 0) return;
	const float kFadeOut = 1.2f;
	const float kFadeIn = 1.6f;
	const float kVolume = 0.8f;
	m_FadeTime += 1.0f / 60.0f;
	if (m_FadeState == 1)
	{
		float k = 1.0f - m_FadeTime / kFadeOut;
		if (m_Bgm) SoundManager::SetBaseVolume(m_Bgm, kVolume * (k > 0.0f ? k : 0.0f));
		if (m_FadeTime < kFadeOut) return;
		// 前の曲を止めて、次の曲を無音から鳴らす(前の部品は GameObject の Uninit で片付く)
		if (m_Bgm)
		{
			SoundManager::Unregister(m_Bgm);
			m_Bgm->Stop();
		}
		m_Bgm = AddComponent<Audio>();
		m_Bgm->Load(m_NextPath);
		SoundManager::RegisterBgm(m_Bgm, 0.0f);
		m_Bgm->Play(true);
		m_FadeState = 2;
		m_FadeTime = 0.0f;
		return;
	}
	float k = m_FadeTime / kFadeIn;
	if (k >= 1.0f) { k = 1.0f; m_FadeState = 0; }
	if (m_Bgm) SoundManager::SetBaseVolume(m_Bgm, kVolume * k);
}

void BattleBgm::Uninit()
{
	if (m_Bgm)
	{
		SoundManager::Unregister(m_Bgm);
		m_Bgm->Uninit();
		m_Bgm = nullptr;
	}
	GameObject::Uninit();
}
