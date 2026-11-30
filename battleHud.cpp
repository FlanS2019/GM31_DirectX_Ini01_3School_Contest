// battleHud.cpp
#include "main.h"
#include "battleHud.h"
#include "hud.h"
#include "manager.h"
#include "Player.h"
#include "boss.h"
#include "camera.h"
#include "effectManager.h"
#include "pauseMenu.h"
#include "settingsScreen.h"
#include "battle.h"
#include "gameTime.h"
#include "combat.h"
#include <cstdio>
#include <cstring>
#include <cmath>

using namespace Combat;

char BattleHud::s_NoticeText[64] = {};
float BattleHud::s_NoticeTimer = 0.0f;
float BattleHud::s_NoticeDuration = 1.0f;
float BattleHud::s_FlashColor[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
float BattleHud::s_FlashTimer = 0.0f;
float BattleHud::s_FlashDuration = 0.3f;

namespace
{
	const float kBossBarX = 460.0f;
	const float kBossBarY = 92.0f;
	const float kBossBarW = 1000.0f;
	const float kBossBarH = 22.0f;
	const float kBreakBarH = 9.0f;

	const float kPlayerBarX = 60.0f;
	const float kPlayerBarY = 968.0f;
	const float kPlayerBarW = 520.0f;
	const float kPlayerBarH = 20.0f;

	void DrawBar(float x, float y, float w, float h, float ratio, float r, float g, float b, float a = 1.0f)
	{
		ratio = Saturate(ratio);
		Hud::DrawFilledRect(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, 0.0f, 0.0f, 0.0f, 0.65f * a);
		Hud::DrawFilledRect(x, y, w, h, 0.12f, 0.12f, 0.14f, 0.85f * a);
		if (ratio > 0.0f) Hud::DrawFilledRect(x, y, w * ratio, h, r, g, b, a);
	}
}

void BattleHud::Init()
{
	m_Layer = 10;
	s_NoticeText[0] = '\0';
	s_NoticeTimer = 0.0f;
	s_FlashTimer = 0.0f;
}

void BattleHud::ShowNotice(const char* text, float duration)
{
	if (!text) return;
	strncpy_s(s_NoticeText, text, _TRUNCATE);
	s_NoticeDuration = (duration > 0.05f) ? duration : 0.05f;
	s_NoticeTimer = s_NoticeDuration;
}

void BattleHud::FlashScreen(float r, float g, float b, float alpha)
{
	s_FlashColor[0] = r;
	s_FlashColor[1] = g;
	s_FlashColor[2] = b;
	s_FlashColor[3] = alpha;
	s_FlashDuration = 0.35f;
	s_FlashTimer = s_FlashDuration;
}

void BattleHud::Update()
{
	float dt = GameTime::RealDt();
	m_Time += dt;

	if (s_NoticeTimer > 0.0f) s_NoticeTimer -= dt;
	if (s_FlashTimer > 0.0f) s_FlashTimer -= dt;

	Boss* boss = Manager::GetGameObject<Boss>();
	if (boss)
	{
		float ratio = boss->GetHp() / boss->GetMaxHp();
		// 白い「削れた分」のバーは少し遅れて追いつく
		if (m_BossHpShown > ratio) m_BossHpShown -= (m_BossHpShown - ratio) * Saturate(dt * 2.5f) + dt * 0.02f;
		if (m_BossHpShown < ratio) m_BossHpShown = ratio;

		bool broken = boss->IsBroken();
		if (broken && !m_WasBroken) m_BreakFlash = 1.0f;
		m_WasBroken = broken;
	}
	if (m_BreakFlash > 0.0f) m_BreakFlash -= dt * 0.8f;

	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		float ratio = player->GetHp() / player->GetMaxHp();
		if (m_PlayerHpShown > ratio) m_PlayerHpShown -= (m_PlayerHpShown - ratio) * Saturate(dt * 2.5f) + dt * 0.02f;
		if (m_PlayerHpShown < ratio) m_PlayerHpShown = ratio;

		int combo = player->GetComboCount();
		if (combo > m_LastCombo) m_ComboPop = 1.0f;
		m_LastCombo = combo;
	}
	if (m_ComboPop > 0.0f) m_ComboPop -= dt * 6.0f;
}

void BattleHud::Draw()
{
	Hud::Begin();

	Player* player = Manager::GetGameObject<Player>();
	Boss* boss = Manager::GetGameObject<Boss>();

	// フェーズ2: 画面の縁を暗くして緊張感を出す
	if (boss && boss->IsPhase2() && !boss->IsDead())
	{
		Hud::DrawVignette(0.35f + 0.08f * sinf(m_Time * 3.0f));
	}

	// 必殺技中: 上下に黒い帯(シネマスコープ)
	{
		static float s_Letterbox = 0.0f;
		float target = (player && player->IsUltimate()) ? 1.0f : 0.0f;
		s_Letterbox += (target - s_Letterbox) * 0.15f;
		if (s_Letterbox > 0.01f)
		{
			float h = 110.0f * s_Letterbox;
			Hud::DrawFilledRect(0.0f, 0.0f, (float)SCREEN_WIDTH, h, 0.0f, 0.0f, 0.0f, 1.0f);
			Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT - h, (float)SCREEN_WIDTH, h, 0.0f, 0.0f, 0.0f, 1.0f);
		}
	}

	// 画面フラッシュ(被弾: 赤 / パリィ: 白)
	if (s_FlashTimer > 0.0f && s_FlashDuration > 0.0f)
	{
		float k = s_FlashTimer / s_FlashDuration;
		Hud::DrawFullScreenTint(s_FlashColor[0], s_FlashColor[1], s_FlashColor[2], s_FlashColor[3] * k * k);
	}

	DrawDamageNumbers();

	bool cinematic = player && player->IsUltimate();
	if (Battle::GetPhase() != Battle::Phase::Intro && !cinematic)
	{
		DrawBossGauge();
		DrawPlayerGauge();
		DrawCombo();
	}

	DrawNotice();
	DrawPhaseText();

	PauseMenu* pause = Manager::GetGameObject<PauseMenu>();
	if (pause) pause->DrawUI();

	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	if (settings) settings->DrawUI();

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}

void BattleHud::DrawBossGauge()
{
	Boss* boss = Manager::GetGameObject<Boss>();
	if (!boss) return;

	const float centerX = SCREEN_WIDTH * 0.5f;
	Hud::DrawTextAlpha(boss->GetName(), centerX, 40.0f, 32.0f, true, 1.0f);

	float hp = boss->GetHp() / boss->GetMaxHp();
	// 下地 → 遅れて減る白 → 本体の赤
	DrawBar(kBossBarX, kBossBarY, kBossBarW, kBossBarH, m_BossHpShown, 0.95f, 0.92f, 0.85f);
	if (hp > 0.0f) Hud::DrawFilledRect(kBossBarX, kBossBarY, kBossBarW * Saturate(hp), kBossBarH, 0.78f, 0.12f, 0.10f, 1.0f);

	// 体勢崩しゲージ(BREAK)
	float breakRatio = boss->GetBreak() / boss->GetMaxBreak();
	float by = kBossBarY + kBossBarH + 10.0f;
	if (boss->IsBroken())
	{
		float pulse = 0.6f + 0.4f * sinf(m_Time * 14.0f);
		DrawBar(kBossBarX, by, kBossBarW, kBreakBarH, 1.0f, 1.0f * pulse, 0.55f * pulse, 0.1f);
	}
	else
	{
		DrawBar(kBossBarX, by, kBossBarW, kBreakBarH, breakRatio, 0.95f, 0.75f, 0.20f);
	}
	Hud::DrawTextAlpha("BREAK", kBossBarX - 90.0f, by - 7.0f, 20.0f, false, 0.85f);

	// 体勢崩しの瞬間に大きく「BREAK!」
	if (m_BreakFlash > 0.0f)
	{
		float a = Saturate(m_BreakFlash * 1.5f);
		float size = 64.0f + (1.0f - m_BreakFlash) * 16.0f;
		Hud::DrawTextAlpha("BREAK!", centerX, 170.0f, size, true, a);
	}
}

void BattleHud::DrawPlayerGauge()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	Hud::DrawTextAlpha("HP", kPlayerBarX, kPlayerBarY - 34.0f, 24.0f, false, 0.95f);
	DrawBar(kPlayerBarX, kPlayerBarY, kPlayerBarW, kPlayerBarH, m_PlayerHpShown, 0.95f, 0.92f, 0.85f);
	float hp = player->GetHp() / player->GetMaxHp();
	bool danger = hp < 0.3f;
	float pulse = danger ? (0.75f + 0.25f * sinf(m_Time * 8.0f)) : 1.0f;
	if (hp > 0.0f)
	{
		if (danger) Hud::DrawFilledRect(kPlayerBarX, kPlayerBarY, kPlayerBarW * Saturate(hp), kPlayerBarH, 0.90f * pulse, 0.25f * pulse, 0.20f * pulse, 1.0f);
		else Hud::DrawFilledRect(kPlayerBarX, kPlayerBarY, kPlayerBarW * Saturate(hp), kPlayerBarH, 0.30f, 0.85f, 0.42f, 1.0f);
	}

	// 回避の残り回数(連続使用の制限、仕様書7章)
	Hud::DrawTextAlpha("DODGE", kPlayerBarX, kPlayerBarY + 30.0f, 18.0f, false, 0.7f);
	float charges = player->GetDodgeCharges();
	for (int i = 0; i < Player::kMaxDodgeCharges; i++)
	{
		float fill = Saturate(charges - (float)i);
		float x = kPlayerBarX + 78.0f + i * 58.0f;
		float y = kPlayerBarY + 34.0f;
		Hud::DrawFilledRect(x - 2.0f, y - 2.0f, 52.0f, 13.0f, 0.0f, 0.0f, 0.0f, 0.6f);
		Hud::DrawFilledRect(x, y, 48.0f, 9.0f, 0.12f, 0.12f, 0.14f, 0.85f);
		if (fill > 0.0f)
		{
			float bright = (fill >= 1.0f) ? 1.0f : 0.55f;
			Hud::DrawFilledRect(x, y, 48.0f * fill, 9.0f, 0.35f * bright, 0.70f * bright, 1.0f * bright, 1.0f);
		}
	}

	// 武器スキル(Q): クールタイムの回復具合
	{
		float ready = Saturate(player->GetSkillReady01());
		bool ok = ready >= 1.0f;
		Hud::DrawTextAlpha(ok ? "SKILL [Q]" : "SKILL", kPlayerBarX + 205.0f, kPlayerBarY + 30.0f, 18.0f, false, ok ? 1.0f : 0.5f);
		float r = ok ? 1.0f : 0.45f, g = ok ? 0.80f : 0.45f, b = ok ? 0.35f : 0.5f;
		DrawBar(kPlayerBarX + 310.0f, kPlayerBarY + 34.0f, kPlayerBarW - 310.0f, 9.0f, ready, r, g, b, 1.0f);
	}

	// 必殺技ゲージ(R)
	{
		float gauge = player->GetUltGauge() / Player::kUltMax;
		bool ready = player->IsUltReady();
		float y = kPlayerBarY - 62.0f;
		if (ready)
		{
			float pulse = 0.7f + 0.3f * sinf(m_Time * 8.0f);
			DrawBar(kPlayerBarX, y, kPlayerBarW, 10.0f, 1.0f, 1.0f * pulse, 0.85f * pulse, 0.35f * pulse);
			Hud::DrawTextAlpha("必殺技 READY  [R]", kPlayerBarX + kPlayerBarW + 20.0f, y - 12.0f, 26.0f, false, pulse);
		}
		else
		{
			DrawBar(kPlayerBarX, y, kPlayerBarW, 10.0f, gauge, 0.85f, 0.65f, 0.20f);
			Hud::DrawTextAlpha("ULT", kPlayerBarX + kPlayerBarW + 20.0f, y - 8.0f, 18.0f, false, 0.6f);
		}
	}

	Hud::DrawTextAlpha("武器: 大剣", kPlayerBarX + kPlayerBarW - 150.0f, kPlayerBarY - 34.0f, 24.0f, false, 0.95f);

	// 反撃チャンス中の表示
	if (player->GetCounterTimer() > 0.0f)
	{
		float a = 0.6f + 0.4f * sinf(m_Time * 18.0f);
		Hud::DrawTextAlpha("COUNTER CHANCE", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 260.0f, 28.0f, true, a);
	}

	// 操作ヒント(右下・2行)
	Hud::DrawTextAlpha("左クリック:攻撃  右クリック:強攻撃  Space:回避  Shift:ガード(直前で押すとパリィ)",
		SCREEN_WIDTH - 40.0f - 980.0f, SCREEN_HEIGHT - 80.0f, 20.0f, false, 0.55f);
	Hud::DrawTextAlpha("Q:武器スキル  R:必殺技(ゲージMAX)  Tab:ロックオン切替  ESC:ポーズ",
		SCREEN_WIDTH - 40.0f - 980.0f, SCREEN_HEIGHT - 50.0f, 20.0f, false, 0.55f);
}

void BattleHud::DrawCombo()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;

	int combo = player->GetComboCount();
	if (combo < 2) return;

	float fade = Saturate(player->GetComboTimer() / 0.6f);
	float pop = Saturate(m_ComboPop);
	float size = 84.0f + pop * 28.0f;

	char buf[32];
	sprintf_s(buf, "%d", combo);
	const float x = SCREEN_WIDTH - 230.0f;
	const float y = 380.0f;
	Hud::DrawTextAlpha(buf, x, y - pop * 14.0f, size, true, fade);
	Hud::DrawTextAlpha("HITS", x, y + 100.0f, 30.0f, true, fade * 0.9f);
}

void BattleHud::DrawDamageNumbers()
{
	EffectManager* effects = EffectManager::Get();
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!effects || !camera) return;

	const std::vector<EffectManager::DamageNumber>& numbers = effects->GetDamageNumbers();
	for (const EffectManager::DamageNumber& n : numbers)
	{
		float sx, sy;
		if (!camera->WorldToScreen(n.position, sx, sy)) continue;

		float t = n.life / n.maxLife;         // 1→0
		float alpha = Saturate(t / 0.4f);      // 最後の4割で消える
		float popIn = Saturate((1.0f - t) / 0.12f);
		float size = (n.heavy ? 52.0f : 38.0f) * (0.7f + 0.3f * popIn) + (1.0f - popIn) * 18.0f;

		char buf[16];
		sprintf_s(buf, "%d", n.value);
		Hud::DrawTextAlpha(buf, sx, sy - size * 0.5f, size, true, alpha);
	}
}

void BattleHud::DrawNotice()
{
	if (s_NoticeTimer <= 0.0f || s_NoticeText[0] == '\0') return;

	float elapsed = s_NoticeDuration - s_NoticeTimer;
	float popIn = Saturate(elapsed / 0.08f);
	float alpha = Saturate(s_NoticeTimer / 0.25f);
	float size = 72.0f + (1.0f - popIn) * 30.0f;

	const float centerX = SCREEN_WIDTH * 0.5f;
	const float y = SCREEN_HEIGHT * 0.30f;
	Hud::DrawFilledRect(centerX - 300.0f, y - 10.0f, 600.0f, size * 1.25f, 0.0f, 0.0f, 0.0f, 0.35f * alpha);
	Hud::DrawTextAlpha(s_NoticeText, centerX, y, size, true, alpha);
}

void BattleHud::DrawPhaseText()
{
	const float centerX = SCREEN_WIDTH * 0.5f;
	float t = Battle::GetPhaseTime();
	Battle::Phase phase = Battle::GetPhase();

	if (phase == Battle::Phase::Intro)
	{
		// 仕様書19.1: 暗転 → ステージ表示 → 「BATTLE START」
		float a = Saturate((t - 0.35f) / 0.25f) * (1.0f - Saturate((t - 1.45f) / 0.3f));
		float size = 122.0f - Saturate((t - 0.35f) / 0.25f) * 12.0f;
		if (a > 0.0f)
		{
			Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 90.0f, (float)SCREEN_WIDTH, 180.0f, 0.0f, 0.0f, 0.0f, 0.45f * a);
			Hud::DrawTextAlpha("BATTLE START", centerX, SCREEN_HEIGHT * 0.5f - size * 0.62f, size, true, a);
		}
		return;
	}

	if (phase != Battle::Phase::Victory && phase != Battle::Phase::Defeat) return;

	bool victory = (phase == Battle::Phase::Victory);
	float a = Saturate((t - 1.0f) / 0.6f);
	if (a <= 0.0f) return;

	Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 150.0f, (float)SCREEN_WIDTH, 330.0f, 0.0f, 0.0f, 0.0f, 0.5f * a);
	Hud::DrawTextAlpha(victory ? "VICTORY" : "DEFEAT", centerX, SCREEN_HEIGHT * 0.5f - 130.0f, 120.0f, true, a);

	Player* player = Manager::GetGameObject<Player>();
	if (player)
	{
		int sec = (int)Battle::GetBattleTime();
		char buf[160];
		sprintf_s(buf, "戦闘時間 %d:%02d    与えたダメージ %d    最大コンボ %d",
			sec / 60, sec % 60, (int)player->GetTotalDamage(), player->GetMaxCombo());
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 30.0f, 26.0f, true, a);

		sprintf_s(buf, "被ダメージ %d    パリィ成功 %d    回避成功 %d",
			(int)player->GetDamageTaken(), player->GetParryCount(), player->GetDodgeSuccessCount());
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 72.0f, 26.0f, true, a);
	}

	if (t >= Battle::kEndInputDelay)
	{
		float blink = 0.55f + 0.45f * sinf(m_Time * 4.0f);
		Hud::DrawTextAlpha("Enter / クリック: もう一度戦う     Backspace / T: タイトルへ", centerX, SCREEN_HEIGHT * 0.5f + 125.0f, 26.0f, true, blink);
	}
}
