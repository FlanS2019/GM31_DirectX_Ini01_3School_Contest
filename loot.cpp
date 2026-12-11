// loot.cpp
#include "main.h"
#include "loot.h"

namespace
{
	const char* const kBenDiary[] =
	{
		"……ルインが王都を呑んだ夜、空は黒く裂けていた。",
		"わしら採掘夫は、山の奥で「封印の核」を掘り当てたばかりだった。",
		"あの石は熱を持ち、触れると誰かの声がした。今思えば、あれが始まりだったのだ。",
		"森のゴブリンどもも、あの夜から妙に騒がしい。南の森には近づくなと、孫に言っておかねば。",
		nullptr,
	};
	const char* const kBenLetter[] =
	{
		"「父さんへ。採掘場の坑道が崩れて、しばらく帰れそうにない。",
		"  崩れた奥で、青く光る結晶を見た。仲間はルインだと言って逃げ出した。",
		"  無事に戻れたら、森の宝の話をまた聞かせてくれ。──トマス」",
		nullptr,
	};
	const char* const kBenBed[] =
	{
		"使い込まれた寝床だ。獣の毛皮が掛けてある。",
		"枕の下に、色あせた森の地図の切れ端がはさまっていた。「光るキノコをたどれ」と書いてある。",
		nullptr,
	};
	const char* const kSeraBed[] =
	{
		"きちんと整えられた寝床だ。干した薬草の香りがする。",
		nullptr,
	};
	const char* const kOldBook[] =
	{
		"『封印の書・断章』",
		"──古き王は、災いの力を三つの核に分けて封じた。",
		"──核が揃うとき、封印の間の扉は開き、黒鉄の騎士が目を覚ます。",
		"──騎士を討てるのは、核の光をその刃に宿した者のみ。",
		nullptr,
	};

	const char* const kMeadowStone[] =
	{
		"苔むした古い石碑だ。文字はほとんど削れている。",
		"──南の森の果て、王は災いを門の向こうに封じた。",
		"──門をくぐる者は、核の光に試される。",
		nullptr,
	};
	const char* const kSealText[] =
	{
		"門の柱に刻まれた碑文だ。",
		"──この門は三つの地へ通じる。崩れた採掘場、古代遺跡の神殿、そして封印の間。",
		"──核を取り戻すごとに、門は次の道を照らす。",
		nullptr,
	};

	const Loot::Entry kTable[] =
	{
		// 宝箱
		{ 1, Loot::Kind::Chest, "宝箱", 60, 1, 0, nullptr },     // 草原の岩陰
		{ 2, Loot::Kind::Chest, "宝箱", 120, 0, 1, nullptr },    // 森: ゴブリンの野営地
		{ 3, Loot::Kind::Chest, "宝箱", 200, 1, 1, nullptr },    // 森: 光るキノコの先の空き地
		{ 4, Loot::Kind::Chest, "宝箱", 40, 1, 0, nullptr },     // ベンの家
		{ 5, Loot::Kind::Chest, "宝箱", 0, 2, 0, nullptr },      // セラの家
		// ベンの家
		{ 11, Loot::Kind::Read, "ベンの日記", 0, 0, 0, kBenDiary },
		{ 12, Loot::Kind::Search, "戸棚", 25, 0, 0, nullptr },
		{ 13, Loot::Kind::Read, "机の上の手紙", 0, 0, 0, kBenLetter },
		{ 14, Loot::Kind::Look, "寝床", 0, 0, 0, kBenBed },
		// セラの家
		{ 15, Loot::Kind::Look, "寝床", 0, 0, 0, kSeraBed },
		{ 16, Loot::Kind::Read, "古い本", 0, 0, 0, kOldBook },
		{ 17, Loot::Kind::Search, "薬の棚", 0, 1, 0, nullptr },
		{ 18, Loot::Kind::Search, "木箱", 15, 0, 0, nullptr },
		// 草原の遺跡・森の奥(round18)
		{ 19, Loot::Kind::Read, "古い石碑", 0, 0, 0, kMeadowStone },
		{ 20, Loot::Kind::Search, "崩れた石壁のすき間", 30, 0, 0, nullptr },
		{ 21, Loot::Kind::Read, "門の碑文", 0, 0, 0, kSealText },
		{ 22, Loot::Kind::Search, "ゴブリンの荷袋", 45, 1, 0, nullptr },
	};
}

const Loot::Entry* Loot::Find(int id)
{
	for (const Entry& e : kTable)
	{
		if (e.id == id) return &e;
	}
	return nullptr;
}

const char* Loot::Prompt(const Entry& e, bool looted)
{
	switch (e.kind)
	{
	case Kind::Chest: return looted ? nullptr : "開ける";
	case Kind::Read:  return "読む";
	default:          return "調べる";
	}
}
