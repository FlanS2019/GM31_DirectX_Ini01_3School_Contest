// areaSound.cpp
#include "main.h"
#include "areaSound.h"
#include "audio.h"
#include "soundManager.h"
#include <cstdio>
#include <cstring>

namespace
{
	const float kFadeTime = 1.6f;   // 鳴り始めてから決めた音量になるまで(秒)

	bool HasSoundExt(const char* name)
	{
		const char* dot = strrchr(name, '.');
		if (!dot) return false;
		return _stricmp(dot, ".mp3") == 0 || _stricmp(dot, ".wav") == 0;
	}
}

bool AreaSound::FindFile(const char* folder, const char* part, char* outPath, int outSize)
{
	char pattern[MAX_PATH];
	sprintf_s(pattern, "%s\\*%s*", folder, part);
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA(pattern, &data);
	if (find == INVALID_HANDLE_VALUE) return false;
	bool found = false;
	do
	{
		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		if (!HasSoundExt(data.cFileName)) continue;
		sprintf_s(outPath, outSize, "%s\\%s", folder, data.cFileName);
		found = true;
	} while (!found && FindNextFileA(find, &data));
	FindClose(find);
	return found;
}

void AreaSound::Setup(const char* bgmPart, float bgmVolume, const char* ambiencePart, float ambienceVolume)
{
	char path[MAX_PATH];
	if (bgmPart && FindFile("audio\\BGM", bgmPart, path, MAX_PATH)) Start(m_Bgm, path, bgmVolume, false);
	if (ambiencePart && FindFile("audio\\SE", ambiencePart, path, MAX_PATH)) Start(m_Ambience, path, ambienceVolume, true);
	m_Time = 0.0f;
	m_Fading = (m_Bgm.audio || m_Ambience.audio);
}

void AreaSound::Start(Track& track, const char* path, float volume, bool se)
{
	Stop(track);
	track.audio = AddComponent<Audio>();
	track.audio->Load(path);
	track.volume = volume;
	track.se = se;
	// 無音から始めて Update で少しずつ上げる
	if (se) SoundManager::RegisterSe(track.audio, 0.0f);
	else SoundManager::RegisterBgm(track.audio, 0.0f);
	track.audio->Play(true);
}

void AreaSound::Stop(Track& track)
{
	if (!track.audio) return;
	SoundManager::Unregister(track.audio);
	track.audio->Stop();
	track.audio = nullptr;   // 部品そのものは GameObject の Uninit で片付く
}

void AreaSound::Update()
{
	if (!m_Fading) return;
	m_Time += 1.0f / 60.0f;
	float k = m_Time / kFadeTime;
	if (k >= 1.0f)
	{
		k = 1.0f;
		m_Fading = false;
	}
	k = k * k * (3.0f - 2.0f * k);
	if (m_Bgm.audio) SoundManager::SetBaseVolume(m_Bgm.audio, m_Bgm.volume * k);
	if (m_Ambience.audio) SoundManager::SetBaseVolume(m_Ambience.audio, m_Ambience.volume * k);
}

void AreaSound::Uninit()
{
	Stop(m_Bgm);
	Stop(m_Ambience);
	GameObject::Uninit();
}
