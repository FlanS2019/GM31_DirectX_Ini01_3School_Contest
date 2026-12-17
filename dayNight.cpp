// dayNight.cpp
#include "main.h"
#include "dayNight.h"
#include "manager.h"
#include "light.h"
#include "world.h"
#include "fireFx.h"
#include "blockMesh.h"
#include <cmath>

float DayNight::s_Hour = DayNight::kStartHour;
bool DayNight::s_HasBase = false;
XMFLOAT4 DayNight::s_BaseDiffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
XMFLOAT4 DayNight::s_BaseAmbient = XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);
int DayNight::s_Place = -1;

namespace
{
	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	float Smooth(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }

	// ó[èƒÇØ(ç°Ç‹Ç≈ÇÃêF)Ç…Ç©ÇØÇÈî{ó¶: íãÇÕîíÇ≠ñæÇÈÇ≠ÅAñÈÇÕê¬Ç≠à√Ç≠
	const XMFLOAT3 kDayDiffuse(1.00f, 1.18f, 1.45f);
	const XMFLOAT3 kDayAmbient(1.15f, 1.20f, 1.12f);
	const XMFLOAT3 kNightDiffuse(0.26f, 0.34f, 0.62f);
	const XMFLOAT3 kNightAmbient(0.46f, 0.52f, 0.80f);

	// ó[èƒÇØÅEí©èƒÇØÇÃã≠Ç≥(18éûÇ∆6éûÇ≈àÍî‘ã≠Ç¢)
	float Dusk(float h)
	{
		float a = 1.0f - fabsf(h - 18.0f) / 1.6f;
		float b = 1.0f - fabsf(h - 6.0f) / 1.3f;
		return Clamp01(a > b ? a : b);
	}
}

void DayNight::SetHour(float hour)
{
	while (hour < 0.0f) hour += 24.0f;
	while (hour >= 24.0f) hour -= 24.0f;
	s_Hour = hour;
}

bool DayNight::IsOutdoor(int place)
{
	return place == World::TownPlace || place == World::ForestPlace || place == World::CityPlace;
}

float DayNight::NightFactor()
{
	float h = s_Hour;
	if (h >= 7.0f && h <= 17.0f) return 0.0f;
	if (h > 17.0f && h < 19.5f) return Smooth((h - 17.0f) / 2.5f);
	if (h >= 4.5f && h < 7.0f) return 1.0f - Smooth((h - 4.5f) / 2.5f);
	return 1.0f;
}

const char* DayNight::PhaseName()
{
	float h = s_Hour;
	if (h >= 5.0f && h < 10.0f) return "í©";
	if (h >= 10.0f && h < 16.5f) return "íã";
	if (h >= 16.5f && h < 19.5f) return "ó[ï˚";
	if (h >= 19.5f || h < 1.0f) return "ñÈ";
	return "ê[ñÈ";
}

void DayNight::BeginScene(int place)
{
	s_Place = place;
	s_HasBase = false;
	Light* light = Manager::GetGameObject<Light>();
	if (!light || !IsOutdoor(place)) return;
	s_BaseDiffuse = light->GetDiffuse();
	s_BaseAmbient = light->GetAmbient();
	s_HasBase = true;
	Update(0.0f, place);
}

void DayNight::Update(float dt, int place)
{
	// ã∑ä‘ÇÃê¢äEÅEÉ{ÉXêÌ(place < 0)Ç≈ÇÕéûä‘Çé~ÇﬂÇÈ
	if (place >= 0 && place != World::RiftPlace) SetHour(s_Hour + dt / kSecondsPerHour);
	if (!s_HasBase || place != s_Place || !IsOutdoor(place)) return;
	Light* light = Manager::GetGameObject<Light>();
	if (!light) return;

	float night = NightFactor();
	float dusk = Dusk(s_Hour) * (1.0f - night);
	float day = 1.0f - night - dusk;
	if (day < 0.0f) day = 0.0f;
	XMFLOAT3 one(1.0f, 1.0f, 1.0f);
	XMFLOAT3 md(kDayDiffuse.x * day + one.x * dusk + kNightDiffuse.x * night,
		kDayDiffuse.y * day + one.y * dusk + kNightDiffuse.y * night,
		kDayDiffuse.z * day + one.z * dusk + kNightDiffuse.z * night);
	XMFLOAT3 ma(kDayAmbient.x * day + one.x * dusk + kNightAmbient.x * night,
		kDayAmbient.y * day + one.y * dusk + kNightAmbient.y * night,
		kDayAmbient.z * day + one.z * dusk + kNightAmbient.z * night);
	light->SetDiffuse(XMFLOAT4(s_BaseDiffuse.x * md.x, s_BaseDiffuse.y * md.y, s_BaseDiffuse.z * md.z, 1.0f));
	light->SetAmbient(XMFLOAT4(s_BaseAmbient.x * ma.x, s_BaseAmbient.y * ma.y, s_BaseAmbient.z * ma.z, 1.0f));
}

XMFLOAT4 DayNight::SkyTint()
{
	if (!IsOutdoor(s_Place)) return XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	float night = NightFactor();
	float dusk = Dusk(s_Hour) * (1.0f - night);
	float day = 1.0f - night - dusk;
	if (day < 0.0f) day = 0.0f;
	XMFLOAT3 cDay(0.78f, 0.95f, 1.40f), cNight(0.10f, 0.12f, 0.24f);
	return XMFLOAT4(cDay.x * day + dusk + cNight.x * night, cDay.y * day + dusk + cNight.y * night, cDay.z * day + dusk + cNight.z * night, 1.0f);
}

void DayNight::DrawStars(const XMFLOAT3& eye)
{
	if (!IsOutdoor(s_Place)) return;
	float night = NightFactor();
	if (night <= 0.02f) return;
	// êØ: ãÛÇÃè„îºï™Ç…åàÇ‹Ç¡ÇΩï¿Ç—Ç≈(ñàâÒìØÇ∂èÍèä)ÅBÇ‰Ç¡Ç≠ÇËÇ‹ÇΩÇΩÇ≠
	const float R = 175.0f;
	static float s_Time = 0.0f;
	s_Time += 1.0f / 60.0f;
	FireFx::Begin();
	unsigned int seed = 12345u;
	auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (float)((seed >> 8) & 0xFFFF) / 65535.0f; };
	for (int i = 0; i < 160; i++)
	{
		float a = rnd() * XM_2PI;
		float e = 0.12f + rnd() * 1.35f;         // ínïΩê¸ÇÊÇËè≠Çµè„Ç©ÇÁê^è„Ç‹Ç≈
		float s = 0.45f + rnd() * 0.9f;
		float tw = 0.65f + 0.35f * sinf(s_Time * (1.0f + rnd() * 2.0f) + i);
		float k = night * tw * (0.35f + rnd() * 0.65f);
		XMFLOAT3 p(eye.x + cosf(e) * sinf(a) * R, eye.y + sinf(e) * R * 0.75f, eye.z + cosf(e) * cosf(a) * R);
		FireFx::AddSprite(p, s, XMFLOAT3(0.75f * k, 0.82f * k, 1.0f * k));
	}
	// åé(ìåÇÃãÛÅBéûçèÇ∆Ç∆Ç‡Ç…è≠ÇµÇ∏Ç¬ìÆÇ≠)
	float t = s_Hour >= 12.0f ? s_Hour - 18.0f : s_Hour + 6.0f;   // 18éûÇ…èoÇƒÅAóÇ6éûÇ…íæÇﬁ
	float ang = t / 12.0f * XM_PI;
	XMFLOAT3 moon(eye.x + cosf(ang) * R * 0.8f, eye.y + sinf(ang) * R * 0.6f + 8.0f, eye.z + R * 0.45f);
	if (sinf(ang) > -0.05f)
	{
		FireFx::AddSprite(moon, 14.0f, XMFLOAT3(0.55f * night, 0.60f * night, 0.70f * night));
		FireFx::AddSprite(moon, 30.0f, XMFLOAT3(0.10f * night, 0.12f * night, 0.18f * night));
	}
	FireFx::End();
	BlockMesh::Begin();
}
