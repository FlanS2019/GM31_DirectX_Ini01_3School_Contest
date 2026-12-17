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
		CityPlace = 5,   // 交易都市リーベルト(草原の東の街道の先。2つ目の街)
		HouseC = 6,      // 交易都市: 宿屋「金の杯亭」の中
		HouseD = 7,      // 交易都市: 職人の家の中
		RiftPlace = 8,   // 狭間の世界(裏ボスを倒すと、森の古い祭壇の奥に扉が開く)
		CavePlace = 9,   // 森の隠し洞窟(森の西の岩戸。古いレバーを引くと開く)
	};

	// 続きから遊ぶ場所(セーブデータに入る。中身を変えたら save.cpp の版を上げる)
	struct Location
	{
		int valid;       // 0 = なし(古いデータ・はじめから)
		int place;       // Place
		float x, y, z, yaw;
	};

	// 移動する(短い暗転)。spawn は着いた先で立つ場所の番号
	static void Go(int place, int spawn);

	// ---- セーブした場所から再開する ----
	// 町・草原・森・家の中のシーンが始まる時に今の場所を教える(ボス戦・タイトルでは -1)
	static void SetHere(int place) { s_Here = place; }
	static int GetHere() { return s_Here; }
	// 記録の直前に呼ぶ: 歩ける場所にいれば、プレイヤーの今の位置を「再開する場所」にする
	// (ボス戦中などは、その前にいた場所のまま)
	static void CaptureLocation();
	static const Location& GetResume() { return s_Resume; }
	static void SetResume(const Location& loc) { s_Resume = loc; }
	static void SetResumePlace(int place, float x, float z, float yaw);
	static void ClearResume() { s_Resume = Location{}; }
	static bool HasResume() { return s_Resume.valid != 0; }
	// 再開する場所へシーンを切り替える(タイトルの「つづきから」)
	static void Resume(float fade);
	// 着いた先で呼ぶ: 立つ場所があれば true(1回きり)
	static bool TakeSpawn(Vector3& outPosition, float& outYaw);
	// 出入口の操作の文字(「入る」など)
	static const char* ExitPrompt(int place, int spawn);

private:
	static int s_Spawn;
	static int s_Here;
	static Location s_Resume;
	static bool s_ResumePending;   // 次のシーンの TakeSpawn で再開の位置を返す
	static void ChangeTo(int place, float fade, bool loading);
};
