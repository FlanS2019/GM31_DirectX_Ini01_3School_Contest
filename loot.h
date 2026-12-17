// loot.h
// DREADBLADE: 調べられる物の一覧(オープンワールド・探索追加仕様書 19章・20章)。
//   配置ファイル(model\layout\*.txt)の「i 番号 x y z 向き 半径」の番号が、この表の番号。
//   - 宝箱(1～9): 開けると中身が手に入る。開けた箱は開いたまま(二度と取れない)
//   - 棚・戸棚・木箱(探す): 小さな報酬。一度探したら「もう何もない」
//   - 本・手紙(読む)・寝床など(見る): 何度でも読める。世界のことが少しずつ分かる
//   - 採れる場所(60～79): 鉱石の岩・霊木・星屑。その場所に来るたびに1回ずつ採れる(セーブには残さない)
//   - 48: 依頼「草原に眠る宝」の宝の場所(依頼を受けている間だけ掘れる)
#pragma once

class Loot
{
public:
	enum class Kind
	{
		Chest,    // 宝箱(モデルを描き、ふたが開く)
		Search,   // 棚・戸棚・木箱
		Read,     // 本・手紙・日記
		Look,     // 見るだけ
	};

	struct Entry
	{
		int id;
		Kind kind;
		const char* name;       // 調べた時に出す名前(会話の窓の見出し)
		int runes;
		int potions;
		int hiPotions;
		const char* const* lines;   // 読む・見る時の文章(nullptr で終わる)
	};

	static const Entry* Find(int id);
	static const char* Prompt(const Entry& e, bool looted);   // 「E 開ける」など
	static bool IsChest(int id) { return id >= 1 && id <= 9; }

	// ---- 素材の採れる場所(60～69 鉄鉱石 / 70～74 霊木の樹皮 / 75～79 星屑の結晶) ----
	enum { GatherFirst = 60, GatherLast = 79, TreasureId = 48 };
	static bool IsGatherPoint(int id) { return id >= GatherFirst && id <= GatherLast; }
	static int GatherMaterial(int id);              // Progress::Material(採れる場所でなければ -1)
	static bool IsGathered(int id);                 // この場所に来てから、もう採ったか
	static void MarkGathered(int id);
	static void ResetGathered();                    // 場所を移るたびに呼ぶ(また採れるようになる)

private:
	static bool s_Gathered[GatherLast - GatherFirst + 1];
};
