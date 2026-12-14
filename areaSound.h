// areaSound.h
// DREADBLADE: 場所ごとのBGMと環境音(追加改修・最終強化指示書 3-2)。
//   家の中 = audio\BGM の「C4」、深い森 = audio\BGM の「伝承の丘」+ audio\SE の森の環境音。
//   ファイル名は一部が合えば見つける(拡張子や前後の文字が違っても流れる)。見つからなければ何も鳴らさない。
//   場所を移るとシーンごと作り直されるので、前の音は Uninit で必ず止まる(二重に鳴らない)。
//   鳴り始めは少しずつ大きくする(急に大きな音が出ないように)。
#pragma once

#include "gameObject.h"

class Audio;

class AreaSound : public GameObject
{
private:
	struct Track
	{
		Audio* audio = nullptr;
		float volume = 0.0f;   // 最終的な基本音量
		bool se = false;       // true = 効果音の音量設定に従う(環境音)
	};
	Track m_Bgm;
	Track m_Ambience;
	float m_Time = 0.0f;
	bool m_Fading = false;

	void Start(Track& track, const char* path, float volume, bool se);
	void Stop(Track& track);

public:
	// folder の中から、名前に part を含む .mp3 / .wav を探す。見つかれば outPath に入れて true
	static bool FindFile(const char* folder, const char* part, char* outPath, int outSize);

	// bgmPart / ambiencePart は nullptr なら鳴らさない
	void Setup(const char* bgmPart, float bgmVolume, const char* ambiencePart, float ambienceVolume);

	void Init() override {}
	void Uninit() override;
	void Update() override;
	void Draw() override {}
	bool IsCullable() const override { return false; }
};
