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
#include "light.h"
#include "minion.h"
#include "subtitle.h"
#include "areaSound.h"
#include <cmath>

using namespace Combat;

int Boss::s_NextHitId = 1;

namespace
{
	const float kApproachSpeed = 3.0f;
	const float kStrafeSpeed = 1.1f;
	const float kTurnSpeed = 2.8f;
	const float kCloseRange = 4.3f;         // この距離以内なら斬りかかる
	const float kChargeRange = 7.5f;        // これより離れていると突進することがある
	const float kBreakDuration = 3.0f;      // 体勢崩し(膝をつく)時間
	const float kParryStaggerDuration = 1.5f;
	const float kBreakRegenPerSec = 15.0f;
	const float kBreakRegenDelay = 3.0f;

	// 突進
	const float kChargeWindup = 0.70f;
	const float kChargeGlint = 0.45f;
	const float kChargeSpeed = 14.0f;
	const float kChargeMaxDash = 1.1f;
	const float kChargeRecover = 0.9f;

	// フェーズ2(STEP08)
	const float kPhase2Speed = 1.2f;         // 攻撃速度の倍率
	const float kPhase2MoveSpeed = 1.25f;
	const float kPhaseShiftDuration = 2.4f;
	const float kPhaseShiftDark = 0.45f;     // 画面が暗くなる
	const float kPhaseShiftRoar = 0.80f;     // 咆哮
	const float kPhaseShiftRoarEnd = 2.1f;

	// 大技の衝撃波
	const float kRingSpeed = 11.0f;
	const float kRingMaxRadius = 11.0f;
	const float kRingTimes[3] = { 1.28f, 1.62f, 1.96f }; // 攻撃開始からの時間(1つ目は叩きつけと同時)
	const float kRingHalfWidth = 0.55f;

	// 強化(調整)
	const float kFlinchImmuneTime = 4.0f;   // 一度ひるんだら、しばらくは強攻撃でもひるまない

	// 回り込み斬り
	const float kStepTime = 0.34f;
	const float kStepSpeed = 11.0f;

	// 跳躍叩きつけ
	const float kJumpStart = 0.55f;
	const float kJumpLand = 1.30f;
	const float kJumpHeight = 6.0f;
	const float kJumpRadius = 3.6f;      // 着地の衝撃の範囲
	const float kJumpReach = 1.5f;       // 着地点から剣が叩きつけられる位置までの距離

	// 召喚・再生(フェーズ2)
	const float kSummonTime = 0.95f;
	const float kSummonCooldown = 18.0f;
	const int kMaxMinions = 4;
	const float kRegenBase = 7.0f;       // 1秒あたりの回復量
	const float kRegenPerMinion = 6.0f;  // 雑魚1体ごとに増える回復量

	float RingMaxRadius() { return (Arena::IsSpace() ? 16.5f : kRingMaxRadius) * Arena::GetSize(); }

	// 黒鉄の断罪(最終フェーズのラスボス専用の必殺技)。時間は攻撃開始から(攻撃速度で縮む)
	const float kJudgeRise = 1.0f;       // 宙へ浮き上がるまで
	const float kJudgeHover = 6.5f;      // 浮いている高さ
	const float kJudgeFirst = 1.75f;     // 1本目の黒い剣が落ちる
	const float kJudgeGap = 0.62f;       // 次の剣までの間
	const float kJudgeWarn = 0.95f;      // 落ちる場所に予告の円が出てから落ちるまで
	const float kJudgeRadius = 2.5f;     // 1本の剣の衝撃の範囲
	const float kJudgeFall = 5.70f;      // 降下を始める
	const float kJudgeSlam = 6.05f;      // 着地して叩きつける(衝撃波を3回)
	const float kJudgeCooldown = 17.0f;  // 次に使うまで
	const float kPhase3Speed = 1.12f;    // 最終フェーズの攻撃速度・移動の倍率
	float JudgeStrikeTime(int k) { return kJudgeFirst + kJudgeGap * (float)k; }

	// ---- 裏ボス「虚無の剣聖」の技(時間は攻撃開始から。攻撃速度では縮まない = 予告の長さはいつも同じ) ----
	// 幻影連斬: 分身がプレイヤーの左・右・後ろに現れ、予告の線に沿って駆け抜ける
	const float kCloneAppear[3] = { 0.35f, 0.80f, 1.25f };
	const float kCloneWarn = 0.85f;       // 現れてから駆け抜けるまで
	const float kCloneDash = 0.22f;       // 駆け抜ける時間
	const float kCloneDist = 7.0f;        // プレイヤーから現れる位置までの距離
	const float kCloneLength = 14.0f;     // 駆け抜ける長さ
	const float kCloneHalfWidth = 0.85f;
	// 次元斬: プレイヤーの足元を通る線を予告し、少し遅れて斬る(3本 → 2本)
	const float kCutMark[2] = { 0.45f, 1.85f };
	const float kCutTime[2] = { 1.55f, 2.95f };
	const float kCutHalfWidth = 0.80f;
	const float kCutLength = 44.0f;
	// 虚無の環: 中央へ跳び、外から縮んでくる環を2つ(3か所の隙間を抜ける)→ 最後に外へ広がる衝撃波
	const float kVoidBlink = 0.30f;
	const float kVoidRingStart[2] = { 1.00f, 1.80f };
	const float kVoidRingSpeed = 9.0f;
	const float kVoidRingHalfWidth = 0.55f;
	const float kVoidGapHalf = 0.24f;     // 隙間の半分の角度(ラジアン)
	const float kVoidBurst = 4.60f;
	float VoidRingRadius(float t, float start) { return Arena::GetPlayRadius() + 1.0f - kVoidRingSpeed * (t - start); }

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
		BossWindow windows[5];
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
		// Rage(フェーズ2): 横→逆横→横→逆横→振り下ろしの高速5連撃(仕様書14.2「怒り攻撃」)
		{ 3.05f, 0.30f, 5, { { 0.33f, 0.48f, 45.0f, 3.0f, false }, { 0.69f, 0.84f, 45.0f, 3.0f, false }, { 1.05f, 1.20f, 45.0f, 3.0f, false },
			{ 1.41f, 1.56f, 45.0f, 3.0f, false }, { 2.00f, 2.14f, 100.0f, 8.0f, true } }, 1.80f, 2.12f, 3.0f },
		// Wide(フェーズ2): 大きく振りかぶって地面を叩き、衝撃波を3回広げる(仕様書14.2「大技: 距離を取る」)
		{ 3.20f, 0.60f, 0, { { 0, 0, 0, 0, false }, { 0, 0, 0, 0, false }, { 0, 0, 0, 0, false } }, 0.80f, 1.28f, 0.0f },
		// StepSlash: 横へ素早く回り込んでから薙ぎ払う(背後に回ったプレイヤーにも届く)
		{ 1.65f, 0.50f, 1, { { 0.67f, 0.85f, 85.0f, 5.5f, false } }, 0.40f, -1.0f, 4.0f },
		// JumpSlam: 跳び上がって叩きつける(着地点に予告リング。着地の衝撃も範囲攻撃)
		{ 2.60f, 0.50f, 1, { { 1.26f, 1.40f, 120.0f, 10.0f, true } }, 0.30f, kJumpLand, 0.0f },
		// Summon(フェーズ2): 剣を掲げて虚無の兵を呼び出す
		{ 1.90f, 1.90f, 0, { { 0, 0, 0, 0, false } }, -1.0f, -1.0f, 0.0f },
		// Judgment(最終フェーズ): 黒鉄の断罪。宙に浮いて黒い剣を6本落とし、降りて叩きつける
		{ 7.10f, 0.90f, 0, { { 0, 0, 0, 0, false } }, 0.45f, -1.0f, 0.0f },
		// PhantomClones(裏ボス): 剣を掲げて分身を3体呼び、次々に駆け抜けさせる
		{ 2.75f, 2.75f, 0, { { 0, 0, 0, 0, false } }, 0.25f, -1.0f, 0.0f },
		// DimensionCut(裏ボス): 空間ごと斬る線を2回走らせる
		{ 3.60f, 3.60f, 0, { { 0, 0, 0, 0, false } }, 0.40f, -1.0f, 0.0f },
		// VoidRing(裏ボス・後半): 中央へ跳び、縮む環を2つ → 外へ広がる衝撃波
		{ 5.30f, 0.40f, 0, { { 0, 0, 0, 0, false } }, 0.60f, -1.0f, 0.0f },
	};

	// ---- 個体ごとの強さ・技(DREADBLADE ゲーム展開案 3章) ----
	struct BossProfile
	{
		const char* name;
		const char* rageName;
		float hp;
		float scale;
		float damageScale;
		float attackSpeed;   // 攻撃モーションの速さ
		float moveSpeed;
		float cooldown;      // 次の行動までの待ち(大きいほど攻撃後の隙が長い)
		float breakMax;
		bool phase2;
		// 近距離で選ぶ技の重み(フェーズ1): 通常斬り/連続/振り下ろし/回り込み/怒り(5連)
		float wSlash, wCombo, wOverhead, wStep, wRage;
		bool canJump;        // 遠距離から跳躍叩きつけを使うか
	};

	const BossProfile kProfiles[4] =
	{
		// 黒鉄の騎士(ラスボス)
		{ "黒鉄の騎士", "黒鉄の騎士 -狂化-", 4600.0f, 1.75f, 1.3f, 1.0f, 1.0f, 1.0f, 130.0f, true,
		  0.26f, 0.28f, 0.22f, 0.24f, 0.0f, true },
		// 守門兵: 大振りで分かりやすい。攻撃後の硬直が長い
		{ "守門兵", "守門兵", 1700.0f, 1.95f, 1.0f, 0.85f, 0.8f, 1.8f, 110.0f, false,
		  0.45f, 0.0f, 0.55f, 0.0f, 0.0f, false },
		// 双刃の執行者: 素早い接近と連続攻撃
		{ "双刃の執行者", "双刃の執行者", 1900.0f, 1.5f, 0.85f, 1.3f, 1.45f, 0.55f, 120.0f, false,
		  0.15f, 0.30f, 0.05f, 0.25f, 0.25f, true },
		// 虚無の剣聖(裏ボス): ラスボスより速く、打たれ強い。瞬間移動と専用の技
		{ "虚無の剣聖", "虚無の剣聖 -深淵-", 6400.0f, 1.6f, 1.35f, 1.15f, 1.35f, 0.75f, 150.0f, true,
		  0.22f, 0.28f, 0.12f, 0.28f, 0.10f, true },
	};

	const BossProfile& ProfileOf(Boss::Variant v) { return kProfiles[(int)v]; }

	BlockStyle MakeBossStyle();

	BlockStyle MakeVariantStyle(Boss::Variant v)
	{
		BlockStyle s = MakeBossStyle();
		if (v == Boss::Variant::Gatekeeper)
		{
			// 青銅の鎧・金の縁取り・琥珀色の目。大盾と幅広の大剣
			s.skin = XMFLOAT4(0.25f, 0.22f, 0.18f, 1.0f);
			s.helmetColor = XMFLOAT4(0.42f, 0.35f, 0.24f, 1.0f);
			s.torso = XMFLOAT4(0.38f, 0.31f, 0.21f, 1.0f);
			s.trim = XMFLOAT4(0.70f, 0.55f, 0.24f, 1.0f);
			s.sleeve = XMFLOAT4(0.34f, 0.28f, 0.20f, 1.0f);
			s.hand = XMFLOAT4(0.22f, 0.19f, 0.15f, 1.0f);
			s.legs = XMFLOAT4(0.30f, 0.25f, 0.18f, 1.0f);
			s.boots = XMFLOAT4(0.18f, 0.15f, 0.12f, 1.0f);
			s.eye = XMFLOAT4(1.0f, 0.80f, 0.30f, 1.0f);
			s.eyeEmission = XMFLOAT3(1.1f, 0.75f, 0.20f);
			s.blade = XMFLOAT4(0.45f, 0.44f, 0.45f, 1.0f);
			s.bladeEdge = XMFLOAT4(0.75f, 0.72f, 0.66f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.12f, 0.10f, 0.06f);
			s.guard = XMFLOAT4(0.70f, 0.55f, 0.24f, 1.0f);
			s.bladeLength = 1.50f;
			s.bladeWidth = 0.34f;
			s.shield = true;
			s.shieldColor = XMFLOAT4(0.33f, 0.28f, 0.20f, 1.0f);
			s.shieldTrim = XMFLOAT4(0.70f, 0.55f, 0.24f, 1.0f);
			s.shieldEmission = XMFLOAT3(0.55f, 0.35f, 0.08f);
		}
		else if (v == Boss::Variant::Executioner)
		{
			// 黒と深紅の細身の鎧・銀の縁取り・紫の目。細い二刀
			s.skin = XMFLOAT4(0.12f, 0.08f, 0.10f, 1.0f);
			s.helmetColor = XMFLOAT4(0.20f, 0.06f, 0.08f, 1.0f);
			s.torso = XMFLOAT4(0.20f, 0.05f, 0.07f, 1.0f);
			s.trim = XMFLOAT4(0.72f, 0.72f, 0.78f, 1.0f);
			s.sleeve = XMFLOAT4(0.14f, 0.05f, 0.06f, 1.0f);
			s.hand = XMFLOAT4(0.10f, 0.07f, 0.08f, 1.0f);
			s.legs = XMFLOAT4(0.12f, 0.05f, 0.06f, 1.0f);
			s.boots = XMFLOAT4(0.08f, 0.05f, 0.05f, 1.0f);
			s.eye = XMFLOAT4(0.70f, 0.55f, 1.0f, 1.0f);
			s.eyeEmission = XMFLOAT3(0.75f, 0.50f, 1.30f);
			s.blade = XMFLOAT4(0.20f, 0.18f, 0.26f, 1.0f);
			s.bladeEdge = XMFLOAT4(0.80f, 0.75f, 1.0f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.35f, 0.25f, 0.60f);
			s.guard = XMFLOAT4(0.72f, 0.72f, 0.78f, 1.0f);
			s.gripLength = 0.28f;
			s.bladeLength = 1.15f;
			s.bladeWidth = 0.16f;
			s.dualBlade = true;
		}
		else if (v == Boss::Variant::Phantom)
		{
			// 虚無の剣聖: 紫がかった黒い衣・銀の縁取り・青白い目。光を呑む細身の長剣
			s.skin = XMFLOAT4(0.70f, 0.68f, 0.78f, 1.0f);
			s.helmetColor = XMFLOAT4(0.12f, 0.10f, 0.18f, 1.0f);
			s.torso = XMFLOAT4(0.10f, 0.08f, 0.16f, 1.0f);
			s.trim = XMFLOAT4(0.78f, 0.74f, 0.96f, 1.0f);
			s.sleeve = XMFLOAT4(0.14f, 0.11f, 0.22f, 1.0f);
			s.hand = XMFLOAT4(0.06f, 0.05f, 0.09f, 1.0f);
			s.legs = XMFLOAT4(0.08f, 0.06f, 0.12f, 1.0f);
			s.boots = XMFLOAT4(0.05f, 0.04f, 0.07f, 1.0f);
			s.eye = XMFLOAT4(0.60f, 0.90f, 1.0f, 1.0f);
			s.eyeEmission = XMFLOAT3(0.50f, 1.10f, 1.40f);
			s.blade = XMFLOAT4(0.06f, 0.05f, 0.09f, 1.0f);
			s.bladeEmission = XMFLOAT3(0.05f, 0.02f, 0.10f);
			s.bladeEdge = XMFLOAT4(0.85f, 0.75f, 1.0f, 1.0f);
			s.bladeEdgeEmission = XMFLOAT3(0.55f, 0.30f, 0.95f);
			s.guard = XMFLOAT4(0.78f, 0.74f, 0.96f, 1.0f);
			s.grip = XMFLOAT4(0.10f, 0.08f, 0.14f, 1.0f);
			s.gripLength = 0.32f;
			s.bladeLength = 2.0f;
			s.bladeWidth = 0.15f;
			s.bladeThickness = 0.05f;
			// 角の兜はやめて、頭巾と白い仮面・長い外套・頭の後ろの欠けた光輪
			s.helmet = false;
			s.hood = true;
			s.hoodColor = XMFLOAT4(0.10f, 0.08f, 0.15f, 1.0f);
			s.maskColor = XMFLOAT4(0.90f, 0.88f, 0.95f, 1.0f);
			s.cape = true;
			s.capeColor = XMFLOAT4(0.07f, 0.05f, 0.11f, 1.0f);
			s.capeLining = XMFLOAT4(0.30f, 0.10f, 0.45f, 1.0f);
			s.capeLiningEmission = XMFLOAT3(0.10f, 0.02f, 0.18f);
			s.halo = true;
		}
		return s;
	}

	// 幻影(分身): 剣聖と同じ形の、影のような体
	BlockStyle MakeCloneStyle()
	{
		BlockStyle s = MakeVariantStyle(Boss::Variant::Phantom);
		s.skin = XMFLOAT4(0.12f, 0.08f, 0.20f, 1.0f);
		s.torso = XMFLOAT4(0.06f, 0.04f, 0.10f, 1.0f);
		s.sleeve = s.torso;
		s.legs = s.torso;
		s.helmetColor = s.torso;
		s.trim = XMFLOAT4(0.55f, 0.35f, 1.0f, 1.0f);
		s.eye = XMFLOAT4(0.85f, 0.50f, 1.0f, 1.0f);
		s.eyeEmission = XMFLOAT3(1.0f, 0.45f, 1.5f);
		s.bladeEdgeEmission = XMFLOAT3(0.90f, 0.45f, 1.50f);
		s.maskColor = XMFLOAT4(0.25f, 0.18f, 0.40f, 1.0f);   // 影なので仮面も暗い
		s.capeColor = XMFLOAT4(0.05f, 0.03f, 0.09f, 1.0f);
		s.capeLift = 1.0f;                                   // 駆け抜ける影の外套は後ろへなびく
		s.halo = false;
		return s;
	}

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

	// フェーズ2移行: しゃがんで力をためる → 天を仰いで咆哮
	BlockPose CrouchPose()
	{
		return MakePose(XMFLOAT3(0.45f, 0.0f, 0.0f), XMFLOAT3(0.30f, 0.0f, 0.0f),
			XMFLOAT3(-0.40f, 0.0f, -0.40f), XMFLOAT3(-0.40f, 0.0f, 0.40f),
			-0.70f, 0.60f, XMFLOAT3(2.10f, 0.0f, 0.0f), -0.40f);
	}
	BlockPose RoarPose()
	{
		return MakePose(XMFLOAT3(-0.35f, 0.0f, 0.0f), XMFLOAT3(-0.65f, 0.0f, 0.0f),
			XMFLOAT3(-1.20f, 0.0f, -1.00f), XMFLOAT3(-1.20f, 0.0f, 1.00f),
			-0.40f, 0.40f, XMFLOAT3(2.10f, 0.0f, 0.0f), -0.10f);
	}
	BlockPose WideRaise()
	{
		return MakePose(XMFLOAT3(-0.45f, 0.0f, 0.0f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
			XMFLOAT3(-3.00f, 0.20f, -0.20f), XMFLOAT3(-3.00f, -0.15f, 0.20f),
			-0.35f, 0.35f, XMFLOAT3(3.14f, 0.0f, 0.0f), 0.05f);
	}
	BlockPose WideSlam()
	{
		return MakePose(XMFLOAT3(0.65f, 0.0f, 0.0f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
			XMFLOAT3(-1.40f, 0.20f, 0.0f), XMFLOAT3(-1.35f, -0.10f, 0.0f),
			-0.90f, 0.60f, XMFLOAT3(3.0f, 0.0f, 0.0f), -0.42f, 0.25f);
	}

	BlockPose RagePose(float t)
	{
		static bool init = false;
		static BossKey keys[14];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 0 };
			keys[1] = { 0.30f, SlashWindup(), 1 };
			keys[2] = { 0.48f, SlashEnd(), 0 };
			keys[3] = { 0.66f, BackSlashWindup(), 1 };
			keys[4] = { 0.84f, BackSlashEnd(), 0 };
			keys[5] = { 1.02f, SlashWindup(), 1 };
			keys[6] = { 1.20f, SlashEnd(), 0 };
			keys[7] = { 1.38f, BackSlashWindup(), 1 };
			keys[8] = { 1.56f, BackSlashEnd(), 0 };
			keys[9] = { 1.85f, OverheadRaise(), 0 };
			keys[10] = { 1.98f, OverheadHold(), 1 };
			keys[11] = { 2.14f, OverheadSlam(), 0 };
			keys[12] = { 2.70f, BlockPose::Lerp(OverheadSlam(), StancePose(), 0.15f), 0 };
			keys[13] = { 3.05f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 14, t);
	}

	BlockPose WidePose(float t)
	{
		static bool init = false;
		static BossKey keys[6];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 2 };
			keys[1] = { 0.85f, WideRaise(), 0 };
			keys[2] = { 1.15f, BlockPose::Lerp(WideRaise(), OverheadHold(), 0.3f), 1 };
			keys[3] = { 1.30f, WideSlam(), 0 };
			keys[4] = { 2.70f, BlockPose::Lerp(WideSlam(), StancePose(), 0.1f), 0 };
			keys[5] = { 3.20f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 6, t);
	}

	// 回り込み斬り: 横へ動きながら振りかぶり、そのまま薙ぎ払う(通常斬りを少し遅らせたもの)
	BlockPose StepSlashPose(float t)
	{
		return SlashPose(t - 0.05f);
	}

	BlockPose JumpPose(float t)
	{
		static bool init = false;
		static BossKey keys[7];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 2 };
			keys[1] = { 0.45f, BlockPose::Lerp(CrouchPose(), OverheadRaise(), 0.35f), 0 };
			keys[2] = { 0.75f, OverheadRaise(), 0 };
			keys[3] = { 1.12f, OverheadHold(), 1 };
			keys[4] = { 1.30f, OverheadSlam(), 0 };
			keys[5] = { 2.05f, BlockPose::Lerp(OverheadSlam(), StancePose(), 0.15f), 0 };
			keys[6] = { 2.60f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 7, t);
	}

	BlockPose SummonPose(float t)
	{
		static bool init = false;
		static BossKey keys[5];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, StancePose(), 0 };
			keys[1] = { 0.55f, WideRaise(), 0 };
			keys[2] = { 1.30f, BlockPose::Lerp(WideRaise(), RoarPose(), 0.25f), 0 };
			keys[3] = { 1.60f, BlockPose::Lerp(RoarPose(), StancePose(), 0.5f), 0 };
			keys[4] = { 1.90f, StancePose(), 0 };
		}
		return SampleBossKeys(keys, 5, t);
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
	m_Model.SetStyle(MakeVariantStyle(m_Variant));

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
	// 必殺技の間は時間が止まる(撃破された時だけは倒れる動きを続ける)
	bool frozen = m_Frozen && m_State != State::Dead;
	float dt = frozen ? 0.0f : GameTime::EnemyDt(); // ジャスト回避のスロー中は敵だけゆっくり
	m_Time += dt;
	m_StateTime += dt;

	if (m_FlashTimer > 0.0f) m_FlashTimer -= GameTime::RealDt();
	if (m_RecoilTimer > 0.0f) m_RecoilTimer -= dt;
	if (m_FlinchImmune > 0.0f) m_FlinchImmune -= dt;

	// 跳躍が途中で中断された(体勢崩し・撃破など)ら地面へ落ちる
	if (m_State != State::Attack && m_JumpY > 0.0f)
	{
		m_JumpY -= 14.0f * dt;
		if (m_JumpY < 0.0f) m_JumpY = 0.0f;
	}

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
		case State::PhaseShift:
			UpdatePhaseShift(dt);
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

	BlockPose target = m_OpMode ? BuildOpeningPose() : BuildPose();
	float follow = m_OpMode ? 16.0f : 10.0f;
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

	BlockStyle style = MakeVariantStyle(m_Variant);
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
		float firstStart = (m_AttackKind == AttackKind::Charge) ? kChargeWindup
			: (def.windowCount > 0 ? def.windows[0].start : def.impactTime);
		float glow = (firstStart > 0.0f) ? SmoothStep01(m_AttackTime / firstStart) : 0.0f;
		if (m_AttackKind == AttackKind::Summon) glow = 0.6f + 0.4f * sinf(m_Time * 12.0f);
		if (m_AttackKind == AttackKind::Overhead || m_AttackKind == AttackKind::Charge || m_AttackKind == AttackKind::Wide
			|| m_AttackKind == AttackKind::JumpSlam || m_AttackKind == AttackKind::Judgment) glow *= 1.6f;
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.8f * glow, style.bladeEdgeEmission.y + 0.10f * glow, style.bladeEdgeEmission.z + 0.04f * glow);
		style.eyeEmission = XMFLOAT3(style.eyeEmission.x + 0.6f * glow, style.eyeEmission.y + 0.1f * glow, style.eyeEmission.z);
	}
	if (m_OpMode)
	{
		// オープニング: 眠っている間は目と刃の光が消えている。目覚めた瞬間に強く燃え上がる
		OpeningPose op = (OpeningPose)m_OpPose;
		if (op == OpeningPose::Dormant)
		{
			style.eyeEmission = XMFLOAT3(0.0f, 0.0f, 0.0f);
			style.eye = XMFLOAT4(0.05f, 0.04f, 0.04f, 1.0f);
			style.bladeEdgeEmission = XMFLOAT3(0.0f, 0.0f, 0.0f);
		}
		else
		{
			float flare = (op == OpeningPose::Awaken) ? expf(-m_OpTime * 1.5f) : 0.0f;
			if (op == OpeningPose::Roar || op == OpeningPose::Slam) flare = 0.6f;
			style.eyeEmission = XMFLOAT3(style.eyeEmission.x * 1.4f + 2.5f * flare, style.eyeEmission.y + 0.5f * flare, style.eyeEmission.z + 0.1f * flare);
			style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.6f + 0.6f * flare, style.bladeEdgeEmission.y + 0.06f, style.bladeEdgeEmission.z);
		}
	}
	else if (m_TitleMode)
	{
		// タイトル画面: 数秒に一度、目と刃が一瞬だけ赤く光る
		float cycle = fmodf(m_Time, 6.5f);
		float k = (cycle < 0.7f) ? sinf(cycle / 0.7f * XM_PI) : 0.0f;
		style.eyeEmission = XMFLOAT3(style.eyeEmission.x + 1.6f * k, style.eyeEmission.y + 0.30f * k, style.eyeEmission.z + 0.08f * k);
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.7f * k, style.bladeEdgeEmission.y + 0.06f * k, style.bladeEdgeEmission.z);
	}
	if (m_Phase2 && m_State != State::Dead)
	{
		// フェーズ2: 目と刃がより強く赤く光る
		style.eyeEmission = XMFLOAT3(style.eyeEmission.x * 1.6f, style.eyeEmission.y * 1.2f, style.eyeEmission.z);
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.35f, style.bladeEdgeEmission.y + 0.03f, style.bladeEdgeEmission.z);
		style.trim = (m_Variant == Variant::Phantom) ? XMFLOAT4(0.75f, 0.45f, 1.0f, 1.0f) : XMFLOAT4(0.75f, 0.12f, 0.08f, 1.0f);
	}
	if (m_Variant == Variant::Phantom)
	{
		// 外套のなびき(歩き・突進・跳躍で後ろへ持ち上がる)と、光輪の回転(後半は速く明るく)
		float lift = m_MoveBlend * 0.55f;
		if (m_Dashing) lift = 1.0f;
		if (m_JumpY > 0.1f) lift = 0.9f;
		if (m_State == State::Attack && m_AttackKind == AttackKind::StepSlash) lift = 0.8f;
		style.capeLift = lift;
		style.capeSway = sinf(m_Time * 1.7f) * 0.05f + sinf(m_Time * 3.1f + 1.0f) * 0.03f + (m_State == State::Attack ? sinf(m_Time * 9.0f) * 0.04f : 0.0f);
		style.haloSpin = m_Time * (m_Phase2 ? 1.4f : 0.6f);
		float hk = m_Phase2 ? 1.5f : 1.0f;
		if (m_State == State::Dead) hk *= 1.0f - Saturate((m_StateTime - 1.0f) / 1.2f);   // 倒れると光輪も消えていく
		style.haloEmission = XMFLOAT3(style.haloEmission.x * hk, style.haloEmission.y * hk, style.haloEmission.z * hk);
		if (m_OpMode && (OpeningPose)m_OpPose == OpeningPose::Dormant) style.haloEmission = XMFLOAT3(0.05f, 0.03f, 0.10f);
	}
	m_Model.SetStyle(style);

	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y + m_JumpY, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.SetPose(m_Pose);
	if (m_TitleMode && !m_OpMode) m_Model.SetTilt(-0.22f * m_TitleImpact, 0.0f); // 覚醒演出の一撃でのけぞる
	m_Model.UpdateMatrices();

	if (!m_TitleMode && !frozen) UpdateRegen(dt);

	if (m_State == State::Attack && !frozen)
	{
		UpdateAttackAfterPose();
	}

	if (!m_TitleMode) UpdateRings();

	// フェーズ2: 体から赤い火の粉が舞い上がる(仕様書15章「ボスの体にエフェクト」)
	if (m_Phase2 && m_State != State::Dead && !frozen)
	{
		m_EmberTimer -= dt;
		if (m_EmberTimer <= 0.0f)
		{
			m_EmberTimer = 0.06f;
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnEmbers(FromXM(m_Model.GetChestPosition()), 1, 1.1f, (m_Variant == Variant::Phantom) ? SparkStyle::Void : SparkStyle::Damage);
		}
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

	float moveScale = MoveSpeedScale();
	if (m_Phase2 && m_SummonCooldown > 0.0f && canAttack) m_SummonCooldown -= dt;
	if (m_Variant == Variant::Phantom && m_SpecialCooldown > 0.0f && canAttack) m_SpecialCooldown -= dt;
	if (m_Phase3 && m_JudgeCooldown > 0.0f && canAttack) m_JudgeCooldown -= dt;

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
	else if (m_Variant == Variant::Phantom && m_SpecialCooldown <= 0.0f)
	{
		// 虚無の剣聖: 専用の技を順番に(後半は虚無の環も)
		const AttackKind order1[2] = { AttackKind::PhantomClones, AttackKind::DimensionCut };
		const AttackKind order2[3] = { AttackKind::VoidRing, AttackKind::PhantomClones, AttackKind::DimensionCut };
		AttackKind sp = m_Phase2 ? order2[m_SpecialNext % 3] : order1[m_SpecialNext % 2];
		m_SpecialNext++;
		m_SpecialCooldown = (m_Phase2 ? 5.5f : 7.5f) + RandomRange(0.0f, 2.0f);
		StartAttack(sp);
		return;
	}
	else if (m_Phase3 && m_JudgeCooldown <= 0.0f)
	{
		// 最終フェーズ: 黒鉄の断罪
		StartAttack(AttackKind::Judgment);
		return;
	}
	else if (m_Phase2 && m_Variant == Variant::Final && m_SummonCooldown <= 0.0f && Minion::CountAlive() < 2)
	{
		// フェーズ2: 雑魚が減ったら呼び足す
		StartAttack(AttackKind::Summon);
		return;
	}
	else if (dist <= kCloseRange)
	{
		// 近距離: 技を選ぶ。同じ技は続けない。フェーズ2では怒り攻撃と大技が加わる
		AttackKind kind;
		float r = RandomRange(0.0f, 1.0f);
		if (!m_Phase2)
		{
			// 個体ごとの重みで選ぶ
			const BossProfile& pr = ProfileOf(m_Variant);
			float total = pr.wSlash + pr.wCombo + pr.wOverhead + pr.wStep + pr.wRage;
			float x = r * total;
			if ((x -= pr.wSlash) < 0.0f) kind = AttackKind::Slash;
			else if ((x -= pr.wCombo) < 0.0f) kind = AttackKind::Combo;
			else if ((x -= pr.wOverhead) < 0.0f) kind = AttackKind::Overhead;
			else if ((x -= pr.wStep) < 0.0f) kind = AttackKind::StepSlash;
			else kind = AttackKind::Rage;
		}
		else
		{
			if (r < 0.10f) kind = AttackKind::Slash;
			else if (r < 0.25f) kind = AttackKind::Combo;
			else if (r < 0.37f) kind = AttackKind::Overhead;
			else if (r < 0.52f) kind = AttackKind::StepSlash;
			else if (r < 0.82f) kind = AttackKind::Rage;
			else kind = AttackKind::Wide;
		}

		if (kind == m_LastAttack && m_RepeatCount >= 1)
		{
			// 同じ技を続けない(守門兵は連続攻撃を持たないので振り下ろしと交互に)
			if (m_Variant == Variant::Gatekeeper) kind = (kind == AttackKind::Slash) ? AttackKind::Overhead : AttackKind::Slash;
			else kind = (kind == AttackKind::Slash) ? AttackKind::Combo : AttackKind::Slash;
		}
		// 虚無の剣聖: 回り込み斬りの前に、プレイヤーの背後へ瞬間移動することがある
		if (m_Variant == Variant::Phantom && kind == AttackKind::StepSlash && RandomRange(0.0f, 1.0f) < 0.55f) PhantomBlink();
		StartAttack(kind);
		return;
	}
	else if (dist > kChargeRange && RandomRange(0.0f, 1.0f) < 0.6f * dt * 4.0f)
	{
		// 遠距離: 突進か跳躍叩きつけ(仕様書14.1「プレイヤー遠距離→突進」)
		bool jump = ProfileOf(m_Variant).canJump && RandomRange(0.0f, 1.0f) >= 0.55f;
		StartAttack(jump ? AttackKind::JumpSlam : AttackKind::Charge);
		return;
	}
	else if (ProfileOf(m_Variant).canJump && dist > 5.0f && dist < 12.0f && m_LastAttack != AttackKind::JumpSlam && RandomRange(0.0f, 1.0f) < 0.12f * dt * 4.0f)
	{
		// 中距離: 跳び上がって一気に間合いを詰める
		StartAttack(AttackKind::JumpSlam);
		return;
	}
	else if (m_Phase2 && dist < 10.0f && RandomRange(0.0f, 1.0f) < 0.15f * dt * 4.0f)
	{
		// フェーズ2: 中距離からも大技を撃ってくる
		StartAttack(AttackKind::Wide);
		return;
	}
	else
	{
		// 接近
		m_State = State::Approach;
		move = forward;
		speed = kApproachSpeed;
	}

	m_Position += move * (speed * moveScale * dt);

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
	s_NextHitId += kMaxWindows;
	for (int i = 0; i < kMaxWindows; i++)
	{
		m_WindowDone[i] = false;
		m_WindowSoundDone[i] = false;
	}
	m_GlintDone = false;
	m_ImpactDone = false;
	m_Dashing = false;
	m_DashEndTime = -1.0f;
	m_DustTimer = 0.0f;
	m_ChainChecked = false;
	m_JumpStarted = false;
	m_JumpY = 0.0f;
	m_SummonDone = false;
	m_AfterImageTimer = 0.0f;
	m_StepDir = (rand() % 2 == 0) ? 1.0f : -1.0f;

	if (kind == AttackKind::Summon)
	{
		BattleSound::PlayGlobal(BattleSe::Roar, 1.25f, 0.7f);
	}
	if (IsPhantomSpecial(kind))
	{
		m_SpecialHitBase = s_NextHitId;
		s_NextHitId += 8;
		for (int i = 0; i < kCloneCount; i++) { m_CloneMarked[i] = false; m_CloneHit[i] = false; m_CloneDashSound[i] = false; }
		for (int i = 0; i < kCutCount; i++) { m_CutMarked[i] = false; m_CutDone[i] = false; }
		for (int i = 0; i < 2; i++) { m_VoidStarted[i] = false; m_VoidHit[i] = false; }
		m_VoidBlinkDone = false;
		m_VoidBurstDone = false;
		m_VoidCenter = m_Position;
		BattleSound::PlayGlobal(BattleSe::Roar, (kind == AttackKind::VoidRing) ? 0.7f : 1.1f, 0.6f);
		BattleHud::ShowNotice(kind == AttackKind::PhantomClones ? "幻影連斬" : (kind == AttackKind::DimensionCut ? "次元斬" : "虚無の環"), 1.0f);
	}
	if (kind == AttackKind::Judgment)
	{
		for (int i = 0; i < kJudgeStrikes; i++)
		{
			m_JudgeMarked[i] = false;
			m_JudgeDone[i] = false;
		}
		m_JudgeSlamDone = false;
		m_JudgeHitBase = s_NextHitId;
		s_NextHitId += kJudgeStrikes;
		m_JudgeCooldown = kJudgeCooldown;
		BattleSound::PlayGlobal(BattleSe::Roar, 0.85f, 1.0f);
		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera) camera->AddShake(0.25f, 0.6f);
	}
}

void Boss::UpdateAttack(float dt)
{
	// フェーズ2は攻撃速度が上がる(仕様書15章)。虚無の剣聖の専用技は、予告の長さを保つため速くしない
	m_AttackTime += dt * (IsPhantomSpecial(m_AttackKind) ? 1.0f : AttackSpeed());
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
			float maxCharge = 14.0f * Arena::GetSize();
			if (m_ChargeDistance > maxCharge) m_ChargeDistance = maxCharge;
			BattleSound::PlayGlobal(BattleSe::BossSwing, 0.55f, 1.2f);
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.12f, 0.2f);
		}

		if (m_Dashing)
		{
			Vector3 before = m_Position;
			float chargeSpeed = kChargeSpeed * (m_Phase2 ? 1.15f : 1.0f);
			m_Position += m_ChargeDir * (chargeSpeed * dt);
			m_Position.y = 0.0f;
			Arena::ClampToArena(m_Position, kRadius);
			Vector3 moved = m_Position - before;
			bool blocked = moved.length() < chargeSpeed * dt * 0.5f; // アリーナの端に着いた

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
			m_ActionCooldown = RandomRange(0.3f, 0.7f) * CooldownScale();
			m_StrafeDir = (rand() % 2 == 0) ? 1.0f : -1.0f;
		}
		return;
	}

	const BossAttackDef& def = kAttackDefs[(int)m_AttackKind];

	// 回り込み斬り: 振りかぶりながら横へ素早く踏み込む
	if (m_AttackKind == AttackKind::StepSlash && t < kStepTime)
	{
		Vector3 right(cosf(m_Yaw), 0.0f, -sinf(m_Yaw));
		float u = t / kStepTime;
		m_Position += (right * (m_StepDir * kStepSpeed * (1.0f - u)) + forward * 2.0f) * dt;
		FacePlayer(dt, 12.0f);
		m_MoveBlend = 1.0f;
		m_WalkPhase += dt * 10.0f;

		m_AfterImageTimer -= dt;
		if (m_AfterImageTimer <= 0.0f)
		{
			m_AfterImageTimer = 0.06f;
			EffectManager* effects = EffectManager::Get();
			if (effects)
			{
				effects->SpawnAfterImage(m_Model, XMFLOAT3(1.0f, 0.30f, 0.20f), 0.30f);
				effects->SpawnDust(m_Position, 1, 0.4f);
			}
		}
	}

	// 黒鉄の断罪: 宙に浮いて黒い剣を落とし、最後に叩きつける
	if (m_AttackKind == AttackKind::Judgment)
	{
		UpdateJudgment(t);
	}
	if (IsPhantomSpecial(m_AttackKind))
	{
		UpdatePhantomSpecial(t);
		if (m_State != State::Attack) return;
	}

	// 跳躍叩きつけ: 跳び上がって、プレイヤーがいた場所の手前へ着地する
	if (m_AttackKind == AttackKind::JumpSlam)
	{
		if (t >= kJumpStart && t < kJumpLand)
		{
			if (!m_JumpStarted)
			{
				m_JumpStarted = true;
				m_JumpFrom = m_Position;
				m_JumpTo = m_Position;

				Player* player = Manager::GetGameObject<Player>();
				Vector3 dir = forward;
				if (player)
				{
					Vector3 p = player->GetPosition();
					Vector3 to(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
					float len = to.length();
					if (len > 0.001f)
					{
						dir = to * (1.0f / len);
						m_JumpTo = Vector3(p.x, 0.0f, p.z) - dir * kJumpReach;
					}
				}
				Arena::ClampToArena(m_JumpTo, kRadius);
				m_Yaw = atan2f(dir.x, dir.z);

				EffectManager* effects = EffectManager::Get();
				if (effects)
				{
					Vector3 impact = m_JumpTo + dir * kJumpReach;
					effects->SpawnTargetMarker(impact, kJumpRadius, (kJumpLand - kJumpStart) / AttackSpeed(), XMFLOAT3(1.0f, 0.25f, 0.12f));
					effects->SpawnDust(m_Position, 10, 1.0f);
				}
				BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.55f, 1.0f);
				Camera* camera = Manager::GetGameObject<Camera>();
				if (camera) camera->AddShake(0.15f, 0.2f);
			}

			float u = (t - kJumpStart) / (kJumpLand - kJumpStart);
			m_Position = m_JumpFrom + (m_JumpTo - m_JumpFrom) * u;
			m_JumpY = kJumpHeight * 4.0f * u * (1.0f - u);
		}
		else
		{
			m_JumpY = 0.0f;
		}
	}

	// 召喚
	if (m_AttackKind == AttackKind::Summon && !m_SummonDone && t >= kSummonTime)
	{
		m_SummonDone = true;
		int alive = Minion::CountAlive();
		int count = kMaxMinions - alive;
		if (count > 3) count = 3;
		if (count > 0)
		{
			SummonMinions(count);
			Subtitle::Show("来たれ、虚無の兵よ。", 2.4f, "黒鉄の騎士");
		}
		m_SummonCooldown = kSummonCooldown;
	}

	// 通常斬りの後は、そのまま次の技へつなぐことがある(攻撃の「つなぎ」)
	float chainAt = -1.0f;
	if (m_AttackKind == AttackKind::Slash) chainAt = 1.10f;
	else if (m_AttackKind == AttackKind::StepSlash) chainAt = 1.20f;
	if (chainAt > 0.0f && !m_ChainChecked && t >= chainAt)
	{
		m_ChainChecked = true;
		Player* player = Manager::GetGameObject<Player>();
		// 守門兵はつなぎ技を出しにくい(攻撃後の隙を狙いやすく)
		float chainChance = m_Phase2 ? 0.60f : ((m_Variant == Variant::Gatekeeper) ? 0.20f : 0.42f);
		if (Battle::IsFighting() && player && !player->IsDead() && !player->IsKnockedDown()
			&& DistanceToPlayer() <= kCloseRange + 1.0f && RandomRange(0.0f, 1.0f) < chainChance)
		{
			AttackKind next = (RandomRange(0.0f, 1.0f) < 0.5f || m_Variant == Variant::Gatekeeper) ? AttackKind::Overhead : AttackKind::Combo;
			if (m_Phase2 && RandomRange(0.0f, 1.0f) < 0.35f) next = AttackKind::Rage;
			StartAttack(next);
			return;
		}
	}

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
		m_ActionCooldown = RandomRange(0.35f, 0.9f) * CooldownScale();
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

	// 大技: 叩きつけた場所から衝撃波を3回広げる
	if (m_AttackKind == AttackKind::Wide)
	{
		for (int i = 0; i < kRingCount; i++)
		{
			if (!m_RingSpawned[i] && t >= kRingTimes[i]) SpawnRing(i);
		}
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
	info.damage = damage * DamageScale();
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
	bool jump = (m_AttackKind == AttackKind::JumpSlam);
	if (jump) ground = m_Position + forward * kJumpReach;

	if (m_AttackKind == AttackKind::Wide)
	{
		// 大技: 衝撃波の中心を決めて、新しいリングの組を始める
		m_RingCenter = ground;
		m_RingHitIdBase = s_NextHitId;
		s_NextHitId += kRingCount;
		for (int i = 0; i < kRingCount; i++)
		{
			m_RingSpawned[i] = false;
			m_RingHitDone[i] = false;
			m_RingSpawnTime[i] = -1.0f;
		}
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnShockwave(ground, jump ? 7.5f : 5.0f, true);
		effects->SpawnSparks(ground + Vector3(0.0f, 0.1f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), jump ? 36 : 20, SparkStyle::Heavy);
		if (jump)
		{
			effects->SpawnDust(m_Position, 16, 1.4f);
			effects->SpawnDebris(ground, 18, 1.2f);
		}
	}

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(jump ? 0.45f : 0.30f, jump ? 0.45f : 0.35f);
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
	float reach = jump ? kJumpRadius : 2.6f;
	if (dx * dx + dz * dz > reach * reach) return;

	m_WindowDone[last] = true;

	Vector3 dir(dx, 0.0f, dz);
	if (dir.length() < 0.001f) dir = forward;
	dir.normalize();

	BossHitInfo info;
	info.damage = (jump ? 95.0f : 50.0f) * DamageScale();
	info.knockback = jump ? 9.0f : 6.0f;
	info.direction = dir;
	info.point = Vector3(p.x, 0.6f, p.z);
	info.hitId = m_HitIdBase + last;
	info.heavy = jump;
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
	case AttackKind::Rage:     return RagePose(t);
	case AttackKind::Wide:     return WidePose(t);
	case AttackKind::StepSlash: return StepSlashPose(t);
	case AttackKind::JumpSlam: return JumpPose(t);
	case AttackKind::Summon:   return SummonPose(t);
	case AttackKind::PhantomClones: return SummonPose(t * 0.9f);   // 剣を掲げて分身を呼ぶ
	case AttackKind::DimensionCut:
	{
		// 振りかぶり、線が走る瞬間に振り下ろす(2回)。振り下ろしの型は 1.10 秒で叩きつける
		float local = (t < 1.75f) ? t - (kCutTime[0] - 1.10f) : t - (kCutTime[1] - 1.10f);
		return OverheadPose(local);
	}
	case AttackKind::VoidRing: return WidePose(t * 0.85f);
	case AttackKind::Judgment:
	{
		// 剣を掲げて吠える → 宙で掲げたまま → 降りながら振り下ろす → 構え直す
		if (t < kJudgeRise) return BlockPose::Lerp(StancePose(), RoarPose(), SmoothStep01(t / 0.5f));
		if (t < kJudgeFall) return BlockPose::Lerp(RoarPose(), WideRaise(), SmoothStep01((t - kJudgeRise) / 0.6f));
		if (t < kJudgeSlam) return BlockPose::Lerp(WideRaise(), WideSlam(), SmoothStep01((t - kJudgeFall) / (kJudgeSlam - kJudgeFall)));
		return BlockPose::Lerp(WideSlam(), StancePose(), SmoothStep01((t - kJudgeSlam - 0.3f) / 0.7f));
	}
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
		if (m_IntroReleased && !m_TitleMode) return StancePose(); // 戦闘開始: そのまま構える
		BlockPose p = PlantedPose();
		p.bodyY += breath * 0.015f;
		p.body.x += breath * 0.015f;
		if (m_TitleMode)
		{
			// タイトル画面: ゆっくり深く呼吸し、柄を握り直すように剣がわずかに揺れる
			float slow = sinf(m_Time * 0.9f);
			p.bodyY += slow * 0.03f;
			p.body.x += slow * 0.03f;
			p.head.x += sinf(m_Time * 0.5f) * 0.05f;
			p.weapon.x += sinf(m_Time * 0.45f) * 0.03f;
		}
		return p;
	}
	case State::Break:
	{
		BlockPose p = KneelPose();
		p.body.z += sinf(m_Time * 30.0f) * 0.015f; // 震え
		return p;
	}
	case State::PhaseShift:
	{
		float t = m_StateTime;
		if (t < kPhaseShiftRoar)
		{
			return BlockPose::Lerp(StancePose(), CrouchPose(), SmoothStep01(t / 0.3f));
		}
		BlockPose roar = RoarPose();
		roar.body.z += sinf(m_Time * 40.0f) * 0.02f; // 咆哮の震え
		if (t < kPhaseShiftRoarEnd) return BlockPose::Lerp(CrouchPose(), roar, EaseOutCubic((t - kPhaseShiftRoar) / 0.2f));
		return BlockPose::Lerp(roar, StancePose(), SmoothStep01((t - kPhaseShiftRoarEnd) / (kPhaseShiftDuration - kPhaseShiftRoarEnd)));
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
	float knockScale = 0.35f;
	if (m_State == State::Break || m_State == State::Attack) knockScale = 0.10f;
	m_Knockback = hit.direction * (hit.knockback * knockScale);

	if (m_Hp <= 0.0f)
	{
		ChangeState(State::Dead);
		m_Knockback = hit.direction * 2.0f;
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.55f, 1.2f);
		Minion::KillAll(false); // ボスが倒れたら雑魚も消える
		Battle::NotifyBossDefeated();
		return true;
	}

	// HPが半分を切ったらフェーズ2へ(仕様書15章)
	if (!m_Phase2 && ProfileOf(m_Variant).phase2 && m_Hp <= m_MaxHp * 0.5f)
	{
		StartPhaseShift();
		return true;
	}
	// HPが4分の1を切ったら最終フェーズへ(ラスボスだけ)
	if (m_Phase2 && !m_Phase3 && m_Variant == Variant::Final && m_Hp <= m_MaxHp * 0.25f)
	{
		EnterPhase3();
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

	// スーパーアーマー: 攻撃中・フェーズ2はひるまない。それ以外でも強い攻撃でしかひるまず、
	// 一度ひるんだらしばらくはひるまない(崩すには体勢崩しゲージを削るかパリィ)
	if (hit.heavy && !m_Phase2 && m_FlinchImmune <= 0.0f
		&& (m_State == State::Idle || m_State == State::Approach || m_State == State::Intro))
	{
		ChangeState(State::Flinch);
		m_FlinchDuration = 0.50f;
		m_FlinchImmune = kFlinchImmuneTime;
		BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.75f);
	}
	else
	{
		m_RecoilDuration = hit.heavy ? 0.22f : 0.10f;
		m_RecoilTimer = m_RecoilDuration;
	}

	return true;
}

void Boss::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	float k = m_DrawScale / kScale; // 個体の大きさに合わせる
	float top = ((m_State == State::Break) ? 2.2f : 2.85f) * k;
	outA = Vector3(m_Position.x, 0.75f * k + m_JumpY, m_Position.z);
	outB = Vector3(m_Position.x, top + m_JumpY, m_Position.z);
	outRadius = 0.85f * k;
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
	else if (m_Phase2 && m_State != State::Dead)
	{
		// フェーズ2: 全身が赤く脈打つ
		float pulse = 0.5f + 0.5f * sinf(m_Time * 5.0f);
		flash = (m_Variant == Variant::Phantom) ? XMFLOAT3(0.04f + 0.04f * pulse, 0.01f, 0.08f + 0.08f * pulse)
			: XMFLOAT3(0.06f + 0.06f * pulse, 0.005f, 0.0f);
	}
	if (m_TitleImpact > 0.0f)
	{
		// タイトル画面の覚醒演出: 白く焼けてから赤く冷める
		float k = m_TitleImpact;
		flash = XMFLOAT3(flash.x + 1.2f * k, flash.y + 0.9f * k * k, flash.z + 0.7f * k * k * k);
	}

	m_Model.Draw(flash);
	DrawJudgment();
	DrawPhantomFx();

	// 虚無の剣聖: 体のまわりを黒紫の結晶の欠片が漂う(後半は数が増えて速くなる)
	if (m_Variant == Variant::Phantom && m_State != State::Dead)
	{
		BlockMesh::Begin();
		XMFLOAT3 chest = m_Model.GetChestPosition();
		int count = m_Phase2 ? 10 : 6;
		float k = m_DrawScale / kScale;
		float speed = m_Phase2 ? 1.6f : 0.9f;
		for (int i = 0; i < count; i++)
		{
			float a = m_Time * speed + (float)i * XM_2PI / (float)count;
			float r = (1.25f + 0.25f * sinf(m_Time * 0.7f + i)) * k;
			float y = chest.y - 0.2f * k + sinf(m_Time * 1.3f + i * 1.9f) * 0.55f * k + m_JumpY * 0.0f;
			float pulse = 0.65f + 0.35f * sinf(m_Time * 4.0f + i);
			float s = (i % 2 == 0) ? 0.16f : 0.11f;
			BlockMesh::DrawBox(XMFLOAT3(chest.x + sinf(a) * r, y, chest.z + cosf(a) * r), XMFLOAT3(s * k, s * 1.9f * k, s * k), a * 2.0f + i,
				XMFLOAT4(0.12f, 0.08f, 0.22f, 1.0f), XMFLOAT3(0.40f * pulse, 0.18f * pulse, 0.85f * pulse));
		}
	}
}

// ---------------------------------------------------------------------------
// STEP08: フェーズ2への移行(仕様書15章)
//   ボスが後退 → 画面が暗くなる → ボスの体にエフェクト → 咆哮 → カメラ振動 → PHASE 2開始
// ---------------------------------------------------------------------------
void Boss::StartPhaseShift()
{
	ChangeState(State::PhaseShift);
	m_Dashing = false;
	m_ShiftDarkDone = false;
	m_ShiftRoarDone = false;
	m_ShiftShakeTimer = 0.0f;
	m_Break = m_MaxBreak;
	m_RecoilTimer = 0.0f;

	// 大きく後ろへ跳ぶ
	m_Knockback = Vector3(-sinf(m_Yaw), 0.0f, -cosf(m_Yaw)) * 11.0f;

	EffectManager* effects = EffectManager::Get();
	if (effects) effects->SpawnDust(m_Position, 12, 1.0f);
	BattleSound::PlayGlobal(BattleSe::BossFlinch, 0.5f, 1.2f);
}

void Boss::UpdatePhaseShift(float dt)
{
	float t = m_StateTime;
	if (t > kPhaseShiftRoar) FacePlayer(dt, 3.0f);

	if (!m_ShiftDarkDone && t >= kPhaseShiftDark)
	{
		m_ShiftDarkDone = true;
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->SetBaseMood(0.38f, XMFLOAT3(1.0f, 0.55f, 0.50f));
	}

	if (!m_ShiftRoarDone && t >= kPhaseShiftRoar)
	{
		m_ShiftRoarDone = true;
		m_Phase2 = true;

		// 咆哮で闘技場が崩れ、宇宙へ転移する
		Arena* arena = Manager::GetGameObject<Arena>();
		if (arena) arena->BeginSpaceTransition();

		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera)
		{
			camera->AddShake(0.55f, 0.8f);
			camera->AddFovKick(-0.10f);
		}
		BattleSound::PlayGlobal(BattleSe::Roar, 0.6f, 1.2f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.5f, 1.0f);

		EffectManager* effects = EffectManager::Get();
		if (effects)
		{
			effects->SpawnShockwave(m_Position, 8.0f, true);
			effects->SpawnEmbers(FromXM(m_Model.GetChestPosition()), 60, 1.6f, SparkStyle::Damage);
		}
		BattleHud::ShowNotice("PHASE 2", 1.8f);
		if (m_Variant == Variant::Phantom)
		{
			Subtitle::Show("……ここからが、虚無の剣だ。", 3.4f, "虚無の剣聖");
			BattleHud::FlashScreen(0.55f, 0.25f, 1.0f, 0.35f);
			Light* light = Manager::GetGameObject<Light>();
			if (light) light->SetBaseMood(0.32f, XMFLOAT3(0.75f, 0.60f, 1.0f));
			// 曲も変わる(「運命の果てに」。無ければそのまま)
			static char path[MAX_PATH];
			if (AreaSound::FindFile("audio\\BGM", "運命の果てに", path, MAX_PATH)) BattleBgm::ChangeTrack(path);
			m_SpecialNext = 0;          // 後半の最初は虚無の環
			m_SpecialCooldown = 2.0f;
		}
		else
		{
			Subtitle::Show("……面白い。ならば、星の果てで終わらせよう。", 3.8f, "黒鉄の騎士");
			BattleHud::FlashScreen(0.8f, 0.10f, 0.05f, 0.35f);
		}

		// 咆哮の風圧で近くのプレイヤーを押し返す
		Player* player = Manager::GetGameObject<Player>();
		if (player)
		{
			Vector3 p = player->GetPosition();
			Vector3 dir(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
			float len = dir.length();
			if (len < 7.0f && len > 0.001f) player->AddPush(dir * (1.0f / len) * 9.0f);
		}
	}

	// 咆哮の間はカメラを揺らし続ける
	if (m_ShiftRoarDone && t < kPhaseShiftRoarEnd)
	{
		m_ShiftShakeTimer -= dt;
		if (m_ShiftShakeTimer <= 0.0f)
		{
			m_ShiftShakeTimer = 0.25f;
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.28f, 0.3f);
		}
	}

	if (t >= kPhaseShiftDuration)
	{
		ChangeState(State::Idle);
		m_ActionCooldown = 0.6f;

		// 宇宙に着いたら、最初の虚無の兵を呼び出す(ラスボスだけ)
		if (!m_ShiftSummonDone && m_Variant == Variant::Final)
		{
			m_ShiftSummonDone = true;
			SummonMinions(3);
			m_SummonCooldown = kSummonCooldown;
		}
	}
}

// ---------------------------------------------------------------------------
// 大技の衝撃波(一定速度で広がるリング)。見た目(EffectManager)と同じ速さ・同じ時計で判定する
// ---------------------------------------------------------------------------
void Boss::SpawnRing(int index)
{
	if (index < 0 || index >= kRingCount) return;
	m_RingSpawned[index] = true;
	m_RingSpawnTime[index] = GameTime::Total();
	m_RingHitDone[index] = false;

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnDangerRing(m_RingCenter, kRingSpeed, RingMaxRadius(), XMFLOAT3(1.0f, 0.30f, 0.12f));
		if (index > 0) effects->SpawnDust(m_RingCenter, 6, 1.0f);
	}
	if (index > 0)
	{
		BattleSound::PlayGlobal(BattleSe::Impact, 0.8f + 0.1f * index, 0.8f);
		Camera* camera = Manager::GetGameObject<Camera>();
		if (camera) camera->AddShake(0.18f, 0.2f);
	}
}

void Boss::UpdateRings()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	Vector3 p = player->GetPosition();
	float dx = p.x - m_RingCenter.x;
	float dz = p.z - m_RingCenter.z;
	float dist = sqrtf(dx * dx + dz * dz);

	for (int i = 0; i < kRingCount; i++)
	{
		if (m_RingSpawnTime[i] < 0.0f || m_RingHitDone[i]) continue;
		if (m_State == State::Dead)
		{
			m_RingSpawnTime[i] = -1.0f;
			continue;
		}

		float radius = kRingSpeed * (GameTime::Total() - m_RingSpawnTime[i]);
		if (radius > RingMaxRadius())
		{
			m_RingSpawnTime[i] = -1.0f;
			continue;
		}

		if (fabsf(dist - radius) <= kRingHalfWidth + Player::kRadius)
		{
			m_RingHitDone[i] = true;

			Vector3 dir(dx, 0.0f, dz);
			if (dist < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
			dir.normalize();

			BossHitInfo info;
			info.damage = 85.0f * DamageScale();
			info.knockback = 7.0f;
			info.direction = dir;
			info.point = Vector3(p.x, 0.5f, p.z);
			info.hitId = m_RingHitIdBase + i;
			info.heavy = true;
			// 衝撃波はパリィされてもボスは崩れない(遠くにいるため)
			player->ReceiveBossAttack(info);
		}
	}
}

// ---------------------------------------------------------------------------
// フェーズ2: 虚無の兵の召喚・体力の再生
// ---------------------------------------------------------------------------
void Boss::SummonMinions(int count)
{
	Player* player = Manager::GetGameObject<Player>();
	Vector3 center = player ? player->GetPosition() : m_Position;

	// プレイヤーを囲むように、ボスとは反対側を中心に並べる
	Vector3 away(center.x - m_Position.x, 0.0f, center.z - m_Position.z);
	float baseAngle = (away.length() > 0.001f) ? atan2f(away.x, away.z) : 0.0f;
	for (int i = 0; i < count; i++)
	{
		float offset = (count > 1) ? ((float)i / (float)(count - 1) - 0.5f) * 2.4f : 0.0f;
		float a = baseAngle + offset;
		float r = RandomRange(4.5f, 5.5f);
		Vector3 pos(center.x + sinf(a) * r, 0.0f, center.z + cosf(a) * r);
		Minion::Spawn(pos, a + XM_PI);
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 tip = FromXM(m_Model.GetBladeTip());
		effects->SpawnColoredFlash(tip, 2.6f, XMFLOAT3(0.70f, 0.30f, 1.0f), 0.4f);
		effects->SpawnSparks(tip, Vector3(0.0f, 1.0f, 0.0f), 30, SparkStyle::Void, 1.1f);
	}
	BattleSound::PlayGlobal(BattleSe::Ultimate, 1.3f, 0.6f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(0.15f, 0.25f);
	BattleHud::ShowNotice("虚無の兵が現れた", 1.2f);
}

float Boss::GetRegenRate() const
{
	if (!IsRegenerating()) return 0.0f;
	return kRegenBase + kRegenPerMinion * (float)Minion::CountAlive();
}

void Boss::UpdateRegen(float dt)
{
	if (!IsRegenerating() || dt <= 0.0f || !Battle::IsFighting()) return;

	float rate = GetRegenRate();
	float before = m_Hp;
	m_Hp += rate * dt;
	if (m_Hp > m_MaxHp) m_Hp = m_MaxHp;
	m_RegenAccum += m_Hp - before;

	EffectManager* effects = EffectManager::Get();

	// 1秒ごとに「+N」を出す
	m_RegenNumberTimer -= dt;
	if (m_RegenNumberTimer <= 0.0f)
	{
		m_RegenNumberTimer = 1.0f;
		int amount = (int)(m_RegenAccum + 0.5f);
		m_RegenAccum = 0.0f;
		if (effects && amount > 0) effects->SpawnHealNumber(FromXM(m_Model.GetHeadPosition()) + Vector3(0.0f, 0.6f, 0.0f), amount);
	}

	// 体から緑の光が立ちのぼる(雑魚が多いほど多い)
	m_RegenFxTimer -= dt;
	if (m_RegenFxTimer <= 0.0f)
	{
		m_RegenFxTimer = 0.20f / (1.0f + 0.5f * (float)Minion::CountAlive());
		if (effects) effects->SpawnEmbers(FromXM(m_Model.GetChestPosition()), 1, 1.0f, SparkStyle::Heal);
	}
}

// ---------------------------------------------------------------------------
// オープニングの演技(OpeningDirectorが段階と時間を指定する)
// ---------------------------------------------------------------------------
BlockPose Boss::BuildOpeningPose() const
{
	float t = m_OpTime;
	switch ((OpeningPose)m_OpPose)
	{
	case OpeningPose::Dormant:
	{
		// うなだれて眠る: 頭を深く垂れ、ゆっくりした呼吸だけ
		BlockPose p = PlantedPose();
		p.head.x += 0.45f;
		p.body.x += 0.12f + sinf(m_Time * 0.8f) * 0.015f;
		p.bodyY -= 0.04f;
		return p;
	}
	case OpeningPose::Awaken:
	{
		BlockPose sleep = PlantedPose();
		sleep.head.x += 0.45f;
		sleep.body.x += 0.12f;
		sleep.bodyY -= 0.04f;
		BlockPose awake = PlantedPose();
		awake.head.x -= 0.10f; // 少し顔を上げてこちらを見る
		return BlockPose::Lerp(sleep, awake, SmoothStep01((t - 0.15f) / 1.1f));
	}
	case OpeningPose::Rise:
	{
		// 柄を握り直し(0～0.5) → 一気に引き抜いて構える(0.5～1.1)
		BlockPose grip = PlantedPose();
		grip.body.x += 0.15f;
		grip.bodyY -= 0.10f;
		BlockPose lift = BlockPose::Lerp(PlantedPose(), OverheadRaise(), 0.45f);
		if (t < 0.5f) return BlockPose::Lerp(PlantedPose(), grip, SmoothStep01(t / 0.5f));
		if (t < 0.8f) return BlockPose::Lerp(grip, lift, EaseOutCubic((t - 0.5f) / 0.3f));
		return BlockPose::Lerp(lift, StancePose(), SmoothStep01((t - 0.8f) / 0.5f));
	}
	case OpeningPose::Roar:
	{
		if (t < 0.35f) return BlockPose::Lerp(StancePose(), CrouchPose(), SmoothStep01(t / 0.35f));
		BlockPose roar = RoarPose();
		roar.body.z += sinf(m_Time * 40.0f) * 0.02f;
		return BlockPose::Lerp(CrouchPose(), roar, EaseOutCubic((t - 0.35f) / 0.2f));
	}
	case OpeningPose::Leap:
		return BlockPose::Lerp(CrouchPose(), OverheadHold(), EaseOutCubic(t / 0.35f));
	case OpeningPose::Slam:
		return BlockPose::Lerp(OverheadHold(), OverheadSlam(), EaseOutCubic(t / 0.12f));
	default:
		break;
	}
	return StancePose();
}

// ---------------------------------------------------------------------------
// 個体の設定
// ---------------------------------------------------------------------------
void Boss::SetVariant(Variant variant)
{
	m_Variant = variant;
	const BossProfile& pr = ProfileOf(variant);
	m_MaxHp = pr.hp;
	m_Hp = pr.hp;
	m_MaxBreak = pr.breakMax;
	m_Break = pr.breakMax;
	m_DrawScale = pr.scale;
	m_Model.SetStyle(MakeVariantStyle(variant));
	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_Yaw, m_DrawScale);
	m_Model.UpdateMatrices();
	if (variant == Variant::Phantom) m_Clone.SetStyle(MakeCloneStyle());
}

const char* Boss::GetName() const
{
	const BossProfile& pr = ProfileOf(m_Variant);
	if (m_Phase3 && m_Variant == Variant::Final) return "黒鉄の騎士 -終焉-";
	return m_Phase2 ? pr.rageName : pr.name;
}

float Boss::AttackSpeed() const
{
	return ProfileOf(m_Variant).attackSpeed * (m_Phase2 ? kPhase2Speed : 1.0f) * (m_Phase3 ? kPhase3Speed : 1.0f);
}

float Boss::MoveSpeedScale() const
{
	return ProfileOf(m_Variant).moveSpeed * (m_Phase2 ? kPhase2MoveSpeed : 1.0f) * (m_Phase3 ? kPhase3Speed : 1.0f);
}

float Boss::CooldownScale() const
{
	return ProfileOf(m_Variant).cooldown * (m_Phase2 ? 0.6f : 1.0f) * (m_Phase3 ? 0.85f : 1.0f);
}

float Boss::DamageScale() const
{
	return ProfileOf(m_Variant).damageScale;
}

// ===========================================================================
// 最終フェーズ・黒鉄の断罪(追加改修・最終強化指示書 7章: ラスボス専用の必殺技)
// ===========================================================================
void Boss::EnterPhase3()
{
	m_Phase3 = true;
	m_JudgeCooldown = 0.0f; // 次に行動できる時に、すぐ断罪を使う
	Subtitle::Show("……見せてやろう。黒鉄の断罪を。", 3.0f, "黒鉄の騎士");
	BattleSound::PlayGlobal(BattleSe::Roar, 0.75f, 1.2f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(0.35f, 0.8f);
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetBaseMood(0.30f, XMFLOAT3(1.0f, 0.40f, 0.42f));
	EffectManager* effects = EffectManager::Get();
	if (effects) effects->SpawnEmbers(FromXM(m_Model.GetChestPosition()), 60, 2.0f, SparkStyle::Damage);
	// 曲も最後の戦いの曲へ(「終焉の果てに見る夢」= stage3.mp3)
	BattleBgm::ChangeTrack("audio\\BGM\\stage3.mp3");
}

void Boss::UpdateJudgment(float t)
{
	Player* player = Manager::GetGameObject<Player>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	float speed = AttackSpeed();

	// 宙へ浮く → 浮いたまま → 降りる
	if (t < kJudgeRise) m_JumpY = kJudgeHover * SmoothStep01(t / kJudgeRise);
	else if (t < kJudgeFall) m_JumpY = kJudgeHover + 0.35f * sinf(t * 3.0f);
	else if (t < kJudgeSlam) m_JumpY = kJudgeHover * (1.0f - SmoothStep01((t - kJudgeFall) / (kJudgeSlam - kJudgeFall)));
	else m_JumpY = 0.0f;

	// 黒い剣: 予告の円をプレイヤーの足元に出し、少し遅れてそこへ落とす(見てから走れば避けられる)
	for (int k = 0; k < kJudgeStrikes; k++)
	{
		float strike = JudgeStrikeTime(k);
		if (!m_JudgeMarked[k] && t >= strike - kJudgeWarn)
		{
			m_JudgeMarked[k] = true;
			Vector3 p = player ? player->GetPosition() : m_Position;
			m_JudgeTarget[k] = Vector3(p.x, 0.0f, p.z);
			Arena::ClampToArena(m_JudgeTarget[k], 0.5f);
			if (effects) effects->SpawnTargetMarker(m_JudgeTarget[k], kJudgeRadius, kJudgeWarn / speed, XMFLOAT3(0.9f, 0.12f, 0.10f));
			BattleSound::PlayGlobal(BattleSe::Guard, 0.45f, 0.35f);
		}
		if (m_JudgeMarked[k] && !m_JudgeDone[k] && t >= strike)
		{
			m_JudgeDone[k] = true;
			Vector3 at = m_JudgeTarget[k];
			if (effects)
			{
				effects->SpawnShockwave(at, 4.0f, true);
				effects->SpawnSparks(at + Vector3(0.0f, 0.2f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 26, SparkStyle::Damage);
				effects->SpawnDebris(at, 10, 1.0f);
				effects->SpawnImpactFlash(at + Vector3(0.0f, 0.6f, 0.0f), 1.4f, true);
			}
			if (camera) camera->AddShake(0.28f, 0.25f);
			BattleSound::PlayGlobal(BattleSe::Impact, RandomRange(0.75f, 0.9f), 1.0f);

			if (player && !player->IsDead())
			{
				Vector3 pp = player->GetPosition();
				float dx = pp.x - at.x, dz = pp.z - at.z;
				if (dx * dx + dz * dz <= kJudgeRadius * kJudgeRadius)
				{
					Vector3 dir(dx, 0.0f, dz);
					if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
					dir.normalize();
					BossHitInfo info;
					info.damage = 85.0f * DamageScale();
					info.knockback = 6.0f;
					info.direction = dir;
					info.point = Vector3(pp.x, 0.6f, pp.z);
					info.hitId = m_JudgeHitBase + k;
					info.heavy = false;
					player->ReceiveBossAttack(info); // 遠くから落とす剣なので、パリィされてもボスは崩れない
				}
			}
		}
	}

	// 叩きつけ: 着地点から衝撃波を3回広げる(大技と同じ仕組み)
	if (!m_JudgeSlamDone && t >= kJudgeSlam)
	{
		m_JudgeSlamDone = true;
		m_RingCenter = m_Position;
		m_RingHitIdBase = s_NextHitId;
		s_NextHitId += kRingCount;
		for (int i = 0; i < kRingCount; i++)
		{
			m_RingSpawned[i] = false;
			m_RingHitDone[i] = false;
			m_RingSpawnTime[i] = -1.0f;
		}
		SpawnRing(0);
		if (effects)
		{
			effects->SpawnShockwave(m_Position, 9.0f, true);
			effects->SpawnDust(m_Position, 20, 1.6f);
			effects->SpawnDebris(m_Position, 22, 1.4f);
		}
		if (camera) camera->AddShake(0.5f, 0.5f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.6f, 1.2f);
	}
	if (m_JudgeSlamDone)
	{
		for (int i = 1; i < kRingCount; i++)
		{
			if (!m_RingSpawned[i] && t >= kJudgeSlam + (kRingTimes[i] - kRingTimes[0])) SpawnRing(i);
		}
	}
}

void Boss::DrawJudgment() const
{
	// 落ちてくる黒い剣(刃と鍔)。落ちる直前に空から降り、地面に刺さってしばらく残る
	if (m_State != State::Attack || m_AttackKind != AttackKind::Judgment) return;
	float t = m_AttackTime;
	for (int k = 0; k < kJudgeStrikes; k++)
	{
		if (!m_JudgeMarked[k]) continue;
		float rel = t - JudgeStrikeTime(k);
		if (rel < -0.35f || rel > 1.1f) continue;
		float bottom = (rel < 0.0f) ? -rel / 0.35f * 14.0f : -0.6f;   // 刃の先の高さ(刺さると少し埋まる)
		const float len = 4.6f;
		Vector3 at = m_JudgeTarget[k];
		float yaw = (float)k * 1.1f;
		float glow = (rel < 0.0f) ? 0.8f : 0.8f * (1.0f - rel / 1.1f);
		BlockMesh::DrawBox(XMFLOAT3(at.x, bottom + len * 0.5f, at.z), XMFLOAT3(0.34f, len, 0.10f), yaw,
			XMFLOAT4(0.10f, 0.09f, 0.11f, 1.0f), XMFLOAT3(0.55f * glow, 0.06f * glow, 0.02f * glow));
		BlockMesh::DrawBox(XMFLOAT3(at.x, bottom + len + 0.08f, at.z), XMFLOAT3(1.2f, 0.18f, 0.24f), yaw,
			XMFLOAT4(0.16f, 0.14f, 0.16f, 1.0f), XMFLOAT3(0.30f * glow, 0.03f * glow, 0.0f));
		BlockMesh::DrawBox(XMFLOAT3(at.x, bottom + len + 0.65f, at.z), XMFLOAT3(0.16f, 1.0f, 0.16f), yaw,
			XMFLOAT4(0.25f, 0.06f, 0.05f, 1.0f));
	}
}

// ===========================================================================
// 裏ボス「虚無の剣聖」(追加改修・最終強化指示書 9章: 裏ボスは専用の攻撃と演出を持つ)
//   瞬間移動 / 幻影連斬 / 次元斬 / 虚無の環。どれも予告(線・環)を見てから避けられる
// ===========================================================================
void Boss::PhantomBlink()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	Vector3 p = player->GetPosition();
	Vector3 d(p.x - m_Position.x, 0.0f, p.z - m_Position.z);
	float len = d.length();
	if (len < 0.01f) return;
	d = d * (1.0f / len);

	EffectManager* effects = EffectManager::Get();
	if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(0.60f, 0.35f, 1.0f), 0.45f);   // 元の場所に残像

	// プレイヤーの向こう側(背後)へ
	Vector3 to = p + d * 2.6f;
	Arena::ClampToArena(to, kRadius);
	m_Position = to;
	m_Yaw = atan2f(p.x - to.x, p.z - to.z);

	if (effects)
	{
		effects->SpawnColoredFlash(to + Vector3(0.0f, 1.4f, 0.0f), 1.8f, XMFLOAT3(0.60f, 0.40f, 1.0f), 0.3f);
		effects->SpawnSparks(to + Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 16, SparkStyle::Void, 0.8f);
	}
	BattleSound::PlayGlobal(BattleSe::Dodge, 0.7f, 0.9f);
}

void Boss::UpdatePhantomSpecial(float t)
{
	Player* player = Manager::GetGameObject<Player>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	Vector3 pp = player ? player->GetPosition() : m_Position;
	bool alive = player && !player->IsDead();

	// 離れた所から当てる攻撃(パリィされても剣聖は崩れない)
	auto hitPlayer = [&](const Vector3& from, float damage, float knock, int hitId, bool heavy)
	{
		if (!alive) return;
		Vector3 dir(pp.x - from.x, 0.0f, pp.z - from.z);
		if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
		dir.normalize();
		BossHitInfo info;
		info.damage = damage * DamageScale();
		info.knockback = knock;
		info.direction = dir;
		info.point = Vector3(pp.x, 1.0f, pp.z);
		info.hitId = hitId;
		info.heavy = heavy;
		player->ReceiveBossAttack(info);
	};

	if (m_AttackKind == AttackKind::PhantomClones)
	{
		Vector3 toP(pp.x - m_Position.x, 0.0f, pp.z - m_Position.z);
		float baseAng = (toP.length() > 0.01f) ? atan2f(toP.x, toP.z) : m_Yaw;
		const float offsets[kCloneCount] = { XM_PIDIV2, -XM_PIDIV2, XM_PI };   // プレイヤーの左・右・向こう側
		for (int k = 0; k < kCloneCount; k++)
		{
			if (!m_CloneMarked[k] && t >= kCloneAppear[k])
			{
				// 分身が現れる: プレイヤーを狙う線を予告する
				m_CloneMarked[k] = true;
				float a = baseAng + offsets[k] + RandomRange(-0.3f, 0.3f);
				Vector3 start(pp.x + sinf(a) * kCloneDist, 0.0f, pp.z + cosf(a) * kCloneDist);
				Arena::ClampToArena(start, 1.0f);
				Vector3 dir(pp.x - start.x, 0.0f, pp.z - start.z);
				if (dir.length() < 0.01f) dir = Vector3(0.0f, 0.0f, 1.0f);
				dir.normalize();
				m_CloneStart[k] = start;
				m_CloneDir[k] = dir;
				if (effects)
				{
					effects->SpawnColoredFlash(start + Vector3(0.0f, 1.2f, 0.0f), 1.6f, XMFLOAT3(0.60f, 0.40f, 1.0f), 0.35f);
					effects->SpawnSparks(start + Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 14, SparkStyle::Void, 0.8f);
				}
				BattleSound::PlayGlobal(BattleSe::Dodge, 0.5f, 0.8f);
			}
			float dashAt = kCloneAppear[k] + kCloneWarn;
			if (m_CloneMarked[k] && !m_CloneDashSound[k] && t >= dashAt)
			{
				m_CloneDashSound[k] = true;
				BattleSound::PlayGlobal(BattleSe::BossSwing, 0.75f, 1.0f);
				if (camera) camera->AddShake(0.12f, 0.15f);
			}
			if (m_CloneMarked[k] && !m_CloneHit[k] && t >= dashAt && t <= dashAt + kCloneDash + 0.02f)
			{
				// 駆け抜けた所(始点から今の位置まで)の近くにいたら当たる
				float u = Saturate((t - dashAt) / kCloneDash);
				const Vector3& s = m_CloneStart[k];
				const Vector3& d = m_CloneDir[k];
				float along = (pp.x - s.x) * d.x + (pp.z - s.z) * d.z;
				if (along < 0.0f) along = 0.0f;
				if (along > kCloneLength * u) along = kCloneLength * u;
				float cx = s.x + d.x * along - pp.x, cz = s.z + d.z * along - pp.z;
				if (cx * cx + cz * cz <= (kCloneHalfWidth + Player::kRadius) * (kCloneHalfWidth + Player::kRadius))
				{
					m_CloneHit[k] = true;
					hitPlayer(s, 90.0f, 6.0f, m_SpecialHitBase + k, false);
				}
			}
		}
		return;
	}

	if (m_AttackKind == AttackKind::DimensionCut)
	{
		for (int w = 0; w < 2; w++)
		{
			int first = (w == 0) ? 0 : 3;
			int count = (w == 0) ? 3 : 2;
			if (!m_CutMarked[first] && t >= kCutMark[w])
			{
				// プレイヤーの足元を通る線を、向きを変えて何本か予告する
				float base = RandomRange(0.0f, XM_PI);
				for (int i = 0; i < count; i++)
				{
					m_CutMarked[first + i] = true;
					m_CutCenter[first + i] = Vector3(pp.x, 0.0f, pp.z);
					m_CutYaw[first + i] = base + (float)i * XM_PI / (float)count;
				}
				if (effects) effects->SpawnTargetMarker(Vector3(pp.x, 0.0f, pp.z), 1.3f, kCutTime[w] - kCutMark[w], XMFLOAT3(0.65f, 0.35f, 1.0f));
				BattleSound::PlayGlobal(BattleSe::Guard, 0.45f, 0.4f);
			}
			if (m_CutMarked[first] && !m_CutDone[first] && t >= kCutTime[w])
			{
				// 斬る: 線の上にいたら当たる(交わる所に立ち止まっていても1回だけ)
				bool hit = false;
				for (int i = 0; i < count; i++)
				{
					int n = first + i;
					m_CutDone[n] = true;
					Vector3 dir(sinf(m_CutYaw[n]), 0.0f, cosf(m_CutYaw[n]));
					float dx = pp.x - m_CutCenter[n].x, dz = pp.z - m_CutCenter[n].z;
					float along = dx * dir.x + dz * dir.z;
					float side = fabsf(dx * dir.z - dz * dir.x);
					if (fabsf(along) <= kCutLength * 0.5f && side <= kCutHalfWidth + Player::kRadius) hit = true;
					if (effects)
					{
						for (int j = -2; j <= 2; j++)
						{
							Vector3 at = m_CutCenter[n] + dir * (4.5f * (float)j);
							effects->SpawnSparks(at + Vector3(0.0f, 0.3f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 8, SparkStyle::Void, 0.9f);
						}
					}
				}
				if (effects) effects->SpawnImpactFlash(m_CutCenter[first] + Vector3(0.0f, 0.8f, 0.0f), 1.6f, true);
				if (hit) hitPlayer(m_CutCenter[first], 95.0f, 7.0f, m_SpecialHitBase + 3 + w, true);
				if (camera) camera->AddShake(0.32f, 0.3f);
				BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.6f, 1.0f);
				BattleSound::PlayGlobal(BattleSe::Impact, 0.9f, 0.9f);
			}
		}
		return;
	}

	if (m_AttackKind == AttackKind::VoidRing)
	{
		if (!m_VoidBlinkDone && t >= kVoidBlink)
		{
			// 闘技場の中央へ跳ぶ
			m_VoidBlinkDone = true;
			if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(0.60f, 0.35f, 1.0f), 0.45f);
			m_Position = Vector3(0.0f, 0.0f, 0.0f);
			m_VoidCenter = m_Position;
			if (effects)
			{
				effects->SpawnColoredFlash(Vector3(0.0f, 1.6f, 0.0f), 2.4f, XMFLOAT3(0.60f, 0.40f, 1.0f), 0.4f);
				effects->SpawnShockwave(m_Position, 5.0f, false);
			}
			BattleSound::PlayGlobal(BattleSe::Dodge, 0.55f, 1.0f);
		}
		for (int r = 0; r < 2; r++)
		{
			if (!m_VoidStarted[r] && t >= kVoidRingStart[r])
			{
				// 外から縮んでくる環。3か所に隙間がある(そこを抜ければ当たらない)
				m_VoidStarted[r] = true;
				float base = RandomRange(0.0f, XM_2PI);
				for (int g = 0; g < 3; g++) m_VoidGap[r][g] = base + (float)g * XM_2PI / 3.0f + RandomRange(-0.4f, 0.4f);
				BattleSound::PlayGlobal(BattleSe::Roar, 0.55f + 0.1f * r, 0.6f);
				if (camera) camera->AddShake(0.15f, 0.3f);
			}
			if (!m_VoidStarted[r] || m_VoidHit[r] || !alive) continue;
			float radius = VoidRingRadius(t, kVoidRingStart[r]);
			if (radius < 0.3f) { m_VoidHit[r] = true; continue; }
			float dx = pp.x - m_VoidCenter.x, dz = pp.z - m_VoidCenter.z;
			float dist = sqrtf(dx * dx + dz * dz);
			if (fabsf(dist - radius) > kVoidRingHalfWidth + Player::kRadius) continue;
			// 隙間の中にいれば当たらない
			float ang = atan2f(dx, dz);
			bool inGap = false;
			for (int g = 0; g < 3; g++)
			{
				float diff = ang - m_VoidGap[r][g];
				while (diff > XM_PI) diff -= XM_2PI;
				while (diff < -XM_PI) diff += XM_2PI;
				if (fabsf(diff) * dist <= kVoidGapHalf * radius + 0.2f) inGap = true;
			}
			if (inGap) continue;
			m_VoidHit[r] = true;
			hitPlayer(m_VoidCenter, 80.0f, 6.0f, m_SpecialHitBase + 5 + r, true);
		}
		if (!m_VoidBurstDone && t >= kVoidBurst)
		{
			// 最後に外へ広がる衝撃波(大技と同じ仕組み)
			m_VoidBurstDone = true;
			m_RingCenter = m_VoidCenter;
			m_RingHitIdBase = s_NextHitId;
			s_NextHitId += kRingCount;
			for (int i = 0; i < kRingCount; i++)
			{
				m_RingSpawned[i] = false;
				m_RingHitDone[i] = false;
				m_RingSpawnTime[i] = -1.0f;
			}
			SpawnRing(0);
			if (effects)
			{
				effects->SpawnShockwave(m_VoidCenter, 9.0f, true);
				effects->SpawnSparks(m_VoidCenter + Vector3(0.0f, 0.3f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 40, SparkStyle::Void, 1.2f);
			}
			if (camera) camera->AddShake(0.45f, 0.45f);
			BattleSound::PlayGlobal(BattleSe::Impact, 0.6f, 1.2f);
		}
	}
}

void Boss::DrawPhantomFx()
{
	if (m_State != State::Attack || !IsPhantomSpecial(m_AttackKind)) return;
	const float t = m_AttackTime;
	BlockMesh::Begin();

	if (m_AttackKind == AttackKind::PhantomClones)
	{
		for (int k = 0; k < kCloneCount; k++)
		{
			if (!m_CloneMarked[k]) continue;
			float dashAt = kCloneAppear[k] + kCloneWarn;
			float rel = t - dashAt;
			if (rel > kCloneDash + 0.35f) continue;
			const Vector3& s = m_CloneStart[k];
			const Vector3& d = m_CloneDir[k];
			float yaw = atan2f(d.x, d.z);

			// 予告の線(駆け抜ける道)。だんだん太く、明るくなる
			if (rel < kCloneDash)
			{
				float warn = Saturate((t - kCloneAppear[k]) / kCloneWarn);
				float pulse = 0.7f + 0.3f * sinf(t * 28.0f);
				Vector3 mid = s + d * (kCloneLength * 0.5f);
				BlockMesh::DrawBox(XMFLOAT3(mid.x, 0.05f, mid.z), XMFLOAT3(0.10f + 0.30f * warn, 0.03f, kCloneLength), yaw,
					XMFLOAT4(0.15f, 0.05f, 0.25f, 1.0f), XMFLOAT3((0.30f + 0.5f * warn) * pulse, 0.12f * pulse, (0.60f + 0.6f * warn) * pulse));
			}

			// 分身(駆け抜けた後は縮んで消える)
			float u = Saturate(rel / kCloneDash);
			Vector3 pos = s + d * (kCloneLength * (rel < 0.0f ? 0.0f : u));
			float fade = (rel > kCloneDash) ? 1.0f - (rel - kCloneDash) / 0.35f : 1.0f;
			BlockPose pose = (rel < 0.0f) ? ChargeWindupPose() : ChargeDashPose();
			m_Clone.SetTransform(XMFLOAT3(pos.x, 0.0f, pos.z), yaw, m_DrawScale * 0.95f * (0.3f + 0.7f * fade));
			m_Clone.SetPose(pose);
			m_Clone.UpdateMatrices();
			m_Clone.Draw(XMFLOAT3(0.30f * fade, 0.10f * fade, 0.55f * fade));
			BlockMesh::Begin();
		}
		return;
	}

	if (m_AttackKind == AttackKind::DimensionCut)
	{
		for (int i = 0; i < kCutCount; i++)
		{
			if (!m_CutMarked[i]) continue;
			int w = (i < 3) ? 0 : 1;
			float rel = t - kCutTime[w];
			if (rel > 0.45f) continue;
			XMFLOAT3 c(m_CutCenter[i].x, 0.05f, m_CutCenter[i].z);
			float yaw = m_CutYaw[i];
			if (rel < 0.0f)
			{
				// 予告: 床を走る細い光の線(斬る直前は強く脈打つ)
				float warn = Saturate((t - kCutMark[w]) / (kCutTime[w] - kCutMark[w]));
				float pulse = 0.6f + 0.4f * sinf(t * (18.0f + 30.0f * warn));
				BlockMesh::DrawBox(c, XMFLOAT3(0.06f + 0.14f * warn, 0.02f, kCutLength), yaw, XMFLOAT4(0.15f, 0.05f, 0.25f, 1.0f),
					XMFLOAT3(0.45f * warn * pulse + 0.1f, 0.25f * warn * pulse, 1.0f * warn * pulse + 0.2f));
			}
			else
			{
				// 斬った瞬間: 空間の裂け目(白く光る壁)が細くなって消える
				float k = 1.0f - rel / 0.45f;
				BlockMesh::DrawBox(XMFLOAT3(c.x, 2.2f * k + 0.1f, c.z), XMFLOAT3(0.04f + 0.20f * k, 4.4f * k + 0.1f, kCutLength), yaw,
					XMFLOAT4(0.9f, 0.85f, 1.0f, 1.0f), XMFLOAT3(1.6f * k, 1.4f * k, 2.0f * k));
				BlockMesh::DrawBox(c, XMFLOAT3(1.6f * k, 0.03f, kCutLength), yaw, XMFLOAT4(0.3f, 0.1f, 0.5f, 1.0f),
					XMFLOAT3(0.6f * k, 0.3f * k, 1.2f * k));
			}
		}
		return;
	}

	if (m_AttackKind == AttackKind::VoidRing)
	{
		for (int r = 0; r < 2; r++)
		{
			if (!m_VoidStarted[r]) continue;
			float radius = VoidRingRadius(t, kVoidRingStart[r]);
			if (radius < 0.3f) continue;
			const int segs = 72;
			float segLen = XM_2PI * radius / (float)segs * 1.05f;
			float pulse = 0.75f + 0.25f * sinf(t * 10.0f + r);
			for (int s = 0; s < segs; s++)
			{
				float a = (float)s / (float)segs * XM_2PI;
				bool gap = false;
				for (int g = 0; g < 3; g++)
				{
					float diff = a - m_VoidGap[r][g];
					while (diff > XM_PI) diff -= XM_2PI;
					while (diff < -XM_PI) diff += XM_2PI;
					if (fabsf(diff) <= kVoidGapHalf) gap = true;
				}
				if (gap) continue;
				XMFLOAT3 p(m_VoidCenter.x + sinf(a) * radius, 0.0f, m_VoidCenter.z + cosf(a) * radius);
				BlockMesh::DrawBox(XMFLOAT3(p.x, 0.7f, p.z), XMFLOAT3(segLen, 1.4f, 0.16f), a, XMFLOAT4(0.20f, 0.08f, 0.35f, 1.0f),
					XMFLOAT3(0.55f * pulse, 0.25f * pulse, 1.10f * pulse));
				BlockMesh::DrawBox(XMFLOAT3(p.x, 0.04f, p.z), XMFLOAT3(segLen, 0.04f, 1.1f), a, XMFLOAT4(0.10f, 0.04f, 0.18f, 1.0f),
					XMFLOAT3(0.30f * pulse, 0.12f * pulse, 0.60f * pulse));
			}
		}
	}
}
