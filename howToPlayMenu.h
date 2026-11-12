#pragma once

#include "gameObject.h"

class HowToPlayMenu : public GameObject
{
public:
	// STEP06(spec 4): where the "back"/confirm row leads. Title is the
	// default (settings-opened re-view); StartGame is used for the one-time
	// post-intro tutorial, so confirming here proceeds into Game instead of
	// bouncing back to the title screen -- see stageSelectMenu.cpp's case 0
	// and settingsScreen.cpp's Row_HowToPlay handling for the two callers.
	enum class ReturnTarget
	{
		Title,
		StartGame,
	};

private:
	int m_Selected = 0;

	static ReturnTarget s_ReturnTarget;

public:
	void Init() override { m_Selected = 0; m_Layer = 10; }
	void Uninit() override {}
	void Update() override;
	void Draw() override;

	static void SetReturnTarget(ReturnTarget target) { s_ReturnTarget = target; }
};
