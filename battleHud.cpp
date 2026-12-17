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
#include "minion.h"
#include "subtitle.h"
#include "gameFlow.h"
#include "progress.h"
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
	Progress::UpdateTimers(dt);
	Subtitle::Update(dt);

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

	// ジャスト回避のスロー中: 画面全体を青紫に染める
	if (player && player->IsWitchTime())
	{
		float remain = Saturate(GameTime::EnemySlowRemaining() / Player::kWitchDuration);
		float fadeOut = Saturate(remain / 0.15f);
		Hud::DrawFullScreenTint(0.30f, 0.20f, 0.70f, (0.10f + 0.03f * sinf(m_Time * 6.0f)) * fadeOut);
		Hud::DrawVignette(0.45f * fadeOut);
	}

	// 必殺技中・演出中: 上下に黒い帯(シネマスコープ)
	bool eventView = IsEventView();
	{
		static float s_Letterbox = 0.0f;
		float target = ((player && player->IsUltimate()) || eventView) ? 1.0f : 0.0f;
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

	bool cinematic = player && player->IsUltimate();
	if (!cinematic) DrawMinionBars();
	DrawDamageNumbers();

	Battle::Phase phase = Battle::GetPhase();
	if (phase != Battle::Phase::Intro && !cinematic && !eventView)
	{
		if (phase != Battle::Phase::BossIntro) DrawBossGauge();
		DrawPlayerGauge();
		DrawCombo();
		DrawWaveInfo();
	}

	// ジャスト回避の残り時間
	if (player && player->IsWitchTime() && !cinematic)
	{
		float remain = Saturate(GameTime::EnemySlowRemaining() / Player::kWitchDuration);
		const float w = 420.0f;
		float x = SCREEN_WIDTH * 0.5f - w * 0.5f;
		float y = 200.0f;
		Hud::DrawTextAlpha("SLOW  - ダメージUP -", SCREEN_WIDTH * 0.5f, y - 40.0f, 30.0f, true, 0.9f);
		DrawBar(x, y, w, 10.0f, remain, 0.65f, 0.55f, 1.0f);
	}

	// 被弾中: 緊急回避できることを知らせる
	if (player && player->CanEmergencyEscape() && Battle::IsFighting())
	{
		float blink = 0.6f + 0.4f * sinf(m_Time * 14.0f);
		Hud::DrawTextAlpha("Space: 緊急回避!", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 300.0f, 40.0f, true, blink);
	}

	DrawNotice();
	DrawPhaseText();

	// 字幕(演出中は下の黒帯の中、戦闘中は画面下の中央)
	Subtitle::Draw(eventView ? SCREEN_HEIGHT - 58.0f : SCREEN_HEIGHT - 205.0f);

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

	// フェーズ2の再生: HPバーの先端が緑に脈打つ + 回復速度の表示
	if (boss->IsRegenerating() && hp > 0.0f)
	{
		float pulse = 0.5f + 0.5f * sinf(m_Time * 6.0f);
		float edge = kBossBarW * Saturate(hp);
		float w = 26.0f + 10.0f * pulse;
		if (w > edge) w = edge;
		Hud::DrawFilledRect(kBossBarX + edge - w, kBossBarY, w, kBossBarH, 0.30f, 1.0f, 0.45f, 0.35f + 0.35f * pulse);

		int minions = Minion::CountAlive();
		char buf[96];
		if (minions > 0) sprintf_s(buf, "再生中 +%d/秒 (虚無の兵 x%d)", (int)(boss->GetRegenRate() + 0.5f), minions);
		else sprintf_s(buf, "再生中 +%d/秒", (int)(boss->GetRegenRate() + 0.5f));
		Hud::DrawTextAlpha(buf, kBossBarX + kBossBarW + 18.0f, kBossBarY - 2.0f, 22.0f, false, 0.65f + 0.35f * pulse);
	}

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

	// 緊急回避: クールタイムの回復具合
	{
		float ready = Saturate(player->GetEscapeReady01());
		bool ok = ready >= 1.0f;
		float y = kPlayerBarY + 54.0f;
		Hud::DrawTextAlpha(ok ? "緊急回避 OK" : "緊急回避", kPlayerBarX, y, 18.0f, false, ok ? 1.0f : 0.5f);
		float r = ok ? 0.45f : 0.40f, g = ok ? 1.0f : 0.45f, b = ok ? 0.95f : 0.5f;
		DrawBar(kPlayerBarX + 120.0f, y + 4.0f, kPlayerBarW - 120.0f, 7.0f, ready, r, g, b, 1.0f);
	}

	{
		char buf[64];
		sprintf_s(buf, "武器: %s", Progress::GetEquippedInfo().name);
		Hud::DrawTextAlpha(buf, kPlayerBarX + kPlayerBarW - 150.0f, kPlayerBarY - 34.0f, 24.0f, false, 0.95f);

		// 回復薬(F)とルーン
		int potions = Progress::GetItemCount(Progress::Potion);
		int hiPotions = Progress::GetItemCount(Progress::HiPotion);
		float px = kPlayerBarX + kPlayerBarW + 40.0f;
		float py = kPlayerBarY + 2.0f;
		sprintf_s(buf, "回復薬 %d / 上級 %d  [F]", potions, hiPotions);
		Hud::DrawTextAlpha(buf, px, py, 22.0f, false, (potions + hiPotions > 0) ? 0.95f : 0.45f);
		sprintf_s(buf, "%d ルーン", Progress::GetRunes());
		Hud::DrawTextAlpha(buf, px, py + 32.0f, 22.0f, false, 0.85f);
		if (Progress::GetGainTimer() > 0.0f)
		{
			sprintf_s(buf, "+%d", Progress::GetLastGain());
			Hud::DrawTextAlpha(buf, px + 170.0f, py + 30.0f - (1.4f - Progress::GetGainTimer()) * 10.0f, 24.0f, false, Saturate(Progress::GetGainTimer() / 0.4f));
		}
	}

	// 反撃チャンス中の表示
	if (player->GetCounterTimer() > 0.0f)
	{
		float a = 0.6f + 0.4f * sinf(m_Time * 18.0f);
		Hud::DrawTextAlpha("COUNTER CHANCE", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 260.0f, 28.0f, true, a);
	}

	// 操作ヒント(右下・2行)
	Hud::DrawTextAlpha("左クリック:攻撃  右クリック:強攻撃  Space:回避  Shift:ガード(直前で押すとパリィ)",
		SCREEN_WIDTH - 40.0f - 980.0f, SCREEN_HEIGHT - 80.0f, 20.0f, false, 0.55f);
	Hud::DrawTextAlpha("Q:武器スキル  R:必殺技  F:回復薬  被弾中Space:緊急回避  Tab:ロックオン  ESC:ポーズ",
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
		if (n.heal)
		{
			// 回復量: 緑の光の上に「+N」
			size *= 0.8f;
			Hud::DrawFilledEllipse(sx, sy, size * 1.1f, size * 0.55f, 0.15f, 0.85f, 0.30f, 0.45f * alpha);
			sprintf_s(buf, "+%d", n.value);
		}
		else
		{
			sprintf_s(buf, "%d", n.value);
		}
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

bool BattleHud::IsEventView() const
{
	float t = Battle::GetPhaseTime();
	switch (Battle::GetPhase())
	{
	case Battle::Phase::Intro:
		return !Battle::IsShortIntro() && Battle::GetBattleStartTime() < 0.0f;
	case Battle::Phase::BossIntro:
		return !Battle::IsShortBossIntro() && t < 3.4f;
	case Battle::Phase::AreaClear:
		return t >= 1.6f && t < Battle::kAreaClearTextTime;
	default:
		return false;
	}
}

void BattleHud::DrawWaveInfo()
{
	if (!Battle::HasWaves() || !Battle::IsFighting()) return;
	if (Manager::GetGameObject<Boss>()) return;
	int wave = Battle::GetWave();
	if (wave <= 0) return;

	char buf[64];
	sprintf_s(buf, "WAVE %d / %d", wave, Battle::GetWaveCount());
	Hud::DrawTextColor(buf, SCREEN_WIDTH * 0.5f, 34.0f, 34.0f, 1, 0.95f, 0.90f, 0.82f, 0.95f, 1);
	sprintf_s(buf, "残りの敵  %d", Minion::CountAlive());
	Hud::DrawTextAlpha(buf, SCREEN_WIDTH * 0.5f, 84.0f, 24.0f, true, 0.85f);
	Hud::DrawTextAlpha(GameFlow::GetObjective(Battle::GetStage()), SCREEN_WIDTH * 0.5f, 118.0f, 20.0f, true, 0.6f);
}

void BattleHud::DrawPhaseText()
{
	const float centerX = SCREEN_WIDTH * 0.5f;
	float t = Battle::GetPhaseTime();
	Battle::Phase phase = Battle::GetPhase();
	int stage = Battle::GetStage();

	if (phase == Battle::Phase::Intro)
	{
		// エリア名と目的(導入演出の前半)
		float cardStart = Battle::IsShortIntro() ? 0.1f : 0.6f;
		float cardEnd = Battle::IsShortIntro() ? Battle::GetIntroEventEnd() + 0.2f : 4.4f;
		float ca = Saturate((t - cardStart) / 0.4f) * (1.0f - Saturate((t - cardEnd) / 0.5f));
		if (ca > 0.0f)
		{
			float y = 250.0f;
			Hud::DrawLine(centerX - 260.0f * ca, y + 8.0f, centerX + 260.0f * ca, y + 8.0f, 2.0f, 0.85f, 0.35f, 0.12f, 0.9f * ca);
			Hud::DrawTextColor(Battle::GetAreaLabelText(), centerX, y + 18.0f, 40.0f, 1, 0.95f, 0.55f, 0.25f, ca, 1);
			Hud::DrawTextColor(Battle::GetAreaNameText(), centerX + 2.0f, y + 72.0f, 62.0f, 1, 0.0f, 0.0f, 0.0f, 0.8f * ca, 0);
			Hud::DrawTextColor(Battle::GetAreaNameText(), centerX, y + 70.0f, 62.0f, 1, 0.97f, 0.94f, 0.88f, ca, 0);
			Hud::DrawLine(centerX - 260.0f * ca, y + 152.0f, centerX + 260.0f * ca, y + 152.0f, 2.0f, 0.85f, 0.35f, 0.12f, 0.9f * ca);
			Hud::DrawTextAlpha(Battle::GetObjectiveText(), centerX, y + 168.0f, 26.0f, true, 0.9f * ca);
		}

		// 仕様書19.1: 「BATTLE START」
		float bt = Battle::GetBattleStartTime();
		if (bt >= 0.0f)
		{
			float a = Saturate(bt / 0.25f) * (1.0f - Saturate((bt - 1.2f) / 0.3f));
			float size = 122.0f - Saturate(bt / 0.25f) * 12.0f;
			if (a > 0.0f)
			{
				Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 90.0f, (float)SCREEN_WIDTH, 180.0f, 0.0f, 0.0f, 0.0f, 0.45f * a);
				Hud::DrawTextAlpha("BATTLE START", centerX, SCREEN_HEIGHT * 0.5f - size * 0.62f, size, true, a);
			}
		}
		return;
	}

	if (phase == Battle::Phase::BossIntro)
	{
		// 中ボスの名前
		Boss* boss = Manager::GetGameObject<Boss>();
		if (!boss) return;
		float start = Battle::IsShortBossIntro() ? 0.6f : 1.2f;
		float end = Battle::IsShortBossIntro() ? 2.2f : 3.6f;
		float a = Saturate((t - start) / 0.3f) * (1.0f - Saturate((t - end) / 0.4f));
		if (a <= 0.0f) return;
		const char* epithet = (boss->GetVariant() == Boss::Variant::Gatekeeper) ? "GATEKEEPER" : "THE TWIN-BLADED EXECUTIONER";
		float y = 230.0f;
		Hud::DrawTextAlpha("─ 中ボス ─", centerX, y, 26.0f, true, 0.85f * a);
		Hud::DrawTextColor(boss->GetName(), centerX + 3.0f, y + 43.0f, 76.0f, 1, 0.0f, 0.0f, 0.0f, 0.8f * a, 0);
		Hud::DrawTextColor(boss->GetName(), centerX, y + 40.0f, 76.0f, 1, 1.0f, 0.88f, 0.75f, a, 0);
		Hud::DrawTextColor(epithet, centerX, y + 138.0f, 26.0f, 1, 0.95f, 0.50f, 0.22f, 0.9f * a, 1);
		return;
	}

	if (phase == Battle::Phase::AreaClear)
	{
		float a = Saturate((t - Battle::kAreaClearTextTime) / 0.5f);
		if (a <= 0.0f) return;
		Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 200.0f, (float)SCREEN_WIDTH, 560.0f, 0.0f, 0.0f, 0.0f, 0.5f * a);
		char buf[160];
		if (Battle::IsSecret())
		{
			// 裏ボス撃破: 報酬の一覧
			Hud::DrawTextColor("SECRET BOSS DEFEATED", centerX, SCREEN_HEIGHT * 0.5f - 190.0f, 92.0f, 1, 0.75f, 0.88f, 1.0f, a, 1);
			Hud::DrawTextAlpha("虚無の剣聖を討ち果たした", centerX, SCREEN_HEIGHT * 0.5f - 60.0f, 34.0f, true, a);
			Hud::DrawTextColor("限定の剣「虚空剣ヌル」　虚ろの鍵　称号「虚無を斬りし者」　ルーン", centerX, SCREEN_HEIGHT * 0.5f - 6.0f, 26.0f, 1,
				0.80f, 0.70f, 1.0f, a, 2);
			Player* hp = Manager::GetGameObject<Player>();
			if (hp)
			{
				int sec = (int)Battle::GetBattleTime();
				sprintf_s(buf, "時間 %d:%02d    最大コンボ %d    被ダメージ %d    パリィ %d    回避 %d",
					sec / 60, sec % 60, hp->GetMaxCombo(), (int)hp->GetDamageTaken(), hp->GetParryCount(), hp->GetDodgeSuccessCount());
				Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 50.0f, 26.0f, true, 0.9f * a);
			}
			DrawEndMenu(a);
			return;
		}
		Hud::DrawTextColor("STAGE CLEAR", centerX, SCREEN_HEIGHT * 0.5f - 190.0f, 110.0f, 1, 1.0f, 0.90f, 0.70f, a, 1);
		sprintf_s(buf, "%s  %s  突破", GameFlow::GetAreaLabel(stage), GameFlow::GetAreaName(stage));
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f - 40.0f, 32.0f, true, a);
		Hud::DrawTextColor("封印の核を取り戻した　　報酬 150 ルーン ＋ 帰還報酬 100 ルーン", centerX, SCREEN_HEIGHT * 0.5f + 4.0f, 26.0f, 1,
			0.70f, 0.88f, 1.0f, a, 2);
		Player* player = Manager::GetGameObject<Player>();
		if (player)
		{
			int sec = (int)Battle::GetBattleTime();
			sprintf_s(buf, "時間 %d:%02d    最大コンボ %d    被ダメージ %d    パリィ %d    回避 %d",
				sec / 60, sec % 60, player->GetMaxCombo(), (int)player->GetDamageTaken(), player->GetParryCount(), player->GetDodgeSuccessCount());
			Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 50.0f, 26.0f, true, 0.9f * a);
		}
		DrawEndMenu(a);
		return;
	}

	if (phase != Battle::Phase::Victory && phase != Battle::Phase::Defeat) return;

	bool victory = (phase == Battle::Phase::Victory);
	Player* player = Manager::GetGameObject<Player>();

	if (victory)
	{
		// リザルト(全エリアの合計と評価)
		float a = Saturate((t - Battle::kVictoryResultTime) / 0.6f);
		if (a <= 0.0f) return;
		GameFlow::Record total = GameFlow::GetTotal();
		if (player)
		{
			total.time += Battle::GetBattleTime();
			total.damageDealt += player->GetTotalDamage();
			total.damageTaken += player->GetDamageTaken();
			if (player->GetMaxCombo() > total.maxCombo) total.maxCombo = player->GetMaxCombo();
			total.parries += player->GetParryCount();
			total.dodges += player->GetDodgeSuccessCount();
		}
		Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 240.0f, (float)SCREEN_WIDTH, 600.0f, 0.0f, 0.0f, 0.0f, 0.55f * a);
		Hud::DrawTextAlpha("VICTORY", centerX, SCREEN_HEIGHT * 0.5f - 230.0f, 110.0f, true, a);

		const char* rank = GameFlow::CalcRank(total);
		Hud::DrawTextAlpha("評価", centerX + 330.0f, SCREEN_HEIGHT * 0.5f - 205.0f, 26.0f, true, 0.8f * a);
		Hud::DrawTextColor(rank, centerX + 330.0f, SCREEN_HEIGHT * 0.5f - 175.0f, 96.0f, 1, 1.0f, 0.72f, 0.25f, a, 1);

		int sec = (int)total.time;
		char buf[160];
		sprintf_s(buf, "クリア時間 %d:%02d    与えたダメージ %d    最大コンボ %d",
			sec / 60, sec % 60, (int)total.damageDealt, total.maxCombo);
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f - 40.0f, 26.0f, true, a);
		sprintf_s(buf, "被ダメージ %d    パリィ成功 %d    回避成功 %d",
			(int)total.damageTaken, total.parries, total.dodges);
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 2.0f, 26.0f, true, a);
		Hud::DrawTextAlpha("(全ステージの合計)", centerX, SCREEN_HEIGHT * 0.5f + 44.0f, 20.0f, true, 0.6f * a);
		DrawEndMenu(a);
		return;
	}

	float a = Saturate((t - 1.0f) / 0.6f);
	if (a <= 0.0f) return;

	Hud::DrawFilledRect(0.0f, SCREEN_HEIGHT * 0.5f - 150.0f, (float)SCREEN_WIDTH, 500.0f, 0.0f, 0.0f, 0.0f, 0.5f * a);
	Hud::DrawTextAlpha("DEFEAT", centerX, SCREEN_HEIGHT * 0.5f - 130.0f, 120.0f, true, a);

	if (player)
	{
		int sec = (int)Battle::GetBattleTime();
		char buf[160];
		sprintf_s(buf, "%s  %s    戦闘時間 %d:%02d    最大コンボ %d",
			Battle::GetAreaLabelText(), Battle::GetAreaNameText(), sec / 60, sec % 60, player->GetMaxCombo());
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 30.0f, 26.0f, true, a);

		sprintf_s(buf, "被ダメージ %d    パリィ成功 %d    回避成功 %d",
			(int)player->GetDamageTaken(), player->GetParryCount(), player->GetDodgeSuccessCount());
		Hud::DrawTextAlpha(buf, centerX, SCREEN_HEIGHT * 0.5f + 72.0f, 26.0f, true, a);
	}
	DrawEndMenu(a);
}

void BattleHud::DrawEndMenu(float a)
{
	// 決着後のメニュー(選択式)
	if (!Battle::IsEndMenuOpen()) return;

	const float centerX = SCREEN_WIDTH * 0.5f;
	const float rowH = Battle::kEndRowH;
	const float halfW = Battle::kEndHalfWidth;
	float pulse = 0.75f + 0.25f * sinf(m_Time * 5.0f);
	int selected = Battle::GetEndSelected();

	if (!Battle::IsEndConfirmQuit())
	{
		for (int i = 0; i < 3; i++)
		{
			float y = Battle::GetEndRowY(i);
			bool sel = (i == selected);
			Hud::DrawFilledRect(centerX - halfW, y, halfW * 2.0f, rowH - 8.0f,
				sel ? 0.75f : 0.10f, sel ? 0.15f : 0.10f, sel ? 0.12f : 0.12f, (sel ? 0.55f * pulse : 0.55f) * a);
			char buf[48];
			sprintf_s(buf, sel ? "> %s <" : "%s", Battle::GetEndLabel(i));
			Hud::DrawTextAlpha(buf, centerX, y + 8.0f, 32.0f, true, (sel ? 1.0f : 0.7f) * a);
		}
	}
	else
	{
		Hud::DrawTextAlpha("ゲームを終了しますか?", centerX, Battle::GetEndRowY(0) + 8.0f, 32.0f, true, a);
		const char* labels[2] = { "いいえ", "はい" };
		for (int i = 0; i < 2; i++)
		{
			float y = Battle::GetEndRowY(i + 1);
			bool sel = (i == selected);
			Hud::DrawFilledRect(centerX - halfW, y, halfW * 2.0f, rowH - 8.0f,
				sel ? 0.75f : 0.10f, sel ? 0.15f : 0.10f, sel ? 0.12f : 0.12f, (sel ? 0.55f * pulse : 0.55f) * a);
			char buf[48];
			sprintf_s(buf, sel ? "> %s <" : "%s", labels[i]);
			Hud::DrawTextAlpha(buf, centerX, y + 8.0f, 32.0f, true, (sel ? 1.0f : 0.7f) * a);
		}
	}
	Hud::DrawTextAlpha("W/S・マウスで選択   Enter・クリックで決定", centerX, Battle::GetEndRowY(3) + 8.0f, 22.0f, true, 0.6f * a);
}

void BattleHud::DrawMinionBars()
{
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!camera) return;

	// 雑魚敵の頭上の小さなHPバー
	std::vector<Minion*> minions = Manager::GetGameObjects<Minion>();
	for (Minion* m : minions)
	{
		float a = m->GetHpBarAlpha();
		if (a <= 0.0f) continue;

		Vector3 head = FromXM(m->GetHeadPosition()) + Vector3(0.0f, 0.55f, 0.0f);
		float sx, sy;
		if (!camera->WorldToScreen(head, sx, sy)) continue;

		const float w = 74.0f;
		const float h = 8.0f;
		float ratio = m->GetHp() / m->GetMaxHp();
		DrawBar(sx - w * 0.5f, sy, w, h, ratio, 0.70f, 0.35f, 1.0f, a);
	}
}
