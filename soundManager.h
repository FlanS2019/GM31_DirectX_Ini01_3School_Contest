#pragma once

#include <vector>

class Audio;

class SoundManager
{
private:
	struct Entry
	{
		Audio* audio;
		float baseVolume;
	};

	static std::vector<Entry> s_BgmEntries;
	static std::vector<Entry> s_SeEntries;

	static float s_PauseAttenuation;

	// STEP-fix(ホラー追加): 停電演出中にBGMを一時的に消すための倍率。
	// s_PauseAttenuationとは別管理(ポーズ中はそちら、停電演出中はこちら、
	// 両方が重なってもおかしくならないように)。bgmPlayer.h自体は一切触らず、
	// このファイル(SoundManager)側だけで音量を絞る。
	static float s_BgmDuck;

public:
	static void RegisterBgm(Audio* audio, float baseVolume = 1.0f);
	static void RegisterSe(Audio* audio, float baseVolume = 1.0f);

	static void Unregister(Audio* audio);
	// 登録済みの音の基本音量を変える(フェードイン用。設定の音量は掛けたまま)
	static void SetBaseVolume(Audio* audio, float baseVolume);
	static void ApplyVolumes();

	static void SetPauseAttenuation(float attenuation);

	// STEP-fix(ホラー追加): duck=0.0でBGMを一時的に無音に、duck=1.0で元に
	// 戻す。horror.cppの停電演出から呼ぶ。
	static void SetBgmDuck(float duck);
};
