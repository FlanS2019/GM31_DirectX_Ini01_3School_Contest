// gameTime.cpp
#include "main.h"
#include "gameTime.h"

float GameTime::s_TimeScale = 1.0f;
float GameTime::s_HitStopTimer = 0.0f;
float GameTime::s_HitStopScale = 0.03f;
float GameTime::s_SlowTimer = 0.0f;
float GameTime::s_SlowScale = 1.0f;
float GameTime::s_TotalGameTime = 0.0f;
float GameTime::s_EnemySlowTimer = 0.0f;
float GameTime::s_EnemySlowScale = 1.0f;
float GameTime::s_EnemyScale = 1.0f;

void GameTime::Reset()
{
	s_TimeScale = 1.0f;
	s_HitStopTimer = 0.0f;
	s_HitStopScale = 0.03f;
	s_SlowTimer = 0.0f;
	s_SlowScale = 1.0f;
	s_TotalGameTime = 0.0f;
	s_EnemySlowTimer = 0.0f;
	s_EnemySlowScale = 1.0f;
	s_EnemyScale = 1.0f;
}

void GameTime::Update()
{
	const float realDt = RealDt();

	float scale = 1.0f;

	if (s_SlowTimer > 0.0f)
	{
		s_SlowTimer -= realDt;
		if (s_SlowTimer < 0.0f) s_SlowTimer = 0.0f;
		scale = s_SlowScale;
	}

	if (s_HitStopTimer > 0.0f)
	{
		s_HitStopTimer -= realDt;
		if (s_HitStopTimer < 0.0f) s_HitStopTimer = 0.0f;
		if (s_HitStopScale < scale) scale = s_HitStopScale;
	}

	s_TimeScale = scale;
	s_TotalGameTime += realDt * s_TimeScale;

	// 敵だけのスロー(実時間で減らす: 全体のスローと重なっても長さが変わらない)
	if (s_EnemySlowTimer > 0.0f)
	{
		s_EnemySlowTimer -= realDt;
		if (s_EnemySlowTimer < 0.0f) s_EnemySlowTimer = 0.0f;
	}
	s_EnemyScale = (s_EnemySlowTimer > 0.0f) ? s_EnemySlowScale : 1.0f;
}

void GameTime::HitStop(float seconds, float scale)
{
	if (seconds <= 0.0f) return;

	// すでにより長いヒットストップ中なら短い方で上書きしない
	if (seconds > s_HitStopTimer)
	{
		s_HitStopTimer = seconds;
	}
	s_HitStopScale = scale;
}

void GameTime::SlowMotion(float seconds, float scale)
{
	if (seconds <= 0.0f) return;
	s_SlowTimer = seconds;
	s_SlowScale = scale;
}

void GameTime::EnemySlow(float seconds, float scale)
{
	if (seconds <= 0.0f) return;
	s_EnemySlowTimer = seconds;
	s_EnemySlowScale = scale;
	s_EnemyScale = scale;
}
