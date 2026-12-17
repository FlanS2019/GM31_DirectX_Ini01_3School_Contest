// loot.cpp
#include "main.h"
#include "loot.h"
#include "progress.h"

namespace
{
	const char* const kBenDiary[] =
	{
		"ccƒ‹ƒCƒ“‚ª‰¤“s‚ğ“Û‚ñ‚¾–éA‹ó‚Í•‚­—ô‚¯‚Ä‚¢‚½B",
		"‚í‚µ‚çÌŒ@•v‚ÍAR‚Ì‰œ‚Åu••ˆó‚ÌŠjv‚ğŒ@‚è“–‚Ä‚½‚Î‚©‚è‚¾‚Á‚½B",
		"‚ ‚ÌÎ‚Í”M‚ğ‚¿AG‚ê‚é‚Æ’N‚©‚Ìº‚ª‚µ‚½B¡v‚¦‚ÎA‚ ‚ê‚ªn‚Ü‚è‚¾‚Á‚½‚Ì‚¾B",
		"X‚ÌƒSƒuƒŠƒ“‚Ç‚à‚àA‚ ‚Ì–é‚©‚ç–­‚É‘›‚ª‚µ‚¢B“ì‚ÌX‚É‚Í‹ß‚Ã‚­‚È‚ÆA‘·‚ÉŒ¾‚Á‚Ä‚¨‚©‚Ë‚ÎB",
		nullptr,
	};
	const char* const kBenLetter[] =
	{
		"u•ƒ‚³‚ñ‚ÖBÌŒ@ê‚ÌB“¹‚ª•ö‚ê‚ÄA‚µ‚Î‚ç‚­‹A‚ê‚»‚¤‚É‚È‚¢B",
		"  •ö‚ê‚½‰œ‚ÅAÂ‚­Œõ‚éŒ‹»‚ğŒ©‚½B’‡ŠÔ‚Íƒ‹ƒCƒ“‚¾‚ÆŒ¾‚Á‚Ä“¦‚°o‚µ‚½B",
		"  –³–‚É–ß‚ê‚½‚çAX‚Ì•ó‚Ì˜b‚ğ‚Ü‚½•·‚©‚¹‚Ä‚­‚êB„Ÿ„Ÿƒgƒ}ƒXv",
		nullptr,
	};
	const char* const kBenBed[] =
	{
		"g‚¢‚Ü‚ê‚½Q°‚¾Bb‚Ì–Ñ”ç‚ªŠ|‚¯‚Ä‚ ‚éB",
		"–‚Ì‰º‚ÉAF‚ ‚¹‚½X‚Ì’n}‚ÌØ‚ê’[‚ª‚Í‚³‚Ü‚Á‚Ä‚¢‚½BuŒõ‚éƒLƒmƒR‚ğ‚½‚Ç‚êv‚Æ‘‚¢‚Ä‚ ‚éB",
		nullptr,
	};
	const char* const kSeraBed[] =
	{
		"‚«‚¿‚ñ‚Æ®‚¦‚ç‚ê‚½Q°‚¾BŠ±‚µ‚½–ò‘‚Ì‚è‚ª‚·‚éB",
		nullptr,
	};
	const char* const kOldBook[] =
	{
		"w••ˆó‚Ì‘E’fÍx",
		"„Ÿ„ŸŒÃ‚«‰¤‚ÍAĞ‚¢‚Ì—Í‚ğO‚Â‚ÌŠj‚É•ª‚¯‚Ä••‚¶‚½B",
		"„Ÿ„ŸŠj‚ª‘µ‚¤‚Æ‚«A••ˆó‚ÌŠÔ‚Ì”à‚ÍŠJ‚«A•“S‚Ì‹Rm‚ª–Ú‚ğŠo‚Ü‚·B",
		"„Ÿ„Ÿ‹Rm‚ğ“¢‚Ä‚é‚Ì‚ÍAŠj‚ÌŒõ‚ğ‚»‚Ìn‚Éh‚µ‚½Ò‚Ì‚İB",
		nullptr,
	};

	const char* const kMeadowStone[] =
	{
		"‘Û‚Ş‚µ‚½ŒÃ‚¢Î”è‚¾B•¶š‚Í‚Ù‚Æ‚ñ‚Çí‚ê‚Ä‚¢‚éB",
		"„Ÿ„Ÿ“ì‚ÌX‚Ì‰Ê‚ÄA‰¤‚ÍĞ‚¢‚ğ–å‚ÌŒü‚±‚¤‚É••‚¶‚½B",
		"„Ÿ„Ÿ–å‚ğ‚­‚®‚éÒ‚ÍAŠj‚ÌŒõ‚É‚³‚ê‚éB",
		nullptr,
	};
	const char* const kSealText[] =
	{
		"–å‚Ì’Œ‚É‚Ü‚ê‚½”è•¶‚¾B",
		"„Ÿ„Ÿ‚±‚Ì–å‚ÍO‚Â‚Ì’n‚Ö’Ê‚¶‚éB•ö‚ê‚½ÌŒ@êAŒÃ‘ãˆâÕ‚Ì_“aA‚»‚µ‚Ä••ˆó‚ÌŠÔB",
		"„Ÿ„ŸŠj‚ğæ‚è–ß‚·‚²‚Æ‚ÉA–å‚ÍŸ‚Ì“¹‚ğÆ‚ç‚·B",
		nullptr,
	};

	const char* const kInnBook[] =
	{
		"h‚Ì’ –Ê‚¾B”‘‚Ü‚è‹q‚Ì–¼‘O‚ª•À‚ñ‚Å‚¢‚éB",
		"ccÅŒã‚Ìƒy[ƒW‚ÉA•“S‚Ì–äÍ‚Ì••˜X‚ª‰Ÿ‚³‚ê‚½ˆêsBu••ˆó‚ÌŠÔ‚ÖŒü‚©‚¤B‹A‚ç‚Ê‚ÍA‚±‚ÌŒ•‚ğ’¬‚Öv",
		nullptr,
	};
	const char* const kEastGateNotice[] =
	{
		"–å‚Í”Â‚Æ–Ø” ‚Å‚Ó‚³‚ª‚ê‚Ä‚¢‚éB’£‚è†‚ª‚µ‚Ä‚ ‚éB",
		"u“Œ‚ÌŠX“¹‚Í—Î‚Ì‚½‚ßA“–•ª‚Ì‚ ‚¢‚¾’Ês~‚ß‚Æ‚·‚éB@ƒŠ[ƒxƒ‹ƒg‰q•º‘àv",
		nullptr,
	};
	// ---- — ƒ{ƒXE‹·ŠÔ‚Ì¢ŠE ----
	const char* const kRiftTablet1[] =
	{
		"Ó‚¯‚½Î”ÂB¯‚Ì‚æ‚¤‚È•¶š‚ª‚Ü‚ê‚Ä‚¢‚éB",
		"u‚±‚±‚Í‚Ì—¬‚ê‚©‚ç‚±‚Ú‚ê—‚¿‚½êŠB–Å‚Ñ‚½‘‚Ì‹L‰¯‚ªAŒ‹»‚Æ‚È‚Á‚Ä•Y‚¤v",
		"uO‚Â‚Ì‹L‰¯‚ğ¯‚ÌÕ’d‚ÖŠÒ‚¹B‚³‚·‚ê‚ÎA¯‘š‚Ìˆß‚ª—·l‚ğç‚é‚¾‚ë‚¤v",
		nullptr,
	};
	const char* const kRiftTablet2[] =
	{
		"”¼‚Î’ˆ‚É•‚‚¢‚½Î”ÂB",
		"u‹•–³‚ÌŒ•¹‚ÍA‚©‚Â‚Ä‰¤‘Å‹­‚ÌŒ•m‚¾‚Á‚½Bƒ‹ƒCƒ“‚ğa‚é‚½‚ß‚ÉA©‚ç‹•–³‚Ö‘Â‚¿‚½‚Ì‚¾v",
		"u‚»‚ÌŒ•‚ğŒp‚®Ò‚æB‹•–³‚É“Û‚Ü‚ê‚é‚ÈB‚¨‘O‚É‚ÍA‹A‚é“”‚ª‚ ‚é‚Ì‚¾‚©‚çv",
		nullptr,
	};
	const char* const kSealedRock[] =
	{
		"Šâ•Ç‚ÉAlŠp‚­Ø‚èo‚³‚ê‚½Î‚ª‚Í‚ß‚Ü‚ê‚Ä‚¢‚éBcc”à‚¾B",
		"‰Ÿ‚µ‚Ä‚à’@‚¢‚Ä‚à‚Ñ‚­‚Æ‚à‚µ‚È‚¢B‚Ç‚±‚©‚ÉA‚±‚ê‚ğ“®‚©‚·dŠ|‚¯‚ª‚ ‚é‚Ì‚©‚à‚µ‚ê‚È‚¢B",
		nullptr,
	};
	const char* const kCaveWriting[] =
	{
		"•Ç‚ÉŒÃ‚¢•¶š‚ª‚Ü‚ê‚Ä‚¢‚éB",
		"u‚±‚ÌB“¹‚ÍA‰¤‚Ì–½‚É‚æ‚è••‚¶‚éBŒõ‚éÎ‚ğŒ@‚è‚·‚¬‚½BX‚ª“{‚Á‚Ä‚¢‚év",
		"uccƒŒƒo[‚ğˆø‚­Ò‚æBX‚ÌŒb‚İ‚ÍA­‚µ‚¸‚Â•ª‚¯‚Ä‚à‚ç‚¤‚à‚Ì‚¾v",
		nullptr,
	};
	const char* const kUnfinishedSword[] =
	{
		"ì‚è‚©‚¯‚ÌŒ•‚¾Bn‚É×‚©‚È•¶š‚ª‚Ü‚ê‚Ä‚¢‚éB",
		"uŠj‚ÌŒõ‚ğh‚·n‚ÍAO“x’b‚¦‚Ä‚æ‚¤‚â‚­–Ú‚ğŠo‚Ü‚·vcc’b–è‚ÌŒ¾‚¢“`‚¦‚ç‚µ‚¢B",
		nullptr,
	};

	const Loot::Entry kTable[] =
	{
		// •ó” 
		{ 1, Loot::Kind::Chest, "•ó” ", 60, 1, 0, nullptr },     // ‘Œ´‚ÌŠâ‰A
		{ 2, Loot::Kind::Chest, "•ó” ", 120, 0, 1, nullptr },    // X: ƒSƒuƒŠƒ“‚Ì–ì‰c’n
		{ 3, Loot::Kind::Chest, "•ó” ", 200, 1, 1, nullptr },    // X: Œõ‚éƒLƒmƒR‚Ìæ‚Ì‹ó‚«’n
		{ 4, Loot::Kind::Chest, "•ó” ", 40, 1, 0, nullptr },     // ƒxƒ“‚Ì‰Æ
		{ 5, Loot::Kind::Chest, "•ó” ", 0, 2, 0, nullptr },      // ƒZƒ‰‚Ì‰Æ
		{ 6, Loot::Kind::Chest, "•ó” ", 150, 0, 1, nullptr },    // ŒğˆÕ“ss: El‚Ì‰Æ
		// ƒxƒ“‚Ì‰Æ
		{ 11, Loot::Kind::Read, "ƒxƒ“‚Ì“ú‹L", 0, 0, 0, kBenDiary },
		{ 12, Loot::Kind::Search, "ŒË’I", 25, 0, 0, nullptr },
		{ 13, Loot::Kind::Read, "Š÷‚Ìã‚Ìè†", 0, 0, 0, kBenLetter },
		{ 14, Loot::Kind::Look, "Q°", 0, 0, 0, kBenBed },
		// ƒZƒ‰‚Ì‰Æ
		{ 15, Loot::Kind::Look, "Q°", 0, 0, 0, kSeraBed },
		{ 16, Loot::Kind::Read, "ŒÃ‚¢–{", 0, 0, 0, kOldBook },
		{ 17, Loot::Kind::Search, "–ò‚Ì’I", 0, 1, 0, nullptr },
		{ 18, Loot::Kind::Search, "–Ø” ", 15, 0, 0, nullptr },
		// ‘Œ´‚ÌˆâÕEX‚Ì‰œ(round18)
		{ 19, Loot::Kind::Read, "ŒÃ‚¢Î”è", 0, 0, 0, kMeadowStone },
		{ 20, Loot::Kind::Search, "•ö‚ê‚½Î•Ç‚Ì‚·‚«ŠÔ", 30, 0, 0, nullptr },
		{ 21, Loot::Kind::Read, "–å‚Ì”è•¶", 0, 0, 0, kSealText },
		{ 22, Loot::Kind::Search, "ƒSƒuƒŠƒ“‚Ì‰×‘Ü", 45, 1, 0, nullptr },
		// ŒğˆÕ“ss‚Ì‰Æ‚Ì’†(round26)
		{ 23, Loot::Kind::Read, "h‚Ì’ –Ê", 0, 0, 0, kInnBook },
		{ 24, Loot::Kind::Search, "ğ’M‚Ì‰A", 35, 0, 0, nullptr },
		{ 25, Loot::Kind::Search, "‹q‚Ì–Y‚ê•¨", 0, 1, 0, nullptr },
		{ 26, Loot::Kind::Look, "ì‚è‚©‚¯‚ÌŒ•", 0, 0, 0, kUnfinishedSword },
		// ŒğˆÕ“ss: ­”NƒeƒBƒ€‚ÌŒõ‚éÎ(5‚ÂW‚ß‚ÄƒeƒBƒ€‚É“Í‚¯‚é)
		{ 27, Loot::Kind::Search, "Œõ‚éÎ", 0, 0, 0, nullptr },
		{ 28, Loot::Kind::Search, "Œõ‚éÎ", 0, 0, 0, nullptr },
		{ 29, Loot::Kind::Search, "Œõ‚éÎ", 0, 0, 0, nullptr },
		{ 30, Loot::Kind::Search, "Œõ‚éÎ", 0, 0, 0, nullptr },
		{ 31, Loot::Kind::Search, "Œõ‚éÎ", 0, 0, 0, nullptr },
		{ 32, Loot::Kind::Read, "•Â‚´‚³‚ê‚½“Œ–å", 0, 0, 0, kEastGateNotice },
		// — ƒ{ƒX(••ˆó‚ÌŒ‡•ĞEŒÃ‚¢Õ’d)B’†g‚Í TownUI ‚ªó‚¯‚Â
		{ 33, Loot::Kind::Search, "ŒÃ–Ø‚Ì‚¤‚ë", 0, 0, 0, nullptr },
		{ 34, Loot::Kind::Look, "ŒÃ‚¢Õ’d", 0, 0, 0, nullptr },
		// ‹·ŠÔ‚Ì¢ŠE(‹L‰¯‚ÌŒ‹»E¯‚ÌÕ’dEÎ”Â)
		{ 35, Loot::Kind::Search, "‹L‰¯‚ÌŒ‹»", 0, 0, 0, nullptr },
		{ 36, Loot::Kind::Search, "‹L‰¯‚ÌŒ‹»", 0, 0, 0, nullptr },
		{ 37, Loot::Kind::Search, "‹L‰¯‚ÌŒ‹»", 0, 0, 0, nullptr },
		{ 38, Loot::Kind::Look, "¯‚ÌÕ’d", 0, 0, 0, nullptr },
		{ 7, Loot::Kind::Chest, "•ó” ", 500, 0, 3, nullptr },    // ‹·ŠÔ‚Ì¢ŠE: –k‚Ì•‚“‡(•ó” ‚Ì”Ô†‚Í 1`9)
		{ 46, Loot::Kind::Read, "Ó‚¯‚½Î”Â", 0, 0, 0, kRiftTablet1 },
		{ 47, Loot::Kind::Read, "•‚‚©‚ÔÎ”Â", 0, 0, 0, kRiftTablet2 },
		// X‚ÌƒMƒ~ƒbƒN(’†g‚Í TownUI ‚Æ FieldMap ‚ªó‚¯‚Â)
		{ 50, Loot::Kind::Search, "“|–Ø", 0, 0, 0, nullptr },
		{ 51, Loot::Kind::Search, "‰ó‚ê‚½‹´", 0, 0, 0, nullptr },
		{ 52, Loot::Kind::Search, "ŒÃ‚¢ƒŒƒo[", 0, 0, 0, nullptr },
		{ 53, Loot::Kind::Look, "•Â‚´‚³‚ê‚½ŠâŒË", 0, 0, 0, kSealedRock },
		{ 54, Loot::Kind::Read, "•Ç‚ÌŒÃ‚¢•¶š", 0, 0, 0, kCaveWriting },
		{ 8, Loot::Kind::Chest, "•ó” ", 260, 0, 1, nullptr },    // X: “Œ‚Ì‘ò‚Ì‰œ(‹´‚ğ’¼‚·‚Æs‚¯‚é)
		{ 9, Loot::Kind::Chest, "ŒÃ‚¢•ó” ", 450, 1, 2, nullptr }, // X‚Ì‰B‚µ“´ŒA‚Ì‰œ
		// ˆË—Šu‘Œ´‚É–°‚é•óv(’†g‚Í TownUI ‚ªó‚¯‚Â)
		{ 48, Loot::Kind::Search, "_‚ç‚©‚¢“y", 0, 0, 0, nullptr },
		// ‘fŞ‚ÌÌ‚ê‚éêŠ(—ˆ‚é‚½‚Ñ‚É1‰ñ‚¸‚ÂB’†g‚Í TownUI)
		{ 60, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 61, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 62, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 63, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 64, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 65, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 66, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 67, Loot::Kind::Search, "“S‚Ìz–¬", 0, 0, 0, nullptr },
		{ 70, Loot::Kind::Search, "”’‚¢—ì–Ø", 0, 0, 0, nullptr },
		{ 71, Loot::Kind::Search, "”’‚¢—ì–Ø", 0, 0, 0, nullptr },
		{ 72, Loot::Kind::Search, "”’‚¢—ì–Ø", 0, 0, 0, nullptr },
		{ 73, Loot::Kind::Search, "”’‚¢—ì–Ø", 0, 0, 0, nullptr },
		{ 75, Loot::Kind::Search, "¯‹û‚Ì‚©‚½‚Ü‚è", 0, 0, 0, nullptr },
		{ 76, Loot::Kind::Search, "¯‹û‚Ì‚©‚½‚Ü‚è", 0, 0, 0, nullptr },
		{ 77, Loot::Kind::Search, "¯‹û‚Ì‚©‚½‚Ü‚è", 0, 0, 0, nullptr },
		{ 78, Loot::Kind::Search, "¯‹û‚Ì‚©‚½‚Ü‚è", 0, 0, 0, nullptr },
	};
}

bool Loot::s_Gathered[Loot::GatherLast - Loot::GatherFirst + 1] = {};

int Loot::GatherMaterial(int id)
{
	if (id >= 60 && id <= 69) return Progress::MatIron;
	if (id >= 70 && id <= 74) return Progress::MatBark;
	if (id >= 75 && id <= 79) return Progress::MatStardust;
	return -1;
}

bool Loot::IsGathered(int id)
{
	return IsGatherPoint(id) && s_Gathered[id - GatherFirst];
}

void Loot::MarkGathered(int id)
{
	if (IsGatherPoint(id)) s_Gathered[id - GatherFirst] = true;
}

void Loot::ResetGathered()
{
	for (bool& g : s_Gathered) g = false;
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
	case Kind::Chest: return looted ? nullptr : "ŠJ‚¯‚é";
	case Kind::Read:  return "“Ç‚Ş";
	default:
		if (IsGatherPoint(e.id))
		{
			// Ì‚ê‚éêŠ: Ì‚Á‚½‚ç(‚±‚ÌêŠ‚É‚¢‚éŠÔ‚Í)‚à‚¤o‚³‚È‚¢
			if (IsGathered(e.id)) return nullptr;
			int m = GatherMaterial(e.id);
			return (m == Progress::MatIron) ? "Œ@‚é" : (m == Progress::MatBark) ? "÷”ç‚ğ‚Í‚®" : "E‚¤";
		}
		// X‚ÌƒMƒ~ƒbƒN: “®‚©‚µ‚½‚ç(ŠJ‚¯‚½‚ç)‚à‚¤o‚³‚È‚¢
		if (e.id == 50) return looted ? nullptr : "‰Ÿ‚·";
		if (e.id == 51) return looted ? nullptr : "’¼‚·";
		if (e.id == 52) return looted ? nullptr : "ˆø‚­";
		if (e.id == 53) return Progress::IsLooted(52) ? nullptr : "’²‚×‚é";
		if (e.id == TreasureId)
		{
			// ˆË—Šu‘Œ´‚É–°‚é•óv‚ğó‚¯‚Ä‚¢‚éŠÔ‚¾‚¯Œ@‚ê‚é
			return (Progress::GetQuestState(2) == Progress::QuestActive && !looted) ? "Œ@‚é" : nullptr;
		}
		if (e.id >= 27 && e.id <= 31) return looted ? nullptr : "E‚¤";   // Œõ‚éÎ‚ÍE‚Á‚½‚çÁ‚¦‚é
		if (e.id == 33) return looted ? nullptr : "è‚ğ“ü‚ê‚é";            // ••ˆó‚ÌŒ‡•Ğ
		if (e.id >= 35 && e.id <= 37) return looted ? nullptr : "E‚¤";   // ‹L‰¯‚ÌŒ‹»
		return "’²‚×‚é";
	}
}
