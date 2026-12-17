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
	// ---- 動き ----
	const float kWalkSpeed = 1.6f;
	const float kRunSpeed = 4.3f;
	const float kNoticeFront = 11.0f;   // 前方ならこの距離で気づく
	const float kNoticeBack = 5.5f;     // 後ろからでもこの距離なら気づく
	const float kCallRadius = 12.0f;    // 見つけた時に仲間を呼ぶ範囲
	const float kLeash = 24.0f;         // 持ち場からプレイヤーがこれ以上離れたらあきらめる
	const float kAlertTime = 0.55f;

	// ---- 剣士 ----
	const float kSwordRange = 1.7f;
	const float kSwordWindup = 0.48f;
	const float kSwordGlint = 0.26f;
	const float kSwordStrike = 0.26f;
	const float kSwordHitStart = 0.05f;
	const float kSwordHitEnd = 0.20f;
	const float kSwordReach = 1.9f;
	const float kSwordLunge = 7.0f;
	const float kSwordRecover = 0.6f;

	// ---- 投石兵 ----
	const float kThrowNear = 4.5f;      // これより近いと下がる
	const float kThrowFar = 10.0f;      // これより遠いと近づく
	const float kThrowWindup = 0.70f;
	const float kThrowRelease = 0.10f;  // 振りかぶりの後、腕を振り下ろしてから離す
	const float kThrowRecover = 0.55f;
	const float kStoneGravity = 16.0f;
	const float kStoneSpeed = 12.0f;    // 水平方向の速さ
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
			// 投石兵: 布の頭巾と肩掛け
			s.torso = XMFLOAT4(0.46f, 0.40f, 0.26f, 1.0f);
			s.sleeve = XMFLOAT4(0.40f, 0.58f, 0.24f, 1.0f);
			s.trim = XMFLOAT4(0.62f, 0.22f, 0.16f, 1.0f);
		}
		else
		{
			// 剣士: 継ぎはぎの革鎧と錆びた短剣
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

	// 強さの段階ごとの見た目
	void ApplyRankStyle(BlockStyle& s, int rank)
	{
		if (rank == 1)
		{
			// ゴブリン王: 黒鉄の鎧と兜・赤い目・大きな鉈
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
			// 影のゴブリン: 紫がかった黒い体・光る紫の目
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

	// 猫背で短剣を構える
	BlockPose StancePose() { return MakePose(XMFLOAT3(0.30f, 0.0f, 0.0f), XMFLOAT3(-0.20f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, -0.30f), XMFLOAT3(-0.75f, 0.15f, 0.25f), -0.30f, 0.20f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.08f); }
	BlockPose SwordWindupPose() { return MakePose(XMFLOAT3(-0.05f, 0.50f, 0.0f), XMFLOAT3(0.05f, -0.40f, 0.0f), XMFLOAT3(-0.80f, 0.0f, -0.50f), XMFLOAT3(-2.70f, 0.20f, 0.35f), -0.55f, 0.45f, XMFLOAT3(2.80f, 0.0f, 0.0f), -0.16f); }
	BlockPose SwordStrikePose() { return MakePose(XMFLOAT3(0.55f, -0.35f, 0.0f), XMFLOAT3(-0.40f, 0.30f, 0.0f), XMFLOAT3(0.30f, 0.0f, -0.40f), XMFLOAT3(-1.25f, -0.30f, -0.10f), -0.85f, 0.55f, XMFLOAT3(2.20f, 0.0f, 0.0f), -0.20f, 0.25f); }
	// 投石: 石を握った右腕を後ろへ大きく引く → 振り下ろす
	BlockPose ThrowWindupPose() { return MakePose(XMFLOAT3(-0.20f, 0.45f, 0.0f), XMFLOAT3(0.10f, -0.35f, 0.0f), XMFLOAT3(-1.10f, 0.0f, -0.40f), XMFLOAT3(-2.90f, 0.40f, 0.20f), -0.40f, 0.40f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.06f); }
	BlockPose ThrowReleasePose() { return MakePose(XMFLOAT3(0.50f, -0.30f, 0.0f), XMFLOAT3(-0.30f, 0.20f, 0.0f), XMFLOAT3(0.40f, 0.0f, -0.40f), XMFLOAT3(-0.70f, -0.20f, 0.10f), -0.70f, 0.50f, XMFLOAT3(1.90f, 0.0f, 0.0f), -0.14f, 0.18f); }
	BlockPose StaggerPose() { return MakePose(XMFLOAT3(-0.45f, 0.0f, 0.12f), XMFLOAT3(-0.50f, 0.0f, 0.0f), XMFLOAT3(-0.70f, 0.0f, -0.80f), XMFLOAT3(-1.60f, 0.0f, 0.80f), 0.35f, -0.30f, XMFLOAT3(2.40f, 0.0f, 0.0f), -0.04f); }
	// 焚き火のそばで座る(膝を抱える)
	BlockPose SitPose() { return MakePose(XMFLOAT3(0.20f, 0.0f, 0.0f), XMFLOAT3(0.10f, 0.0f, 0.0f), XMFLOAT3(-0.90f, 0.0f, -0.20f), XMFLOAT3(-0.90f, 0.0f, 0.20f), -1.45f, -1.45f, XMFLOAT3(2.6f, 0.0f, 0.0f), -0.42f, -0.10f); }
	// きょろきょろ見回す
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

void Goblin::SetPatrol(float distance)
{
	m_Patrol = true;
	m_Sitting = false;
	m_PatrolB = m_Home + Vector3(sinf(m_Yaw) * distance, 0.0f, cosf(m_Yaw) * distance);
	m_PatrolLeg = 0;
	m_WanderTarget = m_Home;
	m_WanderTimer = RandomRange(0.5f, 2.0f);
}

void Goblin::SetAmbush()
{
	m_Hidden = true;
	m_Sitting = false;
	m_Pose = StancePose();
	ChangeState(State::Idle);
}

void Goblin::UpdateHidden()
{
	// 茂みの中で待つ。気づかれずに近づくのはむずかしい(どの向きからでも同じ距離で飛び出す)
	const float kAmbushRange = 5.2f;
	Player* player = Manager::GetGameObject<Player>();
	if (!player || player->IsDead() || player->IsTownMode()) return;
	Vector3 to = player->GetPosition() - m_Position;
	to.y = 0.0f;
	float d = to.length();
	if (d >= kAmbushRange) return;
	m_Hidden = false;
	Vector3 dir = (d > 0.001f) ? to * (1.0f / d) : Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	float jump = (d - 1.2f < 2.2f) ? d - 1.2f : 2.2f;
	if (jump < 0.0f) jump = 0.0f;
	m_LeapFrom = m_Position;
	m_LeapTo = m_Position + dir * jump;
	m_LeapTime = 0.0f;
	m_Yaw = atan2f(dir.x, dir.z);
	ChangeState(State::Alert);
	m_MarkTimer = 1.1f;
	m_AttackCooldown = RandomRange(0.3f, 0.7f);
	BattleSound::PlayGlobal(BattleSe::Roar, RandomRange(2.2f, 2.4f), 0.4f);
	AlertNear(m_Position, kCallRadius);
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		// 葉っぱが散る
		effects->SpawnColoredDebris(m_Position + Vector3(0.0f, 0.7f, 0.0f), 16, 0.9f, XMFLOAT4(0.30f, 0.50f, 0.20f, 1.0f), XMFLOAT3(0.0f, 0.0f, 0.0f), 0.6f);
		effects->SpawnDust(m_Position, 5, 0.5f);
	}
}

void Goblin::SetRank(int rank)
{
	m_Rank = rank;
	if (rank == 1)
	{
		// ゴブリン王: 大きく、とても打たれ強い。一撃も重い
		m_MaxHp = 950.0f;
		m_Damage = 72.0f;
		m_DrawScale = kScale * 1.45f;
	}
	else if (rank == 2)
	{
		// 影のゴブリン: ふつうのゴブリンの倍以上の体力と、重い一撃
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
	// 同時に攻撃してくるのは2体まで(囲まれても見てから避けられるように)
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
	if (m_Hidden) return;   // 待ち伏せ中は仲間の声では出てこない(近づかれたら飛び出す)
	ChangeState(State::Alert);
	m_Sitting = false;
	m_MarkTimer = 1.1f;
	m_AttackCooldown = RandomRange(0.5f, 1.4f);
	if (shout)
	{
		BattleSound::PlayGlobal(BattleSe::Roar, RandomRange(2.0f, 2.3f), 0.35f); // 甲高い叫び声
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
	float dt = GameTime::EnemyDt(); // ジャスト回避のスロー中は敵だけゆっくり
	UpdateStones(dt);
	if (m_State == State::Dead)
	{
		if (m_Stones.empty()) SetDestroy(true);
		return;
	}

	if (m_Hidden)
	{
		UpdateHidden();
		if (m_Hidden) return;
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
		// 持ち場から離れすぎた・町へ逃げ込まれた → あきらめて戻る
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

	// 茂みから飛び出す(山なりに跳ぶ)
	m_LeapY = 0.0f;
	if (m_LeapTime >= 0.0f)
	{
		m_LeapTime += dt;
		float t = Saturate(m_LeapTime / 0.45f);
		m_Position = m_LeapFrom + (m_LeapTo - m_LeapFrom) * t;
		m_LeapY = sinf(t * XM_PI) * 1.1f;
		if (t >= 1.0f)
		{
			m_LeapTime = -1.0f;
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnDust(m_Position, 6, 0.5f);
		}
	}

	// 吹き飛び・押し合い・建物や木の当たり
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
		// 斬りかかる前に刃と目が光る(見てから避ける合図)
		float glow = SmoothStep01(m_StateTime / kSwordWindup);
		style.bladeEdgeEmission = XMFLOAT3(0.9f * glow + 0.05f, 0.75f * glow + 0.05f, 0.35f * glow + 0.05f);
		style.eyeEmission = XMFLOAT3(0.55f + 0.9f * glow, 0.42f + 0.4f * glow, 0.05f);
	}
	m_Model.SetStyle(style);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_LeapY, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Goblin::UpdateCalm(float dt)
{
	Player* player = Manager::GetGameObject<Player>();
	if (player && !player->IsDead() && !player->IsTownMode())
	{
		// 気づく: 前方は遠くまで、後ろは近くだけ
		Vector3 to = player->GetPosition() - m_Position;
		to.y = 0.0f;
		float d = to.length();
		float facing = (d > 0.001f) ? (to.x * sinf(m_Yaw) + to.z * cosf(m_Yaw)) / d : 1.0f;
		float range = (facing > 0.2f) ? kNoticeFront : kNoticeBack;
		if (m_Sitting) range *= 0.8f; // 休んでいる間は少し鈍い
		if (d < range)
		{
			Notice(true);
			return;
		}
	}

	if (m_Sitting) return;

	// うろつく: 持ち場の周りの点へ歩いて、しばらく見回す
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
	if (m_WanderTimer <= 0.0f && m_Patrol)
	{
		// 見回り: 持ち場と先の点を行き来する(着いたら少し見回してから折り返す)
		m_PatrolLeg ^= 1;
		m_WanderTarget = m_PatrolLeg ? m_PatrolB : m_Home;
		Vector3 leg = m_WanderTarget - m_Position;
		leg.y = 0.0f;
		m_WanderTimer = leg.length() / kWalkSpeed + RandomRange(1.5f, 3.0f);
		ChangeState(State::Wander);
		return;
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
			// 順番待ち: 少し離れて横へ回る
			float gap = dist - 2.6f;
			Vector3 move = side + dir * Clamp(gap, -1.0f, 1.0f);
			MoveToward(m_Position + move, kWalkSpeed * 1.3f, dt);
		}
	}
	else
	{
		// 投石兵: 間合いを保つ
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
			// 石を山なりに投げる(相手の少し先を狙う)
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

	// 当たり判定: 前方の扇形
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
	// 持ち場へ戻りながら体力を戻す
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
		// 戻る途中でも、また近くに来たら気づく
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
	// ゴブリン同士・プレイヤーと重ならない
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
	// 壊せる木箱・樽
	Breakable::PushOut(m_Position, kRadius);
	// 建物・木・岩の当たり(プレイヤーと同じ箱)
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
			p.head.x += sinf(m_Time * 0.7f) * 0.10f; // うとうと
			p.bodyY += breath * 0.01f;
			return p;
		}
		return LookPose(m_Time);
	case State::Alert:
	{
		// びくっと跳ねて身構える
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
		AlertNear(m_Position, kCallRadius); // 不意打ちされたら仲間が駆けつける
	}

	if (m_Hp <= 0.0f)
	{
		m_Hp = 0.0f;
		Die();
		return true;
	}

	if (m_Rank == 1)
	{
		// ゴブリン王: 重い一撃でしかよろけない(攻撃中は止まらない)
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

	// 報酬: ルーン(青い光がプレイヤーへ吸い込まれる)。まれに回復薬
	int runes = (m_Type == Type::Thrower) ? 6 + rand() % 5 : 8 + rand() % 7;
	if (m_Rank == 1) runes = 400;
	else if (m_Rank == 2) runes = 25 + rand() % 16;
	if (m_Rank == 1 && !Progress::IsLooted(Progress::FlagShardElite))
	{
		// ゴブリン王を倒した: 封印の欠片(裏ボスの解放条件のひとつ)
		Progress::MarkLooted(Progress::FlagShardElite);
		char note[64];
		sprintf_s(note, "封印の欠片を手に入れた(%d/3)", Progress::GetShardCount());
		TownUI::PushItemNotice(note);
		if (effects) effects->SpawnColoredFlash(chest, 2.4f, XMFLOAT3(0.75f, 0.45f, 1.0f), 0.6f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.2f, 0.6f);
	}
	Progress::AddRunes(runes);
	char text[64];
	sprintf_s(text, "ルーン +%d", runes);
	TownUI::PushItemNotice(text);
	Player* player = Manager::GetGameObject<Player>();
	if (effects && player) effects->SpawnStream(chest, player->GetPosition() + Vector3(0.0f, 1.1f, 0.0f), 8, SparkStyle::Parry, 0.5f);
	if ((rand() % 100) < (m_Rank == 0 ? 10 : 35) && Progress::GetItemCount(Progress::Potion) < Progress::kMaxItems)
	{
		Progress::AddItem(Progress::Potion, 1);
		TownUI::PushItemNotice("回復薬 ×1");
	}

	// 素材: ゴブリンの牙(ふつう 30% / ゴブリン王は3本 / 影は 50%)。影は星屑の結晶も(30%)
	auto give = [&](int mat, int count)
	{
		Progress::AddMaterial(mat, count);
		char m[64];
		sprintf_s(m, "%s ×%d", Progress::GetMaterialInfo(mat).name, count);
		TownUI::PushItemNotice(m);
	};
	if (m_Rank == 1) give(Progress::MatFang, 3);
	else if (m_Rank == 2)
	{
		if (rand() % 100 < 50) give(Progress::MatFang, 1);
		if (rand() % 100 < 30) give(Progress::MatStardust, 1);
	}
	else if (rand() % 100 < 30) give(Progress::MatFang, 1);

	// 依頼所の依頼(討伐の数・ゴブリン王)
	Quest::OnGoblinKilled(m_Rank);
}

void Goblin::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	// 小さい敵なので、剣が当たる範囲を見た目より大きめに取る(頭の上を通る横振りや、細い刃でも当たるように)
	float k = m_DrawScale / kScale;   // ゴブリン王は大きい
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
	const float w = (m_Rank == 1) ? 1.6f : 0.8f;   // ゴブリン王は長いゲージ
	BlockMesh::DrawBox(c, XMFLOAT3(w + 0.06f, 0.11f, 0.03f), yaw, XMFLOAT4(0.05f, 0.05f, 0.05f, 1.0f), XMFLOAT3(0.02f, 0.02f, 0.02f));
	// 赤いゲージ(左から減る): 向きに合わせて左端をそろえる
	float fill = w * rate;
	float off = (w - fill) * 0.5f;
	XMFLOAT3 fc(c.x - cosf(yaw) * off, c.y, c.z + sinf(yaw) * off);
	BlockMesh::DrawBox(XMFLOAT3(fc.x + sinf(yaw) * 0.025f, fc.y, fc.z + cosf(yaw) * 0.025f), XMFLOAT3(fill, 0.07f, 0.03f), yaw,
		XMFLOAT4(0.8f, 0.15f, 0.1f, 1.0f), XMFLOAT3(0.6f, 0.08f, 0.05f));
}

void Goblin::Draw()
{
	BlockMesh::Begin();
	// 飛んでいる石
	for (const Stone& s : m_Stones)
	{
		XMMATRIX world = XMMatrixScaling(0.22f, 0.2f, 0.22f) * XMMatrixRotationRollPitchYaw(s.spin, s.spin * 0.7f, 0.0f)
			* XMMatrixTranslation(s.position.x, s.position.y, s.position.z);
		BlockMesh::Draw(world, XMFLOAT4(0.42f, 0.40f, 0.38f, 1.0f));
	}
	if (m_State == State::Dead || m_Hidden) return;

	XMFLOAT3 flash(0.0f, 0.0f, 0.0f);
	if (m_FlashTimer > 0.0f)
	{
		float k = Saturate(m_FlashTimer / 0.08f) * 0.9f;
		flash = XMFLOAT3(k, k, k);
	}
	m_Model.Draw(flash, m_Type == Type::Swordsman);

	// 投石兵: 振りかぶっている間は手に石を持つ
	if (m_Type == Type::Thrower && m_State == State::Windup)
	{
		XMFLOAT3 hand = m_Model.GetBladeBase();
		BlockMesh::DrawBox(hand, XMFLOAT3(0.2f, 0.18f, 0.2f), m_Time, XMFLOAT4(0.42f, 0.40f, 0.38f, 1.0f));
	}

	// 見つけた!(頭の上に赤い「!」)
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
