// Player.cpp
#include "main.h"
#include "Player.h"
#include "manager.h"
#include "Input.h"
#include "camera.h"
#include "boss.h"
#include "arena.h"
#include "blockMesh.h"
#include "effectManager.h"
#include "battleSound.h"
#include "gameTime.h"
#include "battleHud.h"
#include "battle.h"
#include "light.h"
#include "minion.h"
#include "goblin.h"
#include "breakable.h"
#include "progress.h"
#include "gameFlow.h"
#include <cmath>
#include <cstdio>

using namespace Combat;

int Player::s_NextHitId = 1;

namespace
{
	// ---- ポーズ作成ヘルパー ------------------------------------------------
	struct PoseKey
	{
		float time;
		BlockPose pose;
		int ease; // このキーから次のキーへの補間: 0=なめらか, 1=速く始まる(斬撃), 2=ゆっくり始まる
	};

	BlockPose MakePose(XMFLOAT3 body, XMFLOAT3 head, XMFLOAT3 armL, XMFLOAT3 armR,
		float legL, float legR, XMFLOAT3 weapon, float bodyY, float bodyForward)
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

	// 構え: 両手で大剣を前に向ける(仕様書4.1 Idle)
	BlockPose GuardPose()
	{
		return MakePose(
			XMFLOAT3(0.08f, -0.15f, 0.0f),   // body
			XMFLOAT3(0.0f, 0.15f, 0.0f),     // head
			XMFLOAT3(-0.95f, 0.45f, -0.10f), // armL
			XMFLOAT3(-0.85f, -0.35f, 0.10f), // armR
			-0.22f, 0.18f,                   // legs
			XMFLOAT3(1.95f, 0.0f, 0.0f),     // weapon
			-0.05f, 0.0f);
	}

	BlockPose SampleKeys(const PoseKey* keys, int count, float t)
	{
		if (t <= keys[0].time) return keys[0].pose;
		for (int i = 0; i < count - 1; i++)
		{
			const PoseKey& a = keys[i];
			const PoseKey& b = keys[i + 1];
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

	// ---- 1段目: 右から左への横斬り ----
	BlockPose Combo1Pose(float t)
	{
		static bool init = false;
		static PoseKey keys[5];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, GuardPose(), 0 };
			keys[1] = { 0.10f, MakePose(XMFLOAT3(0.05f, 0.60f, 0.0f), XMFLOAT3(0.0f, -0.40f, 0.0f),
				XMFLOAT3(-1.20f, 0.90f, 0.0f), XMFLOAT3(-1.35f, 0.70f, 0.20f), -0.35f, 0.30f,
				XMFLOAT3(2.75f, 0.0f, 0.15f), -0.10f, 0.0f), 1 };
			keys[2] = { 0.24f, MakePose(XMFLOAT3(0.12f, -0.70f, 0.0f), XMFLOAT3(0.0f, 0.50f, 0.0f),
				XMFLOAT3(-1.30f, -0.60f, 0.0f), XMFLOAT3(-1.45f, -1.00f, -0.10f), -0.55f, 0.40f,
				XMFLOAT3(2.75f, 0.0f, 0.15f), -0.15f, 0.12f), 0 };
			keys[3] = { 0.40f, MakePose(XMFLOAT3(0.10f, -0.60f, 0.0f), XMFLOAT3(0.0f, 0.45f, 0.0f),
				XMFLOAT3(-1.20f, -0.55f, 0.0f), XMFLOAT3(-1.25f, -0.90f, -0.05f), -0.50f, 0.35f,
				XMFLOAT3(2.70f, 0.0f, 0.10f), -0.12f, 0.10f), 0 };
			keys[4] = { 0.52f, GuardPose(), 0 };
		}
		return SampleKeys(keys, 5, t);
	}

	// ---- 2段目: 左から右へ、少し斜め上へ斬り上げる ----
	BlockPose Combo2Pose(float t)
	{
		static bool init = false;
		static PoseKey keys[5];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, MakePose(XMFLOAT3(0.10f, -0.60f, 0.0f), XMFLOAT3(0.0f, 0.45f, 0.0f),
				XMFLOAT3(-1.20f, -0.60f, 0.0f), XMFLOAT3(-1.20f, -0.90f, -0.10f), -0.45f, 0.35f,
				XMFLOAT3(2.75f, 0.0f, 0.0f), -0.12f, 0.0f), 0 };
			keys[1] = { 0.11f, MakePose(XMFLOAT3(0.05f, -0.80f, 0.0f), XMFLOAT3(0.0f, 0.50f, 0.0f),
				XMFLOAT3(-1.05f, -0.75f, 0.0f), XMFLOAT3(-1.15f, -1.05f, -0.35f), -0.40f, 0.35f,
				XMFLOAT3(2.60f, 0.0f, -0.50f), -0.12f, 0.0f), 1 };
			keys[2] = { 0.26f, MakePose(XMFLOAT3(0.10f, 0.75f, 0.0f), XMFLOAT3(0.0f, -0.45f, 0.0f),
				XMFLOAT3(-1.70f, 1.10f, 0.0f), XMFLOAT3(-1.85f, 0.85f, 0.35f), 0.35f, -0.50f,
				XMFLOAT3(2.60f, 0.0f, 0.50f), -0.10f, 0.14f), 0 };
			keys[3] = { 0.42f, MakePose(XMFLOAT3(0.08f, 0.65f, 0.0f), XMFLOAT3(0.0f, -0.40f, 0.0f),
				XMFLOAT3(-1.60f, 1.00f, 0.0f), XMFLOAT3(-1.75f, 0.75f, 0.30f), 0.30f, -0.45f,
				XMFLOAT3(2.60f, 0.0f, 0.50f), -0.08f, 0.10f), 0 };
			keys[4] = { 0.58f, GuardPose(), 0 };
		}
		return SampleKeys(keys, 5, t);
	}

	// ---- 3段目: 振りかぶって叩きつける(衝撃波) ----
	BlockPose Combo3Pose(float t)
	{
		static bool init = false;
		static PoseKey keys[6];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, GuardPose(), 2 };
			keys[1] = { 0.22f, MakePose(XMFLOAT3(-0.30f, 0.0f, 0.0f), XMFLOAT3(0.0f, 0.0f, 0.0f),
				XMFLOAT3(-2.70f, 0.25f, -0.10f), XMFLOAT3(-2.70f, -0.20f, 0.10f), -0.30f, 0.25f,
				XMFLOAT3(3.05f, 0.0f, 0.0f), 0.02f, 0.0f), 0 };
			keys[2] = { 0.29f, MakePose(XMFLOAT3(-0.36f, 0.0f, 0.0f), XMFLOAT3(0.0f, 0.0f, 0.0f),
				XMFLOAT3(-2.85f, 0.25f, -0.10f), XMFLOAT3(-2.85f, -0.20f, 0.10f), -0.30f, 0.25f,
				XMFLOAT3(3.10f, 0.0f, 0.0f), 0.04f, 0.0f), 1 };
			keys[3] = { 0.38f, MakePose(XMFLOAT3(0.55f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
				XMFLOAT3(-1.60f, 0.25f, 0.0f), XMFLOAT3(-1.55f, -0.15f, 0.0f), -0.75f, 0.55f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.32f, 0.25f), 0 };
			keys[4] = { 0.62f, MakePose(XMFLOAT3(0.48f, 0.0f, 0.0f), XMFLOAT3(-0.30f, 0.0f, 0.0f),
				XMFLOAT3(-1.50f, 0.25f, 0.0f), XMFLOAT3(-1.45f, -0.15f, 0.0f), -0.70f, 0.50f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.28f, 0.22f), 0 };
			keys[5] = { 0.88f, GuardPose(), 0 };
		}
		return SampleKeys(keys, 6, t);
	}

	// ---- 強攻撃: 大きく構えて一瞬止まり、全力で叩きつける(仕様書6.2) ----
	BlockPose HeavyPose(float t)
	{
		static bool init = false;
		static PoseKey keys[6];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, GuardPose(), 2 };
			keys[1] = { 0.35f, MakePose(XMFLOAT3(-0.35f, 0.35f, 0.0f), XMFLOAT3(0.0f, -0.30f, 0.0f),
				XMFLOAT3(-2.75f, 0.40f, -0.10f), XMFLOAT3(-2.75f, 0.10f, 0.25f), -0.45f, 0.45f,
				XMFLOAT3(3.10f, 0.0f, 0.0f), 0.0f, 0.0f), 0 };
			keys[2] = { 0.58f, MakePose(XMFLOAT3(-0.42f, 0.30f, 0.0f), XMFLOAT3(0.0f, -0.30f, 0.0f),
				XMFLOAT3(-2.90f, 0.40f, -0.10f), XMFLOAT3(-2.90f, 0.10f, 0.25f), -0.45f, 0.45f,
				XMFLOAT3(3.15f, 0.0f, 0.0f), 0.02f, 0.0f), 1 };
			keys[3] = { 0.70f, MakePose(XMFLOAT3(0.65f, -0.05f, 0.0f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
				XMFLOAT3(-1.70f, 0.25f, 0.0f), XMFLOAT3(-1.65f, -0.10f, 0.0f), -0.85f, 0.60f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.38f, 0.30f), 0 };
			keys[4] = { 1.00f, MakePose(XMFLOAT3(0.58f, -0.05f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
				XMFLOAT3(-1.60f, 0.25f, 0.0f), XMFLOAT3(-1.55f, -0.10f, 0.0f), -0.80f, 0.55f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.34f, 0.26f), 0 };
			keys[5] = { 1.25f, GuardPose(), 0 };
		}
		return SampleKeys(keys, 6, t);
	}

	// ---- 回避・ガード・被弾(STEP05～07) ----
	const float kDodgeDuration = 0.42f;
	const float kDodgeSpeed = 15.0f;
	const float kDodgeInvulnStart = 0.02f;  // 無敵時間(仕様書7章「短時間の無敵時間」)
	const float kDodgeInvulnEnd = 0.30f;
	const float kDodgeChargeTime = 0.8f;    // 回避1回分が回復するまでの時間(連続使用の制限)
	const float kDodgeAttackCancel = 0.24f; // ここから先は回避→攻撃に繋げられる
	const float kGuardMoveSpeed = 2.3f;
	const float kParryWindow = 0.20f;       // Shiftを押してからこの時間内に攻撃を受けるとパリィ
	const float kCounterDuration = 1.5f;    // パリィ後の反撃チャンス
	const float kKnockdownDuration = 1.5f;

	// 緊急回避
	const float kEscapeDuration = 0.50f;
	const float kEscapeSpeed = 13.0f;
	const float kEscapeAttackCancel = 0.30f; // ここから反撃に移れる
	const float kEscapeRadius = 4.5f;        // 衝撃波で押し返す範囲

	// ジャスト回避
	const float kJustDodgeWindow = 0.16f;    // 回避を押してからこの時間内に攻撃が来たらジャスト
	const float kWitchEnemyScale = 0.25f;    // 敵の時間の速さ
	const float kWitchDamageBonus = 1.3f;    // スロー中の攻撃のダメージ倍率

	// ---- 武器スキル・必殺技(STEP09) ----
	const float kUltDashStart = 0.90f;
	const float kUltDashEnd = 1.05f;
	const float kUltSlashInterval = 0.14f;  // 高速連続斬撃の1振りの長さ
	const int kUltSlashCount = 6;
	const float kUltRaiseStart = 1.94f;
	const float kUltSlamStart = 2.45f;
	const float kUltFinalHit = 2.58f;
	const float kUltRelease = 3.00f;
	const float kUltEnd = 3.40f;

	// 星墜の砲撃: 照準 → 頭上に砲台 → 充填 → 光線 → 爆発
	// 星墜の砲撃(カット割り): 剣を掲げる → 宇宙の衛星砲が展開(見上げ) → 衛星の後ろから地上を狙う → 横から光線 → 着弾
	const float kCanAim = 0.90f;         // カット1: 空を見上げる。衛星砲が翼を広げる
	const float kCanCut2 = 2.30f;        // カット2: 衛星の後ろから地上の標的を狙う(充填)
	const float kCanBeam = 3.30f;        // カット3: 横から。光線が空から落ちる
	const float kCanBlast = 4.05f;       // 着弾・大爆発(いつものカメラに戻す)
	const float kCanRelease = 4.70f;
	const float kCanEnd = 5.10f;
	const float kCanHeight = 92.0f;      // 衛星砲の高さ(宇宙)
	const int kCanBeamTicks = 6;
	const int kCanStars = 90;

	// ルイン・ブレイク: 剣が現れる → 敵を囲む → 次々に貫く → 踏み込み → 一閃
	const int kRuinSwords = 8;
	const float kRuinFly = 0.80f;
	const float kRuinSurround = 1.20f;
	const float kRuinPierce = 1.30f;
	const float kRuinPierceGap = 0.11f;
	const float kRuinDash = 2.25f;
	const float kRuinDashEnd = 2.40f;
	const float kRuinSlash = 2.55f;
	const float kRuinRelease = 3.10f;
	const float kRuinEnd = 3.50f;

	// ---- 武器スキル(Q): 跳び上がって叩きつける ----
	BlockPose SkillPose(float t)
	{
		static bool init = false;
		static PoseKey keys[6];
		if (!init)
		{
			init = true;
			keys[0] = { 0.00f, GuardPose(), 0 };
			keys[1] = { 0.15f, MakePose(XMFLOAT3(0.35f, 0.0f, 0.0f), XMFLOAT3(-0.30f, 0.0f, 0.0f),
				XMFLOAT3(-1.80f, 0.25f, -0.10f), XMFLOAT3(-1.80f, -0.20f, 0.10f), -0.60f, 0.50f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.35f, 0.0f), 1 };
			keys[2] = { 0.45f, MakePose(XMFLOAT3(-0.35f, 0.0f, 0.0f), XMFLOAT3(-0.10f, 0.0f, 0.0f),
				XMFLOAT3(-2.95f, 0.25f, -0.10f), XMFLOAT3(-2.95f, -0.20f, 0.10f), -0.90f, -0.30f,
				XMFLOAT3(3.10f, 0.0f, 0.0f), 0.10f, 0.0f), 1 };
			keys[3] = { 0.70f, MakePose(XMFLOAT3(0.65f, -0.05f, 0.0f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
				XMFLOAT3(-1.70f, 0.25f, 0.0f), XMFLOAT3(-1.65f, -0.10f, 0.0f), -0.85f, 0.60f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.38f, 0.30f), 0 };
			keys[4] = { 1.00f, MakePose(XMFLOAT3(0.58f, -0.05f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
				XMFLOAT3(-1.60f, 0.25f, 0.0f), XMFLOAT3(-1.55f, -0.10f, 0.0f), -0.80f, 0.55f,
				XMFLOAT3(3.00f, 0.0f, 0.0f), -0.34f, 0.26f), 0 };
			keys[5] = { 1.25f, GuardPose(), 0 };
		}
		return SampleKeys(keys, 6, t);
	}

	// 必殺技の溜め: 剣を体の前に立てて構える
	BlockPose UltChargePose()
	{
		return MakePose(XMFLOAT3(-0.10f, 0.0f, 0.0f), XMFLOAT3(-0.15f, 0.0f, 0.0f),
			XMFLOAT3(-2.20f, 0.25f, -0.10f), XMFLOAT3(-2.20f, -0.20f, 0.10f), -0.40f, 0.35f,
			XMFLOAT3(3.10f, 0.0f, 0.0f), -0.10f, 0.0f);
	}

	// 回避: 低く構えて駆け抜ける
	BlockPose DodgePoseBase()
	{
		return MakePose(
			XMFLOAT3(0.45f, 0.0f, 0.0f), XMFLOAT3(-0.30f, 0.0f, 0.0f),
			XMFLOAT3(0.60f, 0.0f, -0.35f), XMFLOAT3(0.55f, 0.0f, 0.35f),
			-0.90f, 0.75f, XMFLOAT3(1.60f, 0.0f, 0.0f), -0.22f, 0.0f);
	}

	// ---- タイトル画面の待機モーション ----
	// 剣を前の地面に突き立て、両手で柄を押さえる
	BlockPose TitlePlantedPose()
	{
		return MakePose(
			XMFLOAT3(0.05f, 0.0f, 0.0f), XMFLOAT3(0.10f, 0.0f, 0.0f),
			XMFLOAT3(-1.35f, 0.25f, 0.0f), XMFLOAT3(-1.35f, -0.25f, 0.0f),
			0.0f, 0.0f, XMFLOAT3(3.72f, 0.0f, 0.0f), 0.0f, 0.0f);
	}
	// 大剣を右肩に担ぐ(刃は肩の上から後ろへ)
	BlockPose TitleShoulderPose()
	{
		return MakePose(
			XMFLOAT3(0.0f, -0.15f, 0.0f), XMFLOAT3(-0.05f, 0.25f, 0.0f),
			XMFLOAT3(-0.15f, 0.0f, -0.18f), XMFLOAT3(-1.40f, 0.0f, 0.0f),
			-0.15f, 0.12f, XMFLOAT3(0.20f, 0.0f, 0.0f), 0.0f, 0.0f);
	}

	// 緊急回避の瞬間: 両腕を広げて気を放つ
	BlockPose BurstPose()
	{
		return MakePose(
			XMFLOAT3(-0.25f, 0.0f, 0.0f), XMFLOAT3(-0.35f, 0.0f, 0.0f),
			XMFLOAT3(-0.60f, 0.0f, -1.25f), XMFLOAT3(-0.60f, 0.0f, 1.25f),
			-0.45f, 0.45f, XMFLOAT3(2.20f, 0.0f, 0.0f), 0.0f, 0.0f);
	}

	// ガード: 大剣を体の前で横に構える(仕様書8.1)
	BlockPose GuardPoseBase()
	{
		return MakePose(
			XMFLOAT3(0.05f, -0.10f, 0.0f), XMFLOAT3(0.0f, 0.10f, 0.0f),
			XMFLOAT3(-1.25f, 0.55f, 0.0f), XMFLOAT3(-1.25f, -0.55f, 0.0f),
			-0.35f, 0.30f, XMFLOAT3(2.61f, 0.0f, 0.80f), -0.12f, 0.0f);
	}

	// 被弾: のけぞって両腕が開く
	BlockPose HitPoseBase()
	{
		return MakePose(
			XMFLOAT3(-0.35f, 0.0f, 0.12f), XMFLOAT3(-0.40f, 0.0f, 0.0f),
			XMFLOAT3(-0.30f, 0.0f, -0.70f), XMFLOAT3(-0.40f, 0.0f, 0.60f),
			0.30f, -0.25f, XMFLOAT3(1.95f, 0.0f, 0.0f), -0.06f, 0.0f);
	}

	// 倒れている間: 大の字
	BlockPose LyingPose()
	{
		return MakePose(
			XMFLOAT3(0.0f, 0.0f, 0.0f), XMFLOAT3(-0.2f, 0.0f, 0.0f),
			XMFLOAT3(-0.2f, 0.0f, -1.0f), XMFLOAT3(-0.2f, 0.0f, 1.0f),
			0.15f, -0.15f, XMFLOAT3(1.95f, 0.0f, 0.0f), 0.0f, 0.0f);
	}

	// 起き上がり: しゃがみ
	BlockPose GetUpPose()
	{
		return MakePose(
			XMFLOAT3(0.45f, 0.0f, 0.0f), XMFLOAT3(-0.3f, 0.0f, 0.0f),
			XMFLOAT3(-0.6f, 0.3f, -0.3f), XMFLOAT3(-0.7f, -0.3f, 0.3f),
			-1.0f, 0.6f, XMFLOAT3(1.95f, 0.0f, 0.0f), -0.30f, 0.0f);
	}
}

const std::vector<Player::Collider>* Player::s_Colliders = nullptr;
float (*Player::s_GroundFn)(float x, float z) = nullptr;

void Player::ApplyWeaponStyle(BlockStyle& style)
{
	const Progress::WeaponInfo& w = Progress::GetEquippedInfo();
	style.bladeLength = w.bladeLength;
	style.bladeWidth = w.bladeWidth;
	style.bladeThickness = w.bladeThickness;
	style.gripLength = w.gripLength;
	switch (Progress::GetEquipped())
	{
	case Progress::Sword:
		// 剣: 明るい鋼と青銅の鍔(大剣より軽そうに見せる)
		style.blade = XMFLOAT4(0.86f, 0.88f, 0.92f, 1.0f);
		style.guard = XMFLOAT4(0.62f, 0.44f, 0.20f, 1.0f);
		style.grip = XMFLOAT4(0.25f, 0.15f, 0.10f, 1.0f);
		break;
	case Progress::KnightSword:
		// 騎士の長剣: 青みのある鋼と金の鍔、青い柄
		style.blade = XMFLOAT4(0.80f, 0.86f, 0.98f, 1.0f);
		style.bladeEdgeEmission = XMFLOAT3(0.10f, 0.16f, 0.26f);
		style.guard = XMFLOAT4(0.92f, 0.74f, 0.28f, 1.0f);
		style.grip = XMFLOAT4(0.16f, 0.22f, 0.45f, 1.0f);
		break;
	case Progress::BlackCleaver:
		// 黒鉄の大剣: 黒い刃に赤い光の縁
		style.blade = XMFLOAT4(0.16f, 0.15f, 0.17f, 1.0f);
		style.bladeEmission = XMFLOAT3(0.02f, 0.0f, 0.0f);
		style.bladeEdge = XMFLOAT4(0.95f, 0.30f, 0.15f, 1.0f);
		style.bladeEdgeEmission = XMFLOAT3(0.55f, 0.10f, 0.03f);
		style.guard = XMFLOAT4(0.25f, 0.22f, 0.24f, 1.0f);
		style.grip = XMFLOAT4(0.30f, 0.06f, 0.05f, 1.0f);
		break;
	case Progress::HolySword:
		// 聖剣アストレア: 白金の刃と金の鍔、淡く光る
		style.blade = XMFLOAT4(0.95f, 0.93f, 0.82f, 1.0f);
		style.bladeEmission = XMFLOAT3(0.10f, 0.09f, 0.05f);
		style.bladeEdge = XMFLOAT4(1.0f, 0.95f, 0.75f, 1.0f);
		style.bladeEdgeEmission = XMFLOAT3(0.45f, 0.38f, 0.16f);
		style.guard = XMFLOAT4(0.98f, 0.80f, 0.30f, 1.0f);
		style.grip = XMFLOAT4(0.92f, 0.90f, 0.86f, 1.0f);
		break;
	case Progress::SiegeBlade:
		// 破城の大剣: 鈍い鉄の塊に、溶けた鉄のような橙の縁
		style.blade = XMFLOAT4(0.34f, 0.33f, 0.36f, 1.0f);
		style.bladeEdge = XMFLOAT4(1.0f, 0.55f, 0.15f, 1.0f);
		style.bladeEdgeEmission = XMFLOAT3(0.60f, 0.25f, 0.04f);
		style.guard = XMFLOAT4(0.30f, 0.26f, 0.22f, 1.0f);
		style.grip = XMFLOAT4(0.20f, 0.12f, 0.08f, 1.0f);
		break;
	case Progress::VoidSword:
		// 虚空剣ヌル: 光を呑む黒紫の刃に、青白く光る縁
		style.blade = XMFLOAT4(0.06f, 0.05f, 0.09f, 1.0f);
		style.bladeEmission = XMFLOAT3(0.06f, 0.02f, 0.12f);
		style.bladeEdge = XMFLOAT4(0.80f, 0.80f, 1.0f, 1.0f);
		style.bladeEdgeEmission = XMFLOAT3(0.45f, 0.40f, 1.00f);
		style.guard = XMFLOAT4(0.78f, 0.74f, 0.96f, 1.0f);
		style.grip = XMFLOAT4(0.12f, 0.09f, 0.18f, 1.0f);
		break;
	default:
		break;
	}
}

void Player::ApplyArmorStyle(BlockStyle& style)
{
	// 防具の見た目(胴・袖・縁取り・脚・靴の色)
	const Progress::ArmorInfo& a = Progress::GetEquippedArmorInfo();
	style.torso = a.torso;
	style.sleeve = a.sleeve;
	style.trim = a.trim;
	style.legs = a.legs;
	style.boots = a.boots;
}

bool Player::TryUsePotion()
{
	if (m_DemoMode || m_TownMode || m_State == State::Dead || m_Hp >= m_MaxHp - 0.5f) return false;
	int item = (Progress::GetItemCount(Progress::Potion) > 0) ? (int)Progress::Potion : (int)Progress::HiPotion;
	if (!Progress::UseItem(item)) return false;

	float heal = m_MaxHp * Progress::GetItemInfo(item).healRatio;
	if (m_Hp + heal > m_MaxHp) heal = m_MaxHp - m_Hp;
	m_Hp += heal;

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnEmbers(m_Position + Vector3(0.0f, 1.0f, 0.0f), 18, 0.7f, SparkStyle::Heal);
		effects->SpawnHealNumber(m_Position + Vector3(0.0f, 2.2f, 0.0f), (int)heal);
	}
	BattleSound::PlayGlobal(BattleSe::Guard, 1.9f, 0.45f);
	char buf[64];
	sprintf_s(buf, "%s  HP +%d", Progress::GetItemInfo(item).name, (int)heal);
	BattleHud::ShowNotice(buf, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
void Player::Init()
{
	BlockMesh::Init();

	BlockStyle style; // 既定値がプレイヤーの見た目(青い服+銀の大剣)
	m_Model.SetStyle(style);

	m_Pose = GuardPose();
	m_State = State::Move;
	m_Position = Vector3(0.0f, 0.0f, -7.0f);
	m_Yaw = 0.0f;

	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_Yaw, 1.0f);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();
}

void Player::Uninit()
{
	BlockMesh::Uninit();
	GameObject::Uninit();
}

Vector3 Player::ReadMoveInput() const
{
	Camera* camera = Manager::GetGameObject<Camera>();
	Vector3 forward = camera ? camera->GetFlatForward() : Vector3(0.0f, 0.0f, 1.0f);
	Vector3 right = camera ? camera->GetFlatRight() : Vector3(1.0f, 0.0f, 0.0f);

	Vector3 input(0.0f, 0.0f, 0.0f);
	if (Input::GetKeyPress('W')) input += forward;
	if (Input::GetKeyPress('S')) input -= forward;
	if (Input::GetKeyPress('D')) input += right;
	if (Input::GetKeyPress('A')) input -= right;

	if (input.length() > 0.01f) input.normalize();
	else input = Vector3(0.0f, 0.0f, 0.0f);
	return input;
}

void Player::Update()
{
	float dt = GameTime::Dt();

	if (m_DemoMode)
	{
		m_IdleTime += dt;
		BlockPose demoTarget = m_OpMode ? BuildOpeningPose() : (m_TitleIdle ? BuildTitleIdlePose() : BuildLocomotionPose());
		float demoFollow = (m_OpMode && m_OpPose == (int)OpeningPose::Slash) ? 45.0f : 14.0f;
		if (m_ScriptActive)
		{
			demoTarget = m_ScriptPose;
			demoFollow = m_ScriptFollow;
		}
		m_Pose = BlockPose::Lerp(m_Pose, demoTarget, Saturate(1.0f - expf(-demoFollow * dt)));
		if (m_TitleIdle || m_Awaken > 0.0f || (m_OpMode && m_OpPose >= (int)OpeningPose::Draw))
		{
			// 刃が白く、ゆっくり明滅する
			BlockStyle style;
			float glow = 0.5f + 0.5f * sinf(m_IdleTime * 1.3f);
			style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.35f * glow, style.bladeEdgeEmission.y + 0.38f * glow, style.bladeEdgeEmission.z + 0.45f * glow);
			style.bladeEmission = XMFLOAT3(style.bladeEmission.x + 0.10f * glow, style.bladeEmission.y + 0.11f * glow, style.bladeEmission.z + 0.13f * glow);
			// 覚醒(最終形態): 黒鉄の鎧と赤い亀裂。亀裂は鼓動のように脈打つ
			if (m_Awaken > 0.0f)
			{
				float beat = powf(0.5f + 0.5f * sinf(m_IdleTime * 5.5f), 3.0f);
				style = BlockCharacter::MakeAwakenedStyle(style, m_Awaken, beat);
			}
			m_Model.SetStyle(style);
		}
		m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y, m_Position.z), m_Yaw, 1.0f);
		m_Model.SetPose(m_Pose);
		m_Model.UpdateMatrices();
		return;
	}

	// タイマー類
	if (m_InvulnTimer > 0.0f) m_InvulnTimer -= dt;
	if (m_CounterTimer > 0.0f) m_CounterTimer -= dt;
	if (m_SkillCooldown > 0.0f)
	{
		m_SkillCooldown -= dt;
		if (m_SkillCooldown <= 0.0f)
		{
			m_SkillCooldown = 0.0f;
			BattleSound::PlayGlobal(BattleSe::Guard, 2.0f, 0.35f); // スキル再使用OKの合図
		}
	}
	if (m_EscapeCooldown > 0.0f)
	{
		m_EscapeCooldown -= dt;
		if (m_EscapeCooldown <= 0.0f) m_EscapeCooldown = 0.0f;
	}
	if (!m_EscapeReadyNotified && m_EscapeCooldown <= 0.0f)
	{
		m_EscapeReadyNotified = true;
		BattleSound::PlayGlobal(BattleSe::Guard, 2.2f, 0.3f); // 緊急回避が再使用OKの合図
	}
	if (m_JustCooldown > 0.0f) m_JustCooldown -= GameTime::RealDt();
	if (m_WitchActive)
	{
		if (!GameTime::IsEnemySlowed())
		{
			EndWitchTime();
		}
		else
		{
			// スロー中: 体から青紫の光の粒
			m_WitchFxTimer -= GameTime::RealDt();
			if (m_WitchFxTimer <= 0.0f)
			{
				m_WitchFxTimer = 0.05f;
				EffectManager* effects = EffectManager::Get();
				if (effects) effects->SpawnEmbers(m_Position + Vector3(0.0f, 0.9f, 0.0f), 1, 0.5f, SparkStyle::Parry);
			}
		}
	}
	if (m_State != State::Dodge && m_DodgeCharges < (float)kMaxDodgeCharges)
	{
		m_DodgeCharges += dt / kDodgeChargeTime;
		if (m_DodgeCharges > (float)kMaxDodgeCharges) m_DodgeCharges = (float)kMaxDodgeCharges;
	}

	bool canInput = m_InputEnabled && !m_Victory && m_State != State::Dead && Input::IsMouseCaptureEnabled();
	bool canFight = canInput && !m_TownMode; // 町では攻撃・ガード・技を出さない
	bool attackPressed = canFight && Input::GetMouseLeftTrigger();
	bool heavyPressed = canFight && Input::GetMouseRightTrigger();
	bool dodgePressed = canInput && Input::GetKeyTrigger(VK_SPACE);
	bool guardHeld = canFight && Input::GetKeyPress(VK_SHIFT);
	bool guardPressed = canFight && Input::GetKeyTrigger(VK_SHIFT);
	Vector3 moveInput = canInput ? ReadMoveInput() : Vector3(0.0f, 0.0f, 0.0f);
	// 武器スキル・必殺技はボス戦用(町の外では出さない)
	m_InSkill = canFight && !m_FieldMode && Input::GetKeyTrigger('Q');
	m_InUlt = canFight && !m_FieldMode && Input::GetKeyTrigger('R');
	// 回復薬(F)。動ける状態の時だけ
	if (canFight && Input::GetKeyTrigger('F') && (m_State == State::Move || m_State == State::Guard)) TryUsePotion();

	switch (m_State)
	{
	case State::Move:
		UpdateMove(dt, moveInput, attackPressed, heavyPressed, dodgePressed, guardHeld, guardPressed);
		break;
	case State::Attack:
		UpdateAttack(dt, moveInput, attackPressed, heavyPressed, dodgePressed, guardPressed);
		break;
	case State::Dodge:
		UpdateDodge(dt, moveInput, attackPressed);
		break;
	case State::Guard:
		UpdateGuard(dt, moveInput, attackPressed, heavyPressed, dodgePressed, guardHeld);
		break;
	case State::Hit:
		if (dodgePressed && TryEmergencyEscape(moveInput)) break;
		m_HitTime += dt;
		m_Velocity = m_Velocity * (1.0f - Saturate(10.0f * dt));
		if (m_HitTime >= m_HitDuration) m_State = State::Move;
		break;
	case State::Escape:
		UpdateEscape(dt, moveInput, attackPressed);
		break;
	case State::Knockdown:
	{
		if (dodgePressed && TryEmergencyEscape(moveInput)) break;
		float prevKnock = m_KnockTime;
		m_KnockTime += dt;
		m_Velocity = Vector3(0.0f, 0.0f, 0.0f);
		// 地面に落ちた瞬間: 砂ぼこり + 小さな揺れ
		if (prevKnock < 0.3f && m_KnockTime >= 0.3f)
		{
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnDust(m_Position, 8, 0.6f);
			Camera* camera = Manager::GetGameObject<Camera>();
			if (camera) camera->AddShake(0.12f, 0.2f);
		}
		if (m_KnockTime >= kKnockdownDuration)
		{
			m_State = State::Move;
			m_InvulnTimer = 0.4f; // 起き上がり直後は少しだけ無敵
		}
		break;
	}
	case State::Dead:
		m_DeadTime += dt;
		m_Velocity = Vector3(0.0f, 0.0f, 0.0f);
		break;
	case State::Ultimate:
		UpdateUltimate(dt);
		break;
	}

	// 移動の反映 + アリーナの見えない壁 + ボスとの押し合い
	m_Position += (m_Velocity + m_Push) * dt;
	m_Push = m_Push * (1.0f - Saturate(6.0f * dt));
	m_Position.y = GroundAt(m_Position.x, m_Position.z);   // 高台・石段の上では、その高さに立つ
	if (m_TownMode || m_FieldMode)
	{
		// 町・町の外: 建物・柵・木の箱から押し出す(円と箱の当たり)
		if (s_Colliders)
		{
			for (const Collider& c : *s_Colliders)
			{
				float nx = (m_Position.x < c.minX) ? c.minX : ((m_Position.x > c.maxX) ? c.maxX : m_Position.x);
				float nz = (m_Position.z < c.minZ) ? c.minZ : ((m_Position.z > c.maxZ) ? c.maxZ : m_Position.z);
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
					// 箱の中に入り込んだ: 一番近い辺の外へ
					float l = m_Position.x - c.minX, r = c.maxX - m_Position.x;
					float b = m_Position.z - c.minZ, t = c.maxZ - m_Position.z;
					float m = l; int side = 0;
					if (r < m) { m = r; side = 1; }
					if (b < m) { m = b; side = 2; }
					if (t < m) { m = t; side = 3; }
					if (side == 0) m_Position.x = c.minX - kRadius;
					else if (side == 1) m_Position.x = c.maxX + kRadius;
					else if (side == 2) m_Position.z = c.minZ - kRadius;
					else m_Position.z = c.maxZ + kRadius;
				}
			}
		}
		Breakable::PushOut(m_Position, kRadius);   // 壊せる木箱・樽(壊すまでは通れない)
	}
	else
	{
		Arena::ClampToArena(m_Position, kRadius);
		if (m_State != State::Dead && m_State != State::Knockdown && m_State != State::Ultimate) ResolveBossCollision();
	}

	// コンボ数は一定時間当てないとリセット
	if (m_ComboTimer > 0.0f)
	{
		m_ComboTimer -= dt;
		if (m_ComboTimer <= 0.0f)
		{
			m_ComboTimer = 0.0f;
			m_ComboCount = 0;
		}
	}

	// 移動アニメーション
	m_IdleTime += dt;
	float speed = sqrtf(m_Velocity.x * m_Velocity.x + m_Velocity.z * m_Velocity.z);
	float targetBlend = (m_State == State::Move) ? Saturate(speed / kMoveSpeed) : 0.0f;
	m_MoveBlend += (targetBlend - m_MoveBlend) * Saturate(1.0f - expf(-10.0f * dt));
	m_WalkPhase += dt * speed * 1.9f;

	int step = (int)(m_WalkPhase / XM_PI);
	if (step != m_LastStep)
	{
		m_LastStep = step;
		if (m_MoveBlend > 0.6f)
		{
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnDust(m_Position, 1, 0.1f);
		}
	}

	if (m_Victory && m_State != State::Attack) m_VictoryTime += GameTime::RealDt();

	// ポーズ: 目標ポーズへなめらかに追従(攻撃・回避・被弾中は速く)
	BlockPose target;
	float follow = 14.0f;
	switch (m_State)
	{
	case State::Attack:    target = BuildAttackPose(); follow = 45.0f; break;
	case State::Dodge:     target = BuildDodgePose();  follow = 30.0f; break;
	case State::Guard:     target = BuildGuardPose();  follow = 30.0f; break;
	case State::Hit:
	case State::Knockdown:
	case State::Dead:      target = BuildHitPose();    follow = 25.0f; break;
	case State::Ultimate:  target = BuildUltimatePose(); follow = 40.0f; break;
	case State::Escape:    target = BuildEscapePose(); follow = 35.0f; break;
	default:
		target = m_Victory ? BuildVictoryPose() : BuildLocomotionPose();
		break;
	}
	m_Pose = BlockPose::Lerp(m_Pose, target, Saturate(1.0f - expf(-follow * dt)));

	// 強攻撃の溜め中は刃が光る(仕様書6.2「攻撃前に武器を構える」)/ 反撃チャンス中は刃が青く光る
	// 見た目はどの場所(町・森・家・ボス戦)でも同じ仕組みで決める: 防具の色 → 剣の形と色 → 外見(最終形態)
	BlockStyle style;
	ApplyArmorStyle(style);  // 装備中の防具の色
	ApplyWeaponStyle(style); // 装備中の武器の形と色
	if (Progress::GetOutfit() == Progress::OutfitAwakened)
	{
		// 外見「黒鉄の最終形態」(タイトル画面と同じ。剣の形はそのまま)。亀裂は鼓動のように脈打つ
		float beat = powf(0.5f + 0.5f * sinf(m_IdleTime * 5.5f), 3.0f);
		BlockStyle weapon = style;
		style = BlockCharacter::MakeAwakenedStyle(style, 1.0f, beat);
		// 剣は装備中の剣のまま(形も色も。最終形態でも持ち替えたのが分かるように)
		style.bladeLength = weapon.bladeLength;
		style.bladeWidth = weapon.bladeWidth;
		style.bladeThickness = weapon.bladeThickness;
		style.gripLength = weapon.gripLength;
		style.blade = weapon.blade;
		style.bladeEmission = weapon.bladeEmission;
		style.bladeEdge = weapon.bladeEdge;
		style.bladeEdgeEmission = weapon.bladeEdgeEmission;
		style.guard = weapon.guard;
		style.grip = weapon.grip;
	}
	if (m_State == State::Attack && m_Attack == AttackType::Heavy)
	{
		float glow = SmoothStep01((m_AttackTime - 0.25f) / 0.30f) * (1.0f - SmoothStep01((m_AttackTime - 0.75f) / 0.25f));
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.9f * glow, style.bladeEdgeEmission.y + 0.6f * glow, style.bladeEdgeEmission.z + 0.25f * glow);
		style.bladeEmission = XMFLOAT3(style.bladeEmission.x + 0.4f * glow, style.bladeEmission.y + 0.25f * glow, style.bladeEmission.z + 0.1f * glow);
	}
	if (m_State == State::Ultimate)
	{
		// 必殺技: 武器にエネルギーが集まって金色に輝く
		float glow = 0.6f + 0.4f * SmoothStep01(m_UltTime / 0.8f);
		if (m_UltTime > kUltFinalHit) glow *= 1.0f - SmoothStep01((m_UltTime - kUltFinalHit) / 0.6f);
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 1.4f * glow, style.bladeEdgeEmission.y + 1.0f * glow, style.bladeEdgeEmission.z + 0.35f * glow);
		style.bladeEmission = XMFLOAT3(style.bladeEmission.x + 0.7f * glow, style.bladeEmission.y + 0.5f * glow, style.bladeEmission.z + 0.15f * glow);
	}
	if (m_CounterTimer > 0.0f)
	{
		float k = Saturate(m_CounterTimer / 0.4f) * (0.7f + 0.3f * sinf(m_IdleTime * 25.0f));
		style.bladeEdgeEmission = XMFLOAT3(style.bladeEdgeEmission.x + 0.3f * k, style.bladeEdgeEmission.y + 0.6f * k, style.bladeEdgeEmission.z + 1.0f * k);
	}
	m_Model.SetStyle(style);

	// 武器スキルの跳躍(見た目だけ持ち上げる)
	m_JumpOffset = 0.0f;
	if (m_State == State::Attack && m_Attack == AttackType::Skill)
	{
		float u = (m_AttackTime - 0.15f) / 0.55f;
		if (u > 0.0f && u < 1.0f) m_JumpOffset = 2.0f * 4.0f * u * (1.0f - u);
	}

	m_Model.SetTilt(GetKnockdownTilt(), 0.0f);
	m_Model.SetTransform(XMFLOAT3(m_Position.x, m_Position.y + m_JumpOffset, m_Position.z), m_Yaw, 1.0f);
	m_Model.SetPose(m_Pose);
	m_Model.UpdateMatrices();

	if (m_State == State::Attack)
	{
		UpdateAttackAfterPose();
	}

	// 必殺技の踏み込みは金色の残像
	if (m_State == State::Ultimate && m_UltTime >= kUltDashStart && m_UltTime <= kUltDashEnd + 0.05f)
	{
		EffectManager* effects = EffectManager::Get();
		if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(1.0f, 0.75f, 0.3f), 0.35f);
	}

	// 緊急回避中は水色の残像
	if (m_State == State::Escape)
	{
		m_AfterImageTimer -= GameTime::RealDt();
		if (m_AfterImageTimer <= 0.0f && m_EscapeTime < 0.35f)
		{
			m_AfterImageTimer = 0.04f;
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(0.40f, 1.0f, 0.95f), 0.30f);
		}
	}

	// 回避中は残像を置いていく(仕様書7章)
	if (m_State == State::Dodge)
	{
		m_AfterImageTimer -= GameTime::RealDt();
		if (m_AfterImageTimer <= 0.0f && m_DodgeTime < kDodgeInvulnEnd)
		{
			m_AfterImageTimer = 0.045f;
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(0.45f, 0.70f, 1.0f), 0.28f);
		}
	}

	m_PrevBladeBase = FromXM(m_Model.GetBladeBase());
	m_PrevBladeTip = FromXM(m_Model.GetBladeTip());
	m_HasPrevBlade = true;
}

void Player::UpdateMove(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardHeld, bool guardPressed)
{
	// 優先順位: 必殺技/スキル > 回避 > ガード > 攻撃 > 移動
	if (TrySpecialInputs(moveInput)) return;
	if (dodgePressed && TryStartDodge(moveInput)) return;
	if (guardHeld)
	{
		StartGuard(guardPressed);
		return;
	}
	if (attackPressed)
	{
		StartAttack(AttackType::Combo1, moveInput);
		return;
	}
	if (heavyPressed)
	{
		StartAttack(AttackType::Heavy, moveInput);
		return;
	}

	Vector3 targetVelocity = moveInput * kMoveSpeed;
	m_Velocity = m_Velocity + (targetVelocity - m_Velocity) * Saturate(1.0f - expf(-12.0f * dt));

	if (moveInput.length() > 0.1f)
	{
		float targetYaw = atan2f(moveInput.x, moveInput.z);
		m_Yaw = AngleLerp(m_Yaw, targetYaw, Saturate(1.0f - expf(-14.0f * dt)));
	}
}

void Player::StartAttack(AttackType type, const Vector3& moveInput)
{
	m_State = State::Attack;
	m_Attack = type;
	m_AttackTime = 0.0f;
	m_ComboQueued = false;
	m_HeavyQueued = false;
	m_AttackHitId = s_NextHitId++;
	m_HitThisAttack = false;
	m_ImpactDone = false;
	m_SwingSoundDone = false;
	m_GlintDone = false;

	// 仕様書5.2「敵との距離が近い場合、攻撃方向を自動補正する」
	// 雑魚敵がいる時は「入力方向に近く、距離も近い」相手を選ぶ
	m_AttackTargetYaw = m_Yaw;
	bool aimed = false;
	{
		Vector3 wish = (moveInput.length() > 0.1f) ? moveInput : Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
		wish.normalize();
		float bestScore = 1.0e9f;

		Boss* boss = Manager::GetGameObject<Boss>();
		if (boss && !boss->IsDead())
		{
			Vector3 b = boss->GetPosition();
			Vector3 to(b.x - m_Position.x, 0.0f, b.z - m_Position.z);
			float d = to.length();
			if (d < 8.0f)
			{
				float align = (d > 0.001f) ? Vector3::dot(to * (1.0f / d), wish) : 1.0f;
				float score = (d - Boss::kRadius) * (1.6f - 0.6f * align);
				if (score < bestScore)
				{
					bestScore = score;
					m_AttackTargetYaw = atan2f(to.x, to.z);
					aimed = true;
				}
			}
		}

		std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
		for (Minion* m : minions)
		{
			if (!m->CanBeHit()) continue;
			Vector3 mp = m->GetPosition();
			Vector3 to(mp.x - m_Position.x, 0.0f, mp.z - m_Position.z);
			float d = to.length();
			if (d > 5.5f) continue;
			float align = (d > 0.001f) ? Vector3::dot(to * (1.0f / d), wish) : 1.0f;
			float score = d * (1.6f - 0.6f * align);
			if (score < bestScore)
			{
				bestScore = score;
				m_AttackTargetYaw = atan2f(to.x, to.z);
				aimed = true;
			}
		}
	}
	if (!aimed && moveInput.length() > 0.1f)
	{
		m_AttackTargetYaw = atan2f(moveInput.x, moveInput.z);
	}

	// 斬撃の色(重い攻撃ほど赤く・長く残る)
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		SlashTrail& trail = effects->GetPlayerTrail();
		switch (type)
		{
		case AttackType::Heavy:  trail.SetStyle(XMFLOAT3(1.0f, 0.62f, 0.28f), 1.25f, 0.17f); break;
		case AttackType::Skill:  trail.SetStyle(XMFLOAT3(1.0f, 0.80f, 0.35f), 1.35f, 0.20f); break;
		case AttackType::Combo3: trail.SetStyle(XMFLOAT3(1.0f, 0.82f, 0.50f), 1.10f, 0.15f); break;
		case AttackType::Combo2: trail.SetStyle(XMFLOAT3(0.65f, 0.85f, 1.0f), 1.05f, 0.13f); break;
		default:                 trail.SetStyle(XMFLOAT3(0.70f, 0.88f, 1.0f), 1.0f, 0.12f); break;
		}
	}

	m_Velocity = m_Velocity * 0.3f;

	if (type == AttackType::Skill)
	{
		m_SkillCooldown = kSkillCooldown;
		BattleHud::ShowNotice("SKILL", 0.6f);
		if (effects) effects->SpawnDust(m_Position, 6, 0.4f);
	}
}

void Player::UpdateAttack(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardPressed)
{
	const AttackData& a = GetGreatswordAttack(m_Attack);
	// 武器の重さで振りの速さが変わる(剣は速い)。武器スキルは共通の動き
	float speed = (m_Attack == AttackType::Skill) ? 1.0f : Progress::GetEquippedInfo().speed;
	m_AttackTime += dt * speed;
	float t = m_AttackTime;

	// 攻撃判定が出ている間以外は、回避・ガードでキャンセルできる(仕様書6.1「コンボ中に攻撃をキャンセルして回避」)
	bool cancelable = (t < a.activeStart - 0.02f) || (t > a.activeEnd + 0.02f);
	if (cancelable)
	{
		if (TrySpecialInputs(moveInput)) return;
		if (dodgePressed && TryStartDodge(moveInput)) return;
		if (guardPressed)
		{
			StartGuard(true);
			return;
		}
	}

	// 振りかぶりの間に敵の方へ向き直る
	if (t < a.activeStart)
	{
		m_Yaw = AngleLerp(m_Yaw, m_AttackTargetYaw, Saturate(1.0f - expf(-25.0f * dt)));
	}

	// 踏み込み(攻撃中の前進)。敵に密着しすぎる場合は止める
	float lunge = 0.0f;
	if (t >= a.lungeStart && t <= a.lungeEnd && a.lungeEnd > a.lungeStart)
	{
		float u = (t - a.lungeStart) / (a.lungeEnd - a.lungeStart);
		lunge = a.lungeSpeed * (1.0f - u) * 1.5f;

		Boss* boss = Manager::GetGameObject<Boss>();
		if (boss && !boss->IsDead())
		{
			Vector3 b = boss->GetPosition();
			float dx = b.x - m_Position.x;
			float dz = b.z - m_Position.z;
			float stopDist = kRadius + boss->GetRadius() + 0.6f;
			if (dx * dx + dz * dz < stopDist * stopDist) lunge = 0.0f;
		}
	}
	m_Velocity = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw)) * lunge;

	// 先行入力(仕様書6.1「攻撃中に次の入力を受け付ける」)
	if (attackPressed && t >= a.bufferOpen) m_ComboQueued = true;
	if (heavyPressed && t >= a.bufferOpen && m_Attack != AttackType::Heavy) m_HeavyQueued = true;

	if (t >= a.chainPoint)
	{
		if (m_HeavyQueued)
		{
			StartAttack(AttackType::Heavy, moveInput);
			return;
		}
		if (m_ComboQueued)
		{
			AttackType next = AttackType::Combo1;
			if (m_Attack == AttackType::Combo1) next = AttackType::Combo2;
			else if (m_Attack == AttackType::Combo2) next = AttackType::Combo3;
			StartAttack(next, moveInput);
			return;
		}
		// 後隙は移動入力でキャンセルできる
		if (moveInput.length() > 0.1f && t >= a.chainPoint + 0.06f)
		{
			m_State = State::Move;
			return;
		}
	}

	if (t >= a.duration)
	{
		m_State = State::Move; // コンボ終了後は待機に戻る
	}
}

void Player::UpdateAttackAfterPose()
{
	const AttackData& a = GetGreatswordAttack(m_Attack);
	float t = m_AttackTime;

	Vector3 base = FromXM(m_Model.GetBladeBase());
	Vector3 tip = FromXM(m_Model.GetBladeTip());

	EffectManager* effects = EffectManager::Get();

	// 風切り音
	if (!m_SwingSoundDone && t >= a.activeStart - 0.05f)
	{
		m_SwingSoundDone = true;
		float pitch = 1.0f;
		switch (m_Attack)
		{
		case AttackType::Combo1: pitch = 1.12f; break;
		case AttackType::Combo2: pitch = 1.02f; break;
		case AttackType::Combo3: pitch = 0.88f; break;
		case AttackType::Heavy:  pitch = 0.76f; break;
		case AttackType::Skill:  pitch = 0.70f; break;
		default: break;
		}
		BattleSound::PlayGlobal(a.heavy ? BattleSe::SwingHeavy : BattleSe::Swing, pitch + RandomRange(-0.04f, 0.04f));
	}

	// 強攻撃: 構えた瞬間に刃先がきらっと光る
	if (m_Attack == AttackType::Heavy && !m_GlintDone && t >= 0.45f)
	{
		m_GlintDone = true;
		if (effects) effects->SpawnImpactFlash(tip, 0.9f, false);
	}

	// 斬撃の軌跡(判定区間の少し前後も含めて描く)
	if (effects && t >= a.activeStart - 0.06f && t <= a.activeEnd + 0.05f)
	{
		effects->GetPlayerTrail().AddSample(base, tip, GameTime::Total());
	}

	// 攻撃判定は「判定ON～OFF」の間だけ(仕様書11.2)
	if (t >= a.activeStart && t <= a.activeEnd)
	{
		TryHit(a);
	}

	// 叩きつけの瞬間: 衝撃波
	if (a.impactTime >= 0.0f && !m_ImpactDone && t >= a.impactTime)
	{
		m_ImpactDone = true;
		DoImpact(a);
	}
}

void Player::TryHit(const AttackData& a)
{
	Vector3 base = FromXM(m_Model.GetBladeBase());
	Vector3 tip = FromXM(m_Model.GetBladeTip());
	float bladeR = m_Model.GetBladeRadius() + 0.08f;
	const int steps = 4;

	// ボス(1回の攻撃で1回だけ)
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!m_HitThisAttack && boss && boss->CanBeHit())
	{
		Vector3 capA, capB;
		float capR;
		boss->GetHurtCapsule(capA, capB, capR);

		// 前フレームの刃の位置から今の位置までを分割してチェック(速い振りのすり抜け防止)
		for (int i = 1; i <= steps; i++)
		{
			float s = (float)i / (float)steps;
			Vector3 b = m_HasPrevBlade ? m_PrevBladeBase + (base - m_PrevBladeBase) * s : base;
			Vector3 tp = m_HasPrevBlade ? m_PrevBladeTip + (tip - m_PrevBladeTip) * s : tip;

			Vector3 hitPoint;
			if (BladeVsCapsule(b, tp, bladeR, capA, capB, capR, hitPoint))
			{
				ApplyHit(a, hitPoint, 1.0f);
				break;
			}
		}
	}

	// 雑魚敵(大剣の一振りで何体もまとめて斬れる。同じ攻撃IDは各1回だけ)
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		if (!m->CanBeHit()) continue;
		Vector3 capA, capB;
		float capR;
		m->GetHurtCapsule(capA, capB, capR);
		for (int i = 1; i <= steps; i++)
		{
			float s = (float)i / (float)steps;
			Vector3 b = m_HasPrevBlade ? m_PrevBladeBase + (base - m_PrevBladeBase) * s : base;
			Vector3 tp = m_HasPrevBlade ? m_PrevBladeTip + (tip - m_PrevBladeTip) * s : tip;

			Vector3 hitPoint;
			if (BladeVsCapsule(b, tp, bladeR, capA, capB, capR, hitPoint))
			{
				ApplyHitMinion(a, m, hitPoint, 1.0f);
				break;
			}
		}
	}

	// 町の外のゴブリン
	std::vector<Goblin*> goblins = Manager::GetGameObjects<Goblin>();
	for (Goblin* g : goblins)
	{
		if (!g->CanBeHit()) continue;
		Vector3 capA, capB;
		float capR;
		g->GetHurtCapsule(capA, capB, capR);
		for (int i = 1; i <= steps; i++)
		{
			float s = (float)i / (float)steps;
			Vector3 b = m_HasPrevBlade ? m_PrevBladeBase + (base - m_PrevBladeBase) * s : base;
			Vector3 tp = m_HasPrevBlade ? m_PrevBladeTip + (tip - m_PrevBladeTip) * s : tip;

			Vector3 hitPoint;
			if (BladeVsCapsule(b, tp, bladeR, capA, capB, capR, hitPoint))
			{
				ApplyHitGoblin(a, g, hitPoint);
				break;
			}
		}
	}

	// 壊せる木箱・樽(町の外)
	if (m_FieldMode)
	{
		for (Breakable* bx : Breakable::GetAll())
		{
			if (bx->IsBroken()) continue;
			Vector3 capA, capB;
			float capR;
			bx->GetHurtCapsule(capA, capB, capR);
			for (int i = 1; i <= steps; i++)
			{
				float s = (float)i / (float)steps;
				Vector3 b = m_HasPrevBlade ? m_PrevBladeBase + (base - m_PrevBladeBase) * s : base;
				Vector3 tp = m_HasPrevBlade ? m_PrevBladeTip + (tip - m_PrevBladeTip) * s : tip;
				Vector3 hitPoint;
				if (BladeVsCapsule(b, tp, bladeR, capA, capB, capR, hitPoint))
				{
					if (bx->TakeHit(m_AttackHitId, m_Position, a.heavy))
					{
						GameTime::HitStop(a.hitStop * 0.3f, 0.05f);
						EffectManager* effects = EffectManager::Get();
						if (effects) effects->SpawnHitSparks(hitPoint, Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw)), 4, false);
					}
					break;
				}
			}
		}
	}
}

void Player::ApplyHitGoblin(const AttackData& a, Goblin* goblin, const Vector3& hitPoint)
{
	if (!goblin) return;

	Vector3 gp = goblin->GetPosition();
	Vector3 dir(gp.x - m_Position.x, 0.0f, gp.z - m_Position.z);
	if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	dir.normalize();

	float damage = kPlayerBaseAttack * a.damageMul * Progress::GetEquippedDamageMul() * RandomRange(0.95f, 1.05f);
	bool counter = (m_CounterTimer > 0.0f);
	if (counter) damage *= 1.5f;
	if (m_WitchActive) damage *= kWitchDamageBonus;

	HitInfo info;
	info.damage = damage;
	info.knockback = a.knockback;
	info.direction = dir;
	info.point = hitPoint;
	info.hitId = m_AttackHitId;
	info.heavy = a.heavy;
	if (!goblin->TakeHit(info)) return;
	if (counter) m_CounterTimer = 0.0f;

	GameTime::HitStop(a.hitStop * 0.6f, a.heavy ? 0.0f : 0.05f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(a.shake * 0.6f, a.shakeTime);

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnHitSparks(hitPoint, dir, a.sparkCount / 2 + 4, a.heavy);
		effects->SpawnImpactFlash(hitPoint, a.heavy ? 1.2f : 0.85f, a.heavy);
		effects->SpawnDamageNumber(hitPoint + Vector3(0.0f, 0.4f, 0.0f), (int)(damage + 0.5f), a.heavy);
	}
	BattleSound::PlayGlobal(a.heavy ? BattleSe::HitHeavy : BattleSe::Hit, RandomRange(1.2f, 1.35f), 0.8f);
	CountHit(damage);
}

void Player::CountHit(float damage)
{
	m_ComboCount++;
	m_ComboTimer = 2.5f;
	if (m_ComboCount > m_MaxCombo) m_MaxCombo = m_ComboCount;
	m_TotalHits++;
	m_TotalDamage += damage;
}

void Player::ApplyHitMinion(const AttackData& a, Minion* minion, const Vector3& hitPoint, float damageScale)
{
	if (!minion) return;

	Vector3 mp = minion->GetPosition();
	Vector3 dir(mp.x - m_Position.x, 0.0f, mp.z - m_Position.z);
	if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	dir.normalize();

	float damage = kPlayerBaseAttack * a.damageMul * damageScale * Progress::GetEquippedDamageMul() * RandomRange(0.95f, 1.05f);
	bool counter = (m_CounterTimer > 0.0f);
	if (counter) damage *= 1.5f;
	if (m_WitchActive) damage *= kWitchDamageBonus;

	HitInfo info;
	info.damage = damage;
	info.breakValue = 0.0f;
	info.knockback = a.knockback;
	info.direction = dir;
	info.point = hitPoint;
	info.hitId = m_AttackHitId;
	info.heavy = a.heavy;

	if (!minion->TakeHit(info)) return;
	if (counter)
	{
		m_CounterTimer = 0.0f;
		BattleHud::ShowNotice("COUNTER!", 0.9f);
	}

	// 雑魚へのヒットは軽め(ボスほど止めない)
	GameTime::HitStop(a.hitStop * 0.6f, a.heavy ? 0.0f : 0.05f);
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(a.shake * 0.6f, a.shakeTime);

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnSparks(hitPoint, dir + Vector3(0.0f, 0.3f, 0.0f), a.sparkCount / 2 + 6, SparkStyle::Void);
		effects->SpawnHitSparks(hitPoint, dir, a.sparkCount / 3, a.heavy);
		effects->SpawnImpactFlash(hitPoint, a.heavy ? 1.3f : 0.9f, a.heavy);
		effects->SpawnDamageNumber(hitPoint + Vector3(0.0f, 0.4f, 0.0f), (int)(damage + 0.5f), a.heavy);
	}
	BattleSound::PlayGlobal(a.heavy ? BattleSe::HitHeavy : BattleSe::Hit, RandomRange(1.15f, 1.3f), 0.8f);

	CountHit(damage);
	if (m_State != State::Ultimate)
	{
		AddUltGauge(damage * 0.03f);
		if (!minion->IsAlive()) AddUltGauge(5.0f); // 倒したらボーナス
	}
}

void Player::ApplyHit(const AttackData& a, const Vector3& hitPoint, float damageScale)
{
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!boss) return;

	m_HitThisAttack = true;

	Vector3 bossPos = boss->GetPosition();
	Vector3 dir(bossPos.x - m_Position.x, 0.0f, bossPos.z - m_Position.z);
	if (dir.length() < 0.001f) dir = Vector3(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
	dir.normalize();

	float damage = kPlayerBaseAttack * a.damageMul * damageScale * Progress::GetEquippedDamageMul() * RandomRange(0.95f, 1.05f);
	float breakValue = a.breakValue * damageScale * Progress::GetEquippedInfo().breakMul;

	// ジャスト回避のスロー中はダメージと体勢崩しにボーナス
	if (m_WitchActive)
	{
		damage *= kWitchDamageBonus;
		breakValue *= 1.5f;
	}

	// パリィ後の反撃(仕様書8.2「反撃チャンス発生」): 次の一撃が強くなる
	bool counter = (m_CounterTimer > 0.0f);
	if (counter)
	{
		damage *= 1.5f;
		breakValue *= 1.5f;
		m_CounterTimer = 0.0f;
	}

	HitInfo info;
	info.damage = damage;
	info.breakValue = breakValue;
	info.knockback = a.knockback;
	info.direction = dir;
	info.point = hitPoint;
	info.hitId = m_AttackHitId;
	info.heavy = a.heavy;

	if (!boss->TakeHit(info)) return;

	if (counter) BattleHud::ShowNotice("COUNTER!", 0.9f);

	// ---- ヒット演出(仕様書12章) ----
	// ヒットストップ: 重い攻撃は完全に止める
	GameTime::HitStop(a.hitStop, a.heavy ? 0.0f : 0.04f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(a.shake, a.shakeTime);
		if (a.heavy) camera->AddFovKick(-0.07f);
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 tip = FromXM(m_Model.GetBladeTip());
		Vector3 swing = tip - m_PrevBladeTip;
		if (swing.length() < 0.001f) swing = dir;
		swing.normalize();

		Vector3 outward(hitPoint.x - bossPos.x, 0.0f, hitPoint.z - bossPos.z);
		if (outward.length() < 0.001f) outward = dir * -1.0f;
		outward.normalize();

		Vector3 sparkDir = swing * 0.8f + outward * 0.7f + Vector3(0.0f, 0.25f, 0.0f);

		effects->SpawnHitSparks(hitPoint, sparkDir, a.sparkCount, a.heavy);
		effects->SpawnImpactFlash(hitPoint, a.heavy ? 1.7f : 1.1f, a.heavy);
		effects->SpawnDamageNumber(hitPoint + Vector3(0.0f, 0.5f, 0.0f), (int)(damage + 0.5f), a.heavy);
	}

	if (a.heavy)
	{
		BattleSound::PlayGlobal(BattleSe::HitHeavy, RandomRange(0.78f, 0.86f));
		BattleSound::PlayGlobal(BattleSe::Hit, RandomRange(1.15f, 1.25f), 0.6f);
	}
	else
	{
		float pitch = (m_Attack == AttackType::Combo1) ? 1.08f : 0.98f;
		BattleSound::PlayGlobal(BattleSe::Hit, pitch + RandomRange(-0.05f, 0.05f));
	}

	CountHit(damage);

	// 必殺技ゲージ(仕様書10章「ゲージが最大になった際に使用可能」)
	if (m_State != State::Ultimate) AddUltGauge(damage * (m_WitchActive ? 0.10f : 0.05f));
}

void Player::DoImpact(const AttackData& a)
{
	Vector3 tip = FromXM(m_Model.GetBladeTip());
	Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));

	Vector3 ground(tip.x, 0.0f, tip.z);
	if (tip.y > 1.0f) ground = m_Position + forward * 2.2f; // 念のため(刃が地面に届いていないポーズの時)

	EffectManager* effects = EffectManager::Get();
	if (effects && a.shockwaveRadius > 0.0f)
	{
		effects->SpawnShockwave(ground, a.shockwaveRadius, a.heavy);
		effects->SpawnHitSparks(ground + Vector3(0.0f, 0.1f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), a.sparkCount / 2, a.heavy);
	}

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(a.shake * 0.8f, a.shakeTime + 0.1f);

	BattleSound::PlayGlobal(BattleSe::Impact, a.heavy ? 0.80f : 1.0f);

	// 刃が外れても、衝撃波の範囲にボスがいれば少しダメージ
	if (!m_HitThisAttack && a.shockwaveRadius > 0.0f)
	{
		Boss* boss = Manager::GetGameObject<Boss>();
		if (boss && boss->CanBeHit())
		{
			Vector3 b = boss->GetPosition();
			float dx = b.x - ground.x;
			float dz = b.z - ground.z;
			float reach = a.shockwaveRadius * 0.55f + boss->GetRadius();
			if (dx * dx + dz * dz <= reach * reach)
			{
				ApplyHit(a, FromXM(boss->GetChestPosition()), 0.6f);
			}
		}
	}

	// 衝撃波は近くの雑魚もまとめて吹き飛ばす
	if (a.shockwaveRadius > 0.0f)
	{
		std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
		for (Minion* m : minions)
		{
			if (!m->CanBeHit()) continue;
			Vector3 mp = m->GetPosition();
			float dx = mp.x - ground.x;
			float dz = mp.z - ground.z;
			float reach = a.shockwaveRadius * 0.6f + Minion::kRadius;
			if (dx * dx + dz * dz <= reach * reach)
			{
				ApplyHitMinion(a, m, FromXM(m->GetChestPosition()), 0.7f);
			}
		}
	}
}

void Player::ResolveBossCollision()
{
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!boss || boss->IsDead()) return;
	if (boss->GetJumpHeight() > 1.0f) return; // 跳び越えていく間はぶつからない

	Vector3 b = boss->GetPosition();
	float dx = m_Position.x - b.x;
	float dz = m_Position.z - b.z;
	float dist = sqrtf(dx * dx + dz * dz);
	float minDist = kRadius + boss->GetRadius();
	if (dist < minDist)
	{
		if (dist < 0.0001f)
		{
			dx = -sinf(m_Yaw);
			dz = -cosf(m_Yaw);
			dist = 1.0f;
		}
		float push = minDist - dist;
		m_Position.x += dx / dist * push;
		m_Position.z += dz / dist * push;
		Arena::ClampToArena(m_Position, kRadius);
	}
}

BlockPose Player::BuildLocomotionPose() const
{
	BlockPose idle = GuardPose();
	float breath = sinf(m_IdleTime * 2.2f);
	idle.bodyY += breath * 0.02f;
	idle.armR.x += breath * 0.03f;
	idle.armL.x += breath * 0.03f;

	BlockPose run = GuardPose();
	float s = sinf(m_WalkPhase);
	run.legL.x = -s * 0.8f;
	run.legR.x = s * 0.8f;
	run.body.x = 0.22f;
	run.body.z = s * 0.04f;
	run.head.x = -0.12f;
	run.bodyY = -0.04f - fabsf(cosf(m_WalkPhase)) * 0.06f;
	run.armR.x = -0.75f + s * 0.08f;
	run.armL.x = -0.85f + s * 0.08f;

	return BlockPose::Lerp(idle, run, m_MoveBlend);
}

BlockPose Player::BuildAttackPose() const
{
	switch (m_Attack)
	{
	case AttackType::Combo1: return Combo1Pose(m_AttackTime);
	case AttackType::Combo2: return Combo2Pose(m_AttackTime);
	case AttackType::Combo3: return Combo3Pose(m_AttackTime);
	case AttackType::Heavy:  return HeavyPose(m_AttackTime);
	case AttackType::Skill:  return SkillPose(m_AttackTime);
	default: break;
	}
	return GuardPose();
}

BlockPose Player::BuildVictoryPose() const
{
	// 勝利: 剣を高く掲げる
	float t = SmoothStep01(m_VictoryTime / 0.6f);
	BlockPose up = MakePose(XMFLOAT3(-0.10f, 0.0f, 0.0f), XMFLOAT3(-0.25f, 0.0f, 0.0f),
		XMFLOAT3(-0.15f, 0.0f, -0.35f), XMFLOAT3(-2.95f, 0.0f, 0.25f), 0.0f, 0.0f,
		XMFLOAT3(3.10f, 0.0f, 0.0f), 0.0f, 0.0f);
	return BlockPose::Lerp(GuardPose(), up, t);
}

// ---------------------------------------------------------------------------
// STEP05: 回避
// ---------------------------------------------------------------------------
bool Player::TryStartDodge(const Vector3& moveInput)
{
	if (m_DodgeCharges < 1.0f) return false; // 連続使用の制限(仕様書7章)
	m_DodgeCharges -= 1.0f;

	// 入力方向へ。入力が無ければ後ろへ下がる(仕様書7章: 前方/左/右/後方)
	if (moveInput.length() > 0.1f)
	{
		m_DodgeDir = moveInput;
	}
	else
	{
		m_DodgeDir = Vector3(-sinf(m_Yaw), 0.0f, -cosf(m_Yaw));
	}
	m_DodgeDir.normalize();

	m_State = State::Dodge;
	m_DodgeTime = 0.0f;
	m_AfterImageTimer = 0.0f;
	m_Yaw = atan2f(m_DodgeDir.x, m_DodgeDir.z);

	EffectManager* effects = EffectManager::Get();
	if (effects) effects->SpawnDust(m_Position, 4, 0.3f);
	BattleSound::PlayGlobal(BattleSe::Dodge, RandomRange(1.25f, 1.4f));

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddFovKick(0.04f);
	return true;
}

void Player::UpdateDodge(float dt, const Vector3& moveInput, bool attackPressed)
{
	m_DodgeTime += dt;
	float u = Saturate(m_DodgeTime / kDodgeDuration);
	float k = (1.0f - u);
	m_Velocity = m_DodgeDir * (kDodgeSpeed * k * k);

	if (m_DodgeTime >= kDodgeAttackCancel && TrySpecialInputs(moveInput)) return;

	// 回避の後半から攻撃に繋げられる(回避攻撃)
	if (attackPressed && m_DodgeTime >= kDodgeAttackCancel)
	{
		StartAttack(AttackType::Combo1, moveInput);
		return;
	}

	if (m_DodgeTime >= kDodgeDuration)
	{
		m_State = State::Move;
		m_Velocity = m_Velocity * 0.3f;
	}
}

bool Player::IsDodgeInvulnerable() const
{
	return m_State == State::Dodge && m_DodgeTime >= kDodgeInvulnStart && m_DodgeTime <= kDodgeInvulnEnd;
}

// ---------------------------------------------------------------------------
// STEP06: ガード・パリィ
// ---------------------------------------------------------------------------
void Player::StartGuard(bool fresh)
{
	m_State = State::Guard;
	// 押した瞬間からパリィの受付が始まる。押しっぱなしで入った場合はパリィにならない
	m_GuardTime = fresh ? 0.0f : 1.0f;
}

void Player::FaceBoss(float dt, float speed)
{
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!boss || boss->IsDead()) return;
	Vector3 b = boss->GetPosition();
	float dx = b.x - m_Position.x;
	float dz = b.z - m_Position.z;
	if (dx * dx + dz * dz < 0.0001f) return;
	m_Yaw = AngleLerp(m_Yaw, atan2f(dx, dz), Saturate(1.0f - expf(-speed * dt)));
}

void Player::UpdateGuard(float dt, const Vector3& moveInput, bool attackPressed, bool heavyPressed, bool dodgePressed, bool guardHeld)
{
	m_GuardTime += dt;

	if (TrySpecialInputs(moveInput)) return;
	if (dodgePressed && TryStartDodge(moveInput)) return;
	if (attackPressed)
	{
		StartAttack(AttackType::Combo1, moveInput);
		return;
	}
	if (heavyPressed)
	{
		StartAttack(AttackType::Heavy, moveInput);
		return;
	}
	if (!guardHeld)
	{
		m_State = State::Move;
		return;
	}

	// 構えたままゆっくり動ける。常に敵の方を向く
	Vector3 targetVelocity = moveInput * kGuardMoveSpeed;
	m_Velocity = m_Velocity + (targetVelocity - m_Velocity) * Saturate(1.0f - expf(-12.0f * dt));
	FaceBoss(dt, 15.0f);
}

// ---------------------------------------------------------------------------
// STEP07: ボスの攻撃を受ける
// ---------------------------------------------------------------------------
void Player::GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const
{
	outA = Vector3(m_Position.x, 0.35f, m_Position.z);
	outB = Vector3(m_Position.x, 1.55f, m_Position.z);
	outRadius = kRadius;
}

HitResult Player::ReceiveBossAttack(const BossHitInfo& hit)
{
	if (m_DemoMode || m_State == State::Dead) return HitResult::Ignored;
	if (hit.hitId == m_LastBossHitId) return HitResult::Ignored;
	m_LastBossHitId = hit.hitId;

	if (m_InvulnTimer > 0.0f || m_State == State::Knockdown || m_State == State::Ultimate || m_State == State::Escape) return HitResult::Ignored;

	// 回避の無敵時間で避けた = 回避成功
	if (IsDodgeInvulnerable())
	{
		m_DodgeSuccessCount++;

		// 押した直後に避けた = ジャスト回避: 敵だけがスローになる
		if (m_DodgeTime <= kJustDodgeWindow && !m_WitchActive && m_JustCooldown <= 0.0f)
		{
			StartWitchTime(hit);
			return HitResult::Dodged;
		}

		BattleHud::ShowNotice("回避成功", 0.8f);
		GameTime::SlowMotion(0.30f, 0.45f);
		EffectManager* effects = EffectManager::Get();
		if (effects) effects->SpawnAfterImage(m_Model, XMFLOAT3(0.6f, 0.9f, 1.0f), 0.5f);
		BattleSound::PlayGlobal(BattleSe::Dodge, 1.6f, 0.8f);
		AddUltGauge(8.0f);
		return HitResult::Dodged;
	}

	if (m_State == State::Guard)
	{
		// 正面(左右100度くらい)からの攻撃だけ防げる
		Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
		Vector3 toAttacker = hit.direction * -1.0f;
		if (Vector3::dot(forward, toAttacker) >= -0.17f)
		{
			if (m_GuardTime <= kParryWindow)
			{
				OnParry(hit);
				return HitResult::Parried;
			}
			OnGuard(hit);
			return HitResult::Guarded;
		}
	}

	OnDamaged(hit);
	return HitResult::Hit;
}

void Player::OnParry(const BossHitInfo& hit)
{
	// 仕様書8.2: 大量の火花・一瞬スローモーション・金属音を強調・敵が体勢を崩す・反撃チャンス
	m_ParryCount++;
	AddUltGauge(15.0f);
	m_CounterTimer = kCounterDuration;
	m_GuardTime = 1.0f; // 同じ構えのまま2回目はパリィにならない
	m_Push = hit.direction * 1.5f;

	GameTime::HitStop(0.10f, 0.0f);
	GameTime::SlowMotion(0.55f, 0.2f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.22f, 0.3f);
		camera->AddFovKick(-0.14f);
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 up(0.0f, 0.4f, 0.0f);
		effects->SpawnSparks(hit.point, hit.direction * -1.0f + up, 60, SparkStyle::Parry, 1.2f);
		effects->SpawnSparks(hit.point, hit.direction + up, 25, SparkStyle::Heavy);
		effects->SpawnColoredFlash(hit.point, 2.4f, XMFLOAT3(0.75f, 0.9f, 1.0f), 0.22f);
	}

	BattleSound::PlayGlobal(BattleSe::Parry, 1.9f);
	BattleSound::PlayGlobal(BattleSe::Guard, 1.35f, 0.8f);
	BattleSound::PlayGlobal(BattleSe::Impact, 1.3f, 0.7f);

	BattleHud::ShowNotice("PARRY!", 1.0f);
	BattleHud::FlashScreen(1.0f, 1.0f, 1.0f, 0.35f);
}

void Player::OnGuard(const BossHitInfo& hit)
{
	m_LastHitDir = hit.direction;
	// 仕様書8.1: 被ダメージ軽減・火花・金属音・小さなカメラ振動
	float chip = hit.damage * 0.15f * Progress::GetDamageTakenMul();
	m_Hp -= chip;
	if (m_Hp < 1.0f) m_Hp = 1.0f; // ガードの削りでは倒れない
	m_DamageTaken += chip;

	m_Push = hit.direction * (hit.heavy ? 6.0f : 3.5f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(hit.heavy ? 0.18f : 0.1f, 0.15f);
	GameTime::HitStop(0.05f, 0.05f);

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnSparks(hit.point, hit.direction * -1.0f + Vector3(0.0f, 0.5f, 0.0f), 18, SparkStyle::Normal);
		effects->SpawnImpactFlash(hit.point, 0.9f, false);
	}
	BattleSound::PlayGlobal(BattleSe::Guard, RandomRange(1.45f, 1.6f));

	// 重い攻撃はガードしても体勢が崩れる
	if (hit.heavy)
	{
		m_State = State::Hit;
		m_HitTime = 0.0f;
		m_HitDuration = 0.45f;
		m_Velocity = Vector3(0.0f, 0.0f, 0.0f);
	}
}

void Player::OnDamaged(const BossHitInfo& hit)
{
	m_LastHitDir = hit.direction;
	float damage = hit.damage * Progress::GetDamageTakenMul();   // 防具で減る
	m_Hp -= damage;
	m_DamageTaken += damage;
	m_ComboCount = 0;
	m_ComboTimer = 0.0f;
	m_CounterTimer = 0.0f;
	m_Velocity = Vector3(0.0f, 0.0f, 0.0f);

	// 攻撃してきた方を向く(後ろへ倒れる見た目になる)
	m_Yaw = atan2f(-hit.direction.x, -hit.direction.z);

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		effects->SpawnSparks(hit.point, hit.direction + Vector3(0.0f, 0.4f, 0.0f), hit.heavy ? 30 : 18, SparkStyle::Damage);
		effects->SpawnColoredFlash(hit.point, hit.heavy ? 1.6f : 1.1f, XMFLOAT3(1.0f, 0.35f, 0.25f), 0.12f);
	}
	BattleSound::PlayGlobal(BattleSe::PlayerHit, hit.heavy ? 0.7f : 0.85f);
	GameTime::HitStop(hit.heavy ? 0.09f : 0.06f, 0.03f);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera) camera->AddShake(hit.heavy ? 0.35f : 0.2f, 0.25f);
	BattleHud::FlashScreen(0.8f, 0.05f, 0.05f, hit.heavy ? 0.45f : 0.3f);

	if (m_Hp <= 0.0f)
	{
		m_Hp = 0.0f;
		m_State = State::Dead;
		m_DeadTime = 0.0f;
		m_Push = hit.direction * 7.0f;
		Battle::NotifyPlayerDefeated();
		return;
	}

	if (hit.heavy)
	{
		// 吹き飛び(仕様書4.1 Knockback)
		m_State = State::Knockdown;
		m_KnockTime = 0.0f;
		m_Push = hit.direction * 8.0f;
	}
	else
	{
		m_State = State::Hit;
		m_HitTime = 0.0f;
		m_HitDuration = 0.38f;
		m_Push = hit.direction * (hit.knockback * 0.6f);
		m_InvulnTimer = 0.25f;
	}
}

// ---------------------------------------------------------------------------
// ポーズ(STEP05～07)
// ---------------------------------------------------------------------------
BlockPose Player::BuildDodgePose() const
{
	BlockPose p = DodgePoseBase();
	// 抜けきる直前に体を起こす
	float k = SmoothStep01((m_DodgeTime - 0.28f) / 0.14f);
	return BlockPose::Lerp(p, GuardPose(), k);
}

BlockPose Player::BuildGuardPose() const
{
	BlockPose p = GuardPoseBase();
	// パリィ受付中は少し前に押し出す(構えた瞬間がわかるように)
	float k = 1.0f - Saturate(m_GuardTime / kParryWindow);
	p.body.x += 0.10f * k;
	p.bodyForward += 0.08f * k;

	float s = sinf(m_WalkPhase);
	float moving = Saturate(sqrtf(m_Velocity.x * m_Velocity.x + m_Velocity.z * m_Velocity.z) / kGuardMoveSpeed);
	p.legL.x += -s * 0.35f * moving;
	p.legR.x += s * 0.35f * moving;
	return p;
}

BlockPose Player::BuildHitPose() const
{
	if (m_State == State::Hit)
	{
		float k = 1.0f - SmoothStep01(m_HitTime / m_HitDuration);
		return BlockPose::Lerp(GuardPose(), HitPoseBase(), k);
	}
	if (m_State == State::Dead)
	{
		return LyingPose();
	}

	// Knockdown: 吹き飛ぶ → 倒れている → しゃがんで起き上がる
	float t = m_KnockTime;
	if (t < 0.45f) return HitPoseBase();
	if (t < 1.05f) return LyingPose();
	float k = SmoothStep01((t - 1.05f) / 0.3f);
	BlockPose p = BlockPose::Lerp(LyingPose(), GetUpPose(), k);
	float k2 = SmoothStep01((t - 1.30f) / 0.2f);
	return BlockPose::Lerp(p, GuardPose(), k2);
}

float Player::GetKnockdownTilt() const
{
	// 足元を軸に後ろへ倒れる(マイナス = 後ろ)
	if (m_State == State::Dead)
	{
		return -1.45f * EaseOutCubic(m_DeadTime / 0.6f);
	}
	if (m_State == State::Escape)
	{
		// 倒れかけから一気に起き上がる
		return m_EscapeTilt * (1.0f - SmoothStep01(m_EscapeTime / 0.15f));
	}
	if (m_State != State::Knockdown) return 0.0f;

	float t = m_KnockTime;
	if (t < 0.30f) return -0.9f * EaseOutCubic(t / 0.30f);
	if (t < 0.45f) return -0.9f - 0.55f * SmoothStep01((t - 0.30f) / 0.15f);
	if (t < 1.05f) return -1.45f;
	return -1.45f * (1.0f - SmoothStep01((t - 1.05f) / 0.40f));
}

// ---------------------------------------------------------------------------
// STEP09: 武器スキル・必殺技
// ---------------------------------------------------------------------------
bool Player::TrySpecialInputs(const Vector3& moveInput)
{
	if (m_InUlt && TryStartUltimate()) return true;
	if (m_InSkill && m_SkillCooldown <= 0.0f)
	{
		StartAttack(AttackType::Skill, moveInput);
		return true;
	}
	return false;
}

void Player::AddUltGauge(float amount)
{
	m_UltGauge += amount;
	if (m_UltGauge >= kUltMax)
	{
		m_UltGauge = kUltMax;
		if (!m_UltReadyNotified)
		{
			// 仕様書17.3「必殺技使用可能通知」
			m_UltReadyNotified = true;
			BattleHud::ShowNotice("必殺技 READY [R]", 1.2f);
			BattleSound::PlayGlobal(BattleSe::Guard, 1.8f, 0.6f);
			EffectManager* effects = EffectManager::Get();
			if (effects) effects->SpawnEmbers(m_Position + Vector3(0.0f, 1.0f, 0.0f), 20, 0.8f, SparkStyle::Heavy);
		}
	}
}

bool Player::TryStartUltimate()
{
	if (m_UltGauge < kUltMax) return false;
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!boss || !boss->CanBeHit()) return false;

	m_State = State::Ultimate;
	m_UltTime = 0.0f;
	m_UltHitIndex = 0;
	m_UltDashStarted = false;
	m_UltFinalDone = false;
	m_UltReleased = false;
	m_UltGauge = 0.0f;
	m_UltReadyNotified = false;
	m_UltKind = Progress::GetSelectedSpecial();
	m_UltStep = 0;
	m_UltAim = boss->GetPosition();
	m_Velocity = Vector3(0.0f, 0.0f, 0.0f);
	m_Push = Vector3(0.0f, 0.0f, 0.0f);
	m_CounterTimer = 0.0f;

	// ジャスト回避のスロー中なら終わらせる(必殺技は時間を完全に止める)
	if (m_WitchActive)
	{
		m_WitchActive = false;
		GameTime::CancelEnemySlow();
	}

	// 仕様書10章: 必殺技入力 → カメラ接近 → 時間減速(ボスを止める)→ 構える → 武器にエネルギー集中
	boss->SetFrozen(true);

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->SetCinematic(1);
		camera->AddFovKick(-0.10f);
	}
	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetOverrideMood(true, 0.85f, XMFLOAT3(0.6f, 0.7f, 1.0f));

	BattleHud::ShowNotice(Progress::GetSpecialInfo(m_UltKind).name, 1.2f);
	if (m_UltKind == Progress::SpecialCannon && light) light->SetOverrideMood(true, 0.35f, XMFLOAT3(0.45f, 0.55f, 1.0f)); // 空が宇宙のように暗くなる
	BattleHud::FlashScreen(1.0f, 1.0f, 1.0f, 0.45f);
	BattleSound::PlayGlobal(BattleSe::Ultimate, 0.9f);
	BattleSound::PlayGlobal(BattleSe::Impact, 1.4f, 0.6f);

	EffectManager* effects = EffectManager::Get();
	if (effects) effects->GetPlayerTrail().SetStyle(XMFLOAT3(1.0f, 0.80f, 0.35f), 1.4f, 0.20f);
	return true;
}

void Player::ApplyUltHit(float damageMul, bool finalBlow, const Vector3& hitPoint)
{
	AttackData a = GetGreatswordAttack(finalBlow ? AttackType::Heavy : AttackType::Combo1);
	a.damageMul = damageMul;
	a.hitStop = finalBlow ? 0.25f : 0.035f;
	a.shake = finalBlow ? 0.70f : 0.12f;
	a.shakeTime = finalBlow ? 0.60f : 0.10f;
	a.sparkCount = finalBlow ? 110 : 18;
	a.breakValue = finalBlow ? 40.0f : 6.0f;
	a.knockback = finalBlow ? 6.0f : 0.5f;

	m_AttackHitId = s_NextHitId++;
	m_HitThisAttack = false;
	ApplyHit(a, hitPoint, 1.0f);
}

void Player::UpdateUltimate(float dt)
{
	float prev = m_UltTime;
	m_UltTime += dt;
	float t = m_UltTime;
	m_Velocity = Vector3(0.0f, 0.0f, 0.0f);

	if (m_UltKind == Progress::SpecialCannon) { UpdateUltCannon(t, prev); return; }
	if (m_UltKind == Progress::SpecialRuinBreak) { UpdateUltRuin(t, prev); return; }
	const bool plus = (m_UltKind == Progress::SpecialPlus);

	Boss* boss = Manager::GetGameObject<Boss>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();

	if (t < kUltDashStart || t > kUltDashEnd) FaceBoss(dt, 20.0f);

	Vector3 bladeMid = (FromXM(m_Model.GetBladeBase()) + FromXM(m_Model.GetBladeTip())) * 0.5f;

	// 武器にエネルギー集中
	if (effects && t < kUltDashStart - 0.05f)
	{
		effects->SpawnConverge(bladeMid, 3, 2.4f, SparkStyle::Heavy);
	}

	// 高速で踏み込む
	if (!m_UltDashStarted && t >= kUltDashStart)
	{
		m_UltDashStarted = true;
		m_UltStart = m_Position;
		m_UltTarget = m_Position;
		if (boss)
		{
			Vector3 b = boss->GetPosition();
			Vector3 dir(b.x - m_Position.x, 0.0f, b.z - m_Position.z);
			float len = dir.length();
			if (len > 0.001f)
			{
				dir = dir * (1.0f / len);
				float stop = Boss::kRadius + kRadius + 0.9f;
				if (len > stop) m_UltTarget = m_Position + dir * (len - stop);
			}
		}
		if (camera) camera->SetCinematic(2);
		BattleSound::PlayGlobal(BattleSe::Dodge, 0.8f, 1.0f);
	}
	if (m_UltDashStarted && t <= kUltDashEnd + 0.02f)
	{
		float u = Saturate((t - kUltDashStart) / (kUltDashEnd - kUltDashStart));
		m_Position = m_UltStart + (m_UltTarget - m_UltStart) * EaseOutCubic(u);
	}

	// 高速連続斬撃(各振りの真ん中で当てる)
	while (m_UltHitIndex < kUltSlashCount)
	{
		float hitTime = kUltDashEnd + kUltSlashInterval * (m_UltHitIndex + 0.5f);
		if (t < hitTime) break;
		if (boss && boss->CanBeHit())
		{
			Vector3 chest = FromXM(boss->GetChestPosition());
			Vector3 point = chest + Vector3(RandomRange(-0.4f, 0.4f), RandomRange(-0.5f, 0.4f), RandomRange(-0.4f, 0.4f));
			ApplyUltHit(plus ? 0.7f : 0.6f, false, point);
		}
		BattleSound::PlayGlobal(BattleSe::Swing, RandomRange(1.2f, 1.35f), 0.7f);
		m_UltHitIndex++;
	}

	// とどめの振りかぶり: 再びエネルギーを集める
	if (effects && t >= kUltRaiseStart && t < kUltSlamStart)
	{
		effects->SpawnConverge(FromXM(m_Model.GetBladeTip()), 4, 2.0f, SparkStyle::Heavy);
	}
	if (prev < kUltRaiseStart && t >= kUltRaiseStart)
	{
		BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.6f, 1.0f);
		if (camera) camera->AddFovKick(-0.06f);
	}

	// 強烈な斬撃 → 爆発・衝撃波 → ダメージ表示
	if (!m_UltFinalDone && t >= kUltFinalHit)
	{
		m_UltFinalDone = true;
		Vector3 forward(sinf(m_Yaw), 0.0f, cosf(m_Yaw));
		Vector3 ground = m_Position + forward * 2.2f;
		Vector3 flashPos = ground + Vector3(0.0f, 1.5f, 0.0f);

		if (boss && boss->CanBeHit())
		{
			Vector3 chest = FromXM(boss->GetChestPosition());
			ApplyUltHit(plus ? 6.0f : 5.0f, true, chest);
			ground = Vector3(chest.x, 0.0f, chest.z);
			flashPos = chest;
		}

		if (effects)
		{
			effects->SpawnShockwave(ground, 9.0f, true);
			effects->SpawnShockwave(ground, 5.5f, false);
			effects->SpawnColoredFlash(flashPos, 4.5f, XMFLOAT3(1.0f, 0.85f, 0.45f), 0.40f);
			effects->SpawnDebris(ground, 30, 1.6f);
			effects->SpawnEmbers(flashPos, 40, 1.5f, SparkStyle::Heavy);
			effects->SpawnSparks(flashPos, Vector3(0.0f, 1.0f, 0.0f), 60, SparkStyle::Heavy, 1.3f);
		}
		// 爆発に巻き込まれた雑魚はまとめて吹き飛ぶ
		Minion::DamageInRadius(ground, 9.0f, 600.0f, s_NextHitId++);

		if (camera) camera->AddFovKick(-0.18f);
		BattleHud::FlashScreen(1.0f, 0.95f, 0.8f, 0.6f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.7f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.55f, 1.2f);
	}

	// 極: とどめの後に、追い打ちの斬撃と衝撃波が三度走る
	if (plus && m_UltFinalDone)
	{
		while (m_UltStep < 3 && t >= kUltFinalHit + 0.13f * (m_UltStep + 1))
		{
			Vector3 at = boss ? FromXM(boss->GetChestPosition()) : m_Position;
			if (boss && boss->CanBeHit()) ApplyUltHit(0.8f, false, at + Vector3(RandomRange(-0.5f, 0.5f), RandomRange(-0.3f, 0.5f), RandomRange(-0.5f, 0.5f)));
			if (effects)
			{
				Vector3 ground(at.x, 0.0f, at.z);
				effects->SpawnShockwave(ground, 6.0f + 2.0f * m_UltStep, true);
				effects->SpawnColoredFlash(at, 2.6f, XMFLOAT3(1.0f, 0.45f, 0.20f), 0.25f);
				effects->SpawnSparks(at, Vector3(0.0f, 1.0f, 0.0f), 30, SparkStyle::Heavy);
			}
			Minion::DamageInRadius(Vector3(at.x, 0.0f, at.z), 10.0f, 200.0f, s_NextHitId++);
			if (camera) camera->AddShake(0.3f, 0.2f);
			BattleSound::PlayGlobal(BattleSe::SwingHeavy, 0.75f + 0.1f * m_UltStep, 0.9f);
			m_UltStep++;
		}
	}

	// 通常時間に戻る
	if (!m_UltReleased && t >= kUltRelease)
	{
		m_UltReleased = true;
		if (boss) boss->SetFrozen(false);
		if (camera) camera->SetCinematic(0);
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->SetOverrideMood(false);
		if (boss && !boss->IsDead()) GameTime::SlowMotion(0.5f, 0.45f);
	}

	if (t >= kUltEnd)
	{
		m_State = State::Move;
		m_InvulnTimer = 0.3f;
	}
}

BlockPose Player::BuildUltimatePose() const
{
	float t = m_UltTime;
	// 砲撃・ルイン・ブレイクは、連斬の動きの一部を時間を置き換えて使う
	if (m_UltKind == Progress::SpecialCannon)
	{
		if (t < kCanBlast) t = (t < 0.8f) ? t : kUltDashStart - 0.05f;       // 剣を天へ掲げたまま(光線が落ちるまで)
		else t = kUltFinalHit + (t - kCanBlast);                             // 振り下ろして構え直す
	}
	else if (m_UltKind == Progress::SpecialRuinBreak)
	{
		if (t < kRuinDash) t = (t < 0.8f) ? t : kUltDashStart - 0.05f;
		else if (t < kRuinDashEnd) t = kUltDashStart + (t - kRuinDash) / (kRuinDashEnd - kRuinDash) * (kUltDashEnd - kUltDashStart);
		else if (t < kRuinSlash) t = kUltRaiseStart + (t - kRuinDashEnd) / (kRuinSlash - kRuinDashEnd) * (kUltFinalHit - kUltRaiseStart);
		else t = kUltFinalHit + (t - kRuinSlash);
	}
	if (t < kUltDashStart)
	{
		BlockPose p = BlockPose::Lerp(GuardPose(), UltChargePose(), SmoothStep01(t / 0.4f));
		p.bodyY += sinf(t * 40.0f) * 0.01f; // 力をためる震え
		return p;
	}
	if (t < kUltDashEnd)
	{
		return DodgePoseBase();
	}
	if (t < kUltRaiseStart)
	{
		float phase = (t - kUltDashEnd) / kUltSlashInterval;
		int index = (int)phase;
		float u = phase - (float)index;
		if (index % 2 == 0) return Combo1Pose(0.10f + u * 0.14f);
		return Combo2Pose(0.11f + u * 0.15f);
	}
	if (t < kUltSlamStart)
	{
		float u = (t - kUltRaiseStart) / (kUltSlamStart - kUltRaiseStart);
		return HeavyPose(0.35f + u * 0.23f);
	}
	if (t < kUltFinalHit + 0.02f)
	{
		float u = Saturate((t - kUltSlamStart) / (kUltFinalHit + 0.02f - kUltSlamStart));
		return HeavyPose(0.58f + u * 0.12f);
	}
	float u = Saturate((t - kUltFinalHit) / (kUltEnd - kUltFinalHit));
	return HeavyPose(0.70f + u * 0.55f);
}

void Player::Draw()
{
	m_Model.Draw();
	if (m_State == State::Ultimate) DrawUltFx();
}

// ===========================================================================
// 必殺技: 星墜の砲撃・ルイン・ブレイク(追加改修・最終強化指示書 6章)
// ===========================================================================
XMFLOAT3 Player::UltEnergyColor() const
{
	// 装備中の剣でエネルギーの色を変える
	switch (Progress::GetEquipped())
	{
	case Progress::Greatsword:   return XMFLOAT3(1.0f, 0.55f, 0.20f);
	case Progress::KnightSword:  return XMFLOAT3(0.45f, 0.70f, 1.0f);
	case Progress::BlackCleaver: return XMFLOAT3(1.0f, 0.18f, 0.08f);
	case Progress::HolySword:    return XMFLOAT3(1.0f, 0.90f, 0.55f);
	case Progress::SiegeBlade:   return XMFLOAT3(1.0f, 0.50f, 0.10f);
	case Progress::VoidSword:    return XMFLOAT3(0.65f, 0.45f, 1.0f);
	default:                     return XMFLOAT3(0.75f, 0.92f, 1.0f);
	}
}

void Player::UpdateUltCannon(float t, float prev)
{
	Boss* boss = Manager::GetGameObject<Boss>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	FaceBoss(1.0f / 60.0f, 20.0f);
	if (boss) m_UltAim = boss->GetPosition();
	Vector3 aim(m_UltAim.x, 0.0f, m_UltAim.z);
	Vector3 sat = aim + Vector3(0.0f, kCanHeight, 0.0f);
	Vector3 muzzle = sat - Vector3(0.0f, 13.0f, 0.0f);

	// カメラのための向き: 標的からプレイヤーへ(d)と、その横(side)
	Vector3 d(m_Position.x - aim.x, 0.0f, m_Position.z - aim.z);
	if (d.length() < 0.01f) d = Vector3(0.0f, 0.0f, -1.0f);
	d.normalize();
	Vector3 side(d.z, 0.0f, -d.x);

	// ---- カット割り(位置と注視点を毎フレーム決める) ----
	if (camera)
	{
		if (t >= kCanAim && t < kCanCut2)
		{
			// カット1: プレイヤーの足元から空を見上げる。ゆっくり寄る
			float u = (t - kCanAim) / (kCanCut2 - kCanAim);
			Vector3 eye = m_Position + d * (3.2f - u * 0.8f) + side * 1.6f + Vector3(0.0f, 0.8f, 0.0f);
			camera->SetMode(Camera::Mode::Script);
			camera->SetScriptView(eye, sat + side * (4.0f * (1.0f - u)), 0.22f - u * 0.10f);
		}
		else if (t >= kCanCut2 && t < kCanBeam)
		{
			// カット2: 宇宙の衛星砲の肩越しに、はるか下の標的を見下ろす
			float u = (t - kCanCut2) / (kCanBeam - kCanCut2);
			Vector3 eye = sat + side * (17.0f - u * 3.0f) + d * 9.0f + Vector3(0.0f, 7.0f - u * 2.0f, 0.0f);
			camera->SetScriptView(eye, aim + Vector3(0.0f, 1.0f, 0.0f), -0.08f - u * 0.10f);
		}
		else if (t >= kCanBeam && t < kCanBlast + 0.35f)
		{
			// カット3: 横から。空から落ちる光の柱と、照らされる標的
			float u = (t - kCanBeam) / (kCanBlast + 0.35f - kCanBeam);
			Vector3 eye = aim + side * (24.0f - u * 4.0f) + d * 8.0f + Vector3(0.0f, 4.0f, 0.0f);
			camera->SetScriptView(eye, aim + Vector3(0.0f, 9.0f - u * 5.0f, 0.0f), 0.20f);
		}
		else if (t >= kCanBlast + 0.35f && camera->GetMode() == Camera::Mode::Script)
		{
			// いつものカメラへ戻す(爆発の余韻)
			camera->SetMode(Camera::Mode::Battle);
			camera->SetCinematic(2);
		}
	}

	// 剣を天へ掲げてエネルギーを送る
	if (effects && t < kCanAim) effects->SpawnConverge(FromXM(m_Model.GetBladeTip()), 3, 1.8f, SparkStyle::Heavy);
	if (prev < kCanAim && t >= kCanAim)
	{
		BattleHud::FlashScreen(0.5f, 0.7f, 1.0f, 0.30f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.55f, 0.8f);
	}
	// 照準(標的の足元に大きな円)
	if (prev < kCanCut2 && t >= kCanCut2)
	{
		if (effects) effects->SpawnTargetMarker(aim, 5.5f, (kCanBlast - kCanCut2), XMFLOAT3(0.35f, 0.65f, 1.0f));
		BattleSound::PlayGlobal(BattleSe::Guard, 0.5f, 0.8f);
	}
	// 充填: 砲口に光が集まる
	if (effects && t >= kCanAim + 0.6f && t < kCanBeam)
	{
		effects->SpawnConverge(muzzle, 5, 6.0f, SparkStyle::Heavy);
	}
	if (prev < kCanBeam && t >= kCanBeam)
	{
		BattleHud::FlashScreen(0.7f, 0.85f, 1.0f, 0.45f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.45f, 1.2f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.45f, 1.0f);
	}
	// 光線: 何度も当たる
	while (m_UltStep < kCanBeamTicks && t >= kCanBeam + (kCanBlast - kCanBeam) * (m_UltStep + 0.5f) / kCanBeamTicks)
	{
		if (boss && boss->CanBeHit())
		{
			Vector3 chest = FromXM(boss->GetChestPosition());
			ApplyUltHit(0.7f, false, chest + Vector3(RandomRange(-0.4f, 0.4f), RandomRange(-0.3f, 0.6f), RandomRange(-0.4f, 0.4f)));
		}
		if (effects) effects->SpawnSparks(aim + Vector3(0.0f, 0.3f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 36, SparkStyle::Heavy, 1.3f);
		if (camera) camera->AddShake(0.3f, 0.15f);
		m_UltStep++;
	}
	// 着弾の大爆発
	if (!m_UltFinalDone && t >= kCanBlast)
	{
		m_UltFinalDone = true;
		if (boss && boss->CanBeHit()) ApplyUltHit(7.5f, true, FromXM(boss->GetChestPosition()));
		if (effects)
		{
			effects->SpawnShockwave(aim, 14.0f, true);
			effects->SpawnShockwave(aim, 8.0f, false);
			effects->SpawnColoredFlash(aim + Vector3(0.0f, 2.0f, 0.0f), 8.0f, XMFLOAT3(0.6f, 0.8f, 1.0f), 0.55f);
			effects->SpawnDebris(aim, 46, 2.2f);
			effects->SpawnEmbers(aim + Vector3(0.0f, 1.5f, 0.0f), 70, 2.6f, SparkStyle::Heavy);
		}
		Minion::DamageInRadius(aim, 14.0f, 900.0f, s_NextHitId++);
		if (camera) { camera->AddShake(1.0f, 0.9f); camera->AddFovKick(-0.2f); }
		BattleHud::FlashScreen(1.0f, 1.0f, 1.0f, 0.75f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.5f, 1.2f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.4f, 1.3f);
	}
	if (!m_UltReleased && t >= kCanRelease)
	{
		m_UltReleased = true;
		if (boss) boss->SetFrozen(false);
		if (camera)
		{
			if (camera->GetMode() == Camera::Mode::Script) camera->SetMode(Camera::Mode::Battle);
			camera->SetCinematic(0);
		}
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->SetOverrideMood(false);
		if (boss && !boss->IsDead()) GameTime::SlowMotion(0.5f, 0.45f);
	}
	if (t >= kCanEnd)
	{
		m_State = State::Move;
		m_InvulnTimer = 0.3f;
	}
}

void Player::UpdateUltRuin(float t, float prev)
{
	Boss* boss = Manager::GetGameObject<Boss>();
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	if (t < kRuinDash || t > kRuinDashEnd) FaceBoss(1.0f / 60.0f, 20.0f);
	if (boss) m_UltAim = boss->GetPosition();
	XMFLOAT3 c = UltEnergyColor();

	if (prev < kRuinFly && t >= kRuinFly)
	{
		BattleSound::PlayGlobal(BattleSe::Dodge, 1.3f, 0.8f);
		if (camera) camera->SetCinematic(2);
	}
	// 剣が次々に貫く
	while (m_UltStep < kRuinSwords && t >= kRuinPierce + kRuinPierceGap * m_UltStep)
	{
		if (boss && boss->CanBeHit())
		{
			Vector3 chest = FromXM(boss->GetChestPosition());
			ApplyUltHit(0.7f, false, chest + Vector3(RandomRange(-0.4f, 0.4f), RandomRange(-0.4f, 0.4f), RandomRange(-0.4f, 0.4f)));
			if (effects) effects->SpawnColoredFlash(chest, 1.4f, c, 0.15f);
		}
		Minion::DamageInRadius(Vector3(m_UltAim.x, 0.0f, m_UltAim.z), 5.0f, 120.0f, s_NextHitId++);
		BattleSound::PlayGlobal(BattleSe::Swing, RandomRange(1.4f, 1.6f), 0.6f);
		m_UltStep++;
	}
	// 踏み込み
	if (!m_UltDashStarted && t >= kRuinDash)
	{
		m_UltDashStarted = true;
		m_UltStart = m_Position;
		m_UltTarget = m_Position;
		Vector3 dir(m_UltAim.x - m_Position.x, 0.0f, m_UltAim.z - m_Position.z);
		float len = dir.length();
		float stop = Boss::kRadius + kRadius + 0.9f;
		if (len > stop) m_UltTarget = m_Position + dir * ((len - stop) / len);
		BattleSound::PlayGlobal(BattleSe::Dodge, 0.8f, 1.0f);
	}
	if (m_UltDashStarted && t <= kRuinDashEnd + 0.02f)
	{
		float u = Saturate((t - kRuinDash) / (kRuinDashEnd - kRuinDash));
		m_Position = m_UltStart + (m_UltTarget - m_UltStart) * EaseOutCubic(u);
	}
	// 巨大な一閃
	if (!m_UltFinalDone && t >= kRuinSlash)
	{
		m_UltFinalDone = true;
		Vector3 at = boss ? FromXM(boss->GetChestPosition()) : m_Position + Vector3(0.0f, 1.5f, 0.0f);
		if (boss && boss->CanBeHit()) ApplyUltHit(6.0f, true, at);
		Vector3 ground(at.x, 0.0f, at.z);
		if (effects)
		{
			effects->SpawnShockwave(ground, 10.0f, true);
			effects->SpawnColoredFlash(at, 5.0f, c, 0.45f);
			effects->SpawnSparks(at, Vector3(0.0f, 1.0f, 0.0f), 70, SparkStyle::Heavy, 1.3f);
			effects->SpawnDebris(ground, 24, 1.5f);
		}
		Minion::DamageInRadius(ground, 9.0f, 600.0f, s_NextHitId++);
		if (camera) camera->AddFovKick(-0.18f);
		BattleHud::FlashScreen(c.x, c.y, c.z, 0.55f);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.75f, 1.0f);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.55f, 1.2f);
	}
	if (!m_UltReleased && t >= kRuinRelease)
	{
		m_UltReleased = true;
		if (boss) boss->SetFrozen(false);
		if (camera) camera->SetCinematic(0);
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->SetOverrideMood(false);
		if (boss && !boss->IsDead()) GameTime::SlowMotion(0.5f, 0.45f);
	}
	if (t >= kRuinEnd)
	{
		m_State = State::Move;
		m_InvulnTimer = 0.3f;
	}
}

void Player::DrawUltFx() const
{
	float t = m_UltTime;
	XMFLOAT3 c = UltEnergyColor();
	Vector3 aim(m_UltAim.x, 0.0f, m_UltAim.z);

	if (m_UltKind == Progress::SpecialCannon && t >= kCanAim - 0.2f && t < kCanRelease)
	{
		// ---- 宇宙に浮かぶ衛星砲「星墜」 ----
		Vector3 sat = aim + Vector3(0.0f, kCanHeight, 0.0f);
		float unfold = SmoothStep01((t - kCanAim) / 0.9f);                 // 翼が開く
		float charge = SmoothStep01((t - kCanAim - 0.6f) / (kCanBeam - kCanAim - 0.6f));
		float leave = SmoothStep01((t - kCanBlast - 0.2f) / 0.5f);         // 撃ち終わると光が消える
		float spin = t * 0.6f;
		XMFLOAT4 metal(0.20f, 0.21f, 0.27f, 1.0f);
		XMFLOAT4 dark(0.10f, 0.11f, 0.15f, 1.0f);
		XMFLOAT4 gold(0.70f, 0.58f, 0.30f, 1.0f);
		XMFLOAT4 panel(0.10f, 0.16f, 0.36f, 1.0f);
		XMFLOAT3 glow(0.5f * charge * (1.0f - leave), 0.9f * charge * (1.0f - leave), 1.8f * charge * (1.0f - leave));

		// 星(見上げた時に宇宙に見えるよう、衛星の周りの大きな球の上に小さな光をまく)
		for (int i = 0; i < kCanStars; i++)
		{
			float h1 = sinf(i * 12.9898f) * 43758.5453f; h1 -= floorf(h1);
			float h2 = sinf(i * 78.233f) * 12345.678f; h2 -= floorf(h2);
			float a = h1 * XM_2PI;
			float el = 0.15f + h2 * 1.3f;
			Vector3 p = sat + Vector3(cosf(el) * sinf(a) * 70.0f, sinf(el) * 70.0f - 10.0f, cosf(el) * cosf(a) * 70.0f);
			float tw = 0.6f + 0.4f * sinf(t * 5.0f + i);
			BlockMesh::DrawBox(XMFLOAT3(p.x, p.y, p.z), XMFLOAT3(0.35f, 0.35f, 0.35f), 0.0f, XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), XMFLOAT3(1.6f * tw, 1.6f * tw, 1.8f * tw));
		}
		// 本体・砲身・砲口
		BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y, sat.z), XMFLOAT3(7.0f, 5.0f, 7.0f), spin * 0.3f, metal);
		BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y + 3.2f, sat.z), XMFLOAT3(4.0f, 1.6f, 4.0f), -spin * 0.3f, dark);
		BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y - 7.0f, sat.z), XMFLOAT3(2.8f, 9.0f, 2.8f), spin, dark);
		BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y - 11.8f, sat.z), XMFLOAT3(4.6f, 0.9f, 4.6f), spin * 2.0f, gold, glow);
		BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y - 12.8f, sat.z), XMFLOAT3(2.0f, 0.5f, 2.0f), 0.0f, XMFLOAT4(0.8f, 0.9f, 1.0f, 1.0f), XMFLOAT3(glow.x * 2.0f, glow.y * 2.0f, glow.z * 2.0f));
		// 回る輪(3本)
		for (int k = 0; k < 3; k++)
		{
			float ra = spin * (1.5f + k * 0.7f) * ((k % 2) ? -1.0f : 1.0f);
			BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y - 3.0f - k * 2.6f, sat.z), XMFLOAT3(10.0f - k * 1.8f, 0.35f, 0.7f), ra, gold, glow);
			BlockMesh::DrawBox(XMFLOAT3(sat.x, sat.y - 3.0f - k * 2.6f, sat.z), XMFLOAT3(0.7f, 0.35f, 10.0f - k * 1.8f), ra, gold, glow);
		}
		// 太陽光の翼(左右に開く)
		for (int sgn = -1; sgn <= 1; sgn += 2)
		{
			float len = 18.0f * unfold;
			float yaw = spin * 0.3f;
			float cx = sinf(yaw + XM_PIDIV2) * (3.5f + len * 0.5f) * sgn;
			float cz = cosf(yaw + XM_PIDIV2) * (3.5f + len * 0.5f) * sgn;
			BlockMesh::DrawBox(XMFLOAT3(sat.x + cx, sat.y + 0.5f, sat.z + cz), XMFLOAT3(len, 0.25f, 5.0f), yaw + XM_PIDIV2, panel, XMFLOAT3(0.05f, 0.10f + glow.y * 0.1f, 0.25f + glow.z * 0.1f));
			BlockMesh::DrawBox(XMFLOAT3(sat.x + cx, sat.y + 0.5f, sat.z + cz), XMFLOAT3(len, 0.3f, 0.3f), yaw + XM_PIDIV2, gold);
		}
		// 光の柱(空から地上へ)
		if (t >= kCanBeam && t < kCanBlast + 0.3f)
		{
			float w = 3.0f + 0.7f * sinf(t * 60.0f);
			if (t > kCanBlast) w *= 1.0f - (t - kCanBlast) / 0.3f;
			float top = sat.y - 13.0f;
			BlockMesh::DrawBox(XMFLOAT3(aim.x, top * 0.5f, aim.z), XMFLOAT3(w, top, w), t * 4.0f, XMFLOAT4(0.8f, 0.9f, 1.0f, 1.0f), XMFLOAT3(1.6f, 2.0f, 2.8f));
			BlockMesh::DrawBox(XMFLOAT3(aim.x, top * 0.5f, aim.z), XMFLOAT3(w * 0.45f, top, w * 0.45f), 0.0f, XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), XMFLOAT3(3.2f, 3.2f, 3.2f));
			// 足元で広がる光の輪
			float r = 3.0f + fmodf(t * 18.0f, 6.0f);
			BlockMesh::DrawBox(XMFLOAT3(aim.x, 0.08f, aim.z), XMFLOAT3(r, 0.06f, r), t * 2.0f, XMFLOAT4(0.7f, 0.85f, 1.0f, 1.0f), XMFLOAT3(1.0f, 1.4f, 2.0f));
		}
	}

	if (m_UltKind == Progress::SpecialRuinBreak && t < kRuinSlash + 0.1f)
	{
		// 剣のエネルギー体: プレイヤーの周りに現れ → 敵を囲み → 次々に突き刺さる
		const float len = 1.8f * (Progress::GetEquippedInfo().bladeLength / 1.0f);
		XMFLOAT3 emi(c.x * 1.6f, c.y * 1.6f, c.z * 1.6f);
		XMFLOAT4 col(c.x * 0.6f + 0.4f, c.y * 0.6f + 0.4f, c.z * 0.6f + 0.4f, 1.0f);
		for (int i = 0; i < kRuinSwords; i++)
		{
			float hitAt = kRuinPierce + kRuinPierceGap * i;
			if (t > hitAt + 0.35f) continue;   // 貫いた剣は消える
			float a = (float)i / kRuinSwords * XM_2PI + t * 0.9f;
			Vector3 home = m_Position + Vector3(sinf(a) * 1.7f, 1.8f + 0.2f * sinf(t * 4.0f + i), cosf(a) * 1.7f);
			Vector3 ring = aim + Vector3(sinf(a) * 4.2f, 1.9f, cosf(a) * 4.2f);
			Vector3 center = aim + Vector3(0.0f, 1.9f, 0.0f);
			Vector3 pos;
			float appear = Saturate(t / 0.5f);
			if (t < kRuinFly) pos = home;
			else if (t < kRuinSurround) pos = home + (ring - home) * EaseOutCubic((t - kRuinFly) / (kRuinSurround - kRuinFly));
			else if (t < hitAt) pos = ring;
			else pos = ring + (center - ring) * Saturate((t - hitAt) / 0.08f);
			Vector3 toCenter(center.x - pos.x, 0.0f, center.z - pos.z);
			float yaw = (t < kRuinFly) ? a : atan2f(toCenter.x, toCenter.z);
			BlockMesh::DrawBox(XMFLOAT3(pos.x, pos.y, pos.z), XMFLOAT3(0.16f * appear, 0.06f * appear, len * appear), yaw, col, emi);
			BlockMesh::DrawBox(XMFLOAT3(pos.x - sinf(yaw) * len * 0.5f, pos.y, pos.z - cosf(yaw) * len * 0.5f), XMFLOAT3(0.6f * appear, 0.1f * appear, 0.1f * appear), yaw, col, emi);
		}
	}
}

// ---------------------------------------------------------------------------
// 緊急回避: のけぞり・吹き飛び中にSpaceで、衝撃波を出して抜け出す(クールタイム制)
// ---------------------------------------------------------------------------
bool Player::CanEmergencyEscape() const
{
	if (m_EscapeCooldown > 0.0f || m_DemoMode || !m_InputEnabled || m_Victory) return false;
	if (m_State == State::Hit) return true;
	if (m_State == State::Knockdown) return m_KnockTime < kKnockdownDuration - 0.25f;
	return false;
}

bool Player::TryEmergencyEscape(const Vector3& moveInput)
{
	if (!CanEmergencyEscape()) return false;

	m_EscapeTilt = GetKnockdownTilt();
	m_State = State::Escape;
	m_EscapeTime = 0.0f;
	m_EscapeCooldown = kEscapeCooldown;
	m_EscapeReadyNotified = false;
	m_AfterImageTimer = 0.0f;
	m_Push = Vector3(0.0f, 0.0f, 0.0f);

	// 入力があればその方向へ、無ければ攻撃してきた相手から離れる方向へ(相手の方を向いたまま下がる)
	if (moveInput.length() > 0.1f)
	{
		m_EscapeDir = moveInput;
		m_EscapeDir.normalize();
		m_Yaw = atan2f(m_EscapeDir.x, m_EscapeDir.z);
	}
	else
	{
		m_EscapeDir = m_LastHitDir;
		if (m_EscapeDir.length() < 0.001f) m_EscapeDir = Vector3(-sinf(m_Yaw), 0.0f, -cosf(m_Yaw));
		m_EscapeDir.normalize();
		m_Yaw = atan2f(-m_EscapeDir.x, -m_EscapeDir.z);
	}

	// 衝撃波: 近くの雑魚は吹き飛んでよろけ、ボスも少し押し返される
	Vector3 center = m_Position;
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	int burstId = s_NextHitId++;
	for (Minion* m : minions)
	{
		if (!m->CanBeHit()) continue;
		Vector3 mp = m->GetPosition();
		Vector3 to(mp.x - center.x, 0.0f, mp.z - center.z);
		float d = to.length();
		if (d > kEscapeRadius) continue;
		if (d < 0.001f) to = Vector3(1.0f, 0.0f, 0.0f);
		to.normalize();

		HitInfo info;
		info.damage = 20.0f;
		info.knockback = 8.0f;
		info.direction = to;
		info.point = FromXM(m->GetChestPosition());
		info.hitId = burstId;
		info.heavy = true;
		m->TakeHit(info);
	}
	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss && !boss->IsDead())
	{
		Vector3 b = boss->GetPosition();
		Vector3 to(b.x - center.x, 0.0f, b.z - center.z);
		float d = to.length();
		if (d < kEscapeRadius && d > 0.001f) boss->AddKnockback(to * (1.0f / d) * 5.0f);
	}

	// 演出
	GameTime::HitStop(0.06f, 0.0f);
	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 chest = m_Position + Vector3(0.0f, 1.0f, 0.0f);
		effects->SpawnShockwave(m_Position, kEscapeRadius, false);
		effects->SpawnColoredFlash(chest, 2.6f, XMFLOAT3(0.45f, 1.0f, 0.95f), 0.30f);
		effects->SpawnSparks(chest, Vector3(0.0f, 1.0f, 0.0f), 40, SparkStyle::Parry, 1.1f);
		effects->SpawnDust(m_Position, 10, 1.0f);
	}
	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddShake(0.20f, 0.25f);
		camera->AddFovKick(0.08f);
	}
	BattleSound::PlayGlobal(BattleSe::Parry, 1.2f, 0.9f);
	BattleSound::PlayGlobal(BattleSe::Dodge, 0.9f, 1.0f);
	BattleHud::ShowNotice("緊急回避!", 0.8f);
	BattleHud::FlashScreen(0.45f, 1.0f, 0.95f, 0.30f);
	return true;
}

void Player::UpdateEscape(float dt, const Vector3& moveInput, bool attackPressed)
{
	m_EscapeTime += dt;
	float u = Saturate(m_EscapeTime / kEscapeDuration);
	float k = 1.0f - u;
	float start = SmoothStep01(m_EscapeTime / 0.10f); // 衝撃波を出してから動き出す
	m_Velocity = m_EscapeDir * (kEscapeSpeed * k * k * start);

	// 後半から反撃・スキルに移れる
	if (m_EscapeTime >= kEscapeAttackCancel)
	{
		if (TrySpecialInputs(moveInput)) return;
		if (attackPressed)
		{
			m_InvulnTimer = 0.2f;
			StartAttack(AttackType::Combo1, moveInput);
			return;
		}
	}

	if (m_EscapeTime >= kEscapeDuration)
	{
		m_State = State::Move;
		m_Velocity = m_Velocity * 0.3f;
		m_InvulnTimer = 0.35f; // 抜けた直後も少しだけ無敵
	}
}

BlockPose Player::BuildEscapePose() const
{
	float t = m_EscapeTime;
	if (t < 0.12f) return BurstPose();
	BlockPose p = BlockPose::Lerp(BurstPose(), DodgePoseBase(), SmoothStep01((t - 0.12f) / 0.10f));
	return BlockPose::Lerp(p, GuardPose(), SmoothStep01((t - 0.32f) / 0.16f));
}

// ---------------------------------------------------------------------------
// ジャスト回避: ギリギリで避けると敵だけスローになる(その間の攻撃はボーナス)
// ---------------------------------------------------------------------------
void Player::StartWitchTime(const BossHitInfo& hit)
{
	m_WitchActive = true;
	m_WitchFxTimer = 0.0f;

	// 一瞬だけ全体を止めてから、敵だけゆっくりにする
	GameTime::SlowMotion(0.18f, 0.10f);
	GameTime::EnemySlow(kWitchDuration, kWitchEnemyScale);

	// 回避を1回分返す(すぐ次の動きに移れるように)
	m_DodgeCharges += 1.0f;
	if (m_DodgeCharges > (float)kMaxDodgeCharges) m_DodgeCharges = (float)kMaxDodgeCharges;
	AddUltGauge(15.0f);

	Light* light = Manager::GetGameObject<Light>();
	if (light) light->SetOverrideMood(true, 0.45f, XMFLOAT3(0.70f, 0.72f, 1.0f));

	Camera* camera = Manager::GetGameObject<Camera>();
	if (camera)
	{
		camera->AddFovKick(-0.10f);
		camera->AddShake(0.10f, 0.15f);
	}

	EffectManager* effects = EffectManager::Get();
	if (effects)
	{
		Vector3 chest = m_Position + Vector3(0.0f, 1.0f, 0.0f);
		effects->SpawnAfterImage(m_Model, XMFLOAT3(0.65f, 0.55f, 1.0f), 0.8f);
		effects->SpawnColoredFlash(chest, 2.4f, XMFLOAT3(0.65f, 0.55f, 1.0f), 0.30f);
		effects->SpawnSparks(hit.point, hit.direction * -1.0f + Vector3(0.0f, 0.4f, 0.0f), 30, SparkStyle::Parry, 0.9f);
		effects->SpawnEmbers(chest, 20, 0.8f, SparkStyle::Parry);
	}

	BattleSound::PlayGlobal(BattleSe::Dodge, 0.70f, 1.0f);
	BattleSound::PlayGlobal(BattleSe::Parry, 1.50f, 0.6f);
	BattleSound::PlayGlobal(BattleSe::Ultimate, 1.60f, 0.35f);
	BattleHud::ShowNotice("JUST回避!", 1.0f);
	BattleHud::FlashScreen(0.65f, 0.55f, 1.0f, 0.35f);
}

void Player::EndWitchTime()
{
	m_WitchActive = false;
	m_JustCooldown = 1.5f;
	GameTime::CancelEnemySlow();
	if (m_State != State::Ultimate)
	{
		Light* light = Manager::GetGameObject<Light>();
		if (light) light->SetOverrideMood(false);
	}
	BattleSound::PlayGlobal(BattleSe::Dodge, 1.8f, 0.4f);
}

// ---------------------------------------------------------------------------
// タイトル画面の待機モーション(18秒で一巡):
//   剣を突き立てる(6秒)→ 抜いて構える(5秒)→ 構え直して肩に担ぐ(5秒)→ また突き立てる
// ---------------------------------------------------------------------------
BlockPose Player::BuildTitleIdlePose() const
{
	const float cycle = 18.0f;
	float t = fmodf(m_IdleTime, cycle);

	BlockPose planted = TitlePlantedPose();
	BlockPose guard = GuardPose();
	BlockPose shoulder = TitleShoulderPose();

	BlockPose p;
	if (t < 6.0f) p = planted;
	else if (t < 6.9f) p = BlockPose::Lerp(planted, guard, SmoothStep01((t - 6.0f) / 0.9f));
	else if (t < 11.0f) p = guard;
	else if (t < 11.9f)
	{
		// 構え直し: 一度剣を振り上げてから肩へ
		float u = (t - 11.0f) / 0.9f;
		BlockPose lift = guard;
		lift.armR.x -= 0.9f;
		lift.armL.x -= 0.6f;
		lift.weapon.x += 0.4f;
		p = (u < 0.5f) ? BlockPose::Lerp(guard, lift, SmoothStep01(u / 0.5f))
			: BlockPose::Lerp(lift, shoulder, SmoothStep01((u - 0.5f) / 0.5f));
	}
	else if (t < 17.0f) p = shoulder;
	else p = BlockPose::Lerp(shoulder, planted, SmoothStep01((t - 17.0f) / 1.0f));

	// 呼吸
	float breath = sinf(m_IdleTime * 1.8f);
	p.bodyY += breath * 0.015f;
	p.body.x += breath * 0.01f;
	p.head.x += sinf(m_IdleTime * 0.7f) * 0.03f;
	return p;
}

// ---------------------------------------------------------------------------
// タイトル画面の覚醒演出のポーズ(TitleAwakenから使う)
// ---------------------------------------------------------------------------
BlockPose Player::GetActPose(ActPose pose, float t)
{
	switch (pose)
	{
	case ActPose::Planted:
		return TitlePlantedPose();
	case ActPose::Crouch:
	{
		// 剣を突き立てたまま、深くうつむいて力をためる
		BlockPose p = TitlePlantedPose();
		p.body.x += 0.45f;
		p.head.x += 0.45f;
		p.bodyY -= 0.16f;
		p.legL.x = -0.55f;
		p.legR.x = 0.30f;
		p.armL.x += 0.25f;
		p.armR.x += 0.25f;
		p.bodyY += sinf(t * 38.0f) * 0.008f; // 力をためる震え
		return p;
	}
	case ActPose::Roar:
	{
		// 胸を張り、両腕を広げて吼える(緊急回避の「気を放つ」姿勢をもっと大きく)
		BlockPose p = BurstPose();
		p.body.x -= 0.15f;
		p.head.x -= 0.20f;
		p.armL.z -= 0.15f;
		p.armR.z += 0.15f;
		return p;
	}
	case ActPose::Raise:
	{
		BlockPose p = HeavyPose(0.52f);
		p.bodyY += sinf(t * 30.0f) * 0.006f;
		return p;
	}
	case ActPose::Slash:
		return HeavyPose(0.58f + Saturate(t) * 0.12f);
	case ActPose::Finish:
		return HeavyPose(1.0f);
	default:
		break;
	}
	return GuardPose();
}

// ---------------------------------------------------------------------------
// オープニングの演技(OpeningDirectorが段階と時間を指定する)
// ---------------------------------------------------------------------------
BlockPose Player::BuildOpeningPose() const
{
	float t = m_OpTime;
	switch ((OpeningPose)m_OpPose)
	{
	case OpeningPose::Walk:
	{
		// 大剣を担いだまま、ゆっくり重い足取りで歩く
		BlockPose p = TitleShoulderPose();
		float phase = t * 5.2f;
		float s = sinf(phase);
		p.legL.x = -s * 0.55f;
		p.legR.x = s * 0.55f;
		p.armL.x = -0.15f + s * 0.35f;
		p.bodyY = -fabsf(cosf(phase)) * 0.05f;
		p.body.z = s * 0.03f;
		return p;
	}
	case OpeningPose::Stand:
	{
		BlockPose p = TitleShoulderPose();
		p.bodyY += sinf(m_IdleTime * 1.8f) * 0.015f;
		p.head.x -= 0.05f; // 奥の祭壇を見上げる
		return p;
	}
	case OpeningPose::Draw:
	{
		// 肩から振り上げて(0～0.3) → 前へ振り下ろして構える(0.3～0.7)
		BlockPose lift = TitleShoulderPose();
		lift.armR.x -= 0.9f;
		lift.armL.x = -1.2f;
		lift.weapon.x += 0.6f;
		if (t < 0.3f) return BlockPose::Lerp(TitleShoulderPose(), lift, SmoothStep01(t / 0.3f));
		return BlockPose::Lerp(lift, GuardPose(), EaseOutCubic((t - 0.3f) / 0.4f));
	}
	case OpeningPose::Guard:
	{
		BlockPose p = GuardPose();
		p.bodyY += sinf(m_IdleTime * 1.8f) * 0.015f;
		return p;
	}
	case OpeningPose::Run:
	{
		// 構えたまま前傾で走る
		BlockPose p = GuardPose();
		float phase = t * 11.0f;
		float s = sinf(phase);
		p.body.x += 0.35f;
		p.head.x -= 0.25f;
		p.legL.x = -s * 1.0f;
		p.legR.x = s * 1.0f;
		p.bodyY = -fabsf(cosf(phase)) * 0.08f;
		return p;
	}
	case OpeningPose::Slash:
		return Combo1Pose(0.05f + t);
	default:
		break;
	}
	return GuardPose();
}
