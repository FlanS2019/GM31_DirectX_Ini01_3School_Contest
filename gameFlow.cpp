// gameFlow.cpp
#include "main.h"
#include "gameFlow.h"

int GameFlow::s_Stage = GameFlow::Area1;
bool GameFlow::s_IntroSeen[GameFlow::StageCount] = {};
bool GameFlow::s_BossIntroSeen[GameFlow::StageCount] = {};
GameFlow::Record GameFlow::s_Total;

void GameFlow::StartNewGame()
{
	s_Stage = Area1;
	s_Total = Record();
}

void GameFlow::ClearStage(const Record& record)
{
	s_Total.time += record.time;
	s_Total.damageDealt += record.damageDealt;
	s_Total.damageTaken += record.damageTaken;
	if (record.maxCombo > s_Total.maxCombo) s_Total.maxCombo = record.maxCombo;
	s_Total.parries += record.parries;
	s_Total.dodges += record.dodges;
	if (s_Stage < Final) s_Stage++;
}

const char* GameFlow::GetAreaLabel(int stage)
{
	switch (stage)
	{
	case Area1: return "STAGE 1";
	case Area2: return "STAGE 2";
	default:    return "FINAL";
	}
}

const char* GameFlow::GetAreaName(int stage)
{
	switch (stage)
	{
	case Area1: return "崩れた採掘場";
	case Area2: return "古代遺跡の神殿";
	default:    return "封印の間";
	}
}

const char* GameFlow::GetObjective(int stage)
{
	switch (stage)
	{
	case Area1: return "目的: 石の兵を退け、採掘場の番人から封印の核を取り戻せ";
	case Area2: return "目的: 神殿の兵を退け、双刃の執行者を討て";
	default:    return "目的: 黒鉄の騎士を倒し、最後の封印の核を取り戻せ";
	}
}

const char* GameFlow::CalcRank(const Record& total)
{
	// 時間・被ダメージ・パリィ/回避の成功で点数を付ける
	float score = 0.0f;
	float minutes = total.time / 60.0f;
	if (minutes < 6.0f) score += 40.0f;
	else if (minutes < 9.0f) score += 28.0f;
	else if (minutes < 12.0f) score += 15.0f;

	if (total.damageTaken < 600.0f) score += 35.0f;
	else if (total.damageTaken < 1500.0f) score += 24.0f;
	else if (total.damageTaken < 2600.0f) score += 12.0f;

	float skill = (float)total.parries * 2.0f + (float)total.dodges;
	if (skill >= 24.0f) score += 25.0f;
	else if (skill >= 12.0f) score += 16.0f;
	else if (skill >= 5.0f) score += 8.0f;

	if (score >= 85.0f) return "S";
	if (score >= 65.0f) return "A";
	if (score >= 40.0f) return "B";
	return "C";
}

// セーブ・ロード用
void GameFlow::Export(Snapshot& out)
{
	out = Snapshot{};
	out.stage = s_Stage;
	for (int i = 0; i < StageCount && i < 8; i++)
	{
		out.introSeen[i] = s_IntroSeen[i];
		out.bossIntroSeen[i] = s_BossIntroSeen[i];
	}
	out.total = s_Total;
}

void GameFlow::Import(const Snapshot& in)
{
	s_Stage = (in.stage < Area1) ? Area1 : (in.stage > Final ? Final : in.stage);
	for (int i = 0; i < StageCount && i < 8; i++)
	{
		s_IntroSeen[i] = in.introSeen[i];
		s_BossIntroSeen[i] = in.bossIntroSeen[i];
	}
	s_Total = in.total;
}
