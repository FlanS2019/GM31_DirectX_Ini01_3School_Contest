// camera.cpp
#include "main.h"
#include "camera.h"
#include "renderer.h"
#include "manager.h"
#include "Player.h"
#include "boss.h"
#include "arena.h"
#include "Input.h"
#include "gameSettings.h"
#include "gameTime.h"
#include "combat.h"
#include <cmath>
#include <cstdlib>

namespace
{
	const float kShoulderOffset = 0.55f;   // 肩越し視点の横ずれ
	const float kFocusHeight = 1.55f;
	const float kBaseDistance = 6.6f;
	const float kPitchMin = 0.05f;
	const float kPitchMax = 0.95f;
	const float kYawOffsetMax = 1.0f;

	float ExpLerpFactor(float speed, float dt)
	{
		return 1.0f - expf(-speed * dt);
	}

	Vector3 Lerp(const Vector3& a, const Vector3& b, float t)
	{
		return a + (b - a) * t;
	}
}

const std::vector<Camera::Blocker>* Camera::s_Blockers = nullptr;
float Camera::s_FarClip = Camera::kFarClip;

void Camera::Init()
{
	m_Position = { 0.0f, 3.0f, -8.0f };
	m_Target = { 0.0f, 1.5f, 0.0f };
	m_SmoothPosition = m_Position;
	m_SmoothTarget = m_Target;
	m_Initialized = false;
	m_ViewMatrix = XMMatrixIdentity();
	m_ProjectionMatrix = XMMatrixIdentity();
}

void Camera::Uninit()
{
}

void Camera::Update()
{
	// カメラは実時間で動かす(ヒットストップ中でも揺れ・追従は止めない)
	float dt = GameTime::RealDt();

	if (m_Mode == Mode::Orbit)
	{
		UpdateOrbit(dt);
	}
	else if (m_Mode == Mode::Showcase)
	{
		UpdateShowcase(dt);
	}
	else if (m_Mode == Mode::Script)
	{
		// カット割りなので補間しない(指定された位置へ瞬時に)
		m_SmoothPosition = m_ScriptPosition;
		m_SmoothTarget = m_ScriptTarget;
	}
	else
	{
		UpdateBattle(dt);
	}

	UpdateEffects(dt);

	m_Position = m_SmoothPosition + m_ShakeOffset;
	m_Target = m_SmoothTarget + m_ShakeOffset * 0.6f;
}

void Camera::UpdateOrbit(float dt)
{
	m_OrbitAngle += m_OrbitSpeed * dt;
	Vector3 desired = m_OrbitCenter + Vector3(sinf(m_OrbitAngle) * m_OrbitRadius, m_OrbitHeight, cosf(m_OrbitAngle) * m_OrbitRadius);
	Vector3 target = m_OrbitCenter + Vector3(0.0f, 2.2f, 0.0f);

	if (!m_Initialized)
	{
		m_SmoothPosition = desired;
		m_SmoothTarget = target;
		m_Initialized = true;
	}

	m_SmoothPosition = Lerp(m_SmoothPosition, desired, ExpLerpFactor(3.0f, dt));
	m_SmoothTarget = Lerp(m_SmoothTarget, target, ExpLerpFactor(3.0f, dt));
}

void Camera::UpdateShowcase(float dt)
{
	// 画面酔いしないよう、数十秒かけて左右に少しスライドするだけ(注視点はほぼ固定)
	m_ShowTime += dt;
	float period = (m_ShowPeriod > 1.0f) ? m_ShowPeriod : 1.0f;
	float s = sinf(m_ShowTime / period * XM_2PI);
	float c = sinf(m_ShowTime / period * XM_2PI * 0.5f + 0.7f);

	Vector3 desired = m_ShowPosition + Vector3(m_ShowSway.x * s, m_ShowSway.y * c, m_ShowSway.z * s);
	Vector3 target = m_ShowTarget + Vector3(m_ShowSway.x * s * 0.25f, 0.0f, 0.0f);

	if (m_ShowPathCount >= 4)
	{
		// パラメトリック曲線: 閉じたCatmull-Romスプライン
		//   P(t) = 0.5 * (2P1 + (-P0+P2)t + (2P0-5P1+4P2-P3)t^2 + (-P0+3P1-3P2+P3)t^3)
		float u = fmodf(m_ShowTime / period, 1.0f) * (float)m_ShowPathCount;
		int i1 = (int)u;
		float t = u - (float)i1;
		int n = m_ShowPathCount;
		const Vector3& p0 = m_ShowPath[(i1 + n - 1) % n];
		const Vector3& p1 = m_ShowPath[i1 % n];
		const Vector3& p2 = m_ShowPath[(i1 + 1) % n];
		const Vector3& p3 = m_ShowPath[(i1 + 2) % n];
		float t2 = t * t;
		float t3 = t2 * t;
		Vector3 offset = (p1 * 2.0f + (p2 - p0) * t + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2
			+ (p1 * 3.0f - p0 - p2 * 3.0f + p3) * t3) * 0.5f;
		desired = m_ShowPosition + offset;
		target = m_ShowTarget + Vector3(offset.x * 0.3f, offset.y * 0.2f, 0.0f);
	}

	// 覚醒演出などで一時的に別の構図へ寄せる(寄せている間は追従も速くする)
	float w = m_OverrideWeight;
	if (w > 0.0f)
	{
		desired = Lerp(desired, m_OverridePosition, w);
		target = Lerp(target, m_OverrideTarget, w);
	}

	if (!m_Initialized)
	{
		m_SmoothPosition = desired;
		m_SmoothTarget = target;
		m_Initialized = true;
	}

	float follow = 2.0f + 5.0f * w;
	m_SmoothPosition = Lerp(m_SmoothPosition, desired, ExpLerpFactor(follow, dt));
	m_SmoothTarget = Lerp(m_SmoothTarget, target, ExpLerpFactor(follow, dt));
}

void Camera::UpdateBattle(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	Boss* boss = Manager::GetGameObject<Boss>();
	bool haveBoss = (boss != nullptr) && !boss->IsDead();

	if (Input::IsMouseCaptureEnabled() && (Input::GetKeyTrigger(VK_TAB) || Input::GetKeyTrigger(VK_MBUTTON)))
	{
		m_LockOn = !m_LockOn;
	}

	const float sensitivity = 0.0025f * GameSettings::GetMouseSensitivity();
	float mdx = Input::GetMouseDeltaX();
	float mdy = Input::GetMouseDeltaY();

	// マウスを上へ動かすとカメラが上から見下ろす向き(既定)。設定の「上下反転」ONで逆になる
	m_Pitch += (GameSettings::GetInvertY() ? mdy : -mdy) * sensitivity;
	m_Pitch = Combat::Clamp(m_Pitch, kPitchMin, kPitchMax);

	Vector3 p = player->GetPosition();

	float desiredDistance = kBaseDistance;
	bool locked = m_LockOn && haveBoss;

	if (locked)
	{
		Vector3 b = boss->GetPosition();
		Vector3 toBoss(b.x - p.x, 0.0f, b.z - p.z);
		float flatDist = toBoss.length();

		float baseYaw = m_Yaw - m_YawOffset;
		if (flatDist > 1.0f)
		{
			baseYaw = atan2f(toBoss.x, toBoss.z);
		}

		m_YawOffset += mdx * sensitivity;
		m_YawOffset = Combat::Clamp(m_YawOffset, -kYawOffsetMax, kYawOffsetMax);

		if (fabsf(mdx) < 0.5f) m_IdleTimer += dt; else m_IdleTimer = 0.0f;
		if (m_IdleTimer > 0.6f)
		{
			m_YawOffset -= m_YawOffset * Combat::Saturate(2.5f * dt);
		}

		float targetYaw = baseYaw + m_YawOffset;
		m_Yaw = Combat::AngleLerp(m_Yaw, targetYaw, ExpLerpFactor(7.0f, dt));

		// 離れるほどカメラを引いて、2人とも画面に収める(仕様書13.1)
		desiredDistance = kBaseDistance + Combat::Clamp(flatDist - 3.0f, 0.0f, 12.0f) * 0.22f;
	}
	else
	{
		m_YawOffset = 0.0f;
		m_Yaw = Combat::WrapAngle(m_Yaw + mdx * sensitivity);
	}

	float pitch = m_Pitch;
	if (m_Cinematic == 2)
	{
		desiredDistance = 4.6f;
		pitch = 0.20f;
	}

	desiredDistance *= m_DistanceScale;
	m_Distance += (desiredDistance - m_Distance) * ExpLerpFactor(4.0f, dt);

	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	Vector3 right(cosf(m_Yaw), 0.0f, -sinf(m_Yaw));

	Vector3 focus = p + Vector3(0.0f, kFocusHeight, 0.0f) + right * kShoulderOffset;
	Vector3 desired = focus - forward * (cosf(pitch) * m_Distance) + Vector3(0.0f, sinf(pitch) * m_Distance, 0.0f);
	desired = ResolvePillarCollision(focus, desired);
	desired = ResolveBlockers(focus, desired);
	if (desired.y < 0.4f) desired.y = 0.4f;

	if (m_Cinematic == 1)
	{
		// 必殺技の溜め: プレイヤーの斜め前・低めから寄りで映す
		float py = player->GetYaw() + 0.65f;
		Vector3 front(sinf(py), 0.0f, cosf(py));
		Vector3 closeUp = p + front * 3.0f + Vector3(0.0f, 1.1f, 0.0f);
		Vector3 look = p + Vector3(0.0f, 1.55f, 0.0f);
		m_SmoothPosition = Lerp(m_SmoothPosition, closeUp, ExpLerpFactor(7.0f, dt));
		m_SmoothTarget = Lerp(m_SmoothTarget, look, ExpLerpFactor(9.0f, dt));
		return;
	}

	Vector3 target;
	if (locked)
	{
		Vector3 bossChest = Combat::FromXM(boss->GetChestPosition());
		target = Lerp(p + Vector3(0.0f, 1.4f, 0.0f), bossChest, 0.42f);
	}
	else
	{
		Vector3 look = focus - desired;
		look.normalize();
		target = focus + look * 4.0f;
	}

	if (!m_Initialized)
	{
		m_SmoothPosition = desired;
		m_SmoothTarget = target;
		m_Initialized = true;
	}

	m_SmoothPosition = Lerp(m_SmoothPosition, desired, ExpLerpFactor(11.0f, dt));
	m_SmoothTarget = Lerp(m_SmoothTarget, target, ExpLerpFactor(13.0f, dt));
	// なめらかに追いかける途中でも壁の向こうへ回り込まないように
	m_SmoothPosition = ResolveBlockers(focus, m_SmoothPosition);
}

Vector3 Camera::ResolveBlockers(const Vector3& focus, const Vector3& desired)
{
	if (!s_Blockers) return desired;

	// 注視点→カメラの線分と箱(カメラの太さぶん広げる)の交差を調べ、一番手前で止める
	const float kMargin = 0.3f;
	Vector3 dir = desired - focus;
	float bestT = 1.0f;
	for (const Blocker& b : *s_Blockers)
	{
		float lo[3] = { b.minX - kMargin, b.minY - kMargin, b.minZ - kMargin };
		float hi[3] = { b.maxX + kMargin, b.maxY + kMargin, b.maxZ + kMargin };
		float o[3] = { focus.x, focus.y, focus.z };
		float d[3] = { dir.x, dir.y, dir.z };

		// 注視点がもう箱の中なら、その箱は見ない(壁ぎわでカメラが張り付かないように)
		if (o[0] > lo[0] && o[0] < hi[0] && o[1] > lo[1] && o[1] < hi[1] && o[2] > lo[2] && o[2] < hi[2]) continue;

		float tEnter = 0.0f, tExit = 1.0f;
		bool hit = true;
		for (int a = 0; a < 3 && hit; a++)
		{
			if (fabsf(d[a]) < 1e-6f)
			{
				if (o[a] < lo[a] || o[a] > hi[a]) hit = false;
				continue;
			}
			float t0 = (lo[a] - o[a]) / d[a];
			float t1 = (hi[a] - o[a]) / d[a];
			if (t0 > t1) { float tmp = t0; t0 = t1; t1 = tmp; }
			if (t0 > tEnter) tEnter = t0;
			if (t1 < tExit) tExit = t1;
			if (tEnter > tExit) hit = false;
		}
		if (hit && tEnter < bestT) bestT = tEnter;
	}

	if (bestT >= 1.0f) return desired;
	if (bestT < 0.08f) bestT = 0.08f;
	return focus + dir * bestT;
}

Vector3 Camera::ResolvePillarCollision(const Vector3& focus, const Vector3& desired) const
{
	// 仕様書3.1「カメラが壁やオブジェクトに埋まらないようにする」:
	// 注視点→カメラの線分が柱(円柱)に入ったら、その手前までカメラを寄せる。
	float bestT = 1.0f;
	Vector3 dir = desired - focus;
	float dx = dir.x;
	float dz = dir.z;
	float a = dx * dx + dz * dz;
	if (a < 0.0001f) return desired;

	for (int i = 0; i < Arena::GetPillarCount(); i++)
	{
		Vector3 c;
		float r;
		Arena::GetPillar(i, c, r);
		r += 0.35f;

		float fx = focus.x - c.x;
		float fz = focus.z - c.z;
		float b = 2.0f * (fx * dx + fz * dz);
		float cc = fx * fx + fz * fz - r * r;
		float disc = b * b - 4.0f * a * cc;
		if (disc < 0.0f) continue;

		float t = (-b - sqrtf(disc)) / (2.0f * a);
		if (t > 0.0f && t < bestT) bestT = t;
	}

	if (bestT >= 1.0f) return desired;
	float t = bestT - 0.05f;
	if (t < 0.15f) t = 0.15f;
	return focus + dir * t;
}

void Camera::UpdateEffects(float dt)
{
	if (m_ShakeTime > 0.0f)
	{
		m_ShakeTime -= dt;
		if (m_ShakeTime < 0.0f) m_ShakeTime = 0.0f;

		float k = (m_ShakeDuration > 0.0f) ? (m_ShakeTime / m_ShakeDuration) : 0.0f;
		float amp = m_ShakeStrength * k * k;
		m_ShakeOffset = Vector3(Combat::RandomRange(-amp, amp), Combat::RandomRange(-amp, amp), Combat::RandomRange(-amp, amp));
	}
	else
	{
		m_ShakeOffset = Vector3(0.0f, 0.0f, 0.0f);
	}

	m_FovOffset -= m_FovOffset * ExpLerpFactor(7.0f, dt);
}

void Camera::AddShake(float strength, float duration)
{
	// 今の揺れより強い時だけ上書き(弱い揺れで強い揺れを打ち消さない)
	float currentAmp = (m_ShakeDuration > 0.0f) ? m_ShakeStrength * (m_ShakeTime / m_ShakeDuration) : 0.0f;
	if (strength >= currentAmp)
	{
		m_ShakeStrength = strength;
		m_ShakeDuration = duration;
		m_ShakeTime = duration;
	}
}

void Camera::AddFovKick(float amount)
{
	m_FovOffset += amount;
	m_FovOffset = Combat::Clamp(m_FovOffset, -0.25f, 0.25f);
}

Vector3 Camera::GetFlatForward() const
{
	return Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
}

Vector3 Camera::GetFlatRight() const
{
	return Vector3(cosf(m_Yaw), 0.0f, -sinf(m_Yaw));
}

void Camera::Draw()
{
	XMMATRIX projection = XMMatrixPerspectiveFovLH
	(kFovY + m_FovOffset + ((m_Mode == Mode::Script) ? m_ScriptFov : 0.0f) + ((m_Mode == Mode::Showcase) ? m_OverrideFov * m_OverrideWeight : 0.0f),
		(float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, kNearClip, s_FarClip);

	m_ProjectionMatrix = projection;
	Renderer::SetProjectionMatrix(projection);

	XMFLOAT3 up = XMFLOAT3(0, 1, 0);
	XMFLOAT3 pos = { m_Position.x, m_Position.y, m_Position.z };
	XMFLOAT3 target = { m_Target.x, m_Target.y, m_Target.z };
	m_ViewMatrix = XMMatrixLookAtLH(XMLoadFloat3(&pos), XMLoadFloat3(&target), XMLoadFloat3(&up));

	Renderer::SetViewMatrix(m_ViewMatrix);
}

bool Camera::WorldToScreen(const Vector3& world, float& outX, float& outY)
{
	XMVECTOR p = XMVectorSet(world.x, world.y, world.z, 1.0f);
	XMVECTOR clip = XMVector4Transform(p, m_ViewMatrix * m_ProjectionMatrix);

	float w = XMVectorGetW(clip);
	if (w <= 0.05f) return false;

	float nx = XMVectorGetX(clip) / w;
	float ny = XMVectorGetY(clip) / w;

	outX = (nx * 0.5f + 0.5f) * SCREEN_WIDTH;
	outY = (1.0f - (ny * 0.5f + 0.5f)) * SCREEN_HEIGHT;
	return true;
}
