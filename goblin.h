// goblin.h
// DREADBLADE: 町の外の小型の敵「ゴブリン」(オープンワールド・探索追加仕様書 21章)。
//   小柄で素早い緑の小鬼。単体では弱いが、何体かで来ると厄介。
//   - 剣士: 近づいて素早く斬りかかる(刃が光ってから踏み込む → 見てから避けられる)
//   - 投石兵: 距離を取り、石を山なりに投げてくる(近づくと下がる)
//   - 見つかる前は焚き火の周りで座っていたり、持ち場の周りをうろついている
//   - プレイヤーを見つけると「!」を出し、近くの仲間にも知らせる
//   - 持ち場から離れすぎる・町に逃げ込まれると、あきらめて持ち場へ戻る(その間に体力も戻る)
//   倒すとルーンと、まれに回復薬を落とす。エリアに入り直すとまた現れる。
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include "combat.h"
#include <vector>

class Goblin : public GameObject
{
public:
	enum class Type { Swordsman = 0, Thrower = 1 };

	enum class State
	{
		Idle,     // 座って休む・その場で待つ
		Wander,   // 持ち場の周りをうろつく
		Alert,    // 見つけた!(一瞬止まる)
		Chase,    // 追いかける・間合いを取る
		Windup,   // 攻撃の溜め
		Strike,   // 斬りかかる / 石を投げる
		Recover,  // 攻撃後の隙
		Stagger,  // よろける
		Return,   // 持ち場へ戻る
		Dead,
	};

	static constexpr float kScale = 0.72f;
	static constexpr float kRadius = 0.38f;

private:
	struct Stone
	{
		Vector3 position;
		Vector3 velocity;
		float spin;
		bool alive;
	};

	BlockCharacter m_Model;
	BlockPose m_Pose;
	Type m_Type = Type::Swordsman;
	int m_Rank = 0;                // 0 = ふつう / 1 = ゴブリン王(森の強敵) / 2 = 影のゴブリン(狭間の世界)
	float m_DrawScale = kScale;
	State m_State = State::Idle;
	float m_StateTime = 0.0f;
	float m_Time = 0.0f;
	float m_Yaw = 0.0f;
	Vector3 m_Home{ 0, 0, 0 };
	Vector3 m_WanderTarget{ 0, 0, 0 };
	float m_WanderTimer = 0.0f;
	bool m_Sitting = false;
	Vector3 m_Knockback{ 0, 0, 0 };
	float m_WalkPhase = 0.0f;
	float m_MoveBlend = 0.0f;

	float m_Hp = 100.0f;
	float m_MaxHp = 100.0f;
	float m_Damage = 40.0f;
	float m_FlashTimer = 0.0f;
	float m_HpBarTimer = 0.0f;
	float m_MarkTimer = 0.0f;      // 「!」を出す時間
	float m_StaggerDuration = 0.4f;
	float m_AttackCooldown = 1.0f;
	float m_StrafeDir = 1.0f;
	int m_LastHitId = -1;
	int m_HitId = 0;
	bool m_ActionDone = false;     // 斬り・投げを1回だけ出す
	bool m_HitDone = false;
	bool m_GlintDone = false;
	std::vector<Stone> m_Stones;

	// 見回り(持ち場と、その先の点を行き来する) / 待ち伏せ(茂みに隠れていて、近づくと飛び出す)
	bool m_Patrol = false;
	Vector3 m_PatrolB{ 0, 0, 0 };
	int m_PatrolLeg = 0;
	bool m_Hidden = false;
	float m_LeapTime = -1.0f;      // 飛び出し中の時間(-1 = 飛んでいない)
	float m_LeapY = 0.0f;
	Vector3 m_LeapFrom{ 0, 0, 0 };
	Vector3 m_LeapTo{ 0, 0, 0 };
	void UpdateHidden();

	static int s_NextHitId;

	void ChangeState(State state);
	void Notice(bool shout);
	void UpdateCalm(float dt);
	void UpdateChase(float dt);
	void UpdateWindup(float dt);
	void UpdateStrike(float dt);
	void UpdateReturn(float dt);
	void UpdateStones(float dt);
	void MoveToward(const Vector3& target, float speed, float dt);
	void FaceToward(const Vector3& target, float dt, float speed);
	void PushOut();
	bool TooManyAttacking() const;
	BlockPose BuildPose() const;
	void Die();
	void DrawHpBar() const;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;
	bool IsCullable() const override { return false; }

	// 置く(配置ファイルの g の行から)。sitting = 焚き火のそばで座っている
	void Setup(Type type, const Vector3& home, float yaw, bool sitting);
	// 強さの段階(Setup の後に呼ぶ)。1 = ゴブリン王 / 2 = 影のゴブリン
	void SetRank(int rank);
	int GetRank() const { return m_Rank; }

	// プレイヤーの攻撃を受ける(同じ攻撃IDは1回だけ)
	bool TakeHit(const HitInfo& hit);
	bool IsAlive() const { return m_State != State::Dead; }
	bool CanBeHit() const { return m_State != State::Dead && !m_Hidden; }
	// 見回り: 持ち場から向き(yaw)の方へ distance だけ先の点と行き来する
	void SetPatrol(float distance);
	// 待ち伏せ: 茂み(配置ファイルで置く)の中に隠れて、近づいたら飛び出す
	void SetAmbush();
	bool IsHidden() const { return m_Hidden; }
	bool IsFighting() const { return m_State != State::Idle && m_State != State::Wander && m_State != State::Return && m_State != State::Dead; }
	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;
	XMFLOAT3 GetChestPosition() const { return m_Model.GetChestPosition(); }

	// 近くの仲間に知らせる(斥候の役)
	static void AlertNear(const Vector3& center, float radius);
};
