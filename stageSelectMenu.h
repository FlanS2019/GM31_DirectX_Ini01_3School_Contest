#pragma once
#include "gameObject.h"

class Audio;

// STEP(stage-select): the actual stage-card UI, modeled closely on
// TitleMenu (same mouse-hover-drives-m_Selected pattern, same
// Hud::Begin()/End() draw shape) -- see stageSelectMenu.cpp.
class StageSelectMenu : public GameObject
{
private:
	int m_Selected = 0;

	float m_WarningTimer = 0.0f;
	char m_WarningText[128] = {};

	// STEP(stage-select-horror): free-running clock driving the hovered
	// card's flicker -- see stageSelectMenu.cpp's Draw().
	float m_FlickerTime = 0.0f;

	// STEP05(spec 3.2): looping ambient SE for this screen, volume varies
	// slightly with m_Selected -- see stageSelectMenu.cpp's Update()/Draw().
	Audio* m_Ambient = nullptr;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;
};
