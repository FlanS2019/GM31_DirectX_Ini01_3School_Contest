#include "main.h"
#include "manager.h"
#include "intro.h"
#include "menuBackgroundScene.h"
#include "introText.h"
#include "menuSound.h"

void Intro::Init()
{
	MenuBackgroundScene::Init();

	Manager::AddGameObject<IntroText>();
	Manager::AddGameObject<MenuSound>(); // ƒy[ƒW‘—‚è‰¹
}

void Intro::Uninit()
{
	MenuBackgroundScene::Uninit();
}
