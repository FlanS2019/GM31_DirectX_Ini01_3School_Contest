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
//  - 強化(調整): HP・攻撃力アップ、攻撃の間隔を短く・斬りから次の技へつなぐ、
//      スーパーアーマー強化(連撃ではひるまない)、新技「回り込み斬り」「跳躍叩きつけ」
//  - フェーズ2: 咆哮で宇宙へ転移(Arena)、雑魚敵「虚無の兵」を召喚、体力が少しずつ再生する
//      (雑魚が生きている間は再生が速くなる)
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "combat.h"

class Boss : public GameObject
{
public:
	// DREADBLADE: 同じボスの仕組みで、見た目・強さ・技の違う3体を作る
	enum class Variant
	{
		Final = 0,    // 黒鉄の騎士(ラスボス): フェーズ2・宇宙転移・召喚・再生あり
		Gatekeeper,   // 守門兵(中ボス1): 大盾と大剣。大振りで分かりやすく、攻撃後の隙が長い
		Executioner,  // 双刃の執行者(中ボス2): 二刀流。素早い接近と連続攻撃
		Phantom,      // 虚無の剣聖(裏ボス): 細身の長剣。瞬間移動・幻影連斬・次元斬・虚無の環
	};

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
		StepSlash,  // 回り込み斬り: 横へ素早く踏み込んでから薙ぎ払う
		JumpSlam,   // 跳躍叩きつけ: 跳び上がってプレイヤーの近くへ叩きつける(着地点に予告リング)
		Summon,     // 召喚(フェーズ2): 剣を掲げて虚無の兵を呼び出す
		Judgment,   // 黒鉄の断罪(最終フェーズ・ラスボス専用の必殺技): 宙に浮き、黒い剣を次々とプレイヤーへ落とし、最後に叩きつけて衝撃波
		PhantomClones, // 幻影連斬(裏ボス): 分身を3体呼び、予告の線に沿って次々に駆け抜けさせる
		DimensionCut,  // 次元斬(裏ボス): プレイヤーの足元を通る光の線が走り、少し遅れて空間ごと斬る(2回)
		VoidRing,      // 虚無の環(裏ボス・後半): 中央へ跳び、外から縮んでくる環を2つ(隙間を抜ける)→ 外へ広がる衝撃波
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

	float m_Hp = 3400.0f;
	float m_MaxHp = 3400.0f;
	float m_Break = 130.0f;
	float m_MaxBreak = 130.0f;
	float m_BreakRegenDelay = 0.0f;

	float m_FlashTimer = 0.0f;   // 被弾フラッシュ(実時間)
	float m_RecoilTimer = 0.0f;  // 軽いのけぞり
	float m_RecoilDuration = 0.2f;
	float m_FlinchDuration = 0.5f;
	int m_LastHitId = -1;

	bool m_TitleMode = false;
	float m_TitleImpact = 0.0f;
	Variant m_Variant = Variant::Final;

	// オープニング(OP)の演技。OPの監督(OpeningDirector)が段階と経過時間を指定する
	bool m_OpMode = false;
	int m_OpPose = 0;
	float m_OpTime = 0.0f;
	float m_DrawScale = kScale;   // タイトル画面では大きく見せる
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

	// 強化: つなぎ技・新技
	bool m_ChainChecked = false;     // 斬りの後に次の技へつなぐか、もう判定したか
	float m_StepDir = 1.0f;          // 回り込む向き
	float m_AfterImageTimer = 0.0f;
	Vector3 m_JumpFrom{ 0, 0, 0 };
	Vector3 m_JumpTo{ 0, 0, 0 };
	float m_JumpY = 0.0f;            // 跳躍中の高さ(見た目と当たり判定)
	bool m_JumpStarted = false;
	bool m_SummonDone = false;
	float m_SummonCooldown = 6.0f;
	float m_FlinchImmune = 0.0f;     // ひるんだ後しばらくはひるまない(スーパーアーマー)

	// フェーズ2の再生
	float m_RegenAccum = 0.0f;       // 「+123」と表示するためにためておく回復量
	float m_RegenNumberTimer = 0.0f;
	float m_RegenFxTimer = 0.0f;
	bool m_ShiftSummonDone = false;

	// 最終フェーズ(HP25%以下・ラスボスだけ): 黒鉄の断罪を使い、攻撃がさらに速くなる。曲も変わる
	static const int kJudgeStrikes = 6;
	bool m_Phase3 = false;
	float m_JudgeCooldown = 0.0f;
	int m_JudgeHitBase = 0;
	Vector3 m_JudgeTarget[kJudgeStrikes];
	bool m_JudgeMarked[kJudgeStrikes] = {};
	bool m_JudgeDone[kJudgeStrikes] = {};
	bool m_JudgeSlamDone = false;

	// 裏ボス「虚無の剣聖」専用の技
	static const int kCloneCount = 3;
	static const int kCutCount = 5;     // 1回目に3本、2回目に2本
	float m_SpecialCooldown = 4.0f;
	int m_SpecialNext = 0;
	int m_SpecialHitBase = 0;
	Vector3 m_CloneStart[kCloneCount];
	Vector3 m_CloneDir[kCloneCount];
	bool m_CloneMarked[kCloneCount] = {};
	bool m_CloneHit[kCloneCount] = {};
	bool m_CloneDashSound[kCloneCount] = {};
	Vector3 m_CutCenter[kCutCount];
	float m_CutYaw[kCutCount] = {};
	bool m_CutMarked[kCutCount] = {};
	bool m_CutDone[kCutCount] = {};
	Vector3 m_VoidCenter{ 0, 0, 0 };
	float m_VoidGap[2][3] = {};
	bool m_VoidStarted[2] = {};
	bool m_VoidHit[2] = {};
	bool m_VoidBlinkDone = false;
	bool m_VoidBurstDone = false;
	BlockCharacter m_Clone;          // 幻影(分身)を描く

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
	void SummonMinions(int count);
	void UpdateRegen(float dt);
	void EnterPhase3();
	void UpdateJudgment(float t);
	void DrawJudgment() const;
	void UpdatePhantomSpecial(float t);
	void DrawPhantomFx();
	void PhantomBlink();
	static bool IsPhantomSpecial(AttackKind kind) { return kind == AttackKind::PhantomClones || kind == AttackKind::DimensionCut || kind == AttackKind::VoidRing; }
	float DistanceToPlayer() const;
	BlockPose BuildPose() const;
	BlockPose BuildAttackPose() const;
	BlockPose BuildOpeningPose() const;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetTitleMode(bool title) { m_TitleMode = title; }
	// タイトル画面の覚醒演出: 必殺技を受けて光り、のけぞる(k: 1→0 へ減衰させながら毎フレーム渡す)
	void SetTitleImpact(float k) { m_TitleImpact = k; }
	void SetDrawScale(float scale) { m_DrawScale = scale; }
	// 個体を決める(HP・大きさ・見た目・技)。Init()の直後に呼ぶ
	void SetVariant(Variant variant);
	Variant GetVariant() const { return m_Variant; }
	bool IsMidBoss() const { return m_Variant != Variant::Final; }
	// 空から落ちてくる登場演出(高さを与えると、そこから地面へ落ちる)
	void DropFrom(float height) { m_JumpY = height; }

	// ---- オープニング用 ----
	enum class OpeningPose
	{
		Dormant = 0, // 剣を突き立て、うなだれて眠っている(目は消えている)
		Awaken,      // 目に火がともり、顔を上げる
		Rise,        // 剣を地面から引き抜いて構える
		Roar,        // 天を仰いで咆哮
		Leap,        // 跳び上がって剣を振りかぶる
		Slam,        // 振り下ろす(主人公の剣と激突)
	};
	void SetOpeningMode(bool op) { m_OpMode = op; m_TitleMode = op; }
	bool IsOpeningMode() const { return m_OpMode; }
	void SetOpeningPose(OpeningPose pose, float time) { m_OpPose = (int)pose; m_OpTime = time; }
	void SetOpeningHeight(float y) { m_JumpY = y; }
	XMFLOAT3 GetHeadPosition() const { return m_Model.GetHeadPosition(); }
	XMFLOAT3 GetBladeTip() const { return m_Model.GetBladeTip(); }
	void DrawProjectedShadow(const XMMATRIX& shadow, const XMFLOAT4& color) const { m_Model.DrawShadow(shadow, color); }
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
	bool IsPhase3() const { return m_Phase3; }
	bool IsPhaseShifting() const { return m_State == State::PhaseShift; }
	void SetFrozen(bool frozen) { m_Frozen = frozen; }
	// 外から押す(プレイヤーの緊急回避の衝撃波)。攻撃は止めない
	void AddKnockback(const Vector3& push) { if (m_State != State::Dead) m_Knockback += push; }

	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;
	float GetRadius() const { return kRadius * m_DrawScale / kScale; }
	XMFLOAT3 GetChestPosition() const { return m_Model.GetChestPosition(); }

	float GetHp() const { return m_Hp; }
	float GetMaxHp() const { return m_MaxHp; }
	float GetBreak() const { return m_Break; }
	float GetMaxBreak() const { return m_MaxBreak; }
	const char* GetName() const;

	float GetJumpHeight() const { return m_JumpY; }
	// フェーズ2の再生中か(体勢崩し・移行演出・撃破中は止まる)
	bool IsRegenerating() const { return m_Phase2 && m_Variant == Variant::Final && m_State != State::Dead && m_State != State::Break && m_State != State::PhaseShift; }
	float GetRegenRate() const;   // 1秒あたりの回復量

private:
	float AttackSpeed() const;
	float MoveSpeedScale() const;
	float CooldownScale() const;
	float DamageScale() const;
public:
};
