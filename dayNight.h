// dayNight.h
// DREADBLADE: 昼と夜(追加改修・最終強化指示書 6章)。
//   町・草原・森・交易都市を歩いている間、時間が進む(ゲームの1時間 = 40秒。1日 = 16分)。
//   朝は白く明るく、夕方は今までの夕焼け、夜は青く暗くなり、空には星と月が出る。
//   狭間の世界・家の中・洞窟・ボス戦では光を変えない(家の中にいる間も時間は進む)。
//   時刻はセーブに入る(WorldMap の記録と一緒)。
#pragma once

#include "main.h"

class DayNight
{
public:
	static constexpr float kSecondsPerHour = 40.0f;
	static constexpr float kStartHour = 16.5f;   // はじめから遊ぶ時の時刻(夕方)

	static void Reset() { s_Hour = kStartHour; }
	static float GetHour() { return s_Hour; }
	static void SetHour(float hour);
	// 毎フレーム(TownUI から)。place: World::Place
	static void Update(float dt, int place);
	// シーンが始まった時(TownUI::Init): そのシーンの光の色を覚えておく
	static void BeginScene(int place);
	static bool IsOutdoor(int place);

	static float NightFactor();          // 0 = 昼 / 1 = 真夜中
	static XMFLOAT4 SkyTint();           // 空のドームに掛ける色
	static void DrawStars(const XMFLOAT3& eye);   // 夜空の星と月(FieldMap::DrawSkyDome から)
	static const char* PhaseName();      // 「朝」「昼」「夕方」「夜」「深夜」

private:
	static float s_Hour;
	static bool s_HasBase;
	static XMFLOAT4 s_BaseDiffuse;
	static XMFLOAT4 s_BaseAmbient;
	static int s_Place;
};
