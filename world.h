// world.h
// DREADBLADE: 町の外・森・家の中をつなぐ(オープンワールド・探索追加仕様書 17章・18章・27章)。
//   町と草原は1つの場所として歩いてつながっている。森の奥と家の中は、入口でEを押すと短い暗転で切り替わる。
//   配置ファイルの「e 行き先 出る場所 x z 半径」が出入口。行き先と出る場所の番号はここの表で決める。
//   森の一番奥には「封印の門」があり、ここから次のボスステージへ進む(町の門番に頼んで近道することもできる)。
#pragma once

#include "main.h"

class World
{
public:
	enum Place
	{
		TownPlace = 0,   // 町と草原
		ForestPlace = 1, // 深い森
		HouseA = 2,      // ベンの家
		HouseB = 3,      // セラの家
		SealGate = 4,    // 森の奥の「封印の門」: 次のボスステージ(GameFlow の今のステージ)へ。確認は TownUI が出す
	};

	// 移動する(短い暗転)。spawn は着いた先で立つ場所の番号
	static void Go(int place, int spawn);
	// 着いた先で呼ぶ: 立つ場所があれば true(1回きり)
	static bool TakeSpawn(Vector3& outPosition, float& outYaw);
	// 出入口の操作の文字(「入る」など)
	static const char* ExitPrompt(int place, int spawn);

private:
	static int s_Spawn;
};
