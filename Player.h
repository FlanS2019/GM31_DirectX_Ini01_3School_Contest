// Player.h
// BLOCK BREAKER: プレイヤー(仕様書4章・5章・6章・7章・8章)。
// STEP01: WASD移動(カメラ基準)・敵方向への向き補正
// STEP02: 通常攻撃・攻撃判定・ダメージ処理
// STEP03: 3段コンボ(入力受付・コンボ管理)+ 右クリック強攻撃
// STEP04: ヒット演出(火花・斬撃・衝撃波・ヒットストップ・カメラ振動・SE)の呼び出し
// STEP05: 回避(Space)。移動方向へステップ、無敵時間、残像、連続使用の制限
// STEP06: ガード(Shift長押し)・ジャストパリィ(押した直後に攻撃を受ける)・反撃チャンス
// STEP07: ボスの攻撃を受ける処理(被弾・吹き飛び・敗北)
// STEP09: 武器スキル(Q・クールタイム制)と必殺技(R・ゲージ制、仕様書10章の演出構成)
// 追加: フェーズ2の雑魚敵(虚無の兵)にも攻撃が当たる。近くの敵へ自動で向き直る
// 追加: 緊急回避(のけぞり・吹き飛び中にSpace。衝撃波を出して抜け出す・クールタイム制)
//       ジャスト回避(攻撃をギリギリで避けると敵だけスローになり、その間の攻撃にボーナス)
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "combat.h"
#include <vector>

class Minion;

class Player : public GameObject
{
public:
	enum class State
	{
		Move,
		Attack,
		Dodge,      // 回避中
		Guard,      // ガード中
		Hit,        // 被弾ののけぞり
		Knockdown,  // 吹き飛び→起き上がり
		Dead,       // 敗北
		Ultimate,   // 必殺技の演出中(無敵)
		Escape,     // 緊急回避(被弾中から抜け出す。無敵)
	};

	// 町の建物などの当たり(XZ平面の箱)。町ではアリーナの見えない壁の代わりにこれを使う
	struct Collider { float minX, minZ, maxX, maxZ; };

	static constexpr float kRadius = 0.45f;
	static constexpr float kMoveSpeed = 6.5f;
	static constexpr int kMaxDodgeCharges = 2;
	static constexpr float kSkillCooldown = 8.0f;
	static constexpr float kUltMax = 100.0f;
	static constexpr float kEscapeCooldown = 15.0f;  // 緊急回避の再使用までの時間
	static constexpr float kWitchDuration = 2.6f;    // ジャスト回避のスローの長さ(実時間)

private:
	BlockCharacter m_Model;
	BlockPose m_Pose;          // 実際に表示しているポーズ(目標ポーズへなめらかに追従)

	State m_State = State::Move;
	float m_Yaw = 0.0f;
	Vector3 m_Velocity{ 0, 0, 0 };
	Vector3 m_Push{ 0, 0, 0 };   // 吹き飛び・ガードで押される速度(だんだん弱まる)

	// 移動アニメーション
	float m_MoveBlend = 0.0f;  // 0=待機, 1=走り
	float m_WalkPhase = 0.0f;
	float m_IdleTime = 0.0f;
	int m_LastStep = 0;        // 足音(砂ぼこり)を出したステップ番号

	// 攻撃
	AttackType m_Attack = AttackType::Combo1;
	float m_AttackTime = 0.0f;
	float m_AttackTargetYaw = 0.0f;
	bool m_ComboQueued = false;
	bool m_HeavyQueued = false;
	int m_AttackHitId = 0;
	bool m_HitThisAttack = false;
	bool m_ImpactDone = false;
	bool m_SwingSoundDone = false;
	bool m_GlintDone = false;
	Vector3 m_PrevBladeBase{ 0, 0, 0 };
	Vector3 m_PrevBladeTip{ 0, 0, 0 };
	bool m_HasPrevBlade = false;

	// 回避(STEP05)
	float m_DodgeTime = 0.0f;
	Vector3 m_DodgeDir{ 0, 0, 1 };
	float m_DodgeCharges = (float)kMaxDodgeCharges;
	float m_AfterImageTimer = 0.0f;

	// ガード・パリィ(STEP06)
	float m_GuardTime = 0.0f;      // ガードを押してからの時間(短いうちに受けるとパリィ)
	float m_CounterTimer = 0.0f;   // パリィ後の反撃チャンス

	// 被弾(STEP07)
	float m_HitTime = 0.0f;
	float m_HitDuration = 0.4f;
	float m_KnockTime = 0.0f;
	float m_DeadTime = 0.0f;
	float m_InvulnTimer = 0.0f;
	int m_LastBossHitId = -1;

	// 武器スキル・必殺技(STEP09)
	float m_SkillCooldown = 0.0f;
	float m_UltGauge = 0.0f;
	bool m_UltReadyNotified = false;
	float m_UltTime = 0.0f;
	int m_UltHitIndex = 0;
	bool m_UltDashStarted = false;
	bool m_UltFinalDone = false;
	bool m_UltReleased = false;
	Vector3 m_UltStart{ 0, 0, 0 };
	Vector3 m_UltTarget{ 0, 0, 0 };
	float m_JumpOffset = 0.0f;   // スキルで跳び上がっている高さ(見た目だけ)
	bool m_InSkill = false;      // このフレームのQ/R入力
	bool m_InUlt = false;
	// 必殺技の種類(Progress::Special)。種類ごとの進み具合
	int m_UltKind = 0;
	int m_UltStep = 0;          // 追い打ち・貫いた剣の数など
	Vector3 m_UltAim{ 0, 0, 0 };  // 砲撃・剣の狙う位置(ボスの足元)

	// 緊急回避
	float m_EscapeCooldown = 0.0f;
	float m_EscapeTime = 0.0f;
	Vector3 m_EscapeDir{ 0, 0, -1 };
	float m_EscapeTilt = 0.0f;       // 倒れかけから起き上がる時の傾き
	Vector3 m_LastHitDir{ 0, 0, 1 }; // 最後に攻撃を受けた向き(攻撃してきた相手→自分)
	bool m_EscapeReadyNotified = true;

	// ジャスト回避(敵だけスロー)
	bool m_WitchActive = false;
	float m_JustCooldown = 0.0f;
	float m_WitchFxTimer = 0.0f;

	// 状態
	bool m_InputEnabled = true;
	bool m_TownMode = false;   // 町: 歩く・回避だけ(攻撃・ガード・技は出ない)。建物の当たりで止まる
	bool m_FieldMode = false;  // 町の外・森・家の中: アリーナの見えない壁ではなく、建物や木の当たりで止まる
	static float (*s_GroundFn)(float x, float z);
	static const std::vector<Collider>* s_Colliders;
	bool m_DemoMode = false;   // タイトル画面の飾り(入力も攻撃もしない)
	bool m_TitleIdle = false;  // タイトル画面の待機モーション(剣を突き立てる→構え直す→肩に担ぐ…)
	bool m_OpMode = false;     // オープニングの演技(OpeningDirectorが段階と時間を指定する)
	int m_OpPose = 0;
	float m_OpTime = 0.0f;
	// タイトル画面の覚醒演出(TitleAwakenがポーズと覚醒度を毎フレーム指定する)
	bool m_ScriptActive = false;
	BlockPose m_ScriptPose;
	float m_ScriptFollow = 14.0f;
	float m_Awaken = 0.0f;
	bool m_Victory = false;
	float m_VictoryTime = 0.0f;
	float m_Hp = 1000.0f;
	float m_MaxHp = 1000.0f;

	// 記録(コンボ数表示・リザルト用)
	int m_ComboCount = 0;
	float m_ComboTimer = 0.0f;
	int m_MaxCombo = 0;
	int m_TotalHits = 0;
	float m_TotalDamage = 0.0f;
	int m_ParryCount = 0;
	int m_DodgeSuccessCount = 0;
	float m_DamageTaken = 0.0f;

	static int s_NextHitId;

	Vector3 ReadMoveInput() const;
	void UpdateMove(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardHeld, bool guardPressed);
	void UpdateAttack(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardPressed);
	void UpdateDodge(float dt, const Vector3& moveInput, bool attackPressed);
	void UpdateGuard(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardHeld);
	void StartAttack(AttackType type, const Vector3& moveInput);
	bool TryStartDodge(const Vector3& moveInput);
	void StartGuard(bool fresh);
	void UpdateAttackAfterPose();
	void TryHit(const AttackData& attack);
	void ApplyHit(const AttackData& attack, const Vector3& hitPoint, float damageScale);
	void ApplyHitMinion(const AttackData& attack, Minion* minion, const Vector3& hitPoint, float damageScale);
	void ApplyHitGoblin(const AttackData& attack, class Goblin* goblin, const Vector3& hitPoint);
	void CountHit(float damage);
	void DoImpact(const AttackData& attack);
	void ResolveBossCollision();
	void FaceBoss(float dt, float speed);
	bool TrySpecialInputs(const Vector3& moveInput);
	bool TryStartUltimate();
	void UpdateUltimate(float dt);
	void UpdateUltCannon(float t, float prev);
	void UpdateUltRuin(float t, float prev);
	void DrawUltFx() const;
	XMFLOAT3 UltEnergyColor() const;
	void ApplyUltHit(float damageMul, bool finalBlow, const Vector3& hitPoint);
	void AddUltGauge(float amount);
	bool TryEmergencyEscape(const Vector3& moveInput);
	void UpdateEscape(float dt, const Vector3& moveInput, bool attackPressed);
	void StartWitchTime(const BossHitInfo& hit);
	void EndWitchTime();

	void OnParry(const BossHitInfo& hit);
	void OnGuard(const BossHitInfo& hit);
	void OnDamaged(const BossHitInfo& hit);

	BlockPose BuildLocomotionPose() const;
	BlockPose BuildAttackPose() const;
	BlockPose BuildVictoryPose() const;
	BlockPose BuildDodgePose() const;
	BlockPose BuildGuardPose() const;
	BlockPose BuildHitPose() const;
	BlockPose BuildUltimatePose() const;
	BlockPose BuildEscapePose() const;
	BlockPose BuildTitleIdlePose() const;
	BlockPose BuildOpeningPose() const;
	float GetKnockdownTilt() const;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetDemoMode(bool demo) { m_DemoMode = demo; }
	void SetTownMode(bool town) { m_TownMode = town; }
	void SetFieldMode(bool field) { m_FieldMode = field; }
	bool IsFieldMode() const { return m_FieldMode; }
	static const std::vector<Collider>* GetColliders() { return s_Colliders; }
	bool IsTownMode() const { return m_TownMode; }
	static void SetColliders(const std::vector<Collider>* colliders) { s_Colliders = colliders; }
	// 地面の高さ(交易都市の高台・石段など)。nullptr なら高さ 0 の平らな地面
	static void SetGroundFunction(float (*fn)(float x, float z)) { s_GroundFn = fn; }
	static float GroundAt(float x, float z) { return s_GroundFn ? s_GroundFn(x, z) : 0.0f; }
	// 回復薬を使う(戦闘中 F キー)。使えたら true
	bool TryUsePotion();
	// 装備中の武器の見た目を style に反映する
	static void ApplyWeaponStyle(BlockStyle& style);
	static void ApplyArmorStyle(BlockStyle& style);   // 装備中の防具の色
	void SetTitleIdle(bool idle) { m_TitleIdle = idle; }

	// ---- オープニング用 ----
	enum class OpeningPose
	{
		Walk = 0,  // 大剣を肩に担いで歩く
		Stand,     // 立ち止まって奥を見る
		Draw,      // 剣を肩から下ろして構える
		Guard,     // 構えたまま
		Run,       // 構えたまま走り出す
		Slash,     // 斬りかかる(ボスの剣と激突)
	};
	void SetOpeningMode(bool op) { m_OpMode = op; if (op) m_DemoMode = true; }
	void SetOpeningPose(OpeningPose pose, float time) { m_OpPose = (int)pose; m_OpTime = time; }
	XMFLOAT3 GetBladeTip() const { return m_Model.GetBladeTip(); }
	XMFLOAT3 GetBladeBase() const { return m_Model.GetBladeBase(); }
	XMFLOAT3 GetHeadPosition() const { return m_Model.GetHeadPosition(); }
	XMFLOAT3 GetBodyPoint(const XMFLOAT3& local) const { return m_Model.GetBodyPoint(local); }
	XMFLOAT3 GetChestPosition() const { return m_Model.GetChestPosition(); }

	// ---- タイトル画面の覚醒演出用 ----
	enum class ActPose
	{
		Planted = 0, // 剣を突き立てて待つ
		Crouch,      // うつむいて力をためる
		Roar,        // 胸を張って両腕を広げる(覚醒の瞬間)
		Raise,       // 大剣を頭上に振りかぶる
		Slash,       // 振り下ろす(t=0..1)
		Finish,      // 振り切った姿勢
	};
	static BlockPose GetActPose(ActPose pose, float t);
	// active=true の間、待機モーションの代わりに pose へ follow の速さで寄せる
	void SetTitleScript(bool active, const BlockPose& pose, float follow) { m_ScriptActive = active; m_ScriptPose = pose; m_ScriptFollow = follow; }
	void SetAwaken(float awaken) { m_Awaken = awaken; }
	float GetAwaken() const { return m_Awaken; }
	void DrawProjectedShadow(const XMMATRIX& shadow, const XMFLOAT4& color) const { m_Model.DrawShadow(shadow, color); }
	void SetInputEnabled(bool enabled) { m_InputEnabled = enabled; }
	// 撃破時に呼ぶ。今の攻撃モーションは最後まで振り切ってから勝利ポーズへ(仕様書19.2)
	void SetVictory() { m_Victory = true; m_VictoryTime = 0.0f; }
	void SetYaw(float yaw) { m_Yaw = yaw; }
	float GetYaw() const { return m_Yaw; }

	// ボスの攻撃を受ける(回避/ガード/パリィ/被弾の判定はここで行う)
	HitResult ReceiveBossAttack(const BossHitInfo& hit);
	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;

	bool IsDead() const { return m_State == State::Dead; }
	bool IsUltimate() const { return m_State == State::Ultimate; }
	void AddPush(const Vector3& push) { m_Push += push; }
	float GetUltGauge() const { return m_UltGauge; }
	bool IsUltReady() const { return m_UltGauge >= kUltMax; }
	float GetSkillReady01() const { return 1.0f - m_SkillCooldown / kSkillCooldown; }
	float GetEscapeReady01() const { return 1.0f - m_EscapeCooldown / kEscapeCooldown; }
	// 今Spaceを押せば緊急回避できるか(画面に案内を出す用)
	bool CanEmergencyEscape() const;
	bool IsWitchTime() const { return m_WitchActive; }
	bool IsKnockedDown() const { return m_State == State::Knockdown; }
	bool IsDodgeInvulnerable() const;
	State GetState() const { return m_State; }

	float GetHp() const { return m_Hp; }
	float GetMaxHp() const { return m_MaxHp; }
	float GetDodgeCharges() const { return m_DodgeCharges; }
	float GetCounterTimer() const { return m_CounterTimer; }

	int GetComboCount() const { return m_ComboCount; }
	float GetComboTimer() const { return m_ComboTimer; }
	int GetMaxCombo() const { return m_MaxCombo; }
	int GetTotalHits() const { return m_TotalHits; }
	float GetTotalDamage() const { return m_TotalDamage; }
	int GetParryCount() const { return m_ParryCount; }
	int GetDodgeSuccessCount() const { return m_DodgeSuccessCount; }
	float GetDamageTaken() const { return m_DamageTaken; }

	bool IsAttacking() const { return m_State == State::Attack; }
	AttackType GetCurrentAttack() const { return m_Attack; }
};
