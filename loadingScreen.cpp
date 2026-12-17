// loadingScreen.cpp
#include "main.h"
#include "loadingScreen.h"
#include "manager.h"
#include "hud.h"
#include "world.h"
#include "gameFlow.h"
#include "progress.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

LoadingScreen::Phase LoadingScreen::s_Phase = LoadingScreen::Phase::None;
bool LoadingScreen::s_Requested = false;
float LoadingScreen::s_Anim = 0.0f;
float LoadingScreen::s_Time = 0.0f;
float LoadingScreen::s_PhaseTime = 0.0f;
float LoadingScreen::s_HoldEnd = 0.0f;
float LoadingScreen::s_CompleteAt = -1.0f;
int LoadingScreen::s_Theme = 0;
bool LoadingScreen::s_Quick = false;
int LoadingScreen::s_Tip = 0;
char LoadingScreen::s_Title[64] = {};
char LoadingScreen::s_Subtitle[96] = {};

namespace
{
	// ---- 時間(秒)。家の出入り(短め)は Q の方 ----
	const float kIntroN = 0.55f, kIntroQ = 0.35f;            // 出きってから読み込みを始めるまで(魔法陣が開ききる)
	const float kMinTotalN = 1.75f, kMinTotalQ = 0.95f;      // 出きってから、最低これだけは見せる
	const float kMinAfterLoadN = 0.45f, kMinAfterLoadQ = 0.25f; // 読み込みの後、最低これだけは見せる
	const float kCompleteN = 0.40f, kCompleteQ = 0.25f;      // 満ちて光っている間
	const float kRevealN = 0.60f, kRevealQ = 0.40f;          // 消えていく間(次のシーンが透けて見えてくる)

	bool g_Quick = false;
	float KIntro() { return g_Quick ? kIntroQ : kIntroN; }
	float KMinTotal() { return g_Quick ? kMinTotalQ : kMinTotalN; }
	float KMinAfterLoad() { return g_Quick ? kMinAfterLoadQ : kMinAfterLoadN; }
	float KComplete() { return g_Quick ? kCompleteQ : kCompleteN; }
	float KReveal() { return g_Quick ? kRevealQ : kRevealN; }

	const float kW = (float)SCREEN_WIDTH;
	const float kH = (float)SCREEN_HEIGHT;

	// ---- 色(テーマごと)。a = 主の光 / b = にじむ影の色 ----
	struct Palette { float ar, ag, ab; float br, bg, bb; };
	const Palette kPalettes[] =
	{
		{ 1.00f, 0.64f, 0.26f,  0.85f, 0.28f, 0.10f },   // 町
		{ 0.50f, 1.00f, 0.70f,  0.10f, 0.45f, 0.35f },   // 森
		{ 1.00f, 0.82f, 0.42f,  0.25f, 0.45f, 0.95f },   // 交易都市
		{ 1.00f, 0.32f, 0.22f,  0.60f, 0.05f, 0.08f },   // ボス戦
		{ 0.86f, 0.48f, 1.00f,  0.85f, 0.10f, 0.22f },   // 決戦
		{ 0.62f, 0.90f, 1.00f,  0.40f, 0.12f, 0.80f },   // 裏ボス・狭間の世界
	};
	const int kPaletteCount = (int)(sizeof(kPalettes) / sizeof(kPalettes[0]));

	// ---- ヒント(1回のロードで1つ) ----
	const char* const kTips[] =
	{
		"敵の攻撃に合わせて構えると「パリィ」。大きなすきが生まれる。",
		"回避はぎりぎりで避けるほど、反撃のチャンスになる。",
		"鍛冶屋で剣を鍛えるには、ルーンと素材(鉄鉱石・ゴブリンの牙など)が要る。",
		"宿屋で休むと記録され、次はその場所から再開できる。",
		"防具は受けるダメージを減らす。新しい街では品ぞろえも変わる。",
		"剣術師範のもとで必殺技を覚え、付け替えることができる。",
		"町や森をよく調べよう。宝箱や、ちょっとした発見がある。",
		"交易都市の少年が、なくした「光る石」を探しているらしい。",
		"タイトルへ戻る時やゲームを終える時は、自動でセーブされる。",
		"回復薬は出発の前に買いそろえておこう。",
		"ゴブリンは群れで動く。囲まれる前に一体ずつ崩そう。",
		"ボスの大技の前には必ず予兆がある。光と構えをよく見よう。",
		"見晴らし台から見る夕日は、リーベルトいちばんの景色らしい。",
		"森の奥の古い祭壇には、三つのくぼみがあるという。",
		"森の東に、ひときわ大きなゴブリンが陣を張っているらしい。",
		"M キーで地図を開ける。歩いた所だけが描かれていく。",
		"交易都市の依頼所では、受付のリナが仕事を紹介してくれる。",
		"光っている岩や白い木からは、素材が採れる。場所を移ればまた採れる。",
		"木箱や樽は剣で壊せる。中にルーンや素材が入っていることも。",
		"夜になると、町を歩く人は家に帰っていく。",
		"森の茂みには、ゴブリンが隠れていることがある。",
		"森の西の岩壁に、切り出された石の扉があるらしい。",
	};
	const int kTipCount = (int)(sizeof(kTips) / sizeof(kTips[0]));

	// 物語の一節(物語の段階ごとに2行)
	const char* const kLore[][2] =
	{
		{ "王国は、正体不明の力「ルイン」に呑まれた。", "剣士は、最後の町の門の前で目を覚ます。" },
		{ "封印の核は、三つ。", "ひとつ目は、石の兵が守る採掘場の奥に眠る。" },
		{ "取り戻した核が、かすかに脈打っている。", "ふたつ目は、古代遺跡の神殿の奥に。" },
		{ "二つの核がそろい、封印の間への道が開いた。", "黒鉄の騎士が、その奥で待っている。" },
		{ "封印は閉じ、町に灯が戻った。", "それでも、剣士の旅は続いていく。" },
	};

	// 進み具合のひとこと(帯の上)
	const char* const kStatus[] =
	{
		"大地を形づくっている",
		"灯をともしている",
		"人々を呼び戻している",
		"風を吹かせている",
		"記憶をたどっている",
	};

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	float EaseOutCubic(float t) { t = Clamp01(t); float u = 1.0f - t; return 1.0f - u * u * u; }
	float EaseInOut(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }
	float EaseOutBack(float t)
	{
		t = Clamp01(t);
		const float c1 = 1.70158f, c3 = c1 + 1.0f;
		float u = t - 1.0f;
		return 1.0f + c3 * u * u * u + c1 * u * u;
	}
	// 0..1 の決まった乱数(火の粉の並び用)
	float Hash(int i)
	{
		unsigned int h = (unsigned int)i * 2654435761u;
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
		return (float)(h & 0xFFFF) / 65535.0f;
	}
	void CopyText(char* dst, size_t size, const char* src)
	{
		if (!src) src = "";
		size_t n = strlen(src);
		if (n >= size) n = size - 1;
		memcpy(dst, src, n);
		dst[n] = '\0';
	}

	// 中心 (x, y)・大きさ s のひし形
	void Diamond(float x, float y, float s, float r, float g, float b, float a)
	{
		float xs[4] = { x, x + s, x, x - s };
		float ys[4] = { y - s, y, y + s, y };
		Hud::DrawFilledPolygon(xs, ys, 4, r, g, b, a);
	}

	// 剣の紋章(下向き)。中心 (cx, cy)・大きさ k
	void DrawSwordEmblem(float cx, float cy, float k, const Palette& p, float a, float glow, float flash)
	{
		auto px = [&](float x) { return cx + x * k; };
		auto py = [&](float y) { return cy + y * k; };

		// 後ろの光(縦長)
		for (int i = 0; i < 5; i++)
		{
			float s = 1.0f + i * 0.18f;
			Hud::DrawFilledEllipse(cx, py(-10.0f), 30.0f * k * s, 165.0f * k * s, p.ar, p.ag, p.ab, (0.04f + 0.05f * glow) * a / s);
		}
		// 刃
		{
			float xs[5] = { px(-15.0f), px(15.0f), px(13.0f), px(0.0f), px(-13.0f) };
			float ys[5] = { py(-118.0f), py(-118.0f), py(140.0f), py(188.0f), py(140.0f) };
			Hud::DrawFilledPolygon(xs, ys, 5, 0.60f, 0.61f, 0.66f, a);
			float hx[4] = { px(0.0f), px(15.0f), px(13.0f), px(0.0f) };
			float hy[4] = { py(-118.0f), py(-118.0f), py(140.0f), py(188.0f) };
			Hud::DrawFilledPolygon(hx, hy, 4, 0.40f, 0.41f, 0.46f, a);   // 右半分は影
			if (flash > 0.0f) Hud::DrawFilledPolygon(xs, ys, 5, 1.0f, 0.95f, 0.85f, flash * 0.7f * a);
			Hud::DrawLine(px(0.0f), py(-108.0f), px(0.0f), py(128.0f), 2.5f * k, 0.25f, 0.25f, 0.30f, a);   // 樋
			Hud::DrawLine(px(-14.0f), py(-116.0f), px(-12.0f), py(140.0f), 1.5f, 1.0f, 1.0f, 1.0f, 0.45f * a);
			// 刃に刻まれた光の筋(脈打つ)
			Hud::DrawLine(px(0.0f), py(-100.0f), px(0.0f), py(-100.0f + 228.0f * glow), 2.0f * k, p.ar, p.ag, p.ab, 0.85f * a);
		}
		// 鍔
		{
			float xs[6] = { px(-74.0f), px(74.0f), px(84.0f), px(74.0f), px(-74.0f), px(-84.0f) };
			float ys[6] = { py(-130.0f), py(-130.0f), py(-120.0f), py(-110.0f), py(-110.0f), py(-120.0f) };
			Hud::DrawFilledPolygon(xs, ys, 6, 0.26f, 0.23f, 0.23f, a);
			Hud::DrawLine(px(-74.0f), py(-130.0f), px(74.0f), py(-130.0f), 1.5f, p.ar, p.ag, p.ab, 0.7f * a);
			Diamond(px(0.0f), py(-120.0f), 9.0f * k, p.ar, p.ag, p.ab, a);
		}
		// 柄と柄頭
		Hud::DrawFilledRect(px(-9.0f), py(-200.0f), 18.0f * k, 70.0f * k, 0.24f, 0.15f, 0.10f, a);
		for (int i = 0; i < 6; i++)
		{
			float y = py(-196.0f + i * 11.0f);
			Hud::DrawLine(px(-9.0f), y, px(9.0f), y + 6.0f * k, 1.5f, 0.12f, 0.08f, 0.05f, a);
		}
		Diamond(px(0.0f), py(-214.0f), 17.0f * k, 0.30f, 0.27f, 0.27f, a);
		Diamond(px(0.0f), py(-214.0f), 9.0f * k, p.ar, p.ag, p.ab, a);
	}
}

// ===========================================================================
void LoadingScreen::Request(const char* title, const char* subtitle, int theme)
{
	if (s_Phase != Phase::None) return;   // もう出ている
	CopyText(s_Title, sizeof(s_Title), title);
	CopyText(s_Subtitle, sizeof(s_Subtitle), subtitle);
	s_Theme = (theme >= 0 && theme < kPaletteCount) ? theme : 0;
	s_Tip = rand() % kTipCount;
	s_Anim = 0.0f;
	s_CompleteAt = -1.0f;
	s_Quick = false;
	s_Requested = true;
}

void LoadingScreen::RequestPlace(int place)
{
	switch (place)
	{
	case World::ForestPlace: Request("深い森", "封印の門へと続く、古き森", ThemeForest); break;
	case World::CityPlace:   Request("交易都市リーベルト", "川と坂と、人の声があふれる街", ThemeCity); break;
	case World::HouseA:      Request("ベンの家", "最後の町", ThemeTown); break;
	case World::HouseB:      Request("セラの家", "最後の町", ThemeTown); break;
	case World::HouseC:      Request("宿屋「金の杯亭」", "交易都市リーベルト", ThemeCity); break;
	case World::HouseD:      Request("職人の家", "交易都市リーベルト", ThemeCity); break;
	case World::RiftPlace:   Request("狭間の世界", "時の流れからこぼれ落ちた場所", ThemeVoid); break;
	case World::CavePlace:   Request("森の隠し洞窟", "岩戸の奥に眠る、封じられた坑道", ThemeForest); break;
	default:
		if (Progress::GetStory() == Progress::Prologue && !Progress::IsMayorHeard(Progress::Prologue))
			Request("最後の町", "すべては、ここから始まる", ThemeTown);
		else
			Request("最後の町", "王国に残された、最後の灯", ThemeTown);
		break;
	}
}

void LoadingScreen::RequestBattle(bool retry)
{
	int stage = GameFlow::GetStage();
	const char* sub = retry ? "もう一度、挑む"
		: (stage == GameFlow::Area1) ? "第一の封印へ"
		: (stage == GameFlow::Area2) ? "第二の封印へ"
		: "最後の封印 ── 決戦の時";
	Request(GameFlow::GetAreaName(stage), sub, stage == GameFlow::Final ? ThemeFinal : ThemeBattle);
}

void LoadingScreen::Start()
{
	g_Quick = s_Quick;
	s_Requested = false;
	s_Time = 0.0f;
	SetPhase(Phase::Intro);
}

void LoadingScreen::Update(float dt)
{
	if (s_Requested || s_Phase != Phase::None) s_Anim += dt;
	if (s_Phase == Phase::None) return;
	s_Time += dt;
	s_PhaseTime += dt;
	switch (s_Phase)
	{
	case Phase::Hold:
		if (s_Time >= s_HoldEnd)
		{
			SetPhase(Phase::Complete);
			s_CompleteAt = s_Anim;
		}
		break;
	case Phase::Complete:
		if (s_PhaseTime >= KComplete()) SetPhase(Phase::Reveal);
		break;
	case Phase::Reveal:
		if (s_PhaseTime >= KReveal()) SetPhase(Phase::None);
		break;
	default:
		break;
	}
}

bool LoadingScreen::WantsLoad()
{
	if (s_Phase != Phase::Intro || s_Time < KIntro()) return false;
	SetPhase(Phase::Loading);
	return true;
}

void LoadingScreen::OnLoaded()
{
	SetPhase(Phase::Hold);
	s_HoldEnd = s_Time + KMinAfterLoad();
	if (s_HoldEnd < KMinTotal()) s_HoldEnd = KMinTotal();
}

bool LoadingScreen::BlocksGame()
{
	return s_Phase == Phase::Intro || s_Phase == Phase::Loading || s_Phase == Phase::Hold || s_Phase == Phase::Complete;
}

float LoadingScreen::GetAlpha(float sceneFadeAlpha)
{
	switch (s_Phase)
	{
	case Phase::None:
		// 前のシーンの暗転に合わせて浮かび上がる
		return (s_Requested && Manager::IsChangingScene()) ? EaseInOut(sceneFadeAlpha) : 0.0f;
	case Phase::Reveal:
		return 1.0f - EaseInOut(s_PhaseTime / KReveal());
	default:
		return 1.0f;
	}
}

float LoadingScreen::GetProgress()
{
	switch (s_Phase)
	{
	case Phase::None:
		return 0.12f * EaseOutCubic(s_Anim / 0.8f);
	case Phase::Intro:
	case Phase::Loading:
		return 0.12f + 0.20f * EaseOutCubic(s_Time / KIntro());
	case Phase::Hold:
	{
		float start = s_Time - s_PhaseTime;
		float span = s_HoldEnd - start;
		float k = (span > 0.0f) ? (s_Time - start) / span : 1.0f;
		return 0.32f + 0.68f * EaseInOut(k);
	}
	default:
		return 1.0f;
	}
}

// ===========================================================================
// 描画(Hud の Begin～End の間で呼ぶ)
// ===========================================================================
void LoadingScreen::Draw(float alpha)
{
	if (alpha <= 0.0f) return;
	const float a = Clamp01(alpha);
	const Palette& p = kPalettes[s_Theme];
	const float t = s_Anim;
	const float intro = EaseOutCubic(t / 0.9f);           // 文字や魔法陣が出てくる
	const float prog = Clamp01(GetProgress());
	const bool done = (s_Phase == Phase::Complete || s_Phase == Phase::Reveal);
	const float sinceDone = (s_CompleteAt >= 0.0f && done) ? (t - s_CompleteAt) : -1.0f;
	const float flash = (sinceDone >= 0.0f) ? 1.0f - Clamp01(sinceDone / 0.45f) : 0.0f;
	const float reveal = (s_Phase == Phase::Reveal) ? EaseInOut(s_PhaseTime / KReveal()) : 0.0f;

	// ---- 1. 背景: 上は夜の黒、下へいくほどテーマの色がにじむ ----
	const int kStrips = 36;
	for (int i = 0; i < kStrips; i++)
	{
		float v = (float)i / (float)(kStrips - 1);
		float m = v * v * 0.18f;
		float r = 0.018f + (p.br - 0.018f) * m;
		float g = 0.016f + (p.bg - 0.016f) * m;
		float b = 0.026f + (p.bb - 0.026f) * m;
		Hud::DrawFilledRect(0.0f, kH * i / kStrips, kW, kH / kStrips + 1.0f, r, g, b, a);
	}
	// ゆっくり流れる霧
	for (int k = 0; k < 4; k++)
	{
		float span = kW + 1100.0f;
		float x = fmodf(t * (14.0f + 9.0f * k) + k * 640.0f, span) - 550.0f;
		float y = 600.0f + k * 115.0f;
		Hud::DrawFilledEllipse(x, y, 560.0f, 80.0f + 20.0f * k, p.br, p.bg, p.bb, 0.05f * a);
	}

	// ---- 2. 魔法陣(右): 進み具合に合わせて外周の光が満ちる ----
	const float cx = 1370.0f;
	const float cy = 490.0f + sinf(t * 0.9f) * 4.0f;
	const float R = 290.0f * (0.55f + 0.45f * EaseOutBack(t / 0.9f)) * (1.0f + reveal * 0.25f);
	const float ca = a * intro;

	// 背後の光
	for (int k = 0; k < 7; k++)
	{
		float rad = R * (1.30f - k * 0.14f);
		Hud::DrawFilledEllipse(cx, cy, rad, rad, p.ar, p.ag, p.ab, (0.016f + 0.035f * flash) * ca);
	}

	const float rot = t * 0.16f;
	// 外周の二重の輪と目盛り
	Hud::DrawRingEllipse(cx, cy, R, R, 2.5f, p.ar, p.ag, p.ab, 0.70f * ca);
	Hud::DrawRingEllipse(cx, cy, R - 18.0f, R - 18.0f, 1.2f, p.ar, p.ag, p.ab, 0.45f * ca);
	for (int i = 0; i < 72; i++)
	{
		float ang = rot + i * XM_2PI / 72.0f;
		float len = (i % 6 == 0) ? 16.0f : 7.0f;
		float c = cosf(ang), s = sinf(ang);
		float r0 = R - 18.0f;
		Hud::DrawLine(cx + c * r0, cy + s * r0, cx + c * (r0 + len), cy + s * (r0 + len), (i % 6 == 0) ? 2.0f : 1.0f,
			p.ar, p.ag, p.ab, ((i % 6 == 0) ? 0.85f : 0.45f) * ca);
	}
	// 文字の輪(逆向きに回る)。'|' はひし形
	{
		const char* ring = "DREADBLADE | OATH OF RUIN | SEAL OF THE LAST KINGDOM | ";
		int n = (int)strlen(ring);
		float rr = R - 46.0f;
		for (int i = 0; i < n; i++)
		{
			if (ring[i] == ' ') continue;
			float ang = -rot * 1.5f + i * XM_2PI / n - XM_PIDIV2;
			float x = cx + cosf(ang) * rr;
			float y = cy + sinf(ang) * rr;
			if (ring[i] == '|') { Diamond(x, y, 6.0f, p.ar, p.ag, p.ab, 0.8f * ca); continue; }
			char ch[2] = { ring[i], '\0' };
			Hud::DrawTextColor(ch, x, y - 12.0f, 22.0f, 1, p.ar, p.ag, p.ab, 0.75f * ca, 1);
		}
	}
	// 内側の輪・六芒星・四角(それぞれ違う速さで回る)
	const float r1 = R * 0.70f;
	const float r2 = R * 0.47f;
	Hud::DrawRingEllipse(cx, cy, r1, r1, 2.0f, p.ar, p.ag, p.ab, 0.60f * ca);
	Hud::DrawRingEllipse(cx, cy, r2, r2, 1.0f, p.ar, p.ag, p.ab, 0.45f * ca);
	{
		float rotHex = -t * 0.28f;
		for (int tri = 0; tri < 2; tri++)
		{
			float base = rotHex + tri * XM_PI / 3.0f;
			for (int k = 0; k < 3; k++)
			{
				float a0 = base + k * XM_2PI / 3.0f, a1 = base + (k + 1) * XM_2PI / 3.0f;
				Hud::DrawLine(cx + cosf(a0) * r1, cy + sinf(a0) * r1, cx + cosf(a1) * r1, cy + sinf(a1) * r1, 1.6f, p.ar, p.ag, p.ab, 0.55f * ca);
			}
		}
		for (int k = 0; k < 6; k++)
		{
			float ang = rotHex + k * XM_PI / 3.0f;
			Hud::DrawRingEllipse(cx + cosf(ang) * r1, cy + sinf(ang) * r1, 10.0f, 10.0f, 1.5f, p.ar, p.ag, p.ab, 0.8f * ca);
			Hud::DrawFilledEllipse(cx + cosf(ang) * r1, cy + sinf(ang) * r1, 3.5f, 3.5f, 1.0f, 0.95f, 0.85f, 0.9f * ca);
		}
		float rotSq = t * 0.45f;
		for (int k = 0; k < 4; k++)
		{
			float a0 = rotSq + k * XM_PIDIV2, a1 = rotSq + (k + 1) * XM_PIDIV2;
			Hud::DrawLine(cx + cosf(a0) * r2, cy + sinf(a0) * r2, cx + cosf(a1) * r2, cy + sinf(a1) * r2, 1.2f, p.br, p.bg, p.bb, 0.9f * ca);
		}
	}
	// 外周を満たしていく光(進み具合)
	{
		const float rr = R + 14.0f;
		const float start = -XM_PIDIV2;
		int segs = (int)(96.0f * prog);
		float px = cx + cosf(start) * rr, py = cy + sinf(start) * rr;
		for (int i = 1; i <= segs; i++)
		{
			float ang = start + XM_2PI * prog * i / (float)segs;
			float x = cx + cosf(ang) * rr, y = cy + sinf(ang) * rr;
			Hud::DrawLine(px, py, x, y, 10.0f, p.ar, p.ag, p.ab, 0.12f * ca);
			Hud::DrawLine(px, py, x, y, 3.5f, p.ar, p.ag, p.ab, 0.95f * ca);
			px = x; py = y;
		}
		float headAng = start + XM_2PI * prog;
		float hx = cx + cosf(headAng) * rr, hy = cy + sinf(headAng) * rr;
		Hud::DrawFilledEllipse(hx, hy, 18.0f, 18.0f, p.ar, p.ag, p.ab, 0.25f * ca);
		Hud::DrawFilledEllipse(hx, hy, 6.0f, 6.0f, 1.0f, 0.97f, 0.9f, ca);
	}
	// 回る光の粒(尾を引く)
	for (int k = 0; k < 3; k++)
	{
		for (int j = 0; j < 7; j++)
		{
			float ang = t * 1.25f + k * XM_2PI / 3.0f - j * 0.055f;
			float rr = R * 0.86f;
			float f = 1.0f - j / 7.0f;
			Hud::DrawFilledEllipse(cx + cosf(ang) * rr, cy + sinf(ang) * rr, 4.5f * f + 1.0f, 4.5f * f + 1.0f, 1.0f, 0.92f, 0.75f, 0.8f * f * ca);
		}
	}
	// 中心の剣(ゆっくり脈打つ)
	{
		float glow = 0.5f + 0.5f * sinf(t * 2.2f);
		if (s_Phase == Phase::Complete || s_Phase == Phase::Reveal) glow = 1.0f;
		DrawSwordEmblem(cx, cy + sinf(t * 1.6f) * 6.0f, R / 290.0f * 0.95f, p, ca, glow, flash);
	}
	// 満ちた瞬間の衝撃の輪
	if (sinceDone >= 0.0f)
	{
		float s = Clamp01(sinceDone / 0.8f);
		float rr = R * (1.0f + s * 0.9f);
		Hud::DrawRingEllipse(cx, cy, rr, rr, 8.0f * (1.0f - s) + 1.0f, 1.0f, 0.95f, 0.85f, (1.0f - s) * 0.8f * a);
		float rr2 = R * (1.0f + s * 0.5f);
		Hud::DrawRingEllipse(cx, cy, rr2, rr2, 3.0f, p.ar, p.ag, p.ab, (1.0f - s) * 0.6f * a);
	}

	// ---- 3. 火の粉(画面全体を下から上へ) ----
	for (int i = 0; i < 64; i++)
	{
		float h1 = Hash(i * 4 + 1), h2 = Hash(i * 4 + 2), h3 = Hash(i * 4 + 3), h4 = Hash(i * 4 + 4);
		float speed = 45.0f + 95.0f * h1;
		float y = kH + 30.0f - fmodf(t * speed + h4 * 1400.0f, kH + 120.0f);
		float x = h2 * kW + sinf(t * (0.6f + h1) + h2 * 20.0f) * 35.0f;
		float size = 1.4f + 3.2f * h3;
		float flick = 0.5f + 0.5f * sinf(t * (3.0f + h3 * 5.0f) + (float)i);
		float fade = Clamp01(y / (kH * 0.55f));
		float ea = a * (0.25f + 0.6f * flick) * fade;
		float mix = h3 * 0.5f;
		float r = p.ar + (1.0f - p.ar) * mix, g = p.ag + (1.0f - p.ag) * mix, b = p.ab + (1.0f - p.ab) * mix;
		Hud::DrawFilledEllipse(x, y, size * 3.2f, size * 3.2f, p.ar, p.ag, p.ab, 0.10f * ea);
		Hud::DrawFilledEllipse(x, y, size, size, r, g, b, ea);
	}

	// ---- 4. 映画のような上下の帯 ----
	Hud::DrawFilledRect(0.0f, 0.0f, kW, 64.0f, 0.0f, 0.0f, 0.0f, 0.85f * a);
	Hud::DrawFilledRect(0.0f, kH - 64.0f, kW, 64.0f, 0.0f, 0.0f, 0.0f, 0.85f * a);
	Hud::DrawLine(0.0f, 64.0f, kW, 64.0f, 1.0f, p.ar, p.ag, p.ab, 0.30f * a);
	Hud::DrawLine(0.0f, kH - 64.0f, kW, kH - 64.0f, 1.0f, p.ar, p.ag, p.ab, 0.30f * a);

	// ---- 5. 左: 行き先の名前 ----
	const float tx = 150.0f - 70.0f * (1.0f - intro);
	const float ta = a * intro;
	{
		int dots = ((int)(t * 3.0f)) % 4;
		char buf[32];
		sprintf_s(buf, "NOW LOADING%s", dots == 0 ? "" : dots == 1 ? "." : dots == 2 ? ".." : "...");
		if (done) sprintf_s(buf, "COMPLETE");
		Hud::DrawTextColor(buf, tx, 238.0f, 28.0f, 0, p.ar, p.ag, p.ab, 0.95f * ta, 1);
		Hud::DrawLine(tx, 282.0f, tx + 420.0f * intro, 282.0f, 1.5f, p.ar, p.ag, p.ab, 0.6f * ta);
		Diamond(tx + 420.0f * intro, 282.0f, 5.0f, p.ar, p.ag, p.ab, ta);

		// 名前: 黒鉄の文字に、ときどき光の帯が走る(長い名前は小さく)
		float size = 96.0f;
		float w = Hud::MeasureText(s_Title, size, 2);
		if (w > 900.0f) { size *= 900.0f / w; w = 900.0f; }
		Hud::DrawTextColor(s_Title, tx + 4.0f, 309.0f, size, 0, 0.0f, 0.0f, 0.0f, 0.6f * ta, 2);   // 影
		Hud::DrawTextMetal(s_Title, tx, 305.0f, size, 0, ta, 2);
		float cycle = fmodf(t, 3.4f) / 3.4f;
		float shineX = tx - 250.0f + cycle * (w + 700.0f);
		Hud::DrawTextShine(s_Title, tx, 305.0f, size, 0, shineX, 240.0f, 0.75f * ta, 2);
		if (flash > 0.0f) Hud::DrawTextColor(s_Title, tx, 305.0f, size, 0, 1.0f, 0.95f, 0.85f, flash * 0.6f * a, 2);

		Hud::DrawTextColor(s_Subtitle, tx + 4.0f, 305.0f + size + 26.0f, 32.0f, 0, 0.88f, 0.84f, 0.76f, 0.9f * ta, 2);
		float ly = 305.0f + size + 86.0f;
		Hud::DrawLine(tx, ly, tx + 560.0f * intro, ly, 1.0f, 0.9f, 0.85f, 0.75f, 0.25f * ta);
		Diamond(tx, ly, 4.0f, p.ar, p.ag, p.ab, 0.8f * ta);
	}

	// ---- 5b. 物語の一節(左の中ほど。引用のように縦の線を添える) ----
	{
		int story = Progress::GetStory();
		if (story < 0) story = 0;
		if (story > 4) story = 4;
		float y = 620.0f;
		float la = ta * Clamp01((t - 0.35f) / 0.6f);
		Hud::DrawLine(tx - 2.0f, y + 2.0f, tx - 2.0f, y + 84.0f, 2.0f, p.ar, p.ag, p.ab, 0.55f * la);
		Hud::DrawTextColor(kLore[story][0], tx + 22.0f, y, 28.0f, 0, 0.78f, 0.75f, 0.70f, 0.85f * la, 2);
		Hud::DrawTextColor(kLore[story][1], tx + 22.0f, y + 44.0f, 28.0f, 0, 0.78f, 0.75f, 0.70f, 0.85f * la, 2);
	}

	// ---- 6. ヒント ----
	{
		float y = 832.0f;
		Hud::DrawTextColor("TIPS", tx, y, 24.0f, 0, p.ar, p.ag, p.ab, 0.9f * ta, 1);
		Hud::DrawLine(tx + 78.0f, y + 15.0f, tx + 78.0f + 260.0f * intro, y + 15.0f, 1.0f, p.ar, p.ag, p.ab, 0.35f * ta);
		Hud::DrawTextColor(kTips[s_Tip], tx, y + 38.0f, 29.0f, 0, 0.93f, 0.91f, 0.86f, 0.92f * ta, 0);
	}

	// ---- 7. 進み具合の帯 ----
	{
		const float bx = 150.0f, by = 990.0f, bw = 1620.0f;
		const float fw = bw * prog;
		Diamond(bx - 14.0f, by + 2.0f, 6.0f, p.ar, p.ag, p.ab, 0.8f * a);
		Diamond(bx + bw + 14.0f, by + 2.0f, 6.0f, p.ar, p.ag, p.ab, (prog >= 1.0f ? 1.0f : 0.4f) * a);
		Hud::DrawFilledRect(bx, by, bw, 4.0f, 1.0f, 1.0f, 1.0f, 0.10f * a);
		Hud::DrawFilledRect(bx, by - 5.0f, fw, 14.0f, p.ar, p.ag, p.ab, 0.12f * a);
		Hud::DrawFilledRect(bx, by, fw, 4.0f, p.ar, p.ag, p.ab, 0.95f * a);
		Hud::DrawFilledRect(bx, by, fw, 1.0f, 1.0f, 1.0f, 1.0f, 0.45f * a);
		// 帯の上を走るきらめき
		if (fw > 40.0f)
		{
			float sx = bx + fmodf(t * 700.0f, fw + 120.0f) - 60.0f;
			float s0 = (sx < bx) ? bx : sx, s1 = (sx + 60.0f > bx + fw) ? bx + fw : sx + 60.0f;
			if (s1 > s0) Hud::DrawFilledRect(s0, by - 1.0f, s1 - s0, 6.0f, 1.0f, 1.0f, 1.0f, 0.45f * a);
		}
		Hud::DrawFilledEllipse(bx + fw, by + 2.0f, 30.0f, 10.0f, p.ar, p.ag, p.ab, 0.35f * a);
		Diamond(bx + fw, by + 2.0f, 8.0f, 1.0f, 0.97f, 0.9f, a);

		// 上の文字: 左にひとこと、右に %
		char buf[64];
		if (done) sprintf_s(buf, "旅の支度がととのった");
		else
		{
			int si = (int)(prog * 4.99f);
			int dots = ((int)(t * 3.0f)) % 4;
			sprintf_s(buf, "%s%s", kStatus[si], dots == 0 ? "" : dots == 1 ? "." : dots == 2 ? ".." : "...");
		}
		Hud::DrawTextColor(buf, bx, by - 48.0f, 26.0f, 0, 0.80f, 0.76f, 0.70f, 0.9f * a, 2);
		if (done) Hud::DrawTextColor("READY", bx + bw, by - 52.0f, 32.0f, 2, 1.0f, 0.95f, 0.85f, a, 1);
		else
		{
			sprintf_s(buf, "%d%%", (int)(prog * 100.0f + 0.5f));
			Hud::DrawTextColor(buf, bx + bw, by - 52.0f, 32.0f, 2, p.ar, p.ag, p.ab, a, 1);
		}
	}

	// ---- 8. まわりを暗く・満ちた瞬間の光 ----
	Hud::DrawVignette(0.85f * a);
	if (flash > 0.0f) Hud::DrawFullScreenTint(1.0f, 0.95f, 0.85f, 0.16f * flash * a);
}
