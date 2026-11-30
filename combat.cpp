// combat.cpp
#include "main.h"
#include "combat.h"
#include <cstdlib>
#include <cmath>

namespace
{
	// 大剣の攻撃表(仕様書9.1: 攻撃速度 遅い / 威力 高い / 吹き飛ばし)。
	// 並びは AttackType と同じ: Combo1, Combo2, Combo3, Heavy
	const AttackData kGreatsword[(int)AttackType::Count] =
	{
		// duration activeS activeE bufOpen chain  impact   dmg   break  knock  hitStop shake shakeT  lungeS lungeE lungeV  sparks heavy  shockR
		{  0.52f,   0.13f,  0.24f,  0.12f,  0.28f, -1.0f,   1.0f,  8.0f,  1.2f,  0.055f, 0.10f, 0.12f, 0.04f, 0.20f,  3.2f,   16,    false, 0.0f },
		{  0.58f,   0.14f,  0.26f,  0.12f,  0.30f, -1.0f,   1.2f,  10.0f, 1.6f,  0.065f, 0.13f, 0.14f, 0.05f, 0.22f,  3.6f,   22,    false, 0.0f },
		{  0.88f,   0.30f,  0.40f,  0.20f,  0.62f,  0.38f,  1.8f,  18.0f, 4.0f,  0.110f, 0.28f, 0.22f, 0.16f, 0.36f,  5.0f,   34,    true,  4.0f },
		{  1.25f,   0.60f,  0.70f,  0.30f,  0.95f,  0.68f,  2.5f,  35.0f, 7.0f,  0.170f, 0.45f, 0.30f, 0.50f, 0.66f,  6.5f,   48,    true,  6.0f },
		{  1.25f,   0.60f,  0.74f,  0.50f,  1.00f,  0.70f,  3.0f,  30.0f, 7.0f,  0.150f, 0.50f, 0.30f, 0.15f, 0.62f,  8.0f,   56,    true,  7.5f },
	};
}

namespace Combat
{
	const AttackData& GetGreatswordAttack(AttackType type)
	{
		int i = (int)type;
		if (i < 0 || i >= (int)AttackType::Count) i = 0;
		return kGreatsword[i];
	}

	float Clamp(float v, float lo, float hi)
	{
		if (v < lo) return lo;
		if (v > hi) return hi;
		return v;
	}

	float Saturate(float v) { return Clamp(v, 0.0f, 1.0f); }

	float SmoothStep01(float t)
	{
		t = Saturate(t);
		return t * t * (3.0f - 2.0f * t);
	}

	float EaseOutCubic(float t)
	{
		t = Saturate(t);
		float u = 1.0f - t;
		return 1.0f - u * u * u;
	}

	float EaseInCubic(float t)
	{
		t = Saturate(t);
		return t * t * t;
	}

	float WrapAngle(float a)
	{
		while (a > XM_PI) a -= XM_2PI;
		while (a < -XM_PI) a += XM_2PI;
		return a;
	}

	float AngleLerp(float from, float to, float t)
	{
		float diff = WrapAngle(to - from);
		return WrapAngle(from + diff * t);
	}

	float RandomRange(float lo, float hi)
	{
		return lo + (hi - lo) * (float(rand()) / float(RAND_MAX));
	}

	Vector3 FromXM(const XMFLOAT3& v) { return Vector3(v.x, v.y, v.z); }
	XMFLOAT3 ToXM(const Vector3& v) { return XMFLOAT3(v.x, v.y, v.z); }

	float SegmentSegmentDistSq(const Vector3& p1, const Vector3& q1, const Vector3& p2, const Vector3& q2, Vector3& c1, Vector3& c2)
	{
		const float kEps = 1e-6f;
		Vector3 d1 = q1 - p1;
		Vector3 d2 = q2 - p2;
		Vector3 r = p1 - p2;
		float a = Vector3::dot(d1, d1);
		float e = Vector3::dot(d2, d2);
		float f = Vector3::dot(d2, r);
		float s = 0.0f;
		float t = 0.0f;

		if (a <= kEps && e <= kEps)
		{
			c1 = p1;
			c2 = p2;
			Vector3 d = c1 - c2;
			return Vector3::dot(d, d);
		}

		if (a <= kEps)
		{
			s = 0.0f;
			t = Clamp(f / e, 0.0f, 1.0f);
		}
		else
		{
			float c = Vector3::dot(d1, r);
			if (e <= kEps)
			{
				t = 0.0f;
				s = Clamp(-c / a, 0.0f, 1.0f);
			}
			else
			{
				float b = Vector3::dot(d1, d2);
				float denom = a * e - b * b;
				if (denom != 0.0f)
				{
					s = Clamp((b * f - c * e) / denom, 0.0f, 1.0f);
				}
				else
				{
					s = 0.0f;
				}
				t = (b * s + f) / e;
				if (t < 0.0f)
				{
					t = 0.0f;
					s = Clamp(-c / a, 0.0f, 1.0f);
				}
				else if (t > 1.0f)
				{
					t = 1.0f;
					s = Clamp((b - c) / a, 0.0f, 1.0f);
				}
			}
		}

		c1 = p1 + d1 * s;
		c2 = p2 + d2 * t;
		Vector3 d = c1 - c2;
		return Vector3::dot(d, d);
	}

	bool BladeVsCapsule(const Vector3& bladeBase, const Vector3& bladeTip, float bladeRadius,
		const Vector3& capsuleA, const Vector3& capsuleB, float capsuleRadius, Vector3& hitPoint)
	{
		Vector3 cBlade, cCapsule;
		float distSq = SegmentSegmentDistSq(bladeBase, bladeTip, capsuleA, capsuleB, cBlade, cCapsule);
		float r = bladeRadius + capsuleRadius;
		if (distSq > r * r) return false;

		// 当たった位置は「刃の最近点からカプセル表面方向へ寄せた点」-- 火花をボスの体表に出すため
		Vector3 toBlade = cBlade - cCapsule;
		float len = toBlade.length();
		if (len > 0.0001f)
		{
			hitPoint = cCapsule + toBlade * (capsuleRadius / len);
		}
		else
		{
			hitPoint = cBlade;
		}
		return true;
	}
}
