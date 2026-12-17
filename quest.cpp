// quest.cpp
#include "main.h"
#include "quest.h"
#include "progress.h"
#include "world.h"
#include "townUI.h"
#include <cstdio>
#include <cmath>

int Quest::s_RunState = 0;
bool Quest::s_RunArmed = false;
float Quest::s_RunTime = 0.0f;

namespace
{
	const Quest::Info kQuests[Quest::Count] =
	{
		{ "討伐", "森のゴブリン退治", "街道の商人組合",
			"森のゴブリンが荷馬車を襲っている。8体ほど追い払ってほしい。受けてから倒した数だけ数える。",
			400, 0, 1, Progress::ToStage1 },
		{ "素材", "鉄鉱石の納品", "鍛冶師ドルガン",
			"炉の鉄が足りない。森や草原の岩から鉄鉱石を掘って、5個届けてくれ。掘れる岩は、近づくと光って見える。",
			350, 2, 0, Progress::ToStage1 },
		{ "宝探し", "草原に眠る宝", "古地図を拾った旅人",
			"「最後の町の南、草原の西のはずれ。二本の枯れ木が門のように並ぶ間に、宝を埋めた」……古い地図の走り書きだ。",
			200, 0, 0, Progress::ToStage1 },
		{ "手伝い", "薬師ノアの薬草集め", "薬師ノア",
			"薬に使う「霊木の樹皮」を3枚ほしいの。森の中の、白く光る木からはがせるはずよ。",
			250, 0, 2, Progress::ToStage1 },
		{ "時間", "森の駆け抜け", "衛兵カイ",
			"森の北の入口から、奥の封印の門まで35秒以内に駆け抜けてみろ。足の速さも腕のうちだ。失敗したら、森に入り直せばやり直せる。",
			500, 0, 0, Progress::ToStage1 },
		{ "強敵", "ゴブリン王討伐", "リーベルト衛兵隊",
			"森の東に、ゴブリンどもを束ねる王が陣を張った。並の剣士では歯が立たない。……腕に覚えがあるなら頼む。",
			800, 0, 1, Progress::ToStage2 },
	};
}

const Quest::Info& Quest::Get(int q)
{
	if (q < 0 || q >= Count) q = 0;
	return kQuests[q];
}

bool Quest::IsUnlocked(int q)
{
	return Progress::GetStory() >= Get(q).minStory;
}

int Quest::GetState(int q)
{
	return Progress::GetQuestState(q);
}

void Quest::Accept(int q)
{
	if (GetState(q) != Progress::QuestNone || !IsUnlocked(q)) return;
	Progress::SetQuestState(q, Progress::QuestActive);
	if (q == GoblinHunt) Progress::SetQuestKills(0);
	// ゴブリン王を先に倒していた: すぐ報告できる
	if (q == KingHunt && Progress::IsLooted(Progress::FlagShardElite)) Progress::SetQuestState(q, Progress::QuestCleared);
}

bool Quest::CanReport(int q)
{
	int s = GetState(q);
	if (s == Progress::QuestCleared) return true;
	if (s != Progress::QuestActive) return false;
	if (q == IronDelivery) return Progress::GetMaterial(Progress::MatIron) >= kIronGoal;
	if (q == HerbHelp) return Progress::GetMaterial(Progress::MatBark) >= kBarkGoal;
	return false;
}

void Quest::Report(int q)
{
	if (!CanReport(q)) return;
	const Info& info = Get(q);
	char buf[64];
	if (q == IronDelivery)
	{
		Progress::SpendMaterial(Progress::MatIron, kIronGoal);
		sprintf_s(buf, "%s ×%d を渡した", Progress::GetMaterialInfo(Progress::MatIron).name, kIronGoal);
		TownUI::PushItemNotice(buf);
	}
	if (q == HerbHelp)
	{
		Progress::SpendMaterial(Progress::MatBark, kBarkGoal);
		sprintf_s(buf, "%s ×%d を渡した", Progress::GetMaterialInfo(Progress::MatBark).name, kBarkGoal);
		TownUI::PushItemNotice(buf);
	}
	Progress::SetQuestState(q, Progress::QuestDone);
	if (info.runes > 0)
	{
		Progress::AddRunes(info.runes);
		sprintf_s(buf, "ルーン +%d", info.runes);
		TownUI::PushItemNotice(buf);
	}
	struct { int item; int count; } gifts[2] = { { Progress::Potion, info.potions }, { Progress::HiPotion, info.hiPotions } };
	for (const auto& g : gifts)
	{
		if (g.count <= 0) continue;
		int room = Progress::kMaxItems - Progress::GetItemCount(g.item);
		int add = (g.count < room) ? g.count : room;
		if (add > 0) Progress::AddItem(g.item, add);
		sprintf_s(buf, "%s ×%d%s", Progress::GetItemInfo(g.item).name, g.count, (add < g.count) ? "(持ちきれない)" : "");
		TownUI::PushItemNotice(buf);
	}
}

void Quest::GetProgressText(int q, char* out, size_t size)
{
	int s = GetState(q);
	if (s == Progress::QuestDone) { sprintf_s(out, size, "完了"); return; }
	if (s == Progress::QuestNone) { sprintf_s(out, size, IsUnlocked(q) ? "未受注" : "まだ受けられない"); return; }
	if (s == Progress::QuestCleared) { sprintf_s(out, size, "達成！ 依頼所へ報告しよう"); return; }
	switch (q)
	{
	case GoblinHunt: sprintf_s(out, size, "倒したゴブリン %d / %d 体", Progress::GetQuestKills(), kGoblinGoal); break;
	case IronDelivery: sprintf_s(out, size, "鉄鉱石 %d / %d 個", Progress::GetMaterial(Progress::MatIron), kIronGoal); break;
	case Treasure: sprintf_s(out, size, "草原の西、二本の枯れ木の間を探す"); break;
	case HerbHelp: sprintf_s(out, size, "霊木の樹皮 %d / %d 枚", Progress::GetMaterial(Progress::MatBark), kBarkGoal); break;
	case ForestRun: sprintf_s(out, size, "森の北の入口から走り出す(%d秒以内)", (int)kRunLimit); break;
	case KingHunt: sprintf_s(out, size, "森の東の陣にいるゴブリン王を倒す"); break;
	default: out[0] = '\0'; break;
	}
}

int Quest::CountReportable()
{
	int n = 0;
	for (int q = 0; q < Count; q++) if (CanReport(q)) n++;
	return n;
}

int Quest::CountActive()
{
	int n = 0;
	for (int q = 0; q < Count; q++)
	{
		int s = GetState(q);
		if (s == Progress::QuestActive || s == Progress::QuestCleared) n++;
	}
	return n;
}

void Quest::OnGoblinKilled(int rank)
{
	if (GetState(GoblinHunt) == Progress::QuestActive && rank != 2)
	{
		// 森・草原のゴブリン(狭間の世界の影は数えない)
		int k = Progress::GetQuestKills() + 1;
		Progress::SetQuestKills(k);
		char buf[64];
		if (k >= kGoblinGoal)
		{
			Progress::SetQuestState(GoblinHunt, Progress::QuestCleared);
			TownUI::PushItemNotice("依頼達成「森のゴブリン退治」");
		}
		else
		{
			sprintf_s(buf, "ゴブリン退治 %d / %d", k, kGoblinGoal);
			TownUI::PushItemNotice(buf);
		}
	}
	if (rank == 1 && GetState(KingHunt) == Progress::QuestActive)
	{
		Progress::SetQuestState(KingHunt, Progress::QuestCleared);
		TownUI::PushItemNotice("依頼達成「ゴブリン王討伐」");
	}
}

void Quest::OnTreasureFound()
{
	if (GetState(Treasure) != Progress::QuestActive) return;
	Progress::SetQuestState(Treasure, Progress::QuestCleared);
}

void Quest::ResetRun()
{
	s_RunState = 0;
	s_RunArmed = false;
	s_RunTime = 0.0f;
}

int Quest::UpdateRun(float dt, int place, const Vector3& p)
{
	if (place != World::ForestPlace || GetState(ForestRun) != Progress::QuestActive) return RunNone;
	if (s_RunState == 0)
	{
		// 北の入口(z = 41 あたり)に立ってから、南へ走り出した瞬間に計り始める
		if (p.z >= 40.5f) s_RunArmed = true;
		if (s_RunArmed && p.z < 40.0f)
		{
			s_RunState = 1;
			s_RunTime = 0.0f;
			return RunStarted;
		}
		return RunNone;
	}
	if (s_RunState != 1) return RunNone;
	s_RunTime += dt;
	if (p.z < -34.0f && fabsf(p.x) < 8.0f)
	{
		// 封印の門の前に着いた
		s_RunState = 2;
		if (s_RunTime <= kRunLimit)
		{
			Progress::SetQuestState(ForestRun, Progress::QuestCleared);
			return RunCleared;
		}
		return RunFailed;
	}
	if (s_RunTime > kRunLimit)
	{
		s_RunState = 2;
		return RunFailed;
	}
	return RunNone;
}
