// worldMap.h
// DREADBLADE: 地図(追加改修・最終強化指示書 6章)。
//   - 右下の小さな地図(ミニマップ): 自分のまわり約70m。北が上、自分は矢印
//   - M キーで全体の地図: 歩いた所だけが見える(行っていない所は暗いまま)
//   - 建物・岩・川(当たりの箱)、出入口、開けていない宝箱、素材の採れる場所、店の人、ゴブリンを描く
//   歩いた所(4m ごとのます目)と昼夜の時刻はセーブに入る(Snapshot)。
#pragma once

#include "main.h"

class WorldMap
{
public:
	struct Snapshot
	{
		int valid;               // 0 = 古いセーブ(地図・時刻なし)
		int hourMinutes;         // 昼夜の時刻(分)
		unsigned int bits[72];   // 歩いたます目
		int reserved[8];
	};
	static void Export(Snapshot& out);
	static void Import(const Snapshot& in);
	static void Reset();

	// 地図がある場所か(家の中は無し)
	static bool HasMap(int place);
	// 毎フレーム: 自分のまわりのます目を「歩いた」にする
	static void Update(int place, const Vector3& playerPos);
	// 描く(TownUI の Draw から。Hud::Begin の後)
	static void DrawMini(int place, const Vector3& playerPos, float playerYaw);
	static void DrawFull(int place, const Vector3& playerPos, float playerYaw, float time);

private:
	struct Area
	{
		int place;
		float minX, minZ, maxX, maxZ;
		const char* name;
		int cols, rows, offset;   // ます目の数と、bits の中の始まり(Init で決める)
	};
	static unsigned int s_Bits[72];
	static const Area* FindArea(int place);
	static bool IsVisited(const Area& a, float x, float z);
	static bool CellVisited(const Area& a, int cx, int cz);
	static void DrawLayers(const Area& a, int place, float cx, float cz, float scale, float left, float top, float width, float height,
		bool full, const Vector3& playerPos, float playerYaw, float time);
};
