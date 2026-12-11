// loot.h
// DREADBLADE: 調べられる物の一覧(オープンワールド・探索追加仕様書 19章・20章)。
//   配置ファイル(model\layout\*.txt)の「i 番号 x y z 向き 半径」の番号が、この表の番号。
//   - 宝箱(1～9): 開けると中身が手に入る。開けた箱は開いたまま(二度と取れない)
//   - 棚・戸棚・木箱(探す): 小さな報酬。一度探したら「もう何もない」
//   - 本・手紙(読む)・寝床など(見る): 何度でも読める。世界のことが少しずつ分かる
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
};
