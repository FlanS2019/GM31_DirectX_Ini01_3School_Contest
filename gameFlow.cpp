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
	case Area1: return "•ö‚ê‚½ÌŒ@ê";
	case Area2: return "ŒÃ‘ãˆâÕ‚Ì_“a";
	default:    return "••ˆó‚ÌŠÔ";
	}
}

const char* GameFlow::GetObjective(int stage)
{
	switch (stage)
	{
	case Area1: return "–Ú“I: Î‚Ì•º‚ð‘Þ‚¯AÌŒ@ê‚Ì”Ôl‚©‚ç••ˆó‚ÌŠj‚ðŽæ‚è–ß‚¹";
	case Area2: return "–Ú“I: _“a‚Ì•º‚ð‘Þ‚¯A‘on‚ÌŽ·sŽÒ‚ð“¢‚Ä";
	default:    return "–Ú“I: •“S‚Ì‹RŽm‚ð“|‚µAÅŒã‚Ì••ˆó‚ÌŠj‚ðŽæ‚è–ß‚¹";
	}
}

const char* GameFlow::CalcRank(const Record& total)
{
	// ŽžŠÔE”íƒ_ƒ[ƒWEƒpƒŠƒB/‰ñ”ð‚Ì¬Œ÷‚Å“_”‚ð•t‚¯‚é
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
