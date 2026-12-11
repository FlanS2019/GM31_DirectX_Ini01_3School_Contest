// minion.cpp
#include "main.h"
#include "minion.h"
#include "manager.h"
#include "Player.h"
#include "boss.h"
#include "arena.h"
#include "camera.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "battleSound.h"
#include "gameTime.h"
#include "battle.h"
#include "battleHud.h"
#include "progress.h"
#include <cmath>

using namespace Combat;

int Minion::s_NextHitId = 500000;

namespace
{
	const float kMoveSpeed = 4.4f;
	const float kOrbitSpeed = 2.2f;
	const float kAttackRange = 1.7f;    // Ç±Ç±Ç‹Ç≈ãﬂÇ√Ç¢ÇΩÇÁó≠ÇﬂÇ…ì¸ÇÈ
	const float kWindupTime = 0.50f;
	const float kGlintTime = 0.28f;
	const float kStrikeTime = 0.26f;
	const float kStrikeHitStart = 0.05f;
	const float kStrikeHitEnd = 0.20f;
	const float kStrikeReach = 2.0f;
	const float kStrikeLunge = 7.5f;
	const float kRecoverTime = 0.55f;
	const float kSpawnTime = 0.9f;

	const XMFLOAT3 kVoidColor(0.70f, 0.30f, 1.0f);

	BlockStyle MakeMinionStyle();

	// êFà·Ç¢ÇÃí èÌìG
	BlockStyle MakeVariantStyle(int variant)
	{
		BlockStyle s = MakeMinionStyle();
		if (variant == 1)
		{
			// ñSóÏï∫: äDêFÇÃçúÇ∆éKÇ—ÇΩäZ
			s.skin = XMFLOAT4(0.62f, 0.60f, 0.55f, 1.0f);
			s.hair = XMFLOAT4(0.40f, 0.38f, 0.34f, 1.0f);
			s.helmetColor = XMFLOAT4(0.36f, 0.27f, 0.20f, 1.0f);
			s.torso = XMFLOAT4(0.40f, 0.30f, 0.22f, 1.0f);
			s.trim = XMFLOAT4(0.30f, 0.24f, 0.18f, 1.0f);
			s.sleeve = XMFLOAT4(0.50f, 0.48f, 0.44f, 1.0f);
			s.hand = XMFLOAT4(0.60f, 0.58f, 0.52f, 1.0f);
			s.legs = XMFLOAT4(0.34f, 0.27f, 0.20f, 1.0f);
			s.boots = XMFLOAT4(0.22f, 0.18f, 0.14f, 1.0f);
			s.eye = XMFLOAT4(0.60f, 0.85f, 1.0f, 1.0f);
			s.eyeEmission = XMFLOAT3(0.40f, 0.75f, 1.10f);
			s.blade = XMFLOAT4(0.45f, 0.35f, 0.28f, 1.0f);
			s.bladeEmission = XMFLOAT3(0.0f, 0.0f, 0.0f);
			s.bladeEdge = XMFLOAT4(0.60f, 0.55f, 0.50f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.06f, 0.08f, 0.10f);
		}
		else if (variant == 2)
		{
			// íbñËèÍÇÃï∫: çïìSÇÃäZÇ∆ÅAûÚÇ…èƒÇØÇΩên
			s.skin = XMFLOAT4(0.15f, 0.13f, 0.12f, 1.0f);
			s.helmetColor = XMFLOAT4(0.18f, 0.16f, 0.15f, 1.0f);
			s.torso = XMFLOAT4(0.22f, 0.19f, 0.17f, 1.0f);
			s.trim = XMFLOAT4(0.75f, 0.35f, 0.10f, 1.0f);
			s.sleeve = XMFLOAT4(0.18f, 0.16f, 0.15f, 1.0f);
			s.hand = XMFLOAT4(0.12f, 0.11f, 0.10f, 1.0f);
			s.legs = XMFLOAT4(0.16f, 0.14f, 0.13f, 1.0f);
			s.boots = XMFLOAT4(0.10f, 0.09f, 0.08f, 1.0f);
			s.eye = XMFLOAT4(1.0f, 0.55f, 0.15f, 1.0f);
			s.eyeEmission = XMFLOAT3(1.20f, 0.50f, 0.10f);
			s.blade = XMFLOAT4(0.30f, 0.20f, 0.15f, 1.0f);
			s.bladeEmission = XMFLOAT3(0.10f, 0.03f, 0.0f);
			s.bladeEdge = XMFLOAT4(1.0f, 0.55f, 0.20f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.60f, 0.22f, 0.04f);
		}
		return s;
	}

	XMFLOAT3 VariantGlow(int variant)
	{
		if (variant == 1) return XMFLOAT3(0.45f, 0.75f, 1.0f);
		if (variant == 2) return XMFLOAT3(1.0f, 0.50f, 0.15f);
		return kVoidColor;
	}

	BlockStyle MakeMinionStyle()
	{
		BlockStyle s;
		s.skin = XMFLOAT4(0.16f, 0.10f, 0.24f, 1.0f);
		s.hair = XMFLOAT4(0.10f, 0.06f, 0.16f, 1.0f);
		s.helmet = true;
		s.helmetColor = XMFLOAT4(0.20f, 0.12f, 0.30f, 1.0f);
		s.torso = XMFLOAT4(0.24f, 0.14f, 0.36f, 1.0f);
		s.trim = XMFLOAT4(0.55f, 0.25f, 0.85f, 1.0f);
		s.sleeve = XMFLOAT4(0.20f, 0.12f, 0.30f, 1.0f);
		s.hand = XMFLOAT4(0.14f, 0.09f, 0.20f, 1.0f);
		s.legs = XMFLOAT4(0.15f, 0.09f, 0.22f, 1.0f);
		s.boots = XMFLOAT4(0.10f, 0.06f, 0.14f, 1.0f);
		s.eye = XMFLOAT4(0.75f, 0.40f, 1.0f, 1.0f);
		s.eyeEmission = XMFLOAT3(0.70f, 0.30f, 1.20f);

		s.blade = XMFLOAT4(0.20f, 0.14f, 0.28f, 1.0f);
		s.bladeEmission = XMFLOAT3(0.04f, 0.0f, 0.08f);
		s.bladeEdge = XMFLOAT4(0.70f, 0.35f, 1.0f, 1.0f);
		s.bladeEdgeEmission = XMFLOAT3(0.35f, 0.10f, 0.55f);
		s.guard = XMFLOAT4(0.35f, 0.20f, 0.50f, 1.0f);
		s.grip = XMFLOAT4(0.10f, 0.08f, 0.12f, 1.0f);
		s.gripLength = 0.20f;
		s.bladeLength = 0.75f;
		s.bladeWidth = 0.14f;
		s.bladeThickness = 0.05f;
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

	// ëOÇ©Ç™Ç›Ç≈íZåïÇãtéËãCñ°Ç…ç\Ç¶ÇÈ
	BlockPose StancePose()
	{
		return MakePose(XMFLOAT3(0.25f, 0.15f, 0.0f), XMFLOAT3(-0.15f, -0.15f, 0.0f),
			XMFLOAT3(-0.50f, 0.0f, -0.35f), XMFLOAT3(-0.70f, 0.20f, 0.25f),
			-0.35f, 0.25f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.10f);
	}
	// ó≠Çﬂ: íZåïÇçÇÇ≠êUÇËÇ©Ç‘ÇÈ
	BlockPose WindupPose()
	{
		return MakePose(XMFLOAT3(-0.10f, 0.55f, 0.0f), XMFLOAT3(0.05f, -0.45f, 0.0f),
			XMFLOAT3(-0.90f, 0.0f, -0.50f), XMFLOAT3(-2.70f, 0.20f, 0.35f),
			-0.55f, 0.45f, XMFLOAT3(2.80f, 0.0f, 0.0f), -0.18f);
	}
	// ì•Ç›çûÇ›éaÇË
	BlockPose StrikePose()
	{
		return MakePose(XMFLOAT3(0.55f, -0.35f, 0.0f), XMFLOAT3(-0.40f, 0.30f, 0.0f),
			XMFLOAT3(0.30f, 0.0f, -0.40f), XMFLOAT3(-1.25f, -0.30f, -0.10f),
			-0.85f, 0.55f, XMFLOAT3(2.20f, 0.0f, 0.0f), -0.22f, 0.25f);
	}
	// ÇÊÇÎÇﬂÇ´
	BlockPose StaggerPose()
	{
		return MakePose(XMFLOAT3(-0.45f, 0.0f, 0.12f), XMFLOAT3(-0.50f, 0.0f, 0.0f),
			XMFLOAT3(-0.70f, 0.0f, -0.80f), XMFLOAT3(-1.60f, 0.0f, 0.80f),
			0.35f, -0.30f, XMFLOAT3(2.40f, 0.0f, 0.0f), -0.04f);
	}
	// èoåª: óºòrÇçLÇ∞Çƒínñ Ç©ÇÁÇπÇËè„Ç™ÇÈ
	BlockPose RisePose()
	{
		return MakePose(XMFLOAT3(-0.20f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
			XMFLOAT3(-0.40f, 0.0f, -1.10f), XMFLOAT3(-0.40f, 0.0f, 1.10f),
			0.0f, 0.0f, XMFLOAT3(2.0f, 0.0f, 0.0f), 0.0f);
	}
}

// ---------------------------------------------------------------------------
void Minion::Init()
{
	BlockMesh::Init();
	m_Model.SetStyle(MakeVariantStyle(m_Variant));
	m_State = State::Spawn;
	m_StateTime = 0.0f;
	m_Pose = RisePose();
	m_OrbitDir = (rand() % 2 == 0) ? 1.0f : -1.0f;
	m_OrbitDistance = RandomRange(3.0f, 4.4f);
	m_AttackCooldown = RandomRange(1.2f, 2.6f);
	m_Time = RandomRange(0.0f, 10.0f);

	m_Model.SetTransform(XMFLOAT3(m_Position.x, -m_SpawnDepth, m_Position.z), m_Yaw, kScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Minion::Uninit()
{
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void Minion::ChangeState(State state)
{
	m_State = state;
	m_StateTime = 0.0f;
}

void Minion::FacePlayer(float dt, float speed)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 p = player->GetPosition();
	float dx = p.x - m_Position.x;
	float dz = p.z - m_Position.z;
	if (dx * dx + dz * dz < 0.0001f) return;
	m_Yaw = AngleLerp(m_Yaw, atan2f(dx, dz), Saturate(speed * dt));
}

bool Minion::AnotherIsAttacking() const
{
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		if (m == this) continue;
		if (m->m_State == State::Windup || m->m_State == State::Strike) return true;
	}
	return false;
}

void Minion::Update()
{
	if (m_State == State::Dead) return;

	// ÉvÉåÉCÉÑÅ[ÇÃïKéEãZíÜÇÕéûä‘Ç™é~Ç‹ÇÈ
	Player* player = Manager::GetGameObject<Player>();
	bool frozen = player && player->IsUltimate();
	float dt = frozen ? 0.0f : GameTime::EnemyDt(); // ÉWÉÉÉXÉgâÒîÇÃÉXÉçÅ[íÜÇÕìGÇæÇØÇ‰Ç¡Ç≠ÇË

	m_Time += dt;
	m_StateTime += dt;
	if (m_FlashTimer > 0.0f) m_FlashTimer -= GameTime::RealDt();
	if (m_HpBarTimer > 0.0f) m_HpBarTimer -= GameTime::RealDt();

	switch (m_State)
	{
	case State::Spawn:
	{
		float u = Saturate(m_StateTime / kSpawnTime);
		m_SpawnDepth = 1.9f * (1.0f - EaseOutCubic(u));
		FacePlayer(dt, 4.0f);
		EffectManager* effects = EffectManager::Get();
		if (effects && u < 0.8f && ((int)(m_StateTime * 60.0f) % 3) == 0)
		{
			effects->SpawnEmbers(m_Position + Vector3(0.0f, 0.2f, 0.0f), 1, 0.6f, SparkStyle::Void);
		}
		if (m_StateTime >= kSpawnTime)
		{
			m_SpawnDepth = 0.0f;
			ChangeState(State::Chase);
		}
		break;
	}
	case State::Chase:
		UpdateChase(dt);
		break;
	case State::Windup:
		UpdateWindup(dt);
		break;
	case State::Strike:
		UpdateStrike(dt);
		break;
	case State::Recover:
		if (m_StateTime >= kRecoverTime)
		{
			ChangeState(State::Chase);
			m_AttackCooldown = RandomRange(2.0f, 3.6f);
		}
		break;
	case State::Stagger:
		if (m_StateTime >= m_StaggerDuration)
		{
			ChangeState(State::Chase);
			if (m_AttackCooldown < 0.8f) m_AttackCooldown = 0.8f;
		}
		break;
	default:
		break;
	}

	// êÅÇ´îÚÇ—
	m_Position += m_Knockback * dt;
	m_Knockback = m_Knockback * (1.0f - Saturate(7.0f * dt));
	m_Position.y = 0.0f;
	if (m_State != State::Spawn) Separate();
	Arena::ClampToArena(m_Position, kRadius);

	if (m_State != State::Chase)
	{
		m_MoveBlend += (0.0f - m_MoveBlend) * Saturate(8.0f * dt);
	}

	// É|Å[ÉY
	BlockPose target = BuildPose();
	float follow = (m_State == State::Strike || m_State == State::Stagger) ? 26.0f : 12.0f;
	m_Pose = BlockPose::Lerp(m_Pose, target, Saturate(1.0f - expf(-follow * dt)));

	BlockStyle style = MakeVariantStyle(m_Variant);
	if (m_State == State::Windup)
	{
		float glow = SmoothStep01(m_StateTime / kWindupTime);
		style.bladeEdgeEmission = XMFLOAT3(0.35f + 0.9f * glow, 0.10f + 0.3f * glow, 0.55f + 1.0f * glow);
		style.eyeEmission = XMFLOAT3(0.7f + 0.8f * glow, 0.3f + 0.3f * glow, 1.2f + 0.6f * glow);
	}
	m_Model.SetStyle(style);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, -m_SpawnDepth, m_Position.z), m_Yaw, kScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();

	// É{ÉXÇ÷Åuçƒê∂ÇÃéÖÅvÇêLÇŒÇ∑(éGãõÇ™Ç¢ÇÈä‘ÇÕÉ{ÉXÇÃâÒïúÇ™ëÅÇ¢)
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!frozen && boss && !boss->IsDead() && boss->IsPhase2() && m_State != State::Spawn)
	{
		m_TetherTimer -= dt;
		if (m_TetherTimer <= 0.0f)
		{
			m_TetherTimer = 0.16f;
			EffectManager* effects = EffectManager::Get();
			if (effects)
			{
				Vector3 from = FromXM(m_Model.GetChestPosition());
				Vector3 to = FromXM(boss->GetChestPosition());
				effects->SpawnStream(from, to, 1, SparkStyle::Heal, 0.7f);
			}
		}
	}
}

void Minion::UpdateChase(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	Vector3 p = player->GetPosition();
	Vector3 to(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
	float dist = to.length();
	Vector3 dir = (dist > 0.001f) ? to * (1.0f / dist) : Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	Vector3 side(dir.z * m_OrbitDir, 0.0f, -dir.x * m_OrbitDir);

	FacePlayer(dt, 8.0f);
	m_AttackCooldown -= dt;

	bool canAttack = Battle::IsFighting() && !player->IsDead() && !player->IsKnockedDown()
		&& player->GetState() != Player::State::Hit && m_AttackCooldown <= 0.0f && !AnotherIsAttacking();

	Vector3 move(0.0f, 0.0f, 0.0f);
	float speed = 0.0f;
	if (canAttack)
	{
		if (dist <= kAttackRange)
		{
			ChangeState(State::Windup);
			m_GlintDone = false;
			return;
		}
		move = dir;
		speed = kMoveSpeed;
	}
	else
	{
		// àÕÇﬁ: åàÇﬂÇΩãóó£Çï€ÇøÇ»Ç™ÇÁâ°Ç÷âÒÇÈ
		float gap = dist - m_OrbitDistance;
		move = side + dir * Clamp(gap, -1.0f, 1.0f);
		if (move.length() > 0.001f) move.normalize();
		speed = (fabsf(gap) > 1.5f) ? kMoveSpeed * 0.8f : kOrbitSpeed;
		if (((int)(m_Time * 0.25f)) % 2 == 1 && rand() % 400 == 0) m_OrbitDir = -m_OrbitDir;
	}

	m_Position += move * (speed * dt);

	float targetBlend = Saturate(speed / kMoveSpeed);
	m_MoveBlend += (targetBlend - m_MoveBlend) * Saturate(6.0f * dt);
	m_WalkPhase += dt * 9.0f * m_MoveBlend;
}

void Minion::UpdateWindup(float dt)
{
	FacePlayer(dt, 10.0f);

	if (!m_GlintDone && m_StateTime >= kGlintTime)
	{
		m_GlintDone = true;
		EffectManager* effects = EffectManager::Get();
		if (effects) effects->SpawnColoredFlash(FromXM(m_Model.GetBladeTip()), 1.0f, VariantGlow(m_Variant), 0.25f);
		BattleSound::PlayGlobal(BattleSe::Guard, 2.3f, 0.35f);
	}

	if (m_StateTime >= kWindupTime)
	{
		ChangeState(State::Strike);
		m_SwingDone = false;
		m_StrikeDone = false;
		m_HitId = s_NextHitId++;
	}
}

void Minion::UpdateStrike(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));

	if (!m_SwingDone)
	{
		m_SwingDone = true;
		BattleSound::PlayGlobal(BattleSe::BossSwing, RandomRange(1.45f, 1.6f), 0.7f);
	}

	// ì•Ç›çûÇ›(ëäéËÇ…ñßíÖÇµÇΩÇÁé~Ç‹ÇÈ)
	float dist = 99.0f;
	if (player)
	{
		Vector3 p = player->GetPosition();
		float dx = p.x - m_Position.x;
		float dz = p.z - m_Position.z;
		dist = sqrtf(dx * dx + dz * dz);
	}
	if (m_StateTime < kStrikeHitEnd && dist > kRadius + Player::kRadius + 0.3f)
	{
		float u = m_StateTime / kStrikeHitEnd;
		m_Position += forward * (kStrikeLunge * (1.0f - u) * dt);
	}

	// ìñÇΩÇËîªíË: ëOï˚ÇÃêÓå`(íZåïÇÕè¨Ç≥Ç¢ÇÃÇ≈ênÇ≈ÇÕÇ»Ç≠ãóó£Ç∆äpìxÇ≈å©ÇÈ)
	if (player && !m_StrikeDone && m_StateTime >= kStrikeHitStart && m_StateTime <= kStrikeHitEnd && !player->IsDead())
	{
		Vector3 p = player->GetPosition();
		Vector3 to(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
		float len = to.length();
		if (len <= kStrikeReach && (len < 0.6f || Vector3::dot(to * (1.0f / len), forward) > 0.45f))
		{
			m_StrikeDone = true;

			Vector3 dir = (len > 0.001f) ? to * (1.0f / len) : forward;
			BossHitInfo info;
			info.damage = m_Damage;
			info.knockback = 4.0f;
			info.direction = dir;
			info.point = Vector3(p.x, 1.1f, p.z) - dir * 0.3f;
			info.hitId = m_HitId;
			info.heavy = false;

			HitResult result = player->ReceiveBossAttack(info);
			EffectManager* effects = EffectManager::Get();
			switch (result)
			{
			case HitResult::Parried:
				// ÉpÉäÉBÇ≥ÇÍÇÈÇ∆ëÂÇ´Ç≠ïˆÇÍÇÈ(îΩåÇÉ`ÉÉÉìÉX)
				ChangeState(State::Stagger);
				m_StaggerDuration = 1.4f;
				m_Knockback = dir * -5.0f;
				BattleSound::PlayGlobal(BattleSe::BossFlinch, 1.5f, 0.8f);
				return;
			case HitResult::Guarded:
				ChangeState(State::Stagger);
				m_StaggerDuration = 0.35f;
				m_Knockback = dir * -3.0f;
				return;
			case HitResult::Hit:
				if (effects) effects->SpawnColoredFlash(info.point, 1.2f, VariantGlow(m_Variant), 0.15f);
				break;
			default:
				break;
			}
		}
	}

	if (m_StateTime >= kStrikeTime)
	{
		ChangeState(State::Recover);
	}
}

void Minion::Separate()
{
	// éGãõìØémÅEÉ{ÉXÅEÉvÉåÉCÉÑÅ[Ç∆èdÇ»ÇÁÇ»Ç¢ÇÊÇ§Ç…âüÇµèoÇ∑
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		if (m == this || !m->IsAlive()) continue;
		float dx = m_Position.x - m->m_Position.x;
		float dz = m_Position.z - m->m_Position.z;
		float d = sqrtf(dx * dx + dz * dz);
		float minDist = kRadius * 2.0f + 0.5f;
		if (d < minDist)
		{
			if (d < 0.001f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
			float push = (minDist - d) * 0.5f;
			m_Position.x += dx / d * push;
			m_Position.z += dz / d * push;
		}
	}

	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss && !boss->IsDead())
	{
		Vector3 b = boss->GetPosition();
		float dx = m_Position.x - b.x;
		float dz = m_Position.z - b.z;
		float d = sqrtf(dx * dx + dz * dz);
		float minDist = kRadius + boss->GetRadius() + 0.2f;
		if (d < minDist)
		{
			if (d < 0.001f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
			m_Position.x += dx / d * (minDist - d);
			m_Position.z += dz / d * (minDist - d);
		}
	}

	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		Vector3 p = player->GetPosition();
		float dx = m_Position.x - p.x;
		float dz = m_Position.z - p.z;
		float d = sqrtf(dx * dx + dz * dz);
		float minDist = kRadius + Player::kRadius;
		if (d < minDist)
		{
			if (d < 0.001f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
			m_Position.x += dx / d * (minDist - d);
			m_Position.z += dz / d * (minDist - d);
		}
	}
}

BlockPose Minion::BuildPose() const
{
	float breath = sinf(m_Time * 2.4f);

	switch (m_State)
	{
	case State::Spawn:
	{
		BlockPose p = RisePose();
		return BlockPose::Lerp(p, StancePose(), SmoothStep01((m_StateTime - 0.55f) / 0.35f));
	}
	case State::Windup:
	{
		BlockPose p = BlockPose::Lerp(StancePose(), WindupPose(), EaseOutCubic(m_StateTime / 0.30f));
		p.body.z += sinf(m_Time * 35.0f) * 0.02f; // óÕÇÇΩÇﬂÇƒêkÇ¶ÇÈ
		return p;
	}
	case State::Strike:
		return BlockPose::Lerp(WindupPose(), StrikePose(), EaseOutCubic(m_StateTime / 0.09f));
	case State::Recover:
		return BlockPose::Lerp(StrikePose(), StancePose(), SmoothStep01(m_StateTime / kRecoverTime));
	case State::Stagger:
	{
		float k = 1.0f - SmoothStep01((m_StateTime - m_StaggerDuration * 0.5f) / (m_StaggerDuration * 0.5f));
		BlockPose p = BlockPose::Lerp(StancePose(), StaggerPose(), k);
		p.body.z += sinf(m_Time * 20.0f) * 0.04f * k;
		return p;
	}
	default:
		break;
	}

	BlockPose p = StancePose();
	p.bodyY += breath * 0.02f;
	if (m_MoveBlend > 0.01f)
	{
		float s = sinf(m_WalkPhase);
		BlockPose run = p;
		run.legL.x = -s * 0.8f;
		run.legR.x = s * 0.8f;
		run.armL.x = p.armL.x + s * 0.5f;
		run.body.x = p.body.x + 0.15f;
		run.bodyY = p.bodyY - fabsf(cosf(m_WalkPhase)) * 0.06f;
		p = BlockPose::Lerp(p, run, m_MoveBlend);
	}
	return p;
}

// ---------------------------------------------------------------------------
bool Minion::TakeHit(const HitInfo& hit)
{
	if (!CanBeHit()) return false;
	if (hit.hitId == m_LastHitId) return false;
	m_LastHitId = hit.hitId;

	m_Hp -= hit.damage;
	m_FlashTimer = 0.10f;
	m_HpBarTimer = 3.0f;

	if (m_Hp <= 0.0f)
	{
		m_Hp = 0.0f;
		Die(false);
		return true;
	}

	// è¨Ç≥Ç¢ÇÃÇ≈çUåÇÇéÛÇØÇÈÇΩÇ—Ç…ÇÊÇÎÇØÇƒÅAëÂÇ´Ç≠îÚÇŒÇ≥ÇÍÇÈ
	m_Knockback = hit.direction * (hit.knockback * 1.5f + 2.0f);
	ChangeState(State::Stagger);
	m_StaggerDuration = hit.heavy ? 0.75f : 0.40f;
	return true;
}

void Minion::Die(bool quiet)
{
	if (m_State == State::Dead) return;
	ChangeState(State::Dead);
	SetDestroy(true);

	Vector3 chest = FromXM(m_Model.GetChestPosition());
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		XMFLOAT3 glow = VariantGlow(m_Variant);
		BlockStyle st = m_Model.GetStyle();
		SparkStyle sparks = (m_Variant == 2) ? SparkStyle::Heavy : ((m_Variant == 1) ? SparkStyle::Parry : SparkStyle::Void);
		effects->SpawnColoredDebris(chest, quiet ? 8 : 16, 1.0f, st.torso, XMFLOAT3(glow.x * 0.3f, glow.y * 0.3f, glow.z * 0.3f), 0.6f);
		effects->SpawnSparks(chest, Vector3(0.0f, 1.0f, 0.0f), quiet ? 12 : 30, sparks, 0.9f);
		effects->SpawnEmbers(chest, 12, 0.6f, sparks);
		effects->SpawnColoredFlash(chest, quiet ? 1.2f : 2.0f, glow, 0.25f);
	}
	if (!quiet)
	{
		BattleSound::PlayGlobal(BattleSe::BossFlinch, RandomRange(1.6f, 1.8f), 0.7f);
		BattleSound::PlayGlobal(BattleSe::Impact, 1.5f, 0.6f);
	}

	// ïÒèV: ÉãÅ[Éì(ê¬Ç¢åıÇ™ÉvÉåÉCÉÑÅ[Ç÷ãzÇ¢çûÇ‹ÇÍÇÈ)ÅBÇ‹ÇÍÇ…âÒïúñÚ
	int runes = 6 + rand() % 6 + m_Variant * 3;
	Progress::AddRunes(runes);
	Player* player = Manager::GetGameObject<Player>();
	if (effects && player) effects->SpawnStream(chest, player->GetPosition() + Vector3(0.0f, 1.1f, 0.0f), 8, SparkStyle::Parry, 0.5f);
	if (!quiet && (rand() % 100) < 12 && Progress::GetItemCount(Progress::Potion) < Progress::kMaxItems)
	{
		Progress::AddItem(Progress::Potion, 1);
		BattleHud::ShowNotice("âÒïúñÚÇèEÇ¡ÇΩ", 1.0f);
	}
}

void Minion::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	outA = Vector3(m_Position.x, 0.35f - m_SpawnDepth, m_Position.z);
	outB = Vector3(m_Position.x, 1.35f - m_SpawnDepth, m_Position.z);
	outRadius = kRadius + 0.05f;
}

float Minion::GetHpBarAlpha() const
{
	if (m_State == State::Dead || m_State == State::Spawn) return 0.0f;
	// å∏Ç¡ÇƒÇ¢ÇÈéûÇÕèÌÇ…ÅAñûÉ^ÉìÇ≈Ç‡çUåÇÇéÛÇØÇΩíºå„ÇÕï\é¶
	if (m_Hp < m_MaxHp) return 1.0f;
	return Saturate(m_HpBarTimer);
}

void Minion::Draw()
{
	if (m_State == State::Dead) return;

	XMFLOAT3 flash(0.0f, 0.0f, 0.0f);
	if (m_FlashTimer > 0.0f)
	{
		float k = Saturate(m_FlashTimer / 0.08f) * 0.9f;
		flash = XMFLOAT3(k, k, k);
	}
	else if (m_State == State::Stagger && m_StaggerDuration > 1.0f)
	{
		float pulse = 0.5f + 0.5f * sinf(m_Time * 12.0f);
		flash = XMFLOAT3(0.12f * pulse, 0.04f * pulse, 0.18f * pulse);
	}

	// èoåªíÜ: ë´å≥Ç…éáÇÃâQ
	if (m_State == State::Spawn)
	{
		BlockMesh::Begin();
		float u = Saturate(m_StateTime / kSpawnTime);
		float r = 1.2f * (1.0f - u * 0.5f);
		for (int i = 0; i < 12; i++)
		{
			float a = (float)i / 12.0f * XM_2PI + m_Time * 4.0f;
			BlockMesh::DrawBox(XMFLOAT3(m_Position.x + sinf(a) * r, 0.04f, m_Position.z + cosf(a) * r),
				XMFLOAT3(0.35f, 0.05f, 0.12f), a, XMFLOAT4(0.30f, 0.10f, 0.45f, 1.0f), XMFLOAT3(0.6f, 0.2f, 1.0f));
		}
	}

	m_Model.Draw(flash);
}

// ---------------------------------------------------------------------------
void Minion::SetVariant(int variant)
{
	m_Variant = variant;
	switch (variant)
	{
	case 1: m_MaxHp = 120.0f; m_Damage = 35.0f; break;  // ñSóÏï∫
	case 2: m_MaxHp = 170.0f; m_Damage = 45.0f; break;  // íbñËèÍÇÃï∫
	default: m_MaxHp = 150.0f; m_Damage = 45.0f; break; // ãïñ≥ÇÃï∫
	}
	m_Hp = m_MaxHp;
	m_Model.SetStyle(MakeVariantStyle(variant));
}

Minion* Minion::Spawn(const Vector3& position, float yaw, int variant)
{
	Minion* m = Manager::AddGameObject<Minion>();
	m->SetVariant(variant);
	m->m_Position = Vector3(position.x, 0.0f, position.z);
	Arena::ClampToArena(m->m_Position, kRadius);
	m->m_Yaw = yaw;
	m->m_Model.SetTransform(XMFLOAT3(m->m_Position.x, -m->m_SpawnDepth, m->m_Position.z), yaw, kScale);
	m->m_Model.UpdateMatrices();

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnColoredFlash(m->m_Position + Vector3(0.0f, 0.3f, 0.0f), 1.8f, VariantGlow(variant), 0.35f);
		effects->SpawnConverge(m->m_Position + Vector3(0.0f, 0.5f, 0.0f), 16, 1.6f, SparkStyle::Void);
		effects->SpawnDust(m->m_Position, 6, 0.7f);
	}
	return m;
}

int Minion::CountAlive()
{
	int count = 0;
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		if (m->IsAlive()) count++;
	}
	return count;
}

void Minion::KillAll(bool quiet)
{
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions) m->Die(quiet);
}

int Minion::DamageInRadius(const Vector3& center, float radius, float damage, int hitId)
{
	int hits = 0;
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		if (!m->CanBeHit()) continue;
		float dx = m->m_Position.x - center.x;
		float dz = m->m_Position.z - center.z;
		if (dx * dx + dz * dz > radius * radius) continue;

		Vector3 dir(dx, 0.0f, dz);
		if (dir.length() < 0.001f) dir = Vector3(1.0f, 0.0f, 0.0f);
		dir.normalize();

		HitInfo info;
		info.damage = damage;
		info.knockback = 8.0f;
		info.direction = dir;
		info.point = FromXM(m->GetChestPosition());
		info.hitId = hitId;
		info.heavy = true;
		if (m->TakeHit(info)) hits++;
	}
	return hits;
}
