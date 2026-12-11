// minion.h
// BLOCK BREAKER: フェーズ2でボスが呼び出す雑魚敵「虚無の兵」。
//  - 紫の渦から地面をすり抜けて現れる小さなブロック兵(短剣持ち)
//  - プレイヤーの周りを回りながら、順番に1体ずつ飛びかかってくる(同時攻撃は1体まで)
//  - 攻撃前に目と刃が光る → 踏み込み斬り(回避・ガード・パリィ可能。パリィすると大きく崩れる)
//  - 生きている間はボスへ緑の光の糸を伸ばし、ボスの体力の再生を早める(先に倒す意味を作る)
//  - 体力が少ないので、コンボ2～3発で倒せる。倒すと紫の破片になって砕け散る
// DREADBLADE: エリアの通常敵にも使う(色違い)
//  - 亡霊兵(エリア1: 崩れた闘技場)  灰色の骨と錆びた鎧・青白い目。弱め
//  - 鍛冶場の兵(エリア2: 古代鍛冶場) 黒鉄の鎧・橙に光る目と刃。少し強い
//  ※ ボスへの「再生の糸」はラスボスのフェーズ2の時だけ
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "combat.h"

class Minion : public GameObject
{
public:
	enum class State
	{
		Spawn,    // 渦から現れる(無敵)
		Chase,    // 間合いを取りながらプレイヤーを囲む
		Windup,   // 飛びかかる前の溜め(刃が光る)
		Strike,   // 踏み込み斬り
		Recover,  // 攻撃後の隙
		Stagger,  // 被弾・パリィでよろける
		Dead,
	};

	static constexpr float kScale = 0.85f;
	static constexpr float kRadius = 0.42f;

private:
	BlockCharacter m_Model;
	BlockPose m_Pose;

	State m_State = State::Spawn;
	float m_StateTime = 0.0f;
	float m_Time = 0.0f;
	float m_Yaw = 0.0f;
	Vector3 m_Knockback{ 0, 0, 0 };
	float m_WalkPhase = 0.0f;
	float m_MoveBlend = 0.0f;
	float m_SpawnDepth = 1.9f;  // 地面の下からせり上がる深さ

	int m_Variant = 0;           // 0=虚無の兵 1=亡霊兵 2=鍛冶場の兵
	float m_Damage = 45.0f;
	float m_Hp = 150.0f;
	float m_MaxHp = 150.0f;
	float m_FlashTimer = 0.0f;
	float m_StaggerDuration = 0.4f;
	int m_LastHitId = -1;

	float m_AttackCooldown = 1.5f;
	float m_OrbitDir = 1.0f;
	float m_OrbitDistance = 3.6f;
	bool m_GlintDone = false;
	bool m_SwingDone = false;
	bool m_StrikeDone = false;
	int m_HitId = 0;
	float m_TetherTimer = 0.0f;
	float m_HpBarTimer = 0.0f;  // 攻撃を受けてからしばらくHPバーを見せる

	static int s_NextHitId;

	void ChangeState(State state);
	void UpdateChase(float dt);
	void UpdateWindup(float dt);
	void UpdateStrike(float dt);
	void Separate();
	void FacePlayer(float dt, float speed);
	bool AnotherIsAttacking() const;
	BlockPose BuildPose() const;
	void Die(bool quiet);

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetYaw(float yaw) { m_Yaw = yaw; }
	void SetVariant(int variant);

	// プレイヤーの攻撃を受ける。受け付けたらtrue(同じ攻撃IDは1回だけ)
	bool TakeHit(const HitInfo& hit);

	bool IsAlive() const { return m_State != State::Dead; }
	bool CanBeHit() const { return m_State != State::Dead && !(m_State == State::Spawn && m_StateTime < 0.5f); }
	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;
	XMFLOAT3 GetChestPosition() const { return m_Model.GetChestPosition(); }
	XMFLOAT3 GetHeadPosition() const { return m_Model.GetHeadPosition(); }
	float GetHp() const { return m_Hp; }
	float GetMaxHp() const { return m_MaxHp; }
	float GetHpBarAlpha() const;

	// ---- まとめて扱うための関数 ----
	static Minion* Spawn(const Vector3& position, float yaw, int variant = 0);
	static int CountAlive();
	static void KillAll(bool quiet);
	// center から radius 以内の雑魚に一撃(必殺技のとどめなど)
	static int DamageInRadius(const Vector3& center, float radius, float damage, int hitId);
};
