// titleBgm.cpp
// DREADBLADE: タイトルBGM(仕様書7章: 低音のドローン・重い弦。戦闘曲より落ち着かせる)。
// 専用曲 audio\BGM\title.mp3 を置けばそれを使う。無ければ既存の暗い曲で代用。
// 環境音(風・火の爆ぜる音など)は audio\SE\title_ambience.mp3 を置くと小さくループ再生する。
#include "main.h"
#include "titleBgm.h"
#include "audio.h"
#include "soundManager.h"
#include "battleSound.h"

void TitleBgm::Init()
{
	const char* path = nullptr;
	if (BattleSound::FileExists("audio\\BGM\\title.mp3")) path = "audio\\BGM\\title.mp3";
	else if (BattleSound::FileExists("audio\\BGM\\abandoned_hospital.mp3")) path = "audio\\BGM\\abandoned_hospital.mp3";
	else if (BattleSound::FileExists("audio\\BGM\\Flutter_BGM.mp3")) path = "audio\\BGM\\Flutter_BGM.mp3";
	if (path)
	{
		m_Bgm = AddComponent<Audio>();
		m_Bgm->Load(path);
		SoundManager::RegisterBgm(m_Bgm, 0.85f);
		m_Bgm->Play(true); // ループ再生
	}

	if (BattleSound::FileExists("audio\\SE\\title_ambience.mp3"))
	{
		m_Ambience = AddComponent<Audio>();
		m_Ambience->Load("audio\\SE\\title_ambience.mp3");
		SoundManager::RegisterBgm(m_Ambience, 0.35f);
		m_Ambience->Play(true);
	}
}

void TitleBgm::Uninit()
{
	if (m_Bgm) { SoundManager::Unregister(m_Bgm); m_Bgm->Uninit(); m_Bgm = nullptr; }
	if (m_Ambience) { SoundManager::Unregister(m_Ambience); m_Ambience->Uninit(); m_Ambience = nullptr; }
	GameObject::Uninit();
}
