// boss.cpp
#include "main.h"
#include "boss.h"
#include "manager.h"
#include "Player.h"
#include "camera.h"
#include "arena.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "battleSound.h"
#include "battleHud.h"
#include "gameTime.h"
#include "battle.h"
#include <cmath>

using namespace Combat;

int Boss::s_NextHitId = 1;

namespace
{
	const float kApproachSpeed = 2.6f;
	const float kStrafeSpeed = 1.1f;
	const float kTurnSpeed = 2.8f;
	const float kCloseRange = 4.3f;         // この距離以内なら斬りかかる
	const float kChargeRange = 7.5f;        // これより離れていると突進することがある
	const float kBreakDuration = 3.0f;      // 体勢崩し(膝をつく)時間
	const float kParryStaggerDuration = 1.5f;
	const float kBreakRegenPerSec = 12.0f;
	const float kBreakRegenDelay = 3.0f;

	// 突進
	const float kChargeWindup = 0.70f;
	const float kChargeGlint = 0.45f;
	const float kChargeSpeed = 14.0f;
	const float kChargeMaxDash = 1.1f;
	const float kChargeRecover = 0.9f;

	// ---- 攻撃データ(仕様書14.2) ----
	struct BossWindow
	{
		float start;
		float end;
		float damage;
		float knockback;
		bool heavy;
	};

	struct BossAttackDef
	{
		float duration;
		float trackUntil;   // ここまでプレイヤーの方へ向き直る(以降は向きを固定 = 横に避けられる)
		int windowCount;
		BossWindow windows[3];
		float glintTime;    // 危険な攻撃の前に刃が赤く光る(負数なら無し)
		float impactTime;   // 叩きつけの衝撃波(負数なら無し)
		float lungeSpeed;
	};

	const BossAttackDef kAttackDefs[(int)Boss::AttackKind::Count] =
	{
		// Slash: 横に薙ぎ払う
		{ 1.60f, 0.45f, 1, { { 0.62f, 0.80f, 80.0f, 5.0f, false }, { 0, 0, 0, 0, false }, { 0, 0, 0, 0, false } }, -1.0f, -1.0f, 3.5f },
		// Overhead: 大きく振りかぶって振り下ろす(大ダメージ・吹き飛ばし・衝撃波)
		{ 2.30f, 0.80f, 1, { { 0.98f, 1.12f, 150.0f, 9.0f, true }, { 0, 0, 0, 0, false }, { 0, 0, 0, 0, false } }, 0.70f, 1.10f, 4.5f },
		// Combo: 横→逆横→振り下ろしの3連撃
		{ 2.90f, 0.35f, 3, { { 0.48f, 0.66f, 60.0f, 4.0f, false }, { 1.00f, 1.16f, 60.0f, 4.0f, false }, { 1.66f, 1.80f, 110.0f, 8.0f, true } }, 1.42f, 1.78f, 3.0f },
		// Charge: 時間は突進の長さで変わるので、ここでは使わない
		{ 0.0f, 0.0f, 0, { { 0, 0, 100.0f, 10.0f, true }, { 0, 0, 0, 0, false }, { 0, 0, 0, 0, false } }, kChargeGlint, -1.0f, 0.0f },
	};

	BlockStyle MakeBossStyle()
	{
		BlockStyle s;
		s.skin = XMFLOAT4(0.18f, 0.17f, 0.20f, 1.0f);
		s.helmet = true;
		s.helmetColor = XMFLOAT4(0.22f, 0.21f, 0.25f, 1.0f);
		s.torso = XMFLOAT4(0.25f, 0.24f, 0.29f, 1.0f);
		s.trim = XMFLOAT4(0.55f, 0.10f, 0.10f, 1.0f);
		s.sleeve = XMFLOAT4(0.22f, 0.21f, 0.25f, 1.0f);
		s.hand = XMFLOAT4(0.15f, 0.14f, 0.17f, 1.0f);
		s.legs = XMFLOAT4(0.20f, 0.19f, 0.23f, 1.0f);
		s.boots = XMFLOAT4(0.12f, 0.11f, 0.13f, 1.0f);
		s.eye = XMFLOAT4(1.0f, 0.25f, 0.10f, 1.0f);
		s.eyeEmission = XMFLOAT3(1.3f, 0.18f, 0.05f);

		s.blade = XMFLOAT4(0.17f, 0.17f, 0.19f, 1.0f);
		s.bladeEmission = XMFLOAT3(0.02f, 0.0f, 0.0f);
		s.bladeEdge = XMFLOAT4(0.45f, 0.07f, 0.05f, 1.0f);
		s.bladeEdgeEmission = XMFLOAT3(0.45f, 0.04f, 0.02f);
		s.guard = XMFLOAT4(0.50f, 0.10f, 0.10f, 1.0f);
		s.grip = XMFLOAT4(0.10f, 0.09f, 0.10f, 1.0f);
		s.gripLength = 0.35f;
		s.bladeLength = 1.60f;
		s.bladeWidth = 0.28f;
		s.bladeThickness = 0.07f;
		return s;
	}

	BlockPose MakePose(XMFLOAT3 body, XMFLOAT3 head, XMFLOAT3 armL, XMFLOAT3 armR,
		float legL, float legR, XMFLOAT3 weapon, float bodyY, float bodyForward = 0.0f)
	{
		BlockPose p;
		p.body = body;
		p.head = head;
		p.armL = armL;
		p.armR = armR;
		p.legL = XMFLOAT3(legL, 0.0f, 0.0f);
		p.legR = XMFLOAT3(legR, 0.0f, 0.0f);
		p.weapon = weapon;
		p.bodyY = bodyY;
		p.bodyForward = bodyForward;
		return p;
	}

	// 剣を前方の地面に斜めに突き立て、両手で柄を押さえる(登場・タイトル)
	BlockPose PlantedPose()
	{
		return MakePose(XMFLOAT3(0.05f, 0.0f, 0.0f), XMFLOAT3(0.10f, 0.0f, 0.0f),
			XMFLOAT3(-1.35f, 0.25f, 0.0f), XMFLOAT3(-1.35f, -0.25f, 0.0f),
			0.0f, 0.0f, XMFLOAT3(3.65f, 0.0f, 0.0f), 0.0f);
	}

	// 戦闘の構え: 大剣を低く前に向ける
	BlockPose StancePose()
	{
		return MakePose(XMFLOAT3(0.12f, 0.25f, 0.0f), XMFLOAT3(0.10f, -0.25f, 0.0f),
			XMFLOAT3(-0.30f, -0.10f, -0.25f), XMFLOAT3(-0.40f, 0.20f, 0.25f),
			-0.25f, 0.20f, XMFLOAT3(2.10f, 0.0f, 0.0f), -0.06f);
	}

	// 体勢崩し: 膝をつく(仕様書16章)
	BlockPose KneelPose()
	{
		return MakePose(XMFLOAT3(0.50f, 0.0f, 0.0f), XMFLOAT3(0.45f, 0.0f, 0.0f),
			XMFLOAT3(-0.40f, 0.0f, -0.30f), XMFLOAT3(-0.90f, 0.0f, 0.30f),
			-1.45f, 1.10f, XMFLOAT3(1.80f, 0.0f, 0.0f), -0.55f);
	}

	// パリィされて大きくのけぞる(仕様書8.2「敵が体勢を崩す」)
	BlockPose StaggerPose()
	{
		return MakePose(XMFLOAT3(-0.45f, 0.0f, 0.10f), XMFLOAT3(-0.45f, 0.0f, 0.0f),
			XMFLOAT3(-0.50f, 0.0f, -0.70f), XMFLOAT3(-2.50f, 0.30f, 0.70f),
			0.35f, -0.25f, XMFLOAT3(2.40f, 0.0f, 0.0f), -0.05f);
	}

	// ---- 攻撃のポーズ ----
	BlockPose SlashWindup()
	{
		return MakePose(XMFLOAT3(0.0f, 0.80f, 0.0f), XMFLOAT3(0.0f, -0.60f, 0.0f),
			XMFLOAT3(-0.60f, 0.40f, -0.30f), XMFLOAT3(-0.95f, 0.90f, 0.30f),
			-0.30f, 0.30f, XMFLOAT3(2.65f, 0.0f, 0.10f), -0.08f);
	}
	BlockPose SlashEnd()
	{
		return MakePose(XMFLOAT3(0.10f, -0.80f, 0.0f), XMFLOAT3(0.0f, 0.55f, 0.0f),
			XMFLOAT3(-0.50f, -0.30f, -0.40f), XMFLOAT3(-1.00f, -1.10f, -0.10f),
			-0.50f, 0.40f, XMFLOAT3(2.65f, 0.0f, 0.10f), -0.12f, 0.15f);
	}
	BlockPose BackSlashWindup()
	{
		return MakePose(XMFLOAT3(0.05f, -0.85f, 0.0f), XMFLOAT3(0.0f, 0.55f, 0.0f),
			XMFLOAT3(-0.60f, -0.60f, -0.30f), XMFLOAT3(-0.90f, -1.05f, -0.35f),
			-0.40f, 0.35f, XMFLOAT3(2.60f, 0.0f, -0.50f), -0.10f);
	}
	BlockPose BackSlashEnd()
	{
		return MakePose(XMFLOAT3(0.10f, 0.80f, 0.0f), XMFLOAT3(0.0f, -0.50f, 0.0f),
			XMFLOAT3(-0.60f, 0.50f, -0.30f), XMFLOAT3(-1.20f, 0.90f, 0.35f),
			0.35f, -0.50f, XMFLOAT3(2.60f, 0.0f, 0.50f), -0.10f, 0.12f);
	}
	BlockPose OverheadRaise()
	{
		return MakePose(XMFLOAT3(-0.30f, 0.0f, 0.0f), XMFLOAT3(-0.15f, 0.0f, 0.0f),
			XMFLOAT3(-2.80f, 0.20f, -0.10f), XMFLOAT3(-2.80f, -0.15f, 0.10f),
			-0.30f, 0.30f, XMFLOAT3(3.05f, 0.0f, 0.0f), 0.03f);
	}
	BlockPose OverheadHold()
	{
		return MakePose(XMFLOAT3(-0.36f, 0.0f, 0.0f), XMFLOAT3(-0.15f, 0.0f, 0.0f),
			XMFLOAT3(-2.95f, 0.20f, -0.10f), XMFLOAT3(-2.95f, -0.15f, 0.10f),
			-0.30f, 0.30f, XMFLOAT3(3.10f, 0.0f, 0.0f), 0.05f);
	}
	BlockPose OverheadSlam()
	{
		return MakePose(XMFLOAT3(0.50f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
			XMFLOAT3(-1.55f, 0.20f, 0.0f), XMFLOAT3(-1.50f, -0.10f, 0.0f),
			-0.70f, 0.50f, XMFLOAT3(3.0f, 0.0f, 0.0f), -0.30f, 0.25f);
	}
	BlockPose ChargeWindupPose()
	{
		return MakePose(XMFLOAT3(0.35f, 0.25f, 0.0f), XMFLOAT3(-0.30f, -0.20f, 0.0f),
			XMFLOAT3(-0.50f, 0.0f, -0.40f), XMFLOAT3(-0.20f, 0.60f, 0.45f),
			-0.60f, 0.60f, XMFLOAT3(2.40f, 0.0f, 0.0f), -0.28f);
	}
	BlockPose ChargeDashPose()
	{
		return MakePose(XMFLOAT3(0.45f, 0.0f, 0.0f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
			XMFLOAT3(-0.60f, 0.0f, -0.50f), XMFLOAT3(-1.55f, 0.05f, 0.10f),
			0.0f, 0.0f, XMFLOAT3(3.10f, 0.0f, 0.0f), -0.15f);
	}

	struct BossKey
	{
		float time;
		BlockPose pose;
		int ease; // 0=なめらか, 1=速く始まる(斬撃), 2=ゆっくり始まる
	};

	BlockPose SampleBossKeys(const BossKey* keys, int count, float t)
	{
		if (t <= keys[0].time) return keys[0].pose;
		for (int i = 0; i < count - 1; i++)
		{
			const BossKey& a = keys[i];
			const BossKey& b = keys[i + 1];
			if (t <= b.time)
			{
				float u = (b.time > a.time) ? (t - a.time) / (b.time - a.time) : 1.0f;
				float e;
				switch (a.ease)
				{
				case 1: e = EaseOutCubic(u); break;
				case 2: e = EaseInCubic(u); break;
				default: e = SmoothStep01(u); break;
				}
				return BlockPose::Lerp(a.pose, b.pose, e);
			}
		}
		return keys[count - 1].pose;
	}

	BlockPose SlashPose(float t)
	{
		static bool init = false;
		static BossKey keys[5];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 0 };
			keys[1] = { 0.55f, SlashWindup(), 1 };
			keys[2] = { 0.80f, SlashEnd(), 0 };
			keys[3] = { 1.25f, BlockPose::Lerp(SlashEnd(), StancePose(), 0.2f), 0 };
			keys[4] = { 1.60f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 5, t);
	}

	BlockPose OverheadPose(float t)
	{
		static bool init = false;
		static BossKey keys[6];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 2 };
			keys[1] = { 0.75f, OverheadRaise(), 0 };
			keys[2] = { 0.95f, OverheadHold(), 1 };
			keys[3] = { 1.10f, OverheadSlam(), 0 };
			keys[4] = { 1.90f, BlockPose::Lerp(OverheadSlam(), StancePose(), 0.15f), 0 };
			keys[5] = { 2.30f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 6, t);
	}

	BlockPose ComboPose(float t)
	{
		static bool init = false;
		static BossKey keys[10];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 0 };
			keys[1] = { 0.42f, SlashWindup(), 1 };
			keys[2] = { 0.66f, SlashEnd(), 0 };
			keys[3] = { 0.92f, BackSlashWindup(), 1 };
			keys[4] = { 1.16f, BackSlashEnd(), 0 };
			keys[5] = { 1.48f, OverheadRaise(), 0 };
			keys[6] = { 1.62f, OverheadHold(), 1 };
			keys[7] = { 1.80f, OverheadSlam(), 0 };
			keys[8] = { 2.50f, BlockPose::Lerp(OverheadSlam(), StancePose(), 0.15f), 0 };
			keys[9] = { 2.90f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 10, t);
	}
}

// ---------------------------------------------------------------------------
void Boss::Init()
{
	BlockMesh::Init();
	m_Model.SetStyle(MakeBossStyle());

	m_Position = Vector3(0.0f, 0.0f, 6.0f);
	m_Yaw = XM_PI;
	m_State = State::Intro;
	m_StateTime = 0.0f;
	m_Pose = PlantedPose();
	m_StrafeDir = (rand() % 2 == 0) ? 1.0f : -1.0f;

	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_Yaw, kScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Boss::Uninit()
{
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void Boss::ChangeState(State state)
{
	if (m_State == State::Attack && state != State::Attack)
	{
		m_Dashing = false;
	}
	m_State = state;
	m_StateTime = 0.0f;
}

float Boss::DistanceToPlayer() const
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return 999.0f;
	Vector3 p = player->GetPosition();
	float dx = p.x - m_Position.x;
	float dz = p.z - m_Position.z;
	return sqrtf(dx * dx + dz * dz);
}

void Boss::FacePlayer(float dt, float turnSpeed)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 p = player->GetPosition();
	float dx = p.x - m_Position.x;
	float dz = p.z - m_Position.z;
	if (dx * dx + dz * dz < 0.0001f) return;
	m_Yaw = AngleLerp(m_Yaw, atan2f(dx, dz), Saturate(turnSpeed * dt));
}

void Boss::Update()
{
	float dt = GameTime::Dt();
	m_Time += dt;
	m_StateTime += dt;

	if (m_FlashTimer > 0.0f) m_FlashTimer -= GameTime::RealDt();
	if (m_RecoilTimer > 0.0f) m_RecoilTimer -= dt;

	if (!m_TitleMode)
	{
		switch (m_State)
		{
		case State::Intro:
			if (m_IntroReleased && m_StateTime > 0.3f)
			{
				ChangeState(State::Idle);
				m_ActionCooldown = 0.8f;
			}
			break;
		case State::Idle:
		case State::Approach:
			UpdateAI(dt);
			break;
		case State::Attack:
			UpdateAttack(dt);
			break;
		case State::Flinch:
			if (m_StateTime >= m_FlinchDuration) ChangeState(State::Idle);
			break;
		case State::ParryStagger:
			if (m_StateTime >= kParryStaggerDuration)
			{
				ChangeState(State::Idle);
				m_ActionCooldown = 0.5f;
			}
			break;
		case State::Break:
			if (m_StateTime >= kBreakDuration)
			{
				m_Break = m_MaxBreak;
				ChangeState(State::Idle);
				m_ActionCooldown = 0.4f;
			}
			break;
		case State::Dead:
		default:
			break;
		}

		// 体勢崩しゲージは、しばらく攻撃を受けなければ回復する
		if (m_State != State::Break && m_State != State::Dead)
		{
			if (m_BreakRegenDelay > 0.0f) m_BreakRegenDelay -= dt;
			else
			{
				m_Break += kBreakRegenPerSec * dt;
				if (m_Break > m_MaxBreak) m_Break = m_MaxBreak;
			}
		}

		// 吹き飛び
		m_Position += m_Knockback * dt;
		m_Knockback = m_Knockback * (1.0f - Saturate(6.0f * dt));
		m_Position.y = 0.0f;
		Arena::ClampToArena(m_Position, kRadius);

		if (m_State != State::Idle && m_State != State::Approach && !(m_State == State::Attack && m_Dashing))
		{
			m_MoveBlend += (0.0f - m_MoveBlend) * Saturate(8.0f * dt);
		}
	}

	BlockPose target = BuildPose();
	float follow = 10.0f;
	if (m_State == State::Attack) follow = 28.0f;
	if (m_State == State::Flinch || m_State == State::ParryStagger || m_RecoilTimer > 0.0f) follow = 22.0f;
	m_Pose = BlockPose::Lerp(m_Pose, target, Saturate(1.0f - expf(-follow * dt)));

	// 撃破: 膝をついてから前へ倒れる
	float tilt = 0.0f;
	if (m_State == State::Dead)
	{
		tilt = 1.45f * EaseInCubic((m_StateTime - 0.6f) / 0.7f);
	}
	m_Model.SetTilt(tilt, 0.0f);

	BlockStyle style = MakeBossStyle();
	if (m_State == State::Dead)
	{
		// 撃破後は目と刃の光が消えていく
		float k = 1.0f - Saturate((m_StateTime - 1.0f) / 1.2f);
		style.eyeEmission = XMFLOAT3(style.eyeEmission.x * k, style.eyeEmission.y * k, style.eyeEmission.z * k);
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x * k, style.bladeEdgeEmission.y * k, style.bladeEdgeEmission.z * k);
	}
	else if (m_State == State::Attack)
	{
		// 攻撃準備中は刃が赤く光っていく(仕様書14.1「攻撃準備」をプレイヤーが読めるように)
		const BossAttackDef& def = kAttackDefs[(int)m_AttackKind];
		float firstStart = (m_AttackKind == AttackKind::Charge) ? kChargeWindup : def.windows[0].start;
		float glow = SmoothStep01(m_AttackTime / firstStart);
		if (m_AttackKind == AttackKind::Overhead || m_AttackKind == AttackKind::Charge) glow *= 1.6f;
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.8f * glow, style.bladeEdgeEmission.y + 0.10f * glow, style.bladeEdgeEmission.z + 0.04f * glow);
		style.eyeEmission = XMFLOAT3(style.eyeEmission.x + 0.6f * glow, style.eyeEmission.y + 0.1f * glow, style.eyeEmission.z);
	}
	m_Model.SetStyle(style);

	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_Yaw, kScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();

	if (m_State == State::Attack)
	{
		UpdateAttackAfterPose();
	}

	m_PrevBladeBase = FromXM(m_Model.GetBladeBase());
	m_PrevBladeTip = FromXM(m_Model.GetBladeTip());
	m_HasPrevBlade = true;
}

// ---------------------------------------------------------------------------
// AI(仕様書14.1: 待機→プレイヤー認識→接近→攻撃準備→攻撃→攻撃後硬直→…)
// ---------------------------------------------------------------------------
void Boss::UpdateAI(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	float dist = DistanceToPlayer();
	FacePlayer(dt, kTurnSpeed);

	// 決着後・プレイヤーが倒れている間は攻撃しない
	bool canAttack = Battle::IsFighting() && !player->IsDead();

	float speed = 0.0f;
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	Vector3 right(cosf(m_Yaw), 0.0f, -sinf(m_Yaw));
	Vector3 move(0.0f, 0.0f, 0.0f);

	if (m_ActionCooldown > 0.0f || !canAttack)
	{
		m_ActionCooldown -= dt;

		// 間合いを取る: 横へゆっくり歩く。離れすぎていれば近づく
		if (dist > 8.0f)
		{
			m_State = State::Approach;
			move = forward;
			speed = kApproachSpeed;
		}
		else if (dist < 2.4f)
		{
			m_State = State::Idle;
			move = forward * -1.0f;
			speed = 1.2f;
		}
		else
		{
			m_State = State::Idle;
			move = right * m_StrafeDir;
			speed = kStrafeSpeed;
		}
	}
	else if (player->IsKnockedDown())
	{
		// 倒れている相手には追い打ちしない(理不尽な連続被弾を防ぐ)
		m_ActionCooldown = 0.4f;
	}
	else if (dist <= kCloseRange)
	{
		// 近距離: 3種類から選ぶ。同じ技は3回続けない
		AttackKind kind;
		float r = RandomRange(0.0f, 1.0f);
		if (r < 0.40f) kind = AttackKind::Slash;
		else if (r < 0.75f) kind = AttackKind::Combo;
		else kind = AttackKind::Overhead;

		if (kind == m_LastAttack && m_RepeatCount >= 1)
		{
			kind = (kind == AttackKind::Slash) ? AttackKind::Combo : AttackKind::Slash;
		}
		StartAttack(kind);
		return;
	}
	else if (dist > kChargeRange && RandomRange(0.0f, 1.0f) < 0.55f * dt * 4.0f)
	{
		// 遠距離: ときどき突進(仕様書14.1「プレイヤー遠距離→突進」)
		StartAttack(AttackKind::Charge);
		return;
	}
	else
	{
		// 接近
		m_State = State::Approach;
		move = forward;
		speed = kApproachSpeed;
	}

	m_Position += move * (speed * dt);

	float targetBlend = (speed > 0.0f) ? Saturate(speed / kApproachSpeed) : 0.0f;
	m_MoveBlend += (targetBlend - m_MoveBlend) * Saturate(5.0f * dt);
	m_WalkPhase += dt * 3.5f * m_MoveBlend;
}

void Boss::StartAttack(AttackKind kind)
{
	if (kind == m_LastAttack) m_RepeatCount++;
	else m_RepeatCount = 0;
	m_LastAttack = kind;

	ChangeState(State::Attack);
	m_AttackKind = kind;
	m_AttackTime = 0.0f;
	m_HitIdBase = s_NextHitId;
	s_NextHitId += 3;
	for (int i = 0; i < 3; i++)
	{
		m_WindowDone[i] = false;
		m_WindowSoundDone[i] = false;
	}
	m_GlintDone = false;
	m_ImpactDone = false;
	m_Dashing = false;
	m_DashEndTime = -1.0f;
	m_DustTimer = 0.0f;
}

void Boss::UpdateAttack(float dt)
{
	m_AttackTime += dt;
	float t = m_AttackTime;
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));

	if (m_AttackKind == AttackKind::Charge)
	{
		if (t < kChargeWindup)
		{
			FacePlayer(dt, 3.0f);
			return;
		}

		if (!m_Dashing && m_DashEndTime < 0.0f)
		{
			// 突進開始: 方向を固定(横に避けられる)
			m_Dashing = true;
			m_ChargeDir = forward;
			m_ChargeStart = m_Position;
			float dist = DistanceToPlayer();
			m_ChargeDistance = dist + 3.0f;
			if (m_ChargeDistance > 14.0f) m_ChargeDistance = 14.0f;
			BattleSound::PlayGlobal(BattleSe::BossSwing, 0.55f, 1.2f);
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.12f, 0.2f);
		}

		if (m_Dashing)
		{
			Vector3 before = m_Position;
			m_Position += m_ChargeDir * (kChargeSpeed * dt);
			m_Position.y = 0.0f;
			Arena::ClampToArena(m_Position, kRadius);
			Vector3 moved = m_Position - before;
			bool blocked = moved.length() < kChargeSpeed * dt * 0.5f; // アリーナの端に着いた

			m_MoveBlend = 1.0f;
			m_WalkPhase += dt * 9.0f;

			m_DustTimer -= dt;
			if (m_DustTimer <= 0.0f)
			{
				m_DustTimer = 0.06f;
				EffectManager* effects = EffectManager::Get();
				if (effects) effects->SpawnDust(m_Position, 2, 0.5f);
			}

			Vector3 traveled = m_Position - m_ChargeStart;
			if (traveled.length() >= m_ChargeDistance || (t - kChargeWindup) >= kChargeMaxDash || blocked)
			{
				m_Dashing = false;
				m_DashEndTime = t;
				EffectManager* effects = EffectManager::Get();
				if (effects) effects->SpawnDust(m_Position, 8, 1.0f);
			}
			return;
		}

		if (m_DashEndTime >= 0.0f && t >= m_DashEndTime + kChargeRecover)
		{
			ChangeState(State::Idle);
			m_ActionCooldown = RandomRange(0.6f, 1.2f);
			m_StrafeDir = (rand() % 2 == 0) ? 1.0f : -1.0f;
		}
		return;
	}

	const BossAttackDef& def = kAttackDefs[(int)m_AttackKind];

	// 向き直り: 振りかぶりの前半だけ(以降は固定 = 見てから横に避けられる)
	bool inWindow = false;
	for (int i = 0; i < def.windowCount; i++)
	{
		if (t >= def.windows[i].start - 0.1f && t <= def.windows[i].end) inWindow = true;
	}
	if (t < def.trackUntil)
	{
		FacePlayer(dt, 4.0f);
	}
	else if (!inWindow && def.windowCount > 1 && t < def.windows[def.windowCount - 1].start - 0.2f)
	{
		// 連撃の合間は少しだけ追いかける
		FacePlayer(dt, 2.2f);
	}

	// 踏み込み
	if (inWindow && DistanceToPlayer() > 2.4f)
	{
		m_Position += forward * (def.lungeSpeed * dt);
	}

	if (t >= def.duration)
	{
		ChangeState(State::Idle);
		m_ActionCooldown = RandomRange(0.7f, 1.5f);
		m_StrafeDir = (rand() % 2 == 0) ? 1.0f : -1.0f;
	}
}

void Boss::UpdateAttackAfterPose()
{
	float t = m_AttackTime;
	EffectManager* effects = EffectManager::Get();
	Vector3 base = FromXM(m_Model.GetBladeBase());
	Vector3 tip = FromXM(m_Model.GetBladeTip());

	const BossAttackDef& def = kAttackDefs[(int)m_AttackKind];

	// 危険な攻撃の予兆: 刃先が赤く光る
	if (!m_GlintDone && def.glintTime >= 0.0f && t >= def.glintTime)
	{
		m_GlintDone = true;
		if (effects) effects->SpawnColoredFlash(tip, 1.6f, XMFLOAT3(1.0f, 0.25f, 0.12f), 0.35f);
		BattleSound::PlayGlobal(BattleSe::Guard, 2.0f, 0.5f);
	}

	if (m_AttackKind == AttackKind::Charge)
	{
		if (m_Dashing && !m_WindowDone[0])
		{
			if (effects) effects->GetBossTrail().AddSample(base, tip, GameTime::Total());

			// 体当たり(体同士の距離)か刃のどちらかが触れたら命中(CheckAttackHit内で両方見る)
			CheckAttackHit(0, def.windows[0].damage, def.windows[0].knockback, true);
		}
		return;
	}

	for (int i = 0; i < def.windowCount; i++)
	{
		const BossWindow& w = def.windows[i];

		// 振りの音
		if (!m_WindowSoundDone[i] && t >= w.start - 0.06f)
		{
			m_WindowSoundDone[i] = true;
			BattleSound::PlayGlobal(BattleSe::BossSwing, w.heavy ? 0.55f : RandomRange(0.65f, 0.72f));
		}

		// 軌跡
		if (effects && t >= w.start - 0.06f && t <= w.end + 0.04f)
		{
			effects->GetBossTrail().AddSample(base, tip, GameTime::Total());
		}

		if (!m_WindowDone[i] && t >= w.start && t <= w.end)
		{
			CheckAttackHit(i, w.damage, w.knockback, w.heavy);
		}
	}

	if (!m_ImpactDone && def.impactTime >= 0.0f && t >= def.impactTime)
	{
		m_ImpactDone = true;
		DoImpact();
	}
}

void Boss::CheckAttackHit(int windowIndex, float damage, float knockback, bool heavy)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player || player->IsDead()) return;

	Vector3 capA, capB;
	float capR;
	player->GetHurtCapsule(capA, capB, capR);

	Vector3 base = FromXM(m_Model.GetBladeBase());
	Vector3 tip = FromXM(m_Model.GetBladeTip());
	float bladeR = m_Model.GetBladeRadius() + 0.05f;

	bool hit = false;
	Vector3 hitPoint;

	if (m_AttackKind == AttackKind::Charge)
	{
		// 突進は体当たりも当たり判定にする
		Vector3 p = player->GetPosition();
		float dx = p.x - m_Position.x;
		float dz = p.z - m_Position.z;
		float reach = kRadius + Player::kRadius + 0.3f;
		if (dx * dx + dz * dz <= reach * reach)
		{
			hit = true;
			hitPoint = Vector3(p.x, 1.1f, p.z);
		}
	}

	const int steps = 4;
	for (int i = 1; i <= steps && !hit; i++)
	{
		float s = (float)i / (float)steps;
		Vector3 b = m_HasPrevBlade ? m_PrevBladeBase + (base - m_PrevBladeBase) * s : base;
		Vector3 tp = m_HasPrevBlade ? m_PrevBladeTip + (tip - m_PrevBladeTip) * s : tip;
		if (BladeVsCapsule(b, tp, bladeR, capA, capB, capR, hitPoint)) hit = true;
	}
	if (!hit) return;

	m_WindowDone[windowIndex] = true;

	Vector3 p = player->GetPosition();
	Vector3 dir(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
	if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	dir.normalize();

	BossHitInfo info;
	info.damage = damage;
	info.knockback = knockback;
	info.direction = dir;
	info.point = hitPoint;
	info.hitId = m_HitIdBase + windowIndex;
	info.heavy = heavy;

	HandleHitResult(player->ReceiveBossAttack(info));
}

void Boss::HandleHitResult(HitResult result)
{
	switch (result)
	{
	case HitResult::Parried:
		// 仕様書8.2「敵が体勢を崩す」→「反撃チャンス」
		m_Break -= 30.0f;
		m_BreakRegenDelay = kBreakRegenDelay;
		m_Dashing = false;
		m_Knockback = Vector3(-sinf(m_Yaw), 0.0f, -cosf(m_Yaw)) * 3.0f;
		if (m_Break <= 0.0f)
		{
			m_Break = 0.0f;
			ChangeState(State::Break);
		}
		else
		{
			ChangeState(State::ParryStagger);
		}
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.7f, 1.1f);
		break;

	case HitResult::Guarded:
		// ガードされた: 少し弾かれる(攻撃は続ける)
		m_RecoilDuration = 0.15f;
		m_RecoilTimer = m_RecoilDuration;
		if (m_Dashing)
		{
			// 突進をガードされたら止まる
			m_Dashing = false;
			m_DashEndTime = m_AttackTime;
		}
		break;

	case HitResult::Hit:
		if (m_Dashing)
		{
			// 突進が当たったら止まる
			m_Dashing = false;
			m_DashEndTime = m_AttackTime;
		}
		break;

	default:
		break;
	}
}

void Boss::DoImpact()
{
	Vector3 tip = FromXM(m_Model.GetBladeTip());
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	Vector3 ground(tip.x, 0.0f, tip.z);
	if (tip.y > 1.5f) ground = m_Position + forward * 3.5f;

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnShockwave(ground, 5.0f, true);
		effects->SpawnSparks(ground + Vector3(0.0f, 0.1f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 20, SparkStyle::Heavy);
	}

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(0.30f, 0.35f);
	BattleSound::PlayGlobal(BattleSe::Impact, 0.7f, 1.1f);

	// 衝撃波: 剣が外れても近くにいれば少しダメージ(回避・ガードは有効)
	const BossAttackDef& def = kAttackDefs[(int)m_AttackKind];
	int last = def.windowCount - 1;
	if (last < 0 || m_WindowDone[last]) return;

	Player* player = Manager::GetGameObject<Player>();
	if (!player || player->IsDead()) return;

	Vector3 p = player->GetPosition();
	float dx = p.x - ground.x;
	float dz = p.z - ground.z;
	if (dx * dx + dz * dz > 2.6f * 2.6f) return;

	m_WindowDone[last] = true;

	Vector3 dir(dx, 0.0f, dz);
	if (dir.length() < 0.001f) dir = forward;
	dir.normalize();

	BossHitInfo info;
	info.damage = 50.0f;
	info.knockback = 6.0f;
	info.direction = dir;
	info.point = Vector3(p.x, 0.6f, p.z);
	info.hitId = m_HitIdBase + last;
	info.heavy = false;
	HandleHitResult(player->ReceiveBossAttack(info));
}

// ---------------------------------------------------------------------------
BlockPose Boss::BuildAttackPose() const
{
	float t = m_AttackTime;
	switch (m_AttackKind)
	{
	case AttackKind::Slash:    return SlashPose(t);
	case AttackKind::Overhead: return OverheadPose(t);
	case AttackKind::Combo:    return ComboPose(t);
	case AttackKind::Charge:
	{
		if (t < kChargeWindup)
		{
			return BlockPose::Lerp(StancePose(), ChargeWindupPose(), SmoothStep01(t / 0.5f));
		}
		BlockPose dash = ChargeDashPose();
		float s = sinf(m_WalkPhase);
		dash.legL.x = -s * 0.9f;
		dash.legR.x = s * 0.9f;
		dash.armL.x += s * 0.3f;
		if (m_Dashing || m_DashEndTime < 0.0f) return dash;

		float k = SmoothStep01((t - m_DashEndTime) / kChargeRecover);
		dash.legL.x = 0.0f;
		dash.legR.x = 0.0f;
		return BlockPose::Lerp(dash, StancePose(), k);
	}
	default:
		break;
	}
	return StancePose();
}

BlockPose Boss::BuildPose() const
{
	float breath = sinf(m_Time * 1.6f);

	switch (m_State)
	{
	case State::Intro:
	{
		BlockPose p = PlantedPose();
		p.bodyY += breath * 0.015f;
		p.body.x += breath * 0.015f;
		return p;
	}
	case State::Break:
	{
		BlockPose p = KneelPose();
		p.body.z += sinf(m_Time * 30.0f) * 0.015f; // 震え
		return p;
	}
	case State::ParryStagger:
	{
		float k = 1.0f - SmoothStep01((m_StateTime - 0.9f) / 0.6f);
		BlockPose p = BlockPose::Lerp(StancePose(), StaggerPose(), k);
		p.body.z += sinf(m_Time * 18.0f) * 0.03f * k; // よろめき
		return p;
	}
	case State::Dead:
	{
		BlockPose p = KneelPose();
		p.head.x = 0.7f;
		p.armR = XMFLOAT3(0.1f, 0.0f, 0.5f);
		p.armL = XMFLOAT3(0.1f, 0.0f, -0.5f);
		return p;
	}
	case State::Attack:
	{
		BlockPose p = BuildAttackPose();
		if (m_RecoilTimer > 0.0f && m_RecoilDuration > 0.0f)
		{
			float k = m_RecoilTimer / m_RecoilDuration;
			p.body.x -= 0.12f * k;
			p.head.x -= 0.18f * k;
		}
		return p;
	}
	default:
		break;
	}

	BlockPose p = StancePose();
	p.bodyY += breath * 0.02f;
	p.body.x += breath * 0.015f;

	// 歩き(重い足取り)
	if (m_MoveBlend > 0.01f)
	{
		float s = sinf(m_WalkPhase);
		BlockPose walk = p;
		walk.legL.x = -s * 0.5f;
		walk.legR.x = s * 0.5f;
		walk.body.z = s * 0.05f;
		walk.bodyY = p.bodyY - fabsf(cosf(m_WalkPhase)) * 0.05f;
		walk.armL.x = p.armL.x + s * 0.25f;
		p = BlockPose::Lerp(p, walk, m_MoveBlend);
	}

	// 強い攻撃でひるむ(大きくのけぞる)
	if (m_State == State::Flinch)
	{
		float k = 1.0f - SmoothStep01(m_StateTime / m_FlinchDuration);
		p.body.x -= 0.40f * k;
		p.head.x -= 0.45f * k;
		p.armL.z -= 0.6f * k;
		p.armR.z += 0.3f * k;
		p.bodyY -= 0.05f * k;
		p.legL.x += 0.3f * k;
		p.legR.x -= 0.2f * k;
	}

	// 軽い攻撃でのけぞる
	if (m_RecoilTimer > 0.0f && m_RecoilDuration > 0.0f)
	{
		float k = m_RecoilTimer / m_RecoilDuration;
		p.body.x -= 0.18f * k;
		p.head.x -= 0.25f * k;
	}

	return p;
}

// ---------------------------------------------------------------------------
bool Boss::TakeHit(const HitInfo& hit)
{
	if (!CanBeHit()) return false;
	if (hit.hitId == m_LastHitId) return false;
	m_LastHitId = hit.hitId;

	m_Hp -= hit.damage;
	if (m_Hp < 0.0f) m_Hp = 0.0f;

	m_FlashTimer = hit.heavy ? 0.12f : 0.08f;

	// 巨体なので吹き飛びは控えめ。攻撃中(スーパーアーマー)・体勢崩し中はほとんど動かない
	float knockScale = 0.55f;
	if (m_State == State::Break || m_State == State::Attack) knockScale = 0.25f;
	m_Knockback = hit.direction * (hit.knockback * knockScale);

	if (m_Hp <= 0.0f)
	{
		ChangeState(State::Dead);
		m_Knockback = hit.direction * 2.0f;
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.55f, 1.2f);
		Battle::NotifyBossDefeated();
		return true;
	}

	if (m_State != State::Break)
	{
		m_Break -= hit.breakValue;
		m_BreakRegenDelay = kBreakRegenDelay;

		if (m_Break <= 0.0f)
		{
			// 体勢崩し: 膝をつく・大きな効果音・画面を揺らす(仕様書16章)。攻撃中でも中断させる
			m_Break = 0.0f;
			ChangeState(State::Break);
			BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.6f, 1.2f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.7f, 0.8f);

			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.35f, 0.4f);

			EffectManager* effects = EffectManager::Get();
			if (effects)
			{
				effects->SpawnHitSparks(FromXM(m_Model.GetChestPosition()), Vector3(0.0f, 1.0f, 0.0f), 40, true);
				effects->SpawnDust(m_Position, 14, 1.2f);
			}
			return true;
		}
	}

	// 攻撃中はひるまない(スーパーアーマー)。それ以外で強い攻撃を受けたらひるむ
	if (hit.heavy && (m_State == State::Idle || m_State == State::Approach || m_State == State::Intro))
	{
		ChangeState(State::Flinch);
		m_FlinchDuration = 0.65f;
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.75f);
	}
	else
	{
		m_RecoilDuration = hit.heavy ? 0.30f : 0.18f;
		m_RecoilTimer = m_RecoilDuration;
	}

	return true;
}

void Boss::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	float top = (m_State == State::Break) ? 2.2f : 2.85f;
	outA = Vector3(m_Position.x, 0.75f, m_Position.z);
	outB = Vector3(m_Position.x, top, m_Position.z);
	outRadius = 0.85f;
}

void Boss::Draw()
{
	XMFLOAT3 flash(0.0f, 0.0f, 0.0f);
	if (m_FlashTimer > 0.0f)
	{
		float k = Saturate(m_FlashTimer / 0.10f) * 0.9f;
		flash = XMFLOAT3(k, k, k);
	}
	else if (m_State == State::Break || m_State == State::ParryStagger)
	{
		float pulse = 0.5f + 0.5f * sinf(m_Time * 10.0f);
		flash = XMFLOAT3(0.18f * pulse, 0.03f * pulse, 0.0f);
	}

	m_Model.Draw(flash);
}
