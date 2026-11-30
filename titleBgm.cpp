// titleBgm.cpp
#include "main.h"
#include "titleBgm.h"
#include "audio.h"
#include "soundManager.h"
#include "battleSound.h"

void TitleBgm::Init()
{
	// 専用曲(audio\BGM\title.mp3)を置けばそちらを使う。無ければ既存の曲で代用。
	const char* path = nullptr;
	if (BattleSound::FileExists("audio\\BGM\\title.mp3")) path = "audio\\BGM\\title.mp3";
	else if (BattleSound::FileExists("audio\\BGM\\Flutter_BGM.mp3")) path = "audio\\BGM\\Flutter_BGM.mp3";
	if (!path) return;

	m_Bgm = AddComponent<Audio>();
	m_Bgm->Load(path);
	SoundManager::RegisterBgm(m_Bgm, 1.0f);
	m_Bgm->Play(true); // ループ再生
}

void TitleBgm::Uninit()
{
	if (m_Bgm) { SoundManager::Unregister(m_Bgm); m_Bgm->Uninit(); m_Bgm = nullptr; }
	GameObject::Uninit();
}
