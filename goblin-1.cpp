// goblin.cpp
#include "main.h"
#include "goblin.h"
#include "manager.h"
#include "Player.h"
#include "camera.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "battleSound.h"
#include "gameTime.h"
#include "progress.h"
#include "townUI.h"
#include "quest.h"
#include "breakable.h"
#include <cmath>
#include <cstdio>

using namespace Combat;

int Goblin::s_NextHitId = 800000;

namespace
{
	// ---- ìÆÇ´ ----
	const float kWalkSpeed = 1.6f;
	const float kRunSpeed = 4.3f;
	const float kNoticeFront = 11.0f;   // ëOï˚Ç»ÇÁÇ±ÇÃãóó£Ç≈ãCÇ√Ç≠
	const float kNoticeBack = 5.5f;     // å„ÇÎÇ©ÇÁÇ≈Ç‡Ç±ÇÃãóó£Ç»ÇÁãCÇ√Ç≠
	const float kCallRadius = 12.0f;    // å©Ç¬ÇØÇΩéûÇ…íáä‘ÇåƒÇ‘îÕàÕ
	const float kLeash = 24.0f;         // éùÇøèÍÇ©ÇÁÉvÉåÉCÉÑÅ[Ç™Ç±ÇÍà»è„ó£ÇÍÇΩÇÁÇ†Ç´ÇÁÇﬂÇÈ
	const float kAlertTime = 0.55f;

	// ---- åïém ----
	const float kSwordRange = 1.7f;
	const float kSwordWindup = 0.48f;
	const float kSwordGlint = 0.26f;
	const float kSwordStrike = 0.26f;
	const float kSwordHitStart = 0.05f;
	const float kSwordHitEnd = 0.20f;
	const float kSwordReach = 1.9f;
	const float kSwordLunge = 7.0f;
	const float kSwordRecover = 0.6f;

	// ---- ìäêŒï∫ ----
	const float kThrowNear = 4.5f;      // Ç±ÇÍÇÊÇËãﬂÇ¢Ç∆â∫Ç™ÇÈ
	const float kThrowFar = 10.0f;      // Ç±ÇÍÇÊÇËâìÇ¢Ç∆ãﬂÇ√Ç≠
	const float kThrowWindup = 0.70f;
	const float kThrowRelease = 0.10f;  // êUÇËÇ©Ç‘ÇËÇÃå„ÅAòrÇêUÇËâ∫ÇÎÇµÇƒÇ©ÇÁó£Ç∑
	const float kThrowRecover = 0.55f;
	const float kStoneGravity = 16.0f;
	const float kStoneSpeed = 12.0f;    // êÖïΩï˚å¸ÇÃë¨Ç≥
	const float kStoneDamage = 30.0f;

	BlockStyle MakeGoblinStyle(Goblin::Type type)
	{
		BlockStyle s;
		s.skin = XMFLOAT4(0.42f, 0.62f, 0.26f, 1.0f);
		s.hand = XMFLOAT4(0.40f, 0.58f, 0.24f, 1.0f);
		s.hair = XMFLOAT4(0.20f, 0.16f, 0.10f, 1.0f);
		s.eye = XMFLOAT4(1.0f, 0.85f, 0.20f, 1.0f);
		s.eyeEmission = XMFLOAT3(0.55f, 0.42f, 0.05f);
		s.legs = XMFLOAT4(0.30f, 0.22f, 0.14f, 1.0f);
		s.boots = XMFLOAT4(0.20f, 0.14f, 0.09f, 1.0f);
		if (type == Goblin::Type::Thrower)
		{
			// ìäêŒï∫: ïzÇÃì™ã–Ç∆å®ä|ÇØ
			s.torso = XMFLOAT4(0.46f, 0.40f, 0.26f, 1.0f);
			s.sleeve = XMFLOAT4(0.40f, 0.58f, 0.24f, 1.0f);
			s.trim = XMFLOAT4(0.62f, 0.22f, 0.16f, 1.0f);
		}
		else
		{
			// åïém: åpÇ¨ÇÕÇ¨ÇÃäväZÇ∆éKÇ—ÇΩíZåï
			s.torso = XMFLOAT4(0.40f, 0.27f, 0.15f, 1.0f);
			s.sleeve = XMFLOAT4(0.34f, 0.24f, 0.14f, 1.0f);
			s.trim = XMFLOAT4(0.55f, 0.48f, 0.30f, 1.0f);
		}
		s.blade = XMFLOAT4(0.50f, 0.42f, 0.34f, 1.0f);
		s.bladeEmission = XMFLOAT3(0.0f, 0.0f, 0.0f);
		s.bladeEdge = XMFLOAT4(0.75f, 0.72f, 0.66f, 1.0f);
		s.bladeEdgeEmission = XMFLOAT3(0.05f, 0.05f, 0.05f);
		s.guard = XMFLOAT4(0.30f, 0.24f, 0.18f, 1.0f);
		s.grip = XMFLOAT4(0.22f, 0.15f, 0.10f, 1.0f);
		s.gripLength = 0.18f;
		s.bladeLength = 0.70f;
		s.bladeWidth = 0.14f;
		s.bladeThickness = 0.05f;
		return s;
	}

	// ã≠Ç≥ÇÃíiäKÇ≤Ç∆ÇÃå©ÇΩñ⁄
	void ApplyRankStyle(BlockStyle& s, int rank)
	{
		if (rank == 1)
		{
			// ÉSÉuÉäÉìâ§: çïìSÇÃäZÇ∆äïÅEê‘Ç¢ñ⁄ÅEëÂÇ´Ç»ÁÎ
			s.skin = XMFLOAT4(0.30f, 0.45f, 0.20f, 1.0f);
			s.hand = XMFLOAT4(0.28f, 0.42f, 0.18f, 1.0f);
			s.helmet = true;
			s.helmetColor = XMFLOAT4(0.20f, 0.19f, 0.22f, 1.0f);
			s.torso = XMFLOAT4(0.22f, 0.21f, 0.25f, 1.0f);
			s.sleeve = XMFLOAT4(0.18f, 0.17f, 0.20f, 1.0f);
			s.trim = XMFLOAT4(0.75f, 0.18f, 0.12f, 1.0f);
			s.eye = XMFLOAT4(1.0f, 0.25f, 0.10f, 1.0f);
			s.eyeEmission = XMFLOAT3(1.2f, 0.20f, 0.05f);
			s.blade = XMFLOAT4(0.20f, 0.19f, 0.21f, 1.0f);
			s.bladeEdge = XMFLOAT4(0.95f, 0.35f, 0.15f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.45f, 0.10f, 0.03f);
			s.bladeLength = 1.05f;
			s.bladeWidth = 0.24f;
		}
		else if (rank == 2)
		{
			// âeÇÃÉSÉuÉäÉì: éáÇ™Ç©Ç¡ÇΩçïÇ¢ëÃÅEåıÇÈéáÇÃñ⁄
			s.skin = XMFLOAT4(0.16f, 0.12f, 0.24f, 1.0f);
			s.hand = XMFLOAT4(0.14f, 0.10f, 0.22f, 1.0f);
			s.hair = XMFLOAT4(0.05f, 0.04f, 0.08f, 1.0f);
			s.torso = XMFLOAT4(0.10f, 0.08f, 0.16f, 1.0f);
			s.sleeve = XMFLOAT4(0.12f, 0.09f, 0.18f, 1.0f);
			s.trim = XMFLOAT4(0.55f, 0.35f, 0.95f, 1.0f);
			s.legs = XMFLOAT4(0.08f, 0.06f, 0.12f, 1.0f);
			s.boots = XMFLOAT4(0.05f, 0.04f, 0.08f, 1.0f);
			s.eye = XMFLOAT4(0.80f, 0.55f, 1.0f, 1.0f);
			s.eyeEmission = XMFLOAT3(0.80f, 0.40f, 1.30f);
			s.blade = XMFLOAT4(0.12f, 0.10f, 0.18f, 1.0f);
			s.bladeEdge = XMFLOAT4(0.75f, 0.60f, 1.0f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.35f, 0.20f, 0.65f);
		}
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

	// îLîwÇ≈íZåïÇç\Ç¶ÇÈ
	BlockPose StancePose() { return MakePose(XMFLOAT3(0.30f, 0.0f, 0.0f), XMFLOAT3(-0.20f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, -0.30f), XMFLOAT3(-0.75f, 0.15f, 0.25f), -0.30f, 0.20f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.08f); }
	BlockPose SwordWindupPose() { return MakePose(XMFLOAT3(-0.05f, 0.50f, 0.0f), XMFLOAT3(0.05f, -0.40f, 0.0f), XMFLOAT3(-0.80f, 0.0f, -0.50f), XMFLOAT3(-2.70f, 0.20f, 0.35f), -0.55f, 0.45f, XMFLOAT3(2.80f, 0.0f, 0.0f), -0.16f); }
	BlockPose SwordStrikePose() { return MakePose(XMFLOAT3(0.55f, -0.35f, 0.0f), XMFLOAT3(-0.40f, 0.30f, 0.0f), XMFLOAT3(0.30f, 0.0f, -0.40f), XMFLOAT3(-1.25f, -0.30f, -0.10f), -0.85f, 0.55f, XMFLOAT3(2.20f, 0.0f, 0.0f), -0.20f, 0.25f); }
	// ìäêŒ: êŒÇà¨Ç¡ÇΩâEòrÇå„ÇÎÇ÷ëÂÇ´Ç≠à¯Ç≠ Å® êUÇËâ∫ÇÎÇ∑
	BlockPose ThrowWindupPose() { return MakePose(XMFLOAT3(-0.20f, 0.45f, 0.0f), XMFLOAT3(0.10f, -0.35f, 0.0f), XMFLOAT3(-1.10f, 0.0f, -0.40f), XMFLOAT3(-2.90f, 0.40f, 0.20f), -0.40f, 0.40f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.06f); }
	BlockPose ThrowReleasePose() { return MakePose(XMFLOAT3(0.50f, -0.30f, 0.0f), XMFLOAT3(-0.30f, 0.20f, 0.0f), XMFLOAT3(0.40f, 0.0f, -0.40f), XMFLOAT3(-0.70f, -0.20f, 0.10f), -0.70f, 0.50f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.14f, 0.18f); }
	BlockPose StaggerPose() { return MakePose(XMFLOAT3(-0.45f, 0.0f, 0.12f), XMFLOAT3(-0.50f, 0.0f, 0.0f), XMFLOAT3(-0.70f, 0.0f, -0.80f), XMFLOAT3(-1.60f, 0.0f, 0.80f), 0.35f, -0.30f, XMFLOAT3(2.40f, 0.0f, 0.0f), -0.04f); }
	// ï∞Ç´âŒÇÃÇªÇŒÇ≈ç¿ÇÈ(ïGÇï¯Ç¶ÇÈ)
	BlockPose SitPose() { return MakePose(XMFLOAT3(0.20f, 0.0f, 0.0f), XMFLOAT3(0.10f, 0.0f, 0.0f), XMFLOAT3(-0.90f, 0.0f, -0.20f), XMFLOAT3(-0.90f, 0.0f, 0.20f), -1.45f, -1.45f, XMFLOAT3(2.6f, 0.0f, 0.0f), -0.42f, -0.10f); }
	// Ç´ÇÂÇÎÇ´ÇÂÇÎå©âÒÇ∑
	BlockPose LookPose(float t) { BlockPose p = StancePose(); p.head.y = sinf(t * 0.9f) * 0.7f; p.body.x = 0.15f; p.bodyY = -0.03f; return p; }
}

// ---------------------------------------------------------------------------
void Goblin::Init()
{
	BlockMesh::Init();
	m_Model.SetStyle(MakeGoblinStyle(m_Type));
	m_Pose = StancePose();
	m_Time = RandomRange(0.0f, 10.0f);
	m_Stones.clear();
}

void Goblin::Uninit()
{
	m_Stones.clear();
	BlockMesh::Uninit();
	GameObject::Uninit();
}

void Goblin::Setup(Type type, const Vector3& home, float yaw, bool sitting)
{
	m_Type = type;
	m_Home = Vector3(home.x, 0.0f, home.z);
	m_Position = m_Home;
	m_Yaw = yaw;
	m_Sitting = sitting;
	m_MaxHp = (type == Type::Thrower) ? 70.0f : 110.0f;
	m_Damage = (type == Type::Thrower) ? kStoneDamage : 40.0f;
	m_Hp = m_MaxHp;
	m_WanderTarget = m_Home;
	m_WanderTimer = RandomRange(1.0f, 4.0f);
	m_StrafeDir = (rand() % 2 == 0) ? 1.0f : -1.0f;
	m_Rank = 0;
	m_DrawScale = kScale;
	m_Model.SetStyle(MakeGoblinStyle(type));
	m_Pose = sitting ? SitPose() : StancePose();
	ChangeState(sitting ? State::Idle : State::Wander);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, 0.0f, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Goblin::SetRank(int rank)
{
	m_Rank = rank;
	if (rank == 1)
	{
		// ÉSÉuÉäÉìâ§: ëÂÇ´Ç≠ÅAÇ∆ÇƒÇ‡ë≈ÇΩÇÍã≠Ç¢ÅBàÍåÇÇ‡èdÇ¢
		m_MaxHp = 950.0f;
		m_Damage = 72.0f;
		m_DrawScale = kScale * 1.45f;
	}
	else if (rank == 2)
	{
		// âeÇÃÉSÉuÉäÉì: Ç”Ç¬Ç§ÇÃÉSÉuÉäÉìÇÃî{à»è„ÇÃëÃóÕÇ∆ÅAèdÇ¢àÍåÇ
		m_MaxHp *= 2.3f;
		m_Damage *= 1.6f;
		m_DrawScale = kScale * 1.08f;
	}
	m_Hp = m_MaxHp;
	BlockStyle s = MakeGoblinStyle(m_Type);
	ApplyRankStyle(s, m_Rank);
	m_Model.SetStyle(s);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, 0.0f, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.UpdateMatrices();
}

void Goblin::ChangeState(State state)
{
	m_State = state;
	m_StateTime = 0.0f;
}

void Goblin::FaceToward(const Vector3& target, float dt, float speed)
{
	float dx = target.x - m_Position.x;
	float dz = target.z - m_Position.z;
	if (dx * dx + dz * dz < 0.0001f) return;
	m_Yaw = AngleLerp(m_Yaw, atan2f(dx, dz), Saturate(speed * dt));
}

void Goblin::MoveToward(const Vector3& target, float speed, float dt)
{
	Vector3 to(target.x - m_Position.x, 0.0f, target.z - m_Position.z);
	float d = to.length();
	if (d < 0.05f) return;
	float step = speed * dt;
	if (step > d) step = d;
	m_Position += to * (step / d);
	m_MoveBlend += (Saturate(speed / kRunSpeed) - m_MoveBlend) * Saturate(6.0f * dt);
	m_WalkPhase += dt * (4.0f + speed * 1.6f);
}

bool Goblin::TooManyAttacking() const
{
	// ìØéûÇ…çUåÇÇµÇƒÇ≠ÇÈÇÃÇÕ2ëÃÇ‹Ç≈(àÕÇ‹ÇÍÇƒÇ‡å©ÇƒÇ©ÇÁîÇØÇÁÇÍÇÈÇÊÇ§Ç…)
	int count = 0;
	for (Goblin* g : Manager::GetGameObjects<Goblin>())
	{
		if (g == this) continue;
		if (g->m_State == State::Windup || g->m_State == State::Strike) count++;
	}
	return count >= 2;
}

void Goblin::Notice(bool shout)
{
	if (m_State != State::Idle && m_State != State::Wander && m_State != State::Return) return;
	ChangeState(State::Alert);
	m_Sitting = false;
	m_MarkTimer = 1.1f;
	m_AttackCooldown = RandomRange(0.5f, 1.4f);
	if (shout)
	{
		BattleSound::PlayGlobal(BattleSe::Roar, RandomRange(2.0f, 2.3f), 0.35f); // çbçÇÇ¢ã©Ç—ê∫
		AlertNear(m_Position, kCallRadius);
	}
}

void Goblin::AlertNear(const Vector3& center, float radius)
{
	for (Goblin* g : Manager::GetGameObjects<Goblin>())
	{
		Vector3 d = g->m_Position - center;
		d.y = 0.0f;
		if (d.length() <= radius) g->Notice(false);
	}
}

// ---------------------------------------------------------------------------
void Goblin::Update()
{
	float dt = GameTime::EnemyDt(); // ÉWÉÉÉXÉgâÒîÇÃÉXÉçÅ[íÜÇÕìGÇæÇØÇ‰Ç¡Ç≠ÇË
	UpdateStones(dt);
	if (m_State == State::Dead)
	{
		if (m_Stones.empty()) SetDestroy(true);
		return;
	}

	m_Time += dt;
	m_StateTime += dt;
	if (m_FlashTimer > 0.0f) m_FlashTimer -= GameTime::RealDt();
	if (m_HpBarTimer > 0.0f) m_HpBarTimer -= GameTime::RealDt();
	if (m_MarkTimer > 0.0f) m_MarkTimer -= dt;

	Player* player = Manager::GetGameObject<Player>();
	bool playerGone = !player || player->IsDead() || player->IsTownMode();
	if (player && !playerGone && IsFighting())
	{
		// éùÇøèÍÇ©ÇÁó£ÇÍÇ∑Ç¨ÇΩÅEí¨Ç÷ì¶Ç∞çûÇ‹ÇÍÇΩ Å® Ç†Ç´ÇÁÇﬂÇƒñﬂÇÈ
		Vector3 fromHome = player->GetPosition() - m_Home;
		fromHome.y = 0.0f;
		if (fromHome.length() > kLeash) ChangeState(State::Return);
	}
	if (playerGone && IsFighting() && m_State != State::Stagger) ChangeState(State::Return);

	switch (m_State)
	{
	case State::Idle:
	case State::Wander:
		UpdateCalm(dt);
		break;
	case State::Alert:
		if (player) FaceToward(player->GetPosition(), dt, 10.0f);
		if (m_StateTime >= kAlertTime) ChangeState(State::Chase);
		break;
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
		if (m_StateTime >= ((m_Type == Type::Thrower) ? kThrowRecover : kSwordRecover))
		{
			ChangeState(State::Chase);
			m_AttackCooldown = (m_Type == Type::Thrower) ? RandomRange(2.0f, 3.2f) : RandomRange(1.0f, 2.2f);
		}
		break;
	case State::Stagger:
		if (m_StateTime >= m_StaggerDuration)
		{
			ChangeState(State::Chase);
			if (m_AttackCooldown < 0.6f) m_AttackCooldown = 0.6f;
		}
		break;
	case State::Return:
		UpdateReturn(dt);
		break;
	default:
		break;
	}

	// êÅÇ´îÚÇ—ÅEâüÇµçáÇ¢ÅEåöï®Ç‚ñÿÇÃìñÇΩÇË
	m_Position += m_Knockback * dt;
	m_Knockback = m_Knockback * (1.0f - Saturate(7.0f * dt));
	m_Position.y = 0.0f;
	PushOut();

	bool moving = (m_State == State::Chase || m_State == State::Wander || m_State == State::Return);
	if (!moving) m_MoveBlend += (0.0f - m_MoveBlend) * Saturate(8.0f * dt);

	BlockPose target = BuildPose();
	float follow = (m_State == State::Strike || m_State == State::Stagger) ? 26.0f : 11.0f;
	m_Pose = BlockPose::Lerp(m_Pose, target, Saturate(1.0f - expf(-follow * dt)));

	BlockStyle style = MakeGoblinStyle(m_Type);
	ApplyRankStyle(style, m_Rank);
	if (m_State == State::Windup && m_Type == Type::Swordsman)
	{
		// éaÇËÇ©Ç©ÇÈëOÇ…ênÇ∆ñ⁄Ç™åıÇÈ(å©ÇƒÇ©ÇÁîÇØÇÈçáê})
		float glow = SmoothStep01(m_StateTime / kSwordWindup);
		style.bladeEdgeEmission = XMFLOAT3(0.9f * glow + 0.05f, 0.75f * glow + 0.05f, 0.35f * glow + 0.05f);
		style.eyeEmission = XMFLOAT3(0.55f + 0.9f * glow, 0.42f + 0.4f * glow, 0.05f);
	}
	m_Model.SetStyle(style);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, 0.0f, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Goblin::UpdateCalm(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (player && !player->IsDead() && !player->IsTownMode())
	{
		// ãCÇ√Ç≠: ëOï˚ÇÕâìÇ≠Ç‹Ç≈ÅAå„ÇÎÇÕãﬂÇ≠ÇæÇØ
		Vector3 to = player->GetPosition() - m_Position;
		to.y = 0.0f;
		float d = to.length();
		float facing = (d > 0.001f) ? (to.x * sinf(m_Yaw) + to.z * cosf(m_Yaw)) / d : 1.0f;
		float range = (facing > 0.2f) ? kNoticeFront : kNoticeBack;
		if (m_Sitting) range *= 0.8f; // ãxÇÒÇ≈Ç¢ÇÈä‘ÇÕè≠Çµì›Ç¢
		if (d < range)
		{
			Notice(true);
			return;
		}
	}

	if (m_Sitting) return;

	// Ç§ÇÎÇ¬Ç≠: éùÇøèÍÇÃé¸ÇËÇÃì_Ç÷ï‡Ç¢ÇƒÅAÇµÇŒÇÁÇ≠å©âÒÇ∑
	m_WanderTimer -= dt;
	Vector3 to = m_WanderTarget - m_Position;
	to.y = 0.0f;
	if (to.length() > 0.3f && m_State == State::Wander)
	{
		FaceToward(m_WanderTarget, dt, 5.0f);
		MoveToward(m_WanderTarget, kWalkSpeed, dt);
	}
	else if (m_State == State::Wander)
	{
		ChangeState(State::Idle);
	}
	if (m_WanderTimer <= 0.0f)
	{
		m_WanderTimer = RandomRange(3.0f, 6.0f);
		float a = RandomRange(0.0f, XM_2PI);
		float r = RandomRange(1.0f, 4.0f);
		m_WanderTarget = m_Home + Vector3(sinf(a) * r, 0.0f, cosf(a) * r);
		ChangeState(State::Wander);
	}
}

void Goblin::UpdateChase(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 p = player->GetPosition();
	Vector3 to(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
	float dist = to.length();
	Vector3 dir = (dist > 0.001f) ? to * (1.0f / dist) : Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	Vector3 side(dir.z * m_StrafeDir, 0.0f, -dir.x * m_StrafeDir);

	FaceToward(p, dt, 9.0f);
	m_AttackCooldown -= dt;
	bool canAttack = m_AttackCooldown <= 0.0f && !player->IsKnockedDown() && player->GetState() != Player::State::Hit && !TooManyAttacking();

	if (m_Type == Type::Swordsman)
	{
		if (canAttack && dist <= kSwordRange * (m_DrawScale / kScale))
		{
			ChangeState(State::Windup);
			m_GlintDone = false;
			return;
		}
		if (canAttack || dist > 3.2f)
		{
			MoveToward(p, kRunSpeed, dt);
		}
		else
		{
			// èáî‘ë“Çø: è≠Çµó£ÇÍÇƒâ°Ç÷âÒÇÈ
			float gap = dist - 2.6f;
			Vector3 move = side + dir * Clamp(gap, -1.0f, 1.0f);
			MoveToward(m_Position + move, kWalkSpeed * 1.3f, dt);
		}
	}
	else
	{
		// ìäêŒï∫: ä‘çáÇ¢Çï€Ç¬
		if (dist < kThrowNear)
		{
			MoveToward(m_Position - dir * 2.0f + side, kRunSpeed * 0.75f, dt);
		}
		else if (dist > kThrowFar)
		{
			MoveToward(p, kRunSpeed * 0.85f, dt);
		}
		else
		{
			MoveToward(m_Position + side, kWalkSpeed, dt);
			if (canAttack)
			{
				ChangeState(State::Windup);
				return;
			}
		}
		if (rand() % 300 == 0) m_StrafeDir = -m_StrafeDir;
	}
}

void Goblin::UpdateWindup(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (player) FaceToward(player->GetPosition(), dt, 10.0f);

	if (m_Type == Type::Swordsman)
	{
		if (!m_GlintDone && m_StateTime >= kSwordGlint)
		{
			m_GlintDone = true;
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnColoredFlash(FromXM(m_Model.GetBladeTip()), 0.9f, XMFLOAT3(1.0f, 0.85f, 0.4f), 0.25f);
			BattleSound::PlayGlobal(BattleSe::Guard, 2.4f, 0.3f);
		}
		if (m_StateTime >= kSwordWindup)
		{
			ChangeState(State::Strike);
			m_ActionDone = false;
			m_HitDone = false;
			m_HitId = s_NextHitId++;
		}
	}
	else if (m_StateTime >= kThrowWindup)
	{
		ChangeState(State::Strike);
		m_ActionDone = false;
		m_HitId = s_NextHitId++;
	}
}

void Goblin::UpdateStrike(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));

	if (m_Type == Type::Thrower)
	{
		if (!m_ActionDone && m_StateTime >= kThrowRelease && player)
		{
			m_ActionDone = true;
			// êŒÇéRÇ»ÇËÇ…ìäÇ∞ÇÈ(ëäéËÇÃè≠ÇµêÊÇë_Ç§)
			Vector3 hand = FromXM(m_Model.GetBladeBase());
			Vector3 target = player->GetPosition() + Vector3(0.0f, 0.9f, 0.0f);
			Vector3 flat(target.x - hand.x, 0.0f, target.z - hand.z);
			float dist = flat.length();
			float t = (dist > 0.5f) ? dist / kStoneSpeed : 0.1f;
			Stone s;
			s.position = hand;
			s.velocity = flat * (1.0f / t);
			s.velocity.y = (target.y - hand.y + 0.5f * kStoneGravity * t * t) / t;
			s.spin = RandomRange(0.0f, XM_2PI);
			s.alive = true;
			m_Stones.push_back(s);
			BattleSound::PlayGlobal(BattleSe::Dodge, RandomRange(1.3f, 1.5f), 0.6f);
		}
		if (m_StateTime >= 0.3f) ChangeState(State::Recover);
		return;
	}

	if (!m_ActionDone)
	{
		m_ActionDone = true;
		BattleSound::PlayGlobal(BattleSe::Swing, RandomRange(1.35f, 1.5f), 0.7f);
	}

	float dist = 99.0f;
	if (player)
	{
		Vector3 p = player->GetPosition();
		dist = sqrtf((p.x - m_Position.x) * (p.x - m_Position.x) + (p.z - m_Position.z) * (p.z - m_Position.z));
	}
	if (m_StateTime < kSwordHitEnd && dist > kRadius + Player::kRadius + 0.3f)
	{
		float u = m_StateTime / kSwordHitEnd;
		m_Position += forward * (kSwordLunge * (1.0f - u) * dt);
	}

	// ìñÇΩÇËîªíË: ëOï˚ÇÃêÓå`
	if (player && !m_HitDone && m_StateTime >= kSwordHitStart && m_StateTime <= kSwordHitEnd && !player->IsDead())
	{
		Vector3 p = player->GetPosition();
		Vector3 to(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
		float len = to.length();
		if (len <= kSwordReach * (m_DrawScale / kScale) && (len < 0.6f || Vector3::dot(to * (1.0f / len), forward) > 0.45f))
		{
			m_HitDone = true;
			Vector3 dir = (len > 0.001f) ? to * (1.0f / len) : forward;
			BossHitInfo info;
			info.damage = m_Damage;
			info.knockback = 3.5f;
			info.direction = dir;
			info.point = Vector3(p.x, 1.0f, p.z) - dir * 0.3f;
			info.hitId = m_HitId;
			info.heavy = false;
			HitResult result = player->ReceiveBossAttack(info);
			if (result == HitResult::Parried)
			{
				ChangeState(State::Stagger);
				m_StaggerDuration = 1.3f;
				m_Knockback = dir * -5.0f;
				BattleSound::PlayGlobal(BattleSe::BossFlinch, 1.7f, 0.7f);
				return;
			}
			if (result == HitResult::Guarded)
			{
				ChangeState(State::Stagger);
				m_StaggerDuration = 0.35f;
				m_Knockback = dir * -3.0f;
				return;
			}
		}
	}

	if (m_StateTime >= kSwordStrike) ChangeState(State::Recover);
}

void Goblin::UpdateReturn(float dt)
{
	// éùÇøèÍÇ÷ñﬂÇËÇ»Ç™ÇÁëÃóÕÇñﬂÇ∑
	m_Hp += m_MaxHp * 0.25f * dt;
	if (m_Hp > m_MaxHp) m_Hp = m_MaxHp;
	FaceToward(m_Home, dt, 6.0f);
	MoveToward(m_Home, kRunSpeed * 0.7f, dt);
	Vector3 to = m_Home - m_Position;
	to.y = 0.0f;
	if (to.length() < 0.4f)
	{
		m_Hp = m_MaxHp;
		ChangeState(State::Idle);
		m_WanderTimer = RandomRange(1.0f, 3.0f);
	}
	else
	{
		// ñﬂÇÈìríÜÇ≈Ç‡ÅAÇ‹ÇΩãﬂÇ≠Ç…óàÇΩÇÁãCÇ√Ç≠
		Player* player = Manager::GetGameObject<Player>();
		if (player && !player->IsDead() && !player->IsTownMode() && m_StateTime > 1.5f)
		{
			Vector3 d = player->GetPosition() - m_Position;
			d.y = 0.0f;
			Vector3 fromHome = player->GetPosition() - m_Home;
			fromHome.y = 0.0f;
			if (d.length() < kNoticeBack && fromHome.length() < kLeash - 4.0f)
			{
				ChangeState(State::Idle);
				Notice(false);
			}
		}
	}
}

void Goblin::UpdateStones(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	EffectManager* effects = EffectManager::Get();
	for (Stone& s : m_Stones)
	{
		if (!s.alive) continue;
		s.velocity.y -= kStoneGravity * dt;
		s.position += s.velocity * dt;
		s.spin += dt * 9.0f;

		if (player && !player->IsDead())
		{
			Vector3 p = player->GetPosition() + Vector3(0.0f, 0.9f, 0.0f);
			Vector3 d = s.position - p;
			if (fabsf(d.y) < 0.9f && sqrtf(d.x * d.x + d.z * d.z) < 0.55f)
			{
				Vector3 dir(s.velocity.x, 0.0f, s.velocity.z);
				if (dir.length() > 0.001f) dir.normalize();
				BossHitInfo info;
				info.damage = m_Damage;
				info.knockback = 2.0f;
				info.direction = dir;
				info.point = s.position;
				info.hitId = s_NextHitId++;
				info.heavy = false;
				HitResult r = player->ReceiveBossAttack(info);
				if (r != HitResult::Dodged && r != HitResult::Ignored)
				{
					s.alive = false;
					if (effects) effects->SpawnColoredDebris(s.position, 5, 0.5f, XMFLOAT4(0.45f, 0.43f, 0.40f, 1.0f), XMFLOAT3(0, 0, 0), 1.0f);
					continue;
				}
			}
		}
		if (s.position.y <= 0.05f)
		{
			s.alive = false;
			if (effects) effects->SpawnDust(Vector3(s.position.x, 0.0f, s.position.z), 3, 0.25f);
		}
	}
	for (size_t i = 0; i < m_Stones.size(); )
	{
		if (!m_Stones[i].alive) { m_Stones[i] = m_Stones.back(); m_Stones.pop_back(); }
		else i++;
	}
}

void Goblin::PushOut()
{
	// ÉSÉuÉäÉììØémÅEÉvÉåÉCÉÑÅ[Ç∆èdÇ»ÇÁÇ»Ç¢
	for (Goblin* g : Manager::GetGameObjects<Goblin>())
	{
		if (g == this || !g->IsAlive()) continue;
		float dx = m_Position.x - g->m_Position.x;
		float dz = m_Position.z - g->m_Position.z;
		float d = sqrtf(dx * dx + dz * dz);
		float minDist = kRadius * 2.0f + 0.3f;
		if (d < minDist)
		{
			if (d < 0.001f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
			float push = (minDist - d) * 0.5f;
			m_Position.x += dx / d * push;
			m_Position.z += dz / d * push;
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
	// âÛÇπÇÈñÿî†ÅEíM
	Breakable::PushOut(m_Position, kRadius);
	// åöï®ÅEñÿÅEä‚ÇÃìñÇΩÇË(ÉvÉåÉCÉÑÅ[Ç∆ìØÇ∂î†)
	const std::vector<Player::Collider>* colliders = Player::GetColliders();
	if (!colliders) return;
	for (const Player::Collider& c : *colliders)
	{
		float nx = Clamp(m_Position.x, c.minX, c.maxX);
		float nz = Clamp(m_Position.z, c.minZ, c.maxZ);
		float dx = m_Position.x - nx;
		float dz = m_Position.z - nz;
		float d2 = dx * dx + dz * dz;
		if (d2 >= kRadius * kRadius) continue;
		if (d2 > 0.000001f)
		{
			float d = sqrtf(d2);
			m_Position.x = nx + dx / d * kRadius;
			m_Position.z = nz + dz / d * kRadius;
		}
		else
		{
			float l = m_Position.x - c.minX, r = c.maxX - m_Position.x;
			float b = m_Position.z - c.minZ, t = c.maxZ - m_Position.z;
			float m = l; int side = 0;
			if (r < m) { m = r; side = 1; }
			if (b < m) { m = b; side = 2; }
			if (t < m) { side = 3; }
			if (side == 0) m_Position.x = c.minX - kRadius;
			else if (side == 1) m_Position.x = c.maxX + kRadius;
			else if (side == 2) m_Position.z = c.minZ - kRadius;
			else m_Position.z = c.maxZ + kRadius;
		}
	}
}

BlockPose Goblin::BuildPose() const
{
	float breath = sinf(m_Time * 2.6f);
	switch (m_State)
	{
	case State::Idle:
		if (m_Sitting)
		{
			BlockPose p = SitPose();
			p.head.x += sinf(m_Time * 0.7f) * 0.10f; // Ç§Ç∆Ç§Ç∆
			p.bodyY += breath * 0.01f;
			return p;
		}
		return LookPose(m_Time);
	case State::Alert:
	{
		// Ç—Ç≠Ç¡Ç∆íµÇÀÇƒêgç\Ç¶ÇÈ
		BlockPose p = StancePose();
		float k = 1.0f - Saturate(m_StateTime / 0.25f);
		p.bodyY += 0.18f * k;
		p.armL.z -= 0.6f * k;
		p.armR.z += 0.6f * k;
		return p;
	}
	case State::Windup:
		if (m_Type == Type::Thrower) return BlockPose::Lerp(StancePose(), ThrowWindupPose(), EaseOutCubic(m_StateTime / 0.4f));
		{
			BlockPose p = BlockPose::Lerp(StancePose(), SwordWindupPose(), EaseOutCubic(m_StateTime / 0.28f));
			p.body.z += sinf(m_Time * 35.0f) * 0.02f;
			return p;
		}
	case State::Strike:
		if (m_Type == Type::Thrower) return BlockPose::Lerp(ThrowWindupPose(), ThrowReleasePose(), EaseOutCubic(m_StateTime / 0.1f));
		return BlockPose::Lerp(SwordWindupPose(), SwordStrikePose(), EaseOutCubic(m_StateTime / 0.09f));
	case State::Recover:
		if (m_Type == Type::Thrower) return BlockPose::Lerp(ThrowReleasePose(), StancePose(), SmoothStep01(m_StateTime / kThrowRecover));
		return BlockPose::Lerp(SwordStrikePose(), StancePose(), SmoothStep01(m_StateTime / kSwordRecover));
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
		run.legL.x = -s * 0.9f;
		run.legR.x = s * 0.9f;
		run.armL.x = p.armL.x + s * 0.6f;
		run.body.x = p.body.x + 0.12f;
		run.bodyY = p.bodyY - fabsf(cosf(m_WalkPhase)) * 0.07f;
		p = BlockPose::Lerp(p, run, Saturate(m_MoveBlend * 1.3f));
	}
	return p;
}

// ---------------------------------------------------------------------------
bool Goblin::TakeHit(const HitInfo& hit)
{
	if (!CanBeHit()) return false;
	if (hit.hitId == m_LastHitId) return false;
	m_LastHitId = hit.hitId;

	m_Hp -= hit.damage;
	m_FlashTimer = 0.10f;
	m_HpBarTimer = 3.0f;
	if (m_State == State::Idle || m_State == State::Wander || m_State == State::Return)
	{
		m_Sitting = false;
		AlertNear(m_Position, kCallRadius); // ïsà”ë≈ÇøÇ≥ÇÍÇΩÇÁíáä‘Ç™ãÏÇØÇ¬ÇØÇÈ
	}

	if (m_Hp <= 0.0f)
	{
		m_Hp = 0.0f;
		Die();
		return true;
	}

	if (m_Rank == 1)
	{
		// ÉSÉuÉäÉìâ§: èdÇ¢àÍåÇÇ≈ÇµÇ©ÇÊÇÎÇØÇ»Ç¢(çUåÇíÜÇÕé~Ç‹ÇÁÇ»Ç¢)
		m_Knockback = hit.direction * (hit.knockback * 0.4f);
		if (!hit.heavy || m_State == State::Windup || m_State == State::Strike) return true;
	}
	else
	{
		m_Knockback = hit.direction * (hit.knockback * 1.5f + 2.0f);
	}
	ChangeState(State::Stagger);
	m_StaggerDuration = hit.heavy ? 0.75f : 0.40f;
	return true;
}

void Goblin::Die()
{
	if (m_State == State::Dead) return;
	ChangeState(State::Dead);

	Vector3 chest = FromXM(m_Model.GetChestPosition());
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		BlockStyle st = m_Model.GetStyle();
		effects->SpawnColoredDebris(chest, 14, 1.0f, st.skin, XMFLOAT3(0.0f, 0.0f, 0.0f), 1.0f);
		effects->SpawnColoredDebris(chest, 8, 0.8f, st.torso, XMFLOAT3(0.0f, 0.0f, 0.0f), 1.0f);
		effects->SpawnSparks(chest, Vector3(0.0f, 1.0f, 0.0f), 18, SparkStyle::Normal, 0.8f);
		effects->SpawnDust(m_Position, 6, 0.5f);
	}
	BattleSound::PlayGlobal(BattleSe::BossFlinch, RandomRange(1.9f, 2.1f), 0.6f);

	// ïÒèV: ÉãÅ[Éì(ê¬Ç¢åıÇ™ÉvÉåÉCÉÑÅ[Ç÷ãzÇ¢çûÇ‹ÇÍÇÈ)ÅBÇ‹ÇÍÇ…âÒïúñÚ
	int runes = (m_Type == Type::Thrower) ? 6 + rand() % 5 : 8 + rand() % 7;
	if (m_Rank == 1) runes = 400;
	else if (m_Rank == 2) runes = 25 + rand() % 16;
	if (m_Rank == 1 && !Progress::IsLooted(Progress::FlagShardElite))
	{
		// ÉSÉuÉäÉìâ§Çì|ÇµÇΩ: ïïàÛÇÃåáï–(ó†É{ÉXÇÃâï˙èåèÇÃÇ–Ç∆Ç¬)
		Progress::MarkLooted(Progress::FlagShardElite);
		char note[64];
		sprintf_s(note, "ïïàÛÇÃåáï–ÇéËÇ…ì¸ÇÍÇΩ(%d/3)", Progress::GetShardCount());
		TownUI::PushItemNotice(note);
		if (effects) effects->SpawnColoredFlash(chest, 2.4f, XMFLOAT3(0.75f, 0.45f, 1.0f), 0.6f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.2f, 0.6f);
	}
	Progress::AddRunes(runes);
	char text[64];
	sprintf_s(text, "ÉãÅ[Éì +%d", runes);
	TownUI::PushItemNotice(text);
	Player* player = Manager::GetGameObject<Player>();
	if (effects && player) effects->SpawnStream(chest, player->GetPosition() + Vector3(0.0f, 1.1f, 0.0f), 8, SparkStyle::Parry, 0.5f);
	if ((rand() % 100) < (m_Rank == 0 ? 10 : 35) && Progress::GetItemCount(Progress::Potion) < Progress::kMaxItems)
	{
		Progress::AddItem(Progress::Potion, 1);
		TownUI::PushItemNotice("âÒïúñÚ Å~1");
	}

	// ëfçﬁ: ÉSÉuÉäÉìÇÃâÂ(Ç”Ç¬Ç§ 30% / ÉSÉuÉäÉìâ§ÇÕ3ñ{ / âeÇÕ 50%)ÅBâeÇÕêØã˚ÇÃåãèªÇ‡(30%)
	auto give = [&](int mat, int count)
	{
		Progress::AddMaterial(mat, count);
		char m[64];
		sprintf_s(m, "%s Å~%d", Progress::GetMaterialInfo(mat).name, count);
		TownUI::PushItemNotice(m);
	};
	if (m_Rank == 1) give(Progress::MatFang, 3);
	else if (m_Rank == 2)
	{
		if (rand() % 100 < 50) give(Progress::MatFang, 1);
		if (rand() % 100 < 30) give(Progress::MatStardust, 1);
	}
	else if (rand() % 100 < 30) give(Progress::MatFang, 1);

	// àÀóäèäÇÃàÀóä(ì¢î∞ÇÃêîÅEÉSÉuÉäÉìâ§)
	Quest::OnGoblinKilled(m_Rank);
}

void Goblin::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	// è¨Ç≥Ç¢ìGÇ»ÇÃÇ≈ÅAåïÇ™ìñÇΩÇÈîÕàÕÇå©ÇΩñ⁄ÇÊÇËëÂÇ´ÇﬂÇ…éÊÇÈ(ì™ÇÃè„Çí ÇÈâ°êUÇËÇ‚ÅAç◊Ç¢ênÇ≈Ç‡ìñÇΩÇÈÇÊÇ§Ç…)
	float k = m_DrawScale / kScale;   // ÉSÉuÉäÉìâ§ÇÕëÂÇ´Ç¢
	outA = Vector3(m_Position.x, 0.05f, m_Position.z);
	outB = Vector3(m_Position.x, 1.75f * k, m_Position.z);
	outRadius = (kRadius + 0.40f) * (k > 1.0f ? 1.0f + (k - 1.0f) * 0.6f : 1.0f);
}

void Goblin::DrawHpBar() const
{
	if (m_Hp >= m_MaxHp && m_HpBarTimer <= 0.0f) return;
	Camera* camera = Manager::GetGameObject<Camera>();
	Vector3 eye = camera ? camera->GetPosition() : Vector3(0.0f, 0.0f, -10.0f);
	float yaw = atan2f(eye.x - m_Position.x, eye.z - m_Position.z);
	float rate = Saturate(m_Hp / m_MaxHp);
	XMFLOAT3 head = m_Model.GetHeadPosition();
	XMFLOAT3 c(head.x, head.y + 0.55f, head.z);
	const float w = (m_Rank == 1) ? 1.6f : 0.8f;   // ÉSÉuÉäÉìâ§ÇÕí∑Ç¢ÉQÅ[ÉW
	BlockMesh::DrawBox(c, XMFLOAT3(w + 0.06f, 0.11f, 0.03f), yaw, XMFLOAT4(0.05f, 0.05f, 0.05f, 1.0f), XMFLOAT3(0.02f, 0.02f, 0.02f));
	// ê‘Ç¢ÉQÅ[ÉW(ç∂Ç©ÇÁå∏ÇÈ): å¸Ç´Ç…çáÇÌÇπÇƒç∂í[ÇÇªÇÎÇ¶ÇÈ
	float fill = w * rate;
	float off = (w - fill) * 0.5f;
	XMFLOAT3 fc(c.x - cosf(yaw) * off, c.y, c.z + sinf(yaw) * off);
	BlockMesh::DrawBox(XMFLOAT3(fc.x + sinf(yaw) * 0.025f, fc.y, fc.z + cosf(yaw) * 0.025f), XMFLOAT3(fill, 0.07f, 0.03f), yaw,
		XMFLOAT4(0.8f, 0.15f, 0.1f, 1.0f), XMFLOAT3(0.6f, 0.08f, 0.05f));
}

void Goblin::Draw()
{
	BlockMesh::Begin();
	// îÚÇÒÇ≈Ç¢ÇÈêŒ
	for (const Stone& s : m_Stones)
	{
		XMMATRIX world = XMMatrixScaling(0.22f, 0.2f, 0.22f) * XMMatrixRotationRollPitchYaw(s.spin, s.spin * 0.7f, 0.0f)
			* XMMatrixTranslation(s.position.x, s.position.y, s.position.z);
		BlockMesh::Draw(world, XMFLOAT4(0.42f, 0.40f, 0.38f, 1.0f));
	}
	if (m_State == State::Dead) return;

	XMFLOAT3 flash(0.0f, 0.0f, 0.0f);
	if (m_FlashTimer > 0.0f)
	{
		float k = Saturate(m_FlashTimer / 0.08f) * 0.9f;
		flash = XMFLOAT3(k, k, k);
	}
	m_Model.Draw(flash, m_Type == Type::Swordsman);

	// ìäêŒï∫: êUÇËÇ©Ç‘Ç¡ÇƒÇ¢ÇÈä‘ÇÕéËÇ…êŒÇéùÇ¬
	if (m_Type == Type::Thrower && m_State == State::Windup)
	{
		XMFLOAT3 hand = m_Model.GetBladeBase();
		BlockMesh::DrawBox(hand, XMFLOAT3(0.2f, 0.18f, 0.2f), m_Time, XMFLOAT4(0.42f, 0.40f, 0.38f, 1.0f));
	}

	// å©Ç¬ÇØÇΩ!(ì™ÇÃè„Ç…ê‘Ç¢Åu!Åv)
	if (m_MarkTimer > 0.0f)
	{
		XMFLOAT3 head = m_Model.GetHeadPosition();
		float pop = 1.0f + 0.4f * Saturate((m_MarkTimer - 0.9f) / 0.2f);
		XMFLOAT4 red(0.9f, 0.15f, 0.1f, 1.0f);
		XMFLOAT3 glow(1.0f, 0.25f, 0.12f);
		BlockMesh::DrawBox(XMFLOAT3(head.x, head.y + 0.85f * pop, head.z), XMFLOAT3(0.1f * pop, 0.36f * pop, 0.1f * pop), m_Yaw, red, glow);
		BlockMesh::DrawBox(XMFLOAT3(head.x, head.y + 0.55f * pop, head.z), XMFLOAT3(0.1f * pop, 0.1f * pop, 0.1f * pop), m_Yaw, red, glow);
	}
	DrawHpBar();
}
