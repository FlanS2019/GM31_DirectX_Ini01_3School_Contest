#include "gameStats.h"
#include <cstring>

namespace
{
	int g_ElapsedFrames = 0;
	int g_TotalKeys = 0;
	int g_KeysCollected = 0;

	int g_ItemsSpawned = 0;
	int g_ItemsCollected = 0;

	int g_FearEventCount = 0;

	float g_FinalBatteryPercent = 100.0f;

	char g_FinalLocation[64] = "";

	// STEP-Result: 「探索率」簡易近似値用。マップ側(現時点ではundergroundMap.cpp)
	// が自分のグリッドの行*列を一度だけSetExplorationTotalCells()で渡し、
	// プレイヤーが踏んだセルをNotifyGridCellVisited()でcellIndex単位で報告する。
	// 256は現状の地下グリッド(19行x9列=171)に十分な余裕を持たせた上限。
	const int kMaxExplorationCells = 256;
	bool g_ExplorationVisited[kMaxExplorationCells] = {};
	int g_ExplorationVisitedCount = 0;
	int g_ExplorationTotalCells = 0;

	bool g_OutcomeFailed = false;
	char g_FailureReason[128] = "";
}

void GameStats::Reset()
{
	g_ElapsedFrames = 0;
	g_TotalKeys = 0;
	g_KeysCollected = 0;

	g_ItemsSpawned = 0;
	g_ItemsCollected = 0;

	g_FearEventCount = 0;

	g_FinalBatteryPercent = 100.0f;
	g_FinalLocation[0] = '\0';

	for (int i = 0; i < kMaxExplorationCells; i++) g_ExplorationVisited[i] = false;
	g_ExplorationVisitedCount = 0;
	g_ExplorationTotalCells = 0;

	g_OutcomeFailed = false;
	g_FailureReason[0] = '\0';
}

void GameStats::Tick()
{
	g_ElapsedFrames++;
}

void GameStats::NotifyKeySpawned()
{
	g_TotalKeys++;
}

void GameStats::NotifyKeyCollected()
{
	g_KeysCollected++;
}

float GameStats::GetElapsedSeconds()
{
	// Manager::Update()側のdt固定値(1.0f / 60.0f)に合わせてある。
	return g_ElapsedFrames / 60.0f;
}

int GameStats::GetKeysCollected()
{
	return g_KeysCollected;
}

int GameStats::GetTotalKeys()
{
	return g_TotalKeys;
}

void GameStats::NotifyItemSpawned()
{
	g_ItemsSpawned++;
}

void GameStats::NotifyItemCollected()
{
	g_ItemsCollected++;
}

int GameStats::GetItemsCollected()
{
	return g_ItemsCollected;
}

int GameStats::GetTotalItems()
{
	return g_ItemsSpawned;
}

void GameStats::NotifyFearEvent()
{
	g_FearEventCount++;
}

int GameStats::GetFearEventCount()
{
	return g_FearEventCount;
}

void GameStats::RecordFinalBatteryPercent(float percent)
{
	g_FinalBatteryPercent = percent;
}

float GameStats::GetFinalBatteryPercent()
{
	return g_FinalBatteryPercent;
}

void GameStats::SetFinalLocation(const char* location)
{
	strncpy_s(g_FinalLocation, location ? location : "", _TRUNCATE);
}

const char* GameStats::GetFinalLocation()
{
	return g_FinalLocation;
}

void GameStats::SetExplorationTotalCells(int totalOpenCells)
{
	g_ExplorationTotalCells = totalOpenCells;
}

void GameStats::NotifyGridCellVisited(int cellIndex)
{
	if (cellIndex < 0 || cellIndex >= kMaxExplorationCells) return;

	if (!g_ExplorationVisited[cellIndex])
	{
		g_ExplorationVisited[cellIndex] = true;
		g_ExplorationVisitedCount++;
	}
}

float GameStats::GetExplorationRate()
{
	if (g_ExplorationTotalCells <= 0) return 0.0f;

	int visited = g_ExplorationVisitedCount;
	if (visited > g_ExplorationTotalCells) visited = g_ExplorationTotalCells;

	return 100.0f * (float)visited / (float)g_ExplorationTotalCells;
}

void GameStats::SetOutcomeFailed(bool failed, const char* reason)
{
	g_OutcomeFailed = failed;
	strncpy_s(g_FailureReason, reason ? reason : "", _TRUNCATE);
}

bool GameStats::IsOutcomeFailed()
{
	return g_OutcomeFailed;
}

const char* GameStats::GetFailureReason()
{
	return g_FailureReason;
}
