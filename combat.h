// combat.h
// BLOCK BREAKER: 戦闘まわりの共通データと当たり判定ヘルパー
// (仕様書6章・11章)。攻撃ごとの数値はここの表(GetGreatswordAttack)に
// まとめてあるので、調整はこのファイルとcombat.cppだけで済む。
#pragma once

#include "main.h"

// 攻撃の種類(仕様書6.1/6.2)
enum class AttackType
{
	Combo1 = 0, // 横斬り
	Combo2,     // 逆方向の斬撃
	Combo3,     // 振り下ろし(衝撃波)
	Heavy,      // 強攻撃(右クリック)
	Skill,      // 武器スキル(Q): 大剣は跳び上がって強烈な振り下ろし(仕様書10章)
	Count
};

// 1つの攻撃の時間・威力・演出パラメータ。時間はすべて攻撃開始からの秒数(ゲーム時間)。
struct AttackData
{
	float duration;      // 攻撃全体の長さ
	float activeStart;   // 攻撃判定ON(仕様書11.2「振りかぶり→判定ON」)
	float activeEnd;     // 攻撃判定OFF
	float bufferOpen;    // ここから次の入力を「予約」できる
	float chainPoint;    // ここ以降なら予約済みの次の攻撃へ移れる
	float impactTime;    // 地面に叩きつける瞬間(衝撃波を出す時刻。不要なら負数)

	float damageMul;     // 基礎攻撃力に掛ける倍率(仕様書11.1)
	float breakValue;    // 体勢崩し値(仕様書16章)
	float knockback;     // 吹き飛ばし速度(m/s)

	float hitStop;       // ヒットストップ時間(仕様書12.4)
	float shake;         // カメラ振動の強さ(仕様書13.2)
	float shakeTime;

	float lungeStart;    // 踏み込み(前進)する区間とスピード
	float lungeEnd;
	float lungeSpeed;

	int sparkCount;      // 火花の量(仕様書12.1)
	bool heavy;          // 重い攻撃か(音・火花の色・ヒットストップの質が変わる)
	float shockwaveRadius; // 0なら衝撃波なし(仕様書12.3)
};

// 攻撃が当たった時にボスへ渡す情報
struct HitInfo
{
	float damage = 0.0f;
	float breakValue = 0.0f;
	float knockback = 0.0f;
	Vector3 direction{ 0.0f, 0.0f, 1.0f }; // プレイヤー→ボスの水平方向
	Vector3 point{ 0.0f, 0.0f, 0.0f };     // ヒット位置
	int hitId = 0;                          // 1回の攻撃で同じ相手に何度も当たらないためのID
	bool heavy = false;
};

// ボスの攻撃がプレイヤーに当たった時の情報(STEP07)
struct BossHitInfo
{
	float damage = 0.0f;
	float knockback = 0.0f;
	Vector3 direction{ 0.0f, 0.0f, 1.0f }; // ボス→プレイヤーの水平方向
	Vector3 point{ 0.0f, 0.0f, 0.0f };     // 当たった位置(火花を出す場所)
	int hitId = 0;
	bool heavy = false;                     // trueなら吹き飛ばす・ガードしても体勢が崩れる
};

// ボスの攻撃を受けた結果(仕様書7章・8章)
enum class HitResult
{
	Ignored,  // 無敵中など、何も起きなかった
	Dodged,   // 回避の無敵時間で避けた(回避成功)
	Guarded,  // ガードした
	Parried,  // ジャストパリィ
	Hit,      // 被弾
};

namespace Combat
{
	const float kPlayerBaseAttack = 60.0f;

	const AttackData& GetGreatswordAttack(AttackType type);

	// 線分p1-q1と線分p2-q2の最短距離の2乗。c1/c2に最近点を返す(Ericson, Real-Time Collision Detection)。
	float SegmentSegmentDistSq(const Vector3& p1, const Vector3& q1, const Vector3& p2, const Vector3& q2, Vector3& c1, Vector3& c2);

	// 刃(線分+太さ)とカプセルが重なっているか。重なっていればhitPointに当たった位置。
	bool BladeVsCapsule(const Vector3& bladeBase, const Vector3& bladeTip, float bladeRadius,
		const Vector3& capsuleA, const Vector3& capsuleB, float capsuleRadius, Vector3& hitPoint);

	float Clamp(float v, float lo, float hi);
	float Saturate(float v);
	float SmoothStep01(float t);
	float EaseOutCubic(float t);
	float EaseInCubic(float t);
	float WrapAngle(float a);              // -PI..PI
	float AngleLerp(float from, float to, float t);
	float RandomRange(float lo, float hi);
	Vector3 FromXM(const XMFLOAT3& v);
	XMFLOAT3 ToXM(const Vector3& v);
}
