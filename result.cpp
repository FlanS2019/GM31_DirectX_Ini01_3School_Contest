//result.cpp
#include "main.h"
#include "manager.h"
#include "renderer.h"
#include "Input.h"
#include "result.h"
#include "menuBackgroundScene.h"
#include "polygon2d.h"
#include "title.h"
#include "Game.h"
#include "resultMenu.h"
#include "menuSound.h"
void result::Init()
{
	//村松、単語間違えるなよ。背景くれたのはありがとう。
	MenuBackgroundScene::Init();

	// STEP: SetStageCleared()はどの扉から来たかに関係なく常に0を渡していた
	// ため、扉側(door.cpp)が自分のステージ番号で呼ぶように移動した
	// (door.hのm_ExitStageIndex/SetExitStageIndex()参照)。

	Manager::AddGameObject<ResultMenu>();
	Manager::AddGameObject<MenuSound>(); 
}

void result::Uninit()
{
	MenuBackgroundScene::Uninit();
}

void result::Update()
{
}

void result::Draw()
{
}
