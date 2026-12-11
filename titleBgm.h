#pragma once

#include "gameObject.h"

class TitleBgm : public GameObject
{
private:
	class Audio* m_Bgm = nullptr;
	class Audio* m_Ambience = nullptr; // ”CˆÓ‚ÌŠÂ‹«‰¹(audio\SE\title_ambience.mp3‚ª‚ ‚ê‚Î)

public:
	void Init() override;
	void Uninit() override;
	void Update() override {}
	void Draw() override {}
};
