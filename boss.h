// boss.h
// BLOCK BREAKER: ボス「黒鉄の騎士」(仕様書14～16章)。
//  - HP・体勢崩しゲージ(仕様書16章)・被弾フラッシュ・ひるみ・吹き飛び
//  - 体勢崩し(膝をつく)・パリィされて体勢を崩す・撃破(倒れる)
//  - STEP07: AI(仕様書14.1)と攻撃(仕様書14.2)
//      通常斬り(横) / 振り下ろし(大ダメージ・衝撃波) / 連続攻撃(3連撃) / 突進(離れている時)
//    攻撃準備(振りかぶり)→攻撃→攻撃後硬直→プレイヤー認識…の繰り返し
//  - STEP08: HP50%以下でフェーズ2(仕様書15章)
//      後退 → 画面が暗くなる → 咆哮・カメラ振動 → 体に赤いオーラ・攻撃速度上昇・技が増える
//      追加技: 怒り攻撃(高速5連撃) / 大技(地面を叩いて3重の衝撃波を広げる)
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "combat.h"

class Boss : public GameObject
{
public:
	enum class State
	{
		Intro,         // 剣を地面に突き立てて待つ(戦闘開始演出・タイトル画面)
		Idle,          // 構えてプレイヤーを見る(次の行動までの間合い取り)
		Approach,      // 近づく
		Attack,        // 攻撃中(振りかぶり～攻撃後硬直まで)
		Flinch,        // 強い攻撃でひるむ
		ParryStagger,  // パリィされて体勢を崩す(反撃チャンス)
		PhaseShift,    // フェーズ2への移行演出(無敵)
		Break,         // 体勢崩し(膝をつく)
		Dead,          // 撃破
	};

	enum class AttackKind
	{
		Slash = 0,  // 通常斬り
		Overhead,   // 振り下ろし
		Combo,      // 連続攻撃
		Charge,     // 突進
		Rage,       // 怒り攻撃(フェーズ2): 高速の5連撃
		Wide,       // 大技(フェーズ2): 広範囲の衝撃波を3回
		Count
	};

	static constexpr float kScale = 1.75f;
	static constexpr float kRadius = 1.0f;

private:
	BlockCharacter m_Model;
	BlockPose m_Pose;

	State m_State = State::Intro;
	float m_StateTime = 0.0f;
	float m_Time = 0.0f;
	float m_Yaw = XM_PI;
	Vector3 m_Knockback{ 0, 0, 0 };
	float m_WalkPhase = 0.0f;
	float m_MoveBlend = 0.0f;

	float m_Hp = 2600.0f;
	float m_MaxHp = 2600.0f;
	float m_Break = 100.0f;
	float m_MaxBreak = 100.0f;
	float m_BreakRegenDelay = 0.0f;

	float m_FlashTimer = 0.0f;   // 被弾フラッシュ(実時間)
	float m_RecoilTimer = 0.0f;  // 軽いのけぞり
	float m_RecoilDuration = 0.2f;
	float m_FlinchDuration = 0.5f;
	int m_LastHitId = -1;

	bool m_TitleMode = false;
	bool m_IntroReleased = false;

	// ---- AI・攻撃(STEP07) ----
	float m_ActionCooldown = 1.0f;     // 次の行動までの待ち時間
	float m_StrafeDir = 1.0f;          // 間合いを取る時に横へ歩く向き
	AttackKind m_AttackKind = AttackKind::Slash;
	AttackKind m_LastAttack = AttackKind::Count;
	int m_RepeatCount = 0;
	float m_AttackTime = 0.0f;
	int m_HitIdBase = 0;
	static const int kMaxWindows = 5;
	bool m_WindowDone[kMaxWindows] = {};
	bool m_WindowSoundDone[kMaxWindows] = {};
	bool m_GlintDone = false;
	bool m_ImpactDone = false;
	Vector3 m_PrevBladeBase{ 0, 0, 0 };
	Vector3 m_PrevBladeTip{ 0, 0, 0 };
	bool m_HasPrevBlade = false;

	// 突進
	Vector3 m_ChargeDir{ 0, 0, 1 };
	Vector3 m_ChargeStart{ 0, 0, 0 };
	float m_ChargeDistance = 0.0f;
	bool m_Dashing = false;
	float m_DashEndTime = -1.0f;
	float m_DustTimer = 0.0f;

	// フェーズ2(STEP08)
	bool m_Phase2 = false;
	bool m_ShiftDarkDone = false;
	bool m_ShiftRoarDone = false;
	float m_ShiftShakeTimer = 0.0f;
	float m_EmberTimer = 0.0f;

	// 大技の衝撃波(一定速度で広がるリング)
	static const int kRingCount = 3;
	Vector3 m_RingCenter{ 0, 0, 0 };
	float m_RingSpawnTime[kRingCount] = { -1.0f, -1.0f, -1.0f }; // GameTime::Total()基準。負数=未発生
	bool m_RingSpawned[kRingCount] = {};
	bool m_RingHitDone[kRingCount] = {};
	int m_RingHitIdBase = 0;

	// 必殺技の間は時間を止める(STEP09)
	bool m_Frozen = false;

	static int s_NextHitId;

	void ChangeState(State state);
	void UpdateAI(float dt);
	void StartAttack(AttackKind kind);
	void UpdateAttack(float dt);
	void UpdateAttackAfterPose();
	void CheckAttackHit(int windowIndex, float damage, float knockback, bool heavy);
	void HandleHitResult(HitResult result);
	void DoImpact();
	void FacePlayer(float dt, float turnSpeed);
	void StartPhaseShift();
	void UpdatePhaseShift(float dt);
	void SpawnRing(int index);
	void UpdateRings();
	float DistanceToPlayer() const;
	BlockPose BuildPose() const;
	BlockPose BuildAttackPose() const;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetTitleMode(bool title) { m_TitleMode = title; }
	void SetYaw(float yaw) { m_Yaw = yaw; }

	// 戦闘開始演出が終わったら呼ぶ(Intro→Idle)
	void ReleaseIntro() { m_IntroReleased = true; }

	// 攻撃を受ける。受け付けたらtrue(同じ攻撃IDは1回だけ)
	bool TakeHit(const HitInfo& hit);

	bool CanBeHit() const { return m_State != State::Dead && m_State != State::PhaseShift && !m_TitleMode; }
	bool IsDead() const { return m_State == State::Dead; }
	bool IsBroken() const { return m_State == State::Break; }
	bool IsStaggered() const { return m_State == State::ParryStagger; }
	bool IsAttacking() const { return m_State == State::Attack; }
	State GetState() const { return m_State; }
	bool IsPhase2() const { return m_Phase2; }
	bool IsPhaseShifting() const { return m_State == State::PhaseShift; }
	void SetFrozen(bool frozen) { m_Frozen = frozen; }

	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;
	float GetRadius() const { return kRadius; }
	XMFLOAT3 GetChestPosition() const { return m_Model.GetChestPosition(); }

	float GetHp() const { return m_Hp; }
	float GetMaxHp() const { return m_MaxHp; }
	float GetBreak() const { return m_Break; }
	float GetMaxBreak() const { return m_MaxBreak; }
	const char* GetName() const { return m_Phase2 ? "黒鉄の騎士 -狂化-" : "黒鉄の騎士"; }
};
