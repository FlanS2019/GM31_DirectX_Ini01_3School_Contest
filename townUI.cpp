// townUI.cpp
#include "main.h"
#include "townUI.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "camera.h"
#include "Player.h"
#include "progress.h"
#include "gameFlow.h"
#include "battle.h"
#include "battleSound.h"
#include "menuSound.h"
#include "pauseMenu.h"
#include "settingsScreen.h"
#include "subtitle.h"
#include "combat.h"
#include "fieldMap.h"
#include "loot.h"
#include "world.h"
#include "goblin.h"
#include "save.h"
#include "loadingScreen.h"
#include "effectManager.h"
#include "quest.h"
#include "worldMap.h"
#include "dayNight.h"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cmath>

using namespace Combat;

char TownUI::s_Arrival[96] = {};
TownUI::ItemNotice TownUI::s_ItemNotices[5] = {};
char TownUI::s_AreaTitle[64] = {};
char TownUI::s_AreaSub[96] = {};
float TownUI::s_AreaTimer = 0.0f;

namespace
{
	// ---- 会話の文 ----
	const char* kMayor = "町長 オルド";
	const char* kGuard = "門番 ライル";

	const TownUI::Line kMayorPrologue[] =
	{
		{ kMayor, "目が覚めたか。門の前で倒れていたのを、見張りが運んできたのだ。" },
		{ kMayor, "ここは「最後の町」。ルインに呑まれずに残った、ただ一つの町だ。" },
		{ kMayor, "王国はもう無い。各地の守護者たちも、ルインに心を喰われた。" },
		{ kMayor, "頼みがある。町外れの崩れた採掘場に「封印の核」の光が見えた。" },
		{ kMayor, "核を取り戻せば、ルインの力は弱まるはずだ。……剣は使えるな？" },
		{ kMayor, "わずかだが支度金だ。道具屋で回復薬を揃えてから、南の門へ行け。" },
		{ kMayor, "草原を抜けた先の深い森、その一番奥に古い「封印の門」がある。そこから先が採掘場だ。" },
	};
	const TownUI::Line kMayorStage1[] =
	{
		{ kMayor, "採掘場へは、深い森の奥の「封印の門」をくぐって行く。坑道の奥に、核を守る番人がいるという。" },
		{ kMayor, "無理はするな。危なくなったら、いつでも戻ってこい。" },
	};
	const TownUI::Line kMayorReport2[] =
	{
		{ kMayor, "核を取り戻したか！……町の灯りが、少し強くなった気がする。" },
		{ kMayor, "次は古代遺跡の神殿だ。双刃の執行者が、二つ目の核を守っている。" },
		{ kMayor, "武器屋のガルドが、炉に火を入れ直したそうだ。新しい剣を見ていけ。" },
	};
	const TownUI::Line kMayorStage2[] =
	{
		{ kMayor, "神殿の守り手は二本の刃を操る。正面から受け止めるな。" },
	};
	const TownUI::Line kMayorReport3[] =
	{
		{ kMayor, "二つ目の核……これで、封印の間への道が開いた。" },
		{ kMayor, "遺跡の記録によれば、最後の核は「黒鉄の騎士」が持っている。" },
		{ kMayor, "かつて王を守った騎士だ。今はルインの中心で、全てを拒んでいる。" },
		{ kMayor, "……必ず戻ってこい。それだけだ。" },
	};
	const TownUI::Line kMayorFinal[] =
	{
		{ kMayor, "封印の間へも、森の奥の封印の門から行ける。遺跡のさらに奥だ。準備を怠るな。" },
	};

	const TownUI::Line kGuardWait[] = { { kGuard, "目が覚めたか。町長が会いたがってる。北の館だ。" } };
	const TownUI::Line kGuardReport[] = { { kGuard, "先に町長へ報告してこい。北の館にいる。" } };
	const TownUI::Line kGuardEnd[] = { { kGuard, "……静かになったな。ありがとう、剣士さん。" } };
	const TownUI::Line kGuardDepart[] =
	{
		{ kGuard, "南の門を出て草原を抜けると、深い森がある。その一番奥の「封印の門」が入口だ。" },
		{ kGuard, "門の前にはゴブリンがたむろしてる。森で腕を慣らしながら進め。" },
		{ kGuard, "……門の向こうで戦いが始まったら、決着がつくまで戻れない。支度は町で済ませておけよ。" },
	};
	const TownUI::Line kSealClosed[] = { { "封印の門", "古い石の門。光は消え、固く閉ざされている。" } };
	const TownUI::Line kSealWait[] = { { "封印の門", "門の奥で、何かが脈打っている。……先に町長の話を聞いた方がよさそうだ。" } };
	const TownUI::Line kSealReport[] = { { "封印の門", "門の光は弱まっている。一度町へ戻り、町長に報告しよう。" } };

	// 町の人(talkId ごと、物語の段階ごと)
	const char* kVillagerLines[7][4] =
	{
		{
			"剣士さん、門の前で倒れてたんだよ。……もう、だいじょうぶ？",
			"外にはね、黒いもやをまとった兵士がいるんだって。こわいね。",
			"噴水の水がね、ちょっとだけきれいになったの！剣士さんのおかげ？",
			"ぜったい、帰ってきてね。約束だよ。",
		},
		{
			"王国が崩れた夜のことは、今も夢に見る。空が黒く裂けたんじゃ。",
			"採掘場の坑夫たちは、ルインの瘴気で石の兵に変わってしもうた。",
			"古代遺跡の神殿には、王家が封じた何かが眠っておると聞く。",
			"封印の間……昔の騎士団が守っておった場所じゃ。黒鉄の騎士、か。",
		},
		{
			"あなたが運ばれてきた時、剣だけは離さなかったのよ。",
			"道具屋のミナの薬はよく効くわ。出かける前に寄っていきなさい。",
			"ガルドさん、久しぶりに炉に火を入れたって張り切ってたわ。",
			"町の灯りが、少しずつ戻ってきた。……あなたのおかげね。",
		},
		{
			"ここは交易都市リーベルト。……と言っても、今は門を閉めてる日の方が多いがな。",
			"最後の町から来たのか。あの草原を抜けてくるとは、腕は確かだな。",
			"鍛冶のドルガンに剣を見せてみろ。あいつに鍛えられた剣は、刃こぼれ一つしない。",
			"封印の間へ行くなら、武器商と防具商に寄っていけ。王都の名品が並んでいる。",
		},
		{
			"いらっしゃい、旅の人。この街には何でもあるよ。……お金さえあればね。",
			"宿のマーサさんのところで休むといい。疲れも記録も、ちゃんと残しておかないと。",
			"神殿の核を取り戻したって？ 噂はもう街じゅうに広まってるよ。",
			"聖剣アストレア……王家の剣が売りに出るなんて、それだけ世の中が危ないってことさ。",
		},
		{
			"リーベルトの林檎は甘いよ！ 川の水がいいからね。ひとつどうだい？",
			"市場は朝から晩まで大にぎわい。人込みではスリに気をつけな。",
			"神殿の噂のおかげで旅人がどっと増えてね。商売繁盛さ！",
			"王都からの荷が、また届くようになった。あんたのおかげかねえ。",
		},
		{
			"～古き剣は眠り、黒き霧は満ちる～……おっと、聞いていたのかい？",
			"坂の上の見晴らし台から見る夕日は、この街いちばんの景色さ。",
			"石の兵の話を歌にしたんだ。今夜、宿で披露するよ。",
			"最後の歌はまだ書けない。……結末は、君が決めるんだろう？",
		},
	};
	// 少年ティムの頼みごと(光る石さがし)
	const int kStoneFirst = 27;     // 光る石の番号(loot.cpp) 27..31
	const int kStoneCount = 5;
	const int kKidRewardFlag = 40;  // お礼をもらった印(Progress の looted を使う)
	const char* kStoneHints[kStoneCount] =
	{
		"西門の近くの、職人の家の裏",
		"川べりの、木の橋のそば",
		"坂の上の見晴らし台のすみっこ",
		"市場の東の端の、木箱の陰",
		"川の向こうの、東の畑",
	};
	int CountStones()
	{
		int c = 0;
		for (int i = 0; i < kStoneCount; i++) if (Progress::IsLooted(kStoneFirst + i)) c++;
		return c;
	}
	const TownUI::Line kKidAsk[] =
	{
		{ "少年 ティム", "ねえねえ、剣士さん！ ぼくの宝物の『光る石』、街じゅうに落としちゃったんだ……" },
		{ "少年 ティム", "全部で5つ。キラキラ光ってるから、近くに行けばきっと分かるよ。" },
		{ "少年 ティム", "高いところとか、川のそばとか、家の裏とか……見つけてくれたら、お礼するから！" },
	};
	const TownUI::Line kKidDone[] =
	{
		{ "少年 ティム", "わあっ、5つ全部！？ 剣士さん、すごいや！" },
		{ "少年 ティム", "これ、お礼！ ぼくがためたおこづかい。……大事に使ってね！" },
		{ "少年 ティム", "あとね、これも。石を探してたら川の底で見つけたんだ。冷たく光る、なにかの……かけら？" },
	};
	const TownUI::Line kKidThanks[] = { { "少年 ティム", "光る石、ぜんぶ窓のところに並べたんだ。夜になると、星みたいに光るんだよ！" } };
	const TownUI::Line kTownInnLines[] =
	{
		{ "宿屋の主人 トマス", "よう、剣士さん。ひどい顔だ。少し横になっていきな。" },
		{ "宿屋の主人 トマス", "旅の記録はつけておく。次に目を覚ましたら、ここから歩き出せばいい。" },
	};
	const TownUI::Line kInnLines[] =
	{
		{ "宿の女将 マーサ", "いらっしゃい。長旅だったでしょう。ゆっくり休んでいきなさいな。" },
		{ "宿の女将 マーサ", "あなたの旅のことは、ちゃんと帳面に記しておくからね。" },
	};

	const char* kWeaponGreeting = "いらっしゃい。剣を見ていくかい。";
	const char* kItemGreeting = "いらっしゃいませ。外に出るなら、薬は多めにね。";
	const char* kArmorGreeting = "鎧を見ていくか。守りを固めるのも腕のうちだ。";
	// ---- デバッグ: F9 で「全部無料・入荷待ちなし」を切り替える(確認が終わったら 0 にすれば F9 が効かなくなる) ----
#define DREADBLADE_DEBUG_FREE_SHOP 1
	bool s_DebugFree = false;
	int ShopPrice(int price) { return s_DebugFree ? 0 : price; }

	const char* kSkillGreeting = "技を求めるか。授けるのは型だけだ。使いこなすのはお前の腕だぞ。";

	const char* kSmithGreeting = "鍛えてほしい剣を出しな。いい鉄は、叩くほど強くなる。";
	const char* kMaterialGreeting = "おや、旅の剣士さん。珍しい石や牙、買うのも売るのもこのゼノにおまかせを。";
	const char* kQuestGreeting = "ようこそ、リーベルトの依頼所へ。腕の立つ人は大歓迎よ。";
	const char* kQuestGreetingReport = "おかえりなさい！ 報告できる依頼があるみたいね。";
	const char* kQuestKeeper = "受付 リナ";
	char s_ShopMessageBuf[128] = {};

	// 店ごとの言葉(0=武器屋 1=道具屋 2=防具屋 3=剣術師範 4=鍛冶屋)。交易都市では店主が違う
	const char* ShopTitle(int type)
	{
		if (type == 5) return "珍品商";
		if (type == 1 && TownMap::GetCity() == 1) return "薬屋";
		return type == 0 ? "武器屋" : type == 2 ? "防具屋" : type == 3 ? "剣術師範" : type == 4 ? "鍛冶屋" : "道具屋";
	}
	const char* ShopKeeper(int type)
	{
		if (type == 5) return "ゼノ";
		if (TownMap::GetCity() == 1)
			return type == 0 ? "ロルフ" : type == 2 ? "イルザ" : type == 4 ? "ドルガン" : type == 3 ? "ヴァルド" : "ノア";
		return type == 0 ? "ガルド" : type == 2 ? "ブレン" : type == 3 ? "ヴァルド" : "ミナ";
	}

	// ---- 画面の配置 ----
	const float kShopLeftX = 140.0f;
	const float kShopTopY = 170.0f;
	const float kShopLeftW = 760.0f;
	const float kShopH = 700.0f;
	const float kShopRightX = 940.0f;
	const float kShopRightW = 840.0f;
	const float kRowY0 = 320.0f;
	const float kRowH = 78.0f;

	float Smooth(float t) { t = Saturate(t); return t * t * (3.0f - 2.0f * t); }

	// Shift_JIS の1文字目か(1文字ずつ表示する時、2バイト文字を途中で切らないように)
	bool IsLead(unsigned char c) { return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC); }

	int CountChars(const char* s)
	{
		int n = 0;
		for (const unsigned char* p = (const unsigned char*)s; *p; n++) p += (IsLead(*p) && p[1]) ? 2 : 1;
		return n;
	}

	void CopyChars(char* dst, size_t dstSize, const char* src, int chars)
	{
		size_t i = 0;
		const unsigned char* p = (const unsigned char*)src;
		while (*p && chars > 0)
		{
			size_t len = (IsLead(*p) && p[1]) ? 2 : 1;
			if (i + len >= dstSize) break;
			for (size_t k = 0; k < len; k++) dst[i++] = (char)p[k];
			p += len;
			chars--;
		}
		dst[i] = '\0';
	}

	// 行の頭に来てはいけない文字(句読点・閉じかっこ)
	bool NoLineHead(const unsigned char* p)
	{
		static const char* const kChars[] = { "。", "、", "」", "』", "）", "！", "？", "…", "ー", "っ", "ゃ", "ゅ", "ょ" };
		for (const char* k : kChars)
		{
			if (strncmp((const char*)p, k, strlen(k)) == 0) return true;
		}
		return false;
	}

	// 会話の文を枠の幅で折り返す。starts[i] = i行目が始まる文字の番号(バイトではなく文字数)。行数を返す
	int WrapChars(const char* text, float size, float maxWidth, int starts[], int maxLines)
	{
		int lines = 0;
		starts[lines++] = 0;
		char buf[256];
		size_t len = 0;
		int index = 0;
		const unsigned char* p = (const unsigned char*)text;
		while (*p)
		{
			size_t n = (IsLead(*p) && p[1]) ? 2 : 1;
			if (len + n >= sizeof(buf)) break;
			memcpy(buf + len, p, n);
			buf[len + n] = '\0';
			// はみ出したら、この文字から次の行(句読点は前の行にぶら下げる)
			if (len > 0 && Hud::MeasureText(buf, size, 2) > maxWidth && !NoLineHead(p))
			{
				if (lines >= maxLines) break;
				starts[lines++] = index;
				memcpy(buf, p, n);
				len = n;
				buf[len] = '\0';
			}
			else
			{
				len += n;
			}
			p += n;
			index++;
		}
		return lines;
	}

	// 「。」の後ろで文を分ける(説明文を2行に折り返す)
	int SplitSentences(const char* src, char out[][128], int maxLines)
	{
		int line = 0;
		size_t i = 0;
		out[0][0] = '\0';
		const unsigned char* p = (const unsigned char*)src;
		while (*p && line < maxLines)
		{
			size_t len = (IsLead(*p) && p[1]) ? 2 : 1;
			if (i + len < 127)
			{
				for (size_t k = 0; k < len; k++) out[line][i++] = (char)p[k];
				out[line][i] = '\0';
			}
			bool period = (len == 2 && p[0] == 0x81 && p[1] == 0x42); // 「。」
			p += len;
			if (period && *p && line + 1 < maxLines)
			{
				line++;
				i = 0;
				out[line][0] = '\0';
			}
		}
		return line + 1;
	}

	void Panel(float x, float y, float w, float h, float a)
	{
		Hud::DrawFilledRect(x, y, w, h, 0.03f, 0.03f, 0.04f, 0.82f * a);
		Hud::DrawLine(x, y, x + w, y, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f * a);
		Hud::DrawLine(x, y + h, x + w, y + h, 2.0f, 0.55f, 0.42f, 0.26f, 0.9f * a);
		Hud::DrawLine(x, y, x, y + h, 1.0f, 0.35f, 0.28f, 0.20f, 0.6f * a);
		Hud::DrawLine(x + w, y, x + w, y + h, 1.0f, 0.35f, 0.28f, 0.20f, 0.6f * a);
	}

	void PlaySoundOk() { BattleSound::PlayGlobal(BattleSe::Guard, 2.0f, 0.35f); }
	void PlaySoundNg() { BattleSound::PlayGlobal(BattleSe::Guard, 0.6f, 0.35f); }
}

// ===========================================================================
void TownUI::SetArrivalMessage(const char* text)
{
	if (!text) { s_Arrival[0] = '\0'; return; }
	sprintf_s(s_Arrival, "%s", text);
}

void TownUI::PushItemNotice(const char* text)
{
	// 古いものを下へずらして、一番上に足す
	for (int i = 4; i > 0; i--) s_ItemNotices[i] = s_ItemNotices[i - 1];
	sprintf_s(s_ItemNotices[0].text, "%s", text);
	s_ItemNotices[0].timer = 3.2f;
}

void TownUI::ShowAreaTitle(const char* title, const char* sub)
{
	sprintf_s(s_AreaTitle, "%s", title ? title : "");
	sprintf_s(s_AreaSub, "%s", sub ? sub : "");
	s_AreaTimer = 3.2f;
}

void TownUI::Uninit()
{
	// 町・森・家の中から離れる: この後の記録(ボス戦中など)では場所を上書きしない
	World::SetHere(-1);
}

void TownUI::Init()
{
	m_Layer = 10;
	m_Mode = Mode::Free;
	m_Time = 0.0f;
	m_ModeTime = 0.0f;
	m_NoticeTimer = 0.0f;
	m_DeadTimer = 0.0f;
	m_InteractFocus = -1;
	m_ExitFocus = -1;
	for (ItemNotice& n : s_ItemNotices) n.timer = 0.0f;
	PauseMenu::SetBlocked(false);
	// 場所に来るたびに: 素材の採れる場所が元に戻る / 森の駆け抜けはやり直せる
	Loot::ResetGathered();
	Quest::ResetRun();
	DayNight::BeginScene(World::GetHere());   // 昼と夜: このシーンの光の色を覚えて、今の時刻の色にする

	// 初めて町に来た時: ナレーション(町の中だけ)
	if (Map() && Progress::GetStory() == Progress::Prologue && !Progress::IsMayorHeard(Progress::Prologue))
	{
		Subtitle::Show("王国は、正体不明の力「ルイン」に呑まれた。", 3.2f);
	}
	else if (s_Arrival[0] != '\0')
	{
		ShowNotice(s_Arrival, 3.5f);
		s_Arrival[0] = '\0';
	}

	// 町・草原・森・家の中に入るたびに、選んだスロットへ自動で記録する
	if (SaveSystem::GetSlot() >= 0)
	{
		if (SaveSystem::Save()) PushItemNotice("記録しました");
		else PushItemNotice("記録に失敗しました");
	}
}

TownMap* TownUI::Map() const
{
	return Manager::GetGameObject<TownMap>();
}

void TownUI::ShowNotice(const char* text, float duration)
{
	sprintf_s(m_Notice, "%s", text);
	m_NoticeTimer = duration;
}

bool TownUI::ConfirmPressed() const
{
	return Input::GetKeyTrigger('E') || Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_SPACE);
}

void TownUI::SetMode(Mode mode)
{
	if (m_Mode != Mode::Free && mode == Mode::Free) m_EscCooldown = 0.15f;
	m_Mode = mode;
	m_ModeTime = 0.0f;

	Player* player = Manager::GetGameObject<Player>();
	if (player) player->SetInputEnabled(mode == Mode::Free);
	// 会話・店の間はマウスカーソルを出す(カメラは回さない)
	Input::SetMouseCaptureEnabled(mode == Mode::Free);
	PauseMenu::SetBlocked(mode != Mode::Free || m_EscCooldown > 0.0f);
	m_LastMouseX = Input::GetMouseX();
	m_LastMouseY = Input::GetMouseY();
}

// ---------------------------------------------------------------------------
void TownUI::Update()
{
	const float dt = 1.0f / 60.0f;
	m_Time += dt;
	m_ModeTime += dt;
	if (m_NoticeTimer > 0.0f) m_NoticeTimer -= dt;
	if (m_EscCooldown > 0.0f)
	{
		m_EscCooldown -= dt;
		PauseMenu::SetBlocked(m_EscCooldown > 0.0f || m_Mode != Mode::Free);
	}
	Subtitle::Update(dt);
	Progress::UpdateTimers(dt);
	Progress::AddPlayTime(dt);
#if DREADBLADE_DEBUG_FREE_SHOP
	if (Input::GetKeyTrigger(VK_F10) && m_Mode == Mode::Free)
	{
		// デバッグ: ステージを選んでボス戦へ
		m_DebugSel = GameFlow::GetStage();
		SetMode(Mode::DebugStage);
	}
	if (Input::GetKeyTrigger(VK_F9))
	{
		s_DebugFree = !s_DebugFree;
		ShowNotice(s_DebugFree ? "デバッグ: 店の品物がすべて無料(入荷待ちなし)" : "デバッグ: 無料購入を解除した", 2.2f);
	}
#endif
	for (ItemNotice& n : s_ItemNotices) if (n.timer > 0.0f) n.timer -= dt;
	if (s_AreaTimer > 0.0f) s_AreaTimer -= dt;

	// 町の外で力尽きたら、町へ運ばれる(持ち物はそのまま)
	Player* deadCheck = Manager::GetGameObject<Player>();
	if (deadCheck && deadCheck->IsDead())
	{
		m_DeadTimer += dt;
		if (m_DeadTimer >= 2.8f && !Manager::IsChangingScene())
		{
			SetArrivalMessage("力尽きて倒れていたところを、町の人に運ばれた");
			World::Go(World::TownPlace, 0);
		}
		return;
	}

	// プロローグのナレーションの続き
	if (Map() && Progress::GetStory() == Progress::Prologue && !Progress::IsMayorHeard(Progress::Prologue))
	{
		static const char* kNarration[] =
		{
			"王国は、正体不明の力「ルイン」に呑まれた。",
			"逃げ延びた人々が身を寄せたのは、この最後の町だけ。",
			"あなたは、町の門の前で倒れていたところを助けられた。",
		};
		int step = (int)(m_Time / 3.4f);
		static int s_LastStep = -1;
		if (m_Time < 0.05f) s_LastStep = 0;
		if (step != s_LastStep && step < 3)
		{
			s_LastStep = step;
			Subtitle::Show(kNarration[step], 3.2f);
		}
	}

	DayNight::Update(dt, World::GetHere());
	{
		Player* p = Manager::GetGameObject<Player>();
		if (p) WorldMap::Update(World::GetHere(), p->GetPosition());
	}
	if (Manager::IsChangingScene()) return;
	UpdateRunQuest();
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	PauseMenu* pause = Manager::GetGameObject<PauseMenu>();
	if ((settings && settings->IsOpen()) || (pause && pause->IsOpen())) return;

	switch (m_Mode)
	{
	case Mode::Free:   UpdateFree(); if (m_Mode == Mode::Free) FindInteraction(); break;
	case Mode::Talk:   UpdateTalk(); break;
	case Mode::Shop:   UpdateShop(); break;
	case Mode::Depart: UpdateDepart(); break;
	case Mode::DebugStage: UpdateDebugStage(); break;
	case Mode::Quest:  UpdateQuest(); break;
	case Mode::Inventory: UpdateInventory(); break;
	case Mode::Map:
		// 全体の地図: M・Esc で閉じる
		if (m_ModeTime > 0.1f && (Input::GetKeyTrigger('M') || Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK)))
		{
			MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
			if (menuSound) menuSound->PlayMove();
			SetMode(Mode::Free);
		}
		break;
	}
	// I: 持ち物 / 1～9: 武器をすぐ持ち替える
	if (m_Mode == Mode::Free && Input::GetKeyTrigger('I'))
	{
		MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
		if (menuSound) menuSound->PlayConfirm();
		m_InvSel = 0;
		BuildInventoryRows();
		SetMode(Mode::Inventory);
		return;
	}
	if (m_Mode == Mode::Free) UpdateHotbar();
	// M: 全体の地図を開く(地図のある場所だけ)
	if (m_Mode == Mode::Free && Input::GetKeyTrigger('M') && WorldMap::HasMap(World::GetHere()))
	{
		MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
		if (menuSound) menuSound->PlayConfirm();
		SetMode(Mode::Map);
	}
}

void TownUI::UpdateFree()
{
	TownMap* map = Map();
	Player* player = Manager::GetGameObject<Player>();
	m_Focus = -1;
	if (!map || !player) return;
	if (!player->IsTownMode()) return; // 町の外では町の人に話しかけない

	// 一番近い「話しかけられる人」
	Vector3 p = player->GetPosition();
	float best = 1e9f;
	std::vector<TownMap::Npc>& npcs = map->GetNpcs();
	for (int i = 0; i < (int)npcs.size(); i++)
	{
		float dx = npcs[i].talkPoint.x - p.x;
		float dz = npcs[i].talkPoint.z - p.z;
		float d = sqrtf(dx * dx + dz * dz);
		if (d < npcs[i].talkRadius && d < best)
		{
			best = d;
			m_Focus = i;
		}
	}

	if (m_Focus >= 0 && (Input::GetKeyTrigger('E') || Input::GetKeyTrigger(VK_RETURN)))
	{
		StartTalk(npcs[m_Focus]);
	}
}

void TownUI::FindInteraction()
{
	// 話せる人がいなければ、近くの「調べられる物」か「出入口」
	m_InteractFocus = -1;
	m_ExitFocus = -1;
	const PropLayout* layout = FieldMap::GetActiveLayout();
	Player* player = Manager::GetGameObject<Player>();
	if (!layout || !player || m_Focus >= 0) return;
	Vector3 p = player->GetPosition();

	float best = 1e9f;
	const std::vector<PropLayout::Interact>& items = layout->GetInteracts();
	for (int i = 0; i < (int)items.size(); i++)
	{
		const Loot::Entry* e = Loot::Find(items[i].id);
		if (!e || !Loot::Prompt(*e, Progress::IsLooted(e->id))) continue;
		float dx = items[i].position.x - p.x, dz = items[i].position.z - p.z;
		float d = sqrtf(dx * dx + dz * dz);
		if (d < items[i].radius && d < best) { best = d; m_InteractFocus = i; }
	}
	const std::vector<PropLayout::Exit>& exits = layout->GetExits();
	for (int i = 0; i < (int)exits.size(); i++)
	{
		if (exits[i].place == World::RiftPlace && !Progress::HasVoidKey()) continue;   // 狭間の扉は虚ろの鍵が無いと開かない
		if (exits[i].place == World::CavePlace && !Progress::IsLooted(52)) continue;   // 隠し洞窟は岩戸が開くまで入れない
		float dx = exits[i].x - p.x, dz = exits[i].z - p.z;
		float d = sqrtf(dx * dx + dz * dz);
		if (d < exits[i].radius && d < best) { best = d; m_ExitFocus = i; m_InteractFocus = -1; }
	}

	if (!(Input::GetKeyTrigger('E') || Input::GetKeyTrigger(VK_RETURN))) return;
	if (m_ExitFocus >= 0)
	{
		const PropLayout::Exit& e = exits[m_ExitFocus];
		MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
		if (menuSound) menuSound->PlayConfirm();
		if (e.place == World::SealGate)
		{
			// 封印の門: 次のボスステージへ(確認を出す)。行ける時期でなければ一言だけ
			int story = Progress::GetStory();
			if (story >= Progress::Ending) BeginLines(kSealClosed, 1, After::None);
			else if (story == Progress::Prologue) BeginLines(kSealWait, 1, After::None);
			else if (!Progress::CanDepart()) BeginLines(kSealReport, 1, After::None);
			else if (AnyGoblinFighting())
			{
				// 戦っている最中は門をくぐれない(確認の窓の間に殴られないように)
				ShowNotice("敵に狙われている。先に追い払おう", 2.0f);
				PlaySoundNg();
			}
			else
			{
				m_DepartSel = 0;
				m_DepartFromGate = true;
				m_DepartSecret = false;
				SetMode(Mode::Depart);
			}
			return;
		}
		World::Go(e.place, e.spawn);
	}
	else if (m_InteractFocus >= 0)
	{
		Interact(m_InteractFocus);
	}
}

bool TownUI::AnyGoblinFighting()
{
	std::vector<Goblin*> goblins = Manager::GetGameObjects<Goblin>();
	for (Goblin* g : goblins)
	{
		if (g && g->IsFighting()) return true;
	}
	return false;
}

void TownUI::Interact(int index)
{
	const PropLayout* layout = FieldMap::GetActiveLayout();
	if (!layout || index < 0 || index >= (int)layout->GetInteracts().size()) return;
	const Loot::Entry* e = Loot::Find(layout->GetInteracts()[index].id);
	if (!e) return;
	if (InteractGather(index)) return;
	if (InteractGimmick(e->id)) return;
	if (InteractSecret(e->id)) return;

	// 読む・見る: 会話の窓で文章を出す(何度でも)
	if (e->kind == Loot::Kind::Read || e->kind == Loot::Kind::Look)
	{
		static std::vector<Line> lines;
		lines.clear();
		for (int i = 0; e->lines && e->lines[i]; i++) lines.push_back({ e->name, e->lines[i] });
		if (!lines.empty()) BeginLines(lines.data(), (int)lines.size(), After::None);
		MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
		if (menuSound) menuSound->PlayConfirm();
		return;
	}

	// 宝箱・棚: 中身は一度だけ
	if (Progress::IsLooted(e->id))
	{
		ShowNotice("もう何もない", 1.2f);
		PlaySoundNg();
		return;
	}
	Progress::MarkLooted(e->id);
	if (e->id >= kStoneFirst && e->id < kStoneFirst + kStoneCount)
	{
		// 光る石: 何個目か
		char sb[64];
		int c = CountStones();
		sprintf_s(sb, c >= kStoneCount ? "光る石を拾った (%d/%d) ティムに届けよう" : "光る石を拾った (%d/%d)", c, kStoneCount);
		ShowNotice(sb, 2.4f);
		PlaySoundOk();
		return;
	}
	if (e->kind == Loot::Kind::Chest)
	{
		FieldMap::OpenChest(e->id);
		BattleSound::PlayGlobal(BattleSe::Impact, 1.8f, 0.4f);
	}

	char buf[64];
	bool any = false;
	if (e->runes > 0)
	{
		Progress::AddRunes(e->runes);
		sprintf_s(buf, "ルーン +%d", e->runes);
		PushItemNotice(buf);
		any = true;
	}
	struct { int item; int count; } gifts[2] = { { Progress::Potion, e->potions }, { Progress::HiPotion, e->hiPotions } };
	for (const auto& g : gifts)
	{
		if (g.count <= 0) continue;
		int room = Progress::kMaxItems - Progress::GetItemCount(g.item);
		int add = (g.count < room) ? g.count : room;
		if (add > 0) Progress::AddItem(g.item, add);
		sprintf_s(buf, "%s ×%d%s", Progress::GetItemInfo(g.item).name, g.count, (add < g.count) ? "(持ちきれない)" : "");
		PushItemNotice(buf);
		any = true;
	}
	if (e->kind == Loot::Kind::Chest) ShowNotice("宝箱を開けた", 1.6f);
	else
	{
		sprintf_s(buf, any ? "%sを調べた" : "%sには何もなかった", e->name);
		ShowNotice(buf, 1.6f);
	}
	if (any) PlaySoundOk();
}

void TownUI::StartTalk(const TownMap::Npc& npc)
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (menuSound) menuSound->PlayConfirm();

	int story = Progress::GetStory();
	switch (npc.role)
	{
	case TownMap::Role::Mayor:
		if (story == Progress::Prologue) BeginLines(kMayorPrologue, 7, After::MayorPrologue);
		else if (story == Progress::ToStage1) BeginLines(kMayorStage1, 2, After::None);
		else if (story == Progress::ToStage2)
		{
			if (!Progress::IsMayorHeard(story)) BeginLines(kMayorReport2, 3, After::MayorReport);
			else BeginLines(kMayorStage2, 1, After::None);
		}
		else if (story == Progress::ToFinal)
		{
			if (!Progress::IsMayorHeard(story)) BeginLines(kMayorReport3, 4, After::MayorReport);
			else BeginLines(kMayorFinal, 1, After::None);
		}
		else BeginLines(kMayorFinal, 1, After::None);
		break;
	case TownMap::Role::WeaponShop:
		OpenShop(0);
		break;
	case TownMap::Role::ItemShop:
		OpenShop(1);
		break;
	case TownMap::Role::ArmorShop:
		OpenShop(2);
		break;
	case TownMap::Role::SkillMaster:
		OpenShop(3);
		break;
	case TownMap::Role::Blacksmith:
		OpenShop(4);
		break;
	case TownMap::Role::MaterialShop:
		OpenShop(5);
		break;
	case TownMap::Role::QuestBoard:
		OpenQuestBoard();
		break;
	case TownMap::Role::Inn:
		BeginLines(TownMap::GetCity() == 1 ? kInnLines : kTownInnLines, 2, After::InnRest);
		break;
	case TownMap::Role::Guard:
		if (story >= Progress::Ending) BeginLines(kGuardEnd, 1, After::None);
		else if (story == Progress::Prologue) BeginLines(kGuardWait, 1, After::None);
		else if (!Progress::CanDepart()) BeginLines(kGuardReport, 1, After::None);
		else BeginLines(kGuardDepart, 3, After::None);   // 門番は道案内だけ(ここからボス戦へは行かない)
		break;
	case TownMap::Role::Villager:
	{
		static Line line;
		int id = (npc.talkId >= 0 && npc.talkId < 7) ? npc.talkId : 0;
		int stage = story;
		if (stage > 3) stage = 3;
		line.speaker = npc.name;
		line.text = kVillagerLines[id][stage];
		BeginLines(&line, 1, After::None);
		break;
	}
	case TownMap::Role::QuestKid:
	{
		int found = CountStones();
		if (Progress::IsLooted(kKidRewardFlag)) BeginLines(kKidThanks, 1, After::None);
		else if (found >= kStoneCount) BeginLines(kKidDone, 3, After::KidReward);
		else if (found == 0) BeginLines(kKidAsk, 3, After::None);
		else
		{
			// 見つかっていない石のうち、最初の1つの場所をそれとなく教える
			static char text[192];
			static Line line;
			int hint = 0;
			for (int i = 0; i < kStoneCount; i++) if (!Progress::IsLooted(kStoneFirst + i)) { hint = i; break; }
			sprintf_s(text, "あと%d個！ そういえば……%sでも遊んだ気がする。", kStoneCount - found, kStoneHints[hint]);
			line.speaker = npc.name;
			line.text = text;
			BeginLines(&line, 1, After::None);
		}
		break;
	}
	}
}

void TownUI::BeginLines(const Line* lines, int count, After after)
{
	m_Lines.assign(lines, lines + count);
	m_LineIndex = 0;
	m_TypeTime = 0.0f;
	m_After = after;
	SetMode(Mode::Talk);
}

void TownUI::UpdateTalk()
{
	const float dt = 1.0f / 60.0f;
	m_TypeTime += dt;
	if (m_LineIndex >= (int)m_Lines.size())
	{
		FinishTalk();
		return;
	}
	if (m_ModeTime < 0.1f) return; // 話しかけたキーで1行目を飛ばさない

	const float kCharsPerSec = 32.0f;
	int total = CountChars(m_Lines[m_LineIndex].text);
	bool typing = m_TypeTime * kCharsPerSec < (float)total;

	bool next = ConfirmPressed() || Input::GetMouseLeftTrigger();
	if (Input::GetKeyTrigger(VK_ESCAPE))
	{
		// Esc: 会話を最後まで飛ばす(報酬などの処理は行う)
		m_LineIndex = (int)m_Lines.size();
		FinishTalk();
		return;
	}
	if (!next) return;

	if (typing)
	{
		m_TypeTime = (float)total / kCharsPerSec + 0.01f; // 1回目: 全文を出す
		return;
	}
	m_LineIndex++;
	m_TypeTime = 0.0f;
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (menuSound) menuSound->PlayMove();
	if (m_LineIndex >= (int)m_Lines.size()) FinishTalk();
}

void TownUI::FinishTalk()
{
	After after = m_After;
	m_After = After::None;
	m_Lines.clear();
	SetMode(Mode::Free);

	int story = Progress::GetStory();
	switch (after)
	{
	case After::MayorPrologue:
		// 依頼を受けた: 支度金と回復薬。南の門から出られるようになる
		if (!Progress::IsMayorHeard(Progress::Prologue))
		{
			Progress::MarkMayorHeard(Progress::Prologue);
			Progress::SetStory(Progress::ToStage1);
			Progress::MarkMayorHeard(Progress::ToStage1);
			Progress::AddRunes(50);
			Progress::AddItem(Progress::Potion, 1);
			Subtitle::Clear();
			ShowNotice("支度金 50ルーン と 回復薬 を受け取った", 3.0f);
			PlaySoundOk();
		}
		break;
	case After::InnRest:
		// 宿屋: 休んで、今のスロットへ記録する
		if (SaveSystem::GetSlot() >= 0 && SaveSystem::Save()) ShowNotice("ぐっすり休んだ。旅の記録を残した(次はここから再開)", 2.8f);
		else if (SaveSystem::GetSlot() >= 0) ShowNotice("ぐっすり休んだ。(記録に失敗しました)", 2.6f);
		else ShowNotice("ぐっすり休んだ", 2.0f);
		PlaySoundOk();
		break;
	case After::SecretConfirm:
		// 祭壇の言葉の後: 挑むかどうかの確認(門の確認の窓を使う)
		m_DepartSel = 1;
		m_DepartFromGate = false;
		m_DepartSecret = true;
		SetMode(Mode::Depart);
		break;
	case After::KidReward:
		// 光る石を全部届けた: 300ルーンと回復薬
		if (!Progress::IsLooted(kKidRewardFlag))
		{
			Progress::MarkLooted(kKidRewardFlag);
			Progress::AddRunes(300);
			if (Progress::GetItemCount(Progress::Potion) < Progress::kMaxItems) Progress::AddItem(Progress::Potion, 1);
			PushItemNotice("ルーン +300");
			PushItemNotice("回復薬 ×1");
			char shard[64];
			sprintf_s(shard, "封印の欠片を手に入れた(%d/3)", Progress::GetShardCount());
			PushItemNotice(shard);
			ShowNotice("ティムからお礼をもらった", 2.6f);
			PlaySoundOk();
		}
		break;
	case After::MayorReport:
		Progress::MarkMayorHeard(story);
		if (story == Progress::ToStage2) ShowNotice("武器屋に「大剣」、道具屋に「上級回復薬」が入荷した", 3.2f);
		else ShowNotice("封印の間への道が開いた", 3.0f);
		PlaySoundOk();
		break;
	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// 店
// ---------------------------------------------------------------------------
void TownUI::OpenShop(int type)
{
	m_ShopType = type;
	m_ShopSel = 0;
	m_Confirm = 0;
	m_ConfirmSel = 0;
	m_ShopMessage = (type == 0) ? kWeaponGreeting : (type == 2) ? kArmorGreeting : (type == 3) ? kSkillGreeting : (type == 4) ? kSmithGreeting : (type == 5) ? kMaterialGreeting : kItemGreeting;
	if (TownMap::GetCity() == 1 && type == 0) m_ShopMessage = "ようこそリーベルトへ。王都の名工の品を揃えてるぜ。";
	if (TownMap::GetCity() == 1 && type == 2) m_ShopMessage = "いらっしゃい。命を預ける鎧よ、妥協はしないで。";

	// 並べる品: 武器・防具は街ごとの品ぞろえ(表の shopMask)。鍛冶屋は持っている武器
	int cityBit = (TownMap::GetCity() == 1) ? 2 : 1;
	m_ShopRowN = 0;
	auto push = [&](int index) { if (m_ShopRowN < 16) m_ShopRows[m_ShopRowN++] = index; };
	// 店に並ばない限定品(shopMask 0: 虚空剣・星霜の外套)は、持っていればどの店でも装備を替えられる
	if (type == 0) { for (int i = 0; i < Progress::WeaponCount; i++) { int m = Progress::GetWeaponInfo(i).shopMask; if ((m & cityBit) || (m == 0 && Progress::IsOwned(i))) push(i); } }
	else if (type == 2) { for (int i = 0; i < Progress::ArmorCount; i++) { int m = Progress::GetArmorInfo(i).shopMask; if ((m & cityBit) || (m == 0 && Progress::IsArmorOwned(i))) push(i); } }
	else if (type == 3) { for (int i = 0; i < Progress::SpecialCount; i++) push(i); }
	else if (type == 4) { for (int i = 0; i < Progress::WeaponCount; i++) if (Progress::IsOwned(i)) push(i); }
	else if (type == 5) { for (int i = 0; i < Progress::MaterialCount; i++) push(i); }
	else { for (int i = 0; i < Progress::ItemCount; i++) push(i); }
	SetMode(Mode::Shop);
}

int TownUI::ShopRowCount() const
{
	// 商品 + 「店を出る」
	return m_ShopRowN + 1;
}

bool TownUI::ShopRowLocked(int row) const
{
	if (s_DebugFree) return false;
	// 武器・防具は物語の段階で入荷する(表の unlockStory)。上級回復薬は採掘場の核を取り戻してから
	if (m_ShopType == 4 || m_ShopType == 5) return false;
	if (IsGearShop())
	{
		Gear g = GetGear(row);
		return !g.owned && Progress::GetStory() < g.unlockStory;
	}
	return row == Progress::HiPotion && Progress::GetStory() < Progress::ToStage2;
}

TownUI::Gear TownUI::GetGear(int row) const
{
	Gear g{};
	int index = RowItem(row);
	if (m_ShopType == 4)
	{
		// 鍛冶屋: 「黒鉄の大剣 +2」のように今の段階を名前に付ける。値段は次の段階へ鍛える値段(最大なら 0)
		static char s_Names[16][48];
		static int s_Next = 0;
		char* name = s_Names[s_Next];
		s_Next = (s_Next + 1) % 16;
		const Progress::WeaponInfo& w = Progress::GetWeaponInfo(index);
		int lv = Progress::GetWeaponLevel(index);
		if (lv > 0) sprintf_s(name, 48, "%s +%d", w.name, lv);
		else strcpy_s(name, 48, w.name);
		g = { name, "鍛えるごとに威力が8%上がる(最大 +3)。ルーンのほかに鉄鉱石などの素材が要る。鍛えた分は装備を替えても残る。", ShopPrice(Progress::GetEnhanceCost(index)),
			Progress::Prologue, false, Progress::GetEquipped() == index };
	}
	else if (m_ShopType == 3)
	{
		const Progress::SpecialInfo& sp = Progress::GetSpecialInfo(index);
		g = { sp.name, sp.desc, ShopPrice(sp.price), sp.unlockStory, Progress::IsSpecialOwned(index), Progress::GetSelectedSpecial() == index };
	}
	else if (m_ShopType == 2)
	{
		const Progress::ArmorInfo& a = Progress::GetArmorInfo(index);
		g = { a.name, a.desc, ShopPrice(a.price), a.unlockStory, Progress::IsArmorOwned(index), Progress::GetArmorEquipped() == index };
	}
	else
	{
		const Progress::WeaponInfo& w = Progress::GetWeaponInfo(index);
		g = { w.name, w.desc, ShopPrice(w.price), w.unlockStory, Progress::IsOwned(index), Progress::GetEquipped() == index };
	}
	return g;
}

void TownUI::GiveGear(int row)
{
	int index = RowItem(row);
	if (m_ShopType == 4) Progress::EnhanceWeapon(index);
	else if (m_ShopType == 3) Progress::GiveSpecial(index);
	else if (m_ShopType == 2) Progress::GiveArmor(index);
	else Progress::GiveWeapon(index);
}

void TownUI::EquipGear(int row)
{
	int index = RowItem(row);
	if (m_ShopType == 3) Progress::SelectSpecial(index);
	else if (m_ShopType == 2) Progress::EquipArmor(index);
	else Progress::Equip(index);
}

void TownUI::ShopSelect()
{
	int exitRow = ShopRowCount() - 1;
	if (m_ShopSel == exitRow)
	{
		SetMode(Mode::Free);
		return;
	}
	if (ShopRowLocked(m_ShopSel))
	{
		m_ShopMessage = (m_ShopType == 0) ? "そいつはまだ打てていない。もう少し待ってくれ。"
			: (m_ShopType == 2) ? "その鎧はまだ仕立て中だ。もう少し待ってくれ。"
			: (m_ShopType == 3) ? "その技は、まだお前には早い。核を取り戻してから来い。" : "ごめんなさい、まだ材料が手に入らないの。";
		PlaySoundNg();
		return;
	}

	if (m_ShopType == 4)
	{
		Gear info = GetGear(m_ShopSel);
		if (Progress::GetEnhanceCost(RowItem(m_ShopSel)) <= 0)
		{
			m_ShopMessage = "これ以上は鍛えられん。そいつはもう完成している。";
			PlaySoundNg();
			return;
		}
		if (Progress::GetRunes() < info.price)
		{
			m_ShopMessage = "ルーンが足りないな。鉄も炭もただじゃない。";
			PlaySoundNg();
			return;
		}
		if (!s_DebugFree && !Progress::HasEnhanceMaterials(RowItem(m_ShopSel)))
		{
			// 足りない素材を言う(最初の1つ)
			Progress::EnhanceNeed need = Progress::GetEnhanceNeed(RowItem(m_ShopSel));
			for (int i = 0; i < Progress::MaterialCount; i++)
			{
				int lack = need.need[i] - Progress::GetMaterial(i);
				if (lack <= 0) continue;
				sprintf_s(s_ShopMessageBuf, "素材が足りん。%sがあと %d 要る。", Progress::GetMaterialInfo(i).name, lack);
				break;
			}
			m_ShopMessage = s_ShopMessageBuf;
			PlaySoundNg();
			return;
		}
		m_Confirm = 1;
		m_ConfirmSel = 0;
		return;
	}
	if (IsGearShop())
	{
		Gear info = GetGear(m_ShopSel);
		if (info.owned)
		{
			if (info.equipped)
			{
				m_ShopMessage = (m_ShopType == 2) ? "それは今、着ているやつだな。" : (m_ShopType == 3) ? "その技は、もう身についている。" : "それは今、腰に下げてるやつだな。";
				PlaySoundNg();
			}
			else
			{
				m_Confirm = 2;
				m_ConfirmSel = 0;
			}
			return;
		}
		if (Progress::GetRunes() < info.price)
		{
			m_ShopMessage = "ルーンが足りないな。外で稼いでから来な。";
			PlaySoundNg();
			return;
		}
		m_Confirm = 1;
		m_ConfirmSel = 0;
	}
	else if (IsMaterialShop())
	{
		int m = RowItem(m_ShopSel);
		if (Progress::GetMaterial(m) >= Progress::kMaxMaterial)
		{
			m_ShopMessage = "それ以上は、かばんに入りませんよ。";
			PlaySoundNg();
			return;
		}
		if (Progress::GetRunes() < ShopPrice(Progress::GetMaterialInfo(m).price))
		{
			m_ShopMessage = "おっと、ルーンが足りないようで。";
			PlaySoundNg();
			return;
		}
		m_Confirm = 1;
		m_ConfirmSel = 0;
	}
	else
	{
		int item = m_ShopSel;
		const Progress::ItemInfo& info = Progress::GetItemInfo(item);
		if (Progress::GetItemCount(item) >= Progress::kMaxItems)
		{
			m_ShopMessage = "それ以上は持てないわ。";
			PlaySoundNg();
			return;
		}
		if (Progress::GetRunes() < ShopPrice(info.price))
		{
			m_ShopMessage = "ルーンが足りないみたい。";
			PlaySoundNg();
			return;
		}
		m_Confirm = 1;
		m_ConfirmSel = 0;
	}
}

void TownUI::UpdateShop()
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (m_ModeTime < 0.1f) return;

	int mx = Input::GetMouseX();
	int my = Input::GetMouseY();
	bool mouseMoved = (abs(mx - m_LastMouseX) > 2 || abs(my - m_LastMouseY) > 2);
	m_LastMouseX = mx;
	m_LastMouseY = my;
	bool click = Input::GetMouseLeftTrigger();

	// ---- 確認(はい/いいえ) ----
	if (m_Confirm != 0)
	{
		const float bx = SCREEN_WIDTH * 0.5f - 360.0f, by = 470.0f;
		for (int i = 0; i < 2; i++)
		{
			float x = bx + 120.0f + i * 300.0f;
			bool over = mx >= x - 20 && mx <= x + 220 && my >= by + 110 && my <= by + 170;
			if (over && (mouseMoved || click) && m_ConfirmSel != i) { m_ConfirmSel = i; if (menuSound) menuSound->PlayMove(); }
		}
		if (Input::GetKeyTrigger('A') || Input::GetKeyTrigger(VK_LEFT) || Input::GetKeyTrigger('D') || Input::GetKeyTrigger(VK_RIGHT)
			|| Input::GetKeyTrigger('W') || Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_UP) || Input::GetKeyTrigger(VK_DOWN))
		{
			m_ConfirmSel = 1 - m_ConfirmSel;
			if (menuSound) menuSound->PlayMove();
		}
		if (Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK))
		{
			m_Confirm = 0;
			return;
		}
		bool clickedButton = false;
		if (click)
		{
			for (int i = 0; i < 2; i++)
			{
				float x = bx + 120.0f + i * 300.0f;
				if (mx >= x - 20 && mx <= x + 220 && my >= by + 110 && my <= by + 170) clickedButton = true;
			}
		}
		if (!(ConfirmPressed() || clickedButton)) return;

		int kind = m_Confirm;
		m_Confirm = 0;
		if (m_ConfirmSel != 0)
		{
			if (kind == 3) m_ShopMessage = "気が向いたら、いつでも持ち替えな。";
			return; // いいえ / あとで
		}
		if (kind == 4)
		{
			// 武器を売る(半値。鍛えた段階は消える)
			int w = RowItem(m_ShopSel);
			if (Progress::CanSellWeapon(w))
			{
				int price = Progress::GetWeaponInfo(w).price / 2;
				Progress::TakeWeapon(w);
				Progress::AddRunes(price);
				sprintf_s(s_ShopMessageBuf, "%d ルーンで引き取った。大事に使われてたな。", price);
				m_ShopMessage = s_ShopMessageBuf;
				PlaySoundOk();
			}
			return;
		}
		if (kind == 5)
		{
			// 素材を1つ売る(半値)
			int m = RowItem(m_ShopSel);
			if (Progress::SpendMaterial(m, 1))
			{
				int price = Progress::GetMaterialInfo(m).price / 2;
				Progress::AddRunes(price);
				sprintf_s(s_ShopMessageBuf, "まいど。%s、%d ルーンで頂きます。", Progress::GetMaterialInfo(m).name, price);
				m_ShopMessage = s_ShopMessageBuf;
				PlaySoundOk();
			}
			return;
		}
		if (IsGearShop())
		{
			int w = m_ShopSel;
			if (kind == 1)
			{
				// 購入: 残高確認 → 減算 → 付与 の順(足りなければ何も起きない)
				bool smithOk = (m_ShopType != 4) || s_DebugFree || Progress::HasEnhanceMaterials(RowItem(w));
				if (m_ShopType == 4 && smithOk && Progress::SpendRunes(GetGear(w).price))
				{
					// 鍛冶屋: 鍛えたらそのまま(装備の確認は出さない)。素材も使う
					if (!s_DebugFree) Progress::SpendEnhanceMaterials(RowItem(w));
					GiveGear(w);
					PlaySoundOk();
					BattleSound::PlayGlobal(BattleSe::Guard, 1.4f, 0.6f);
					sprintf_s(s_ShopMessageBuf, "……できたぞ。%s だ。", GetGear(w).name);
					m_ShopMessage = s_ShopMessageBuf;
				}
				else if (m_ShopType != 4 && Progress::SpendRunes(GetGear(w).price))
				{
					GiveGear(w);
					PlaySoundOk();
					m_ShopMessage = (m_ShopType == 2) ? "まいど！ 体に合わせておいたぞ。" : (m_ShopType == 3) ? "よかろう。型は授けた。" : "まいど！ いい刃だろう。";
					m_Confirm = 3; // そのまま装備するか
					m_ConfirmSel = 0;
				}
				else
				{
					m_ShopMessage = "ルーンが足りないな。";
					PlaySoundNg();
				}
			}
			else
			{
				EquipGear(w);
				PlaySoundOk();
				char buf[96];
				sprintf_s(buf, (m_ShopType == 3) ? "必殺技を %s にした" : "%s を装備した", GetGear(w).name);
				ShowNotice(buf, 1.8f);
				m_ShopMessage = (m_ShopType == 2) ? "よく似合ってる。見違えたな。" : (m_ShopType == 3) ? "R の一振りに、その技を込めろ。" : "よく似合ってる。振り回して壁を壊すなよ。";
			}
		}
		else if (IsMaterialShop())
		{
			int m = RowItem(m_ShopSel);
			if (Progress::SpendRunes(ShopPrice(Progress::GetMaterialInfo(m).price)))
			{
				Progress::AddMaterial(m, 1);
				PlaySoundOk();
				m_ShopMessage = "毎度あり。いい品でしょう？";
			}
			else
			{
				m_ShopMessage = "おっと、ルーンが足りないようで。";
				PlaySoundNg();
			}
		}
		else
		{
			int item = m_ShopSel;
			if (Progress::SpendRunes(ShopPrice(Progress::GetItemInfo(item).price)))
			{
				Progress::AddItem(item, 1);
				PlaySoundOk();
				m_ShopMessage = "ありがとう！ 気をつけてね。";
			}
			else
			{
				m_ShopMessage = "ルーンが足りないみたい。";
				PlaySoundNg();
			}
		}
		return;
	}

	// ---- 一覧 ----
	int count = ShopRowCount();
	for (int i = 0; i < count; i++)
	{
		float y = kRowY0 + kRowH * i;
		bool over = mx >= kShopLeftX && mx <= kShopLeftX + kShopLeftW && my >= y - 8 && my <= y + kRowH - 14;
		if (over && mouseMoved && m_ShopSel != i) { m_ShopSel = i; if (menuSound) menuSound->PlayMove(); }
		if (over && click)
		{
			m_ShopSel = i;
			if (menuSound) menuSound->PlayConfirm();
			ShopSelect();
			return;
		}
	}
	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		m_ShopSel = (m_ShopSel + count - 1) % count;
		if (menuSound) menuSound->PlayMove();
	}
	if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		m_ShopSel = (m_ShopSel + 1) % count;
		if (menuSound) menuSound->PlayMove();
	}
	if (Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger('Q') || Input::GetKeyTrigger(VK_BACK))
	{
		SetMode(Mode::Free);
		return;
	}
	// 武器屋: X で持っている武器を売る(装備中・初期の剣は売れない) / 珍品商: X で素材を1つ売る
	if (Input::GetKeyTrigger('X') && m_ShopSel < ShopRowCount() - 1)
	{
		if (m_ShopType == 0)
		{
			int w = RowItem(m_ShopSel);
			if (Progress::CanSellWeapon(w)) { m_Confirm = 4; m_ConfirmSel = 1; if (menuSound) menuSound->PlayConfirm(); }
			else
			{
				m_ShopMessage = !Progress::IsOwned(w) ? "持ってない物は買い取れねえな。"
					: (w == Progress::GetEquipped()) ? "腰に下げてるやつは売れねえよ。先に持ち替えな。" : "そいつは買い取れねえ。大事にしな。";
				PlaySoundNg();
			}
			return;
		}
		if (m_ShopType == 5)
		{
			int m = RowItem(m_ShopSel);
			if (Progress::GetMaterial(m) > 0) { m_Confirm = 5; m_ConfirmSel = 0; if (menuSound) menuSound->PlayConfirm(); }
			else { m_ShopMessage = "売る物がないようですな。"; PlaySoundNg(); }
			return;
		}
	}
	// 防具屋: T で外見を切り替える(ラスボスを倒すと「黒鉄の最終形態」を選べる。性能は今の防具のまま)
	if (m_ShopType == 2 && Input::GetKeyTrigger('T'))
	{
		if (Progress::IsFinalArmor(Progress::GetArmorEquipped()))
		{
			m_ShopMessage = "その鎧を着ている間は、いつでも黒鉄の最終形態の姿よ。";
			PlaySoundNg();
		}
		else if (!Progress::IsAwakenedOutfitUnlocked())
		{
			m_ShopMessage = "その外見は……最終装備か、王国を救った剣士にしか似合わないわね。";
			PlaySoundNg();
		}
		else
		{
			bool awaken = Progress::GetOutfit() != Progress::OutfitAwakened;
			Progress::SetOutfit(awaken ? Progress::OutfitAwakened : Progress::OutfitArmor);
			m_ShopMessage = awaken ? "黒鉄の最終形態……性能は今の防具のまま、見た目だけ替えておいたわ。" : "いつもの防具の見た目に戻したわ。";
			if (menuSound) menuSound->PlayConfirm();
		}
		return;
	}
	if (ConfirmPressed())
	{
		if (menuSound) menuSound->PlayConfirm();
		ShopSelect();
	}
}

// ---------------------------------------------------------------------------
// 出発の確認
// ---------------------------------------------------------------------------
void TownUI::UpdateDepart()
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (m_ModeTime < 0.1f) return;
	int mx = Input::GetMouseX();
	int my = Input::GetMouseY();
	const float bx = SCREEN_WIDTH * 0.5f - 360.0f, by = 420.0f;
	int hover = -1;
	for (int i = 0; i < 2; i++)
	{
		float x = bx + 120.0f + i * 300.0f;
		if (mx >= x - 20 && mx <= x + 220 && my >= by + 150 && my <= by + 210) hover = i;
	}
	bool mouseMoved = (abs(mx - m_LastMouseX) > 2 || abs(my - m_LastMouseY) > 2);
	m_LastMouseX = mx;
	m_LastMouseY = my;
	if (hover >= 0 && mouseMoved && hover != m_DepartSel) { m_DepartSel = hover; if (menuSound) menuSound->PlayMove(); }

	if (Input::GetKeyTrigger('A') || Input::GetKeyTrigger('D') || Input::GetKeyTrigger(VK_LEFT) || Input::GetKeyTrigger(VK_RIGHT)
		|| Input::GetKeyTrigger('W') || Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_UP) || Input::GetKeyTrigger(VK_DOWN))
	{
		m_DepartSel = 1 - m_DepartSel;
		if (menuSound) menuSound->PlayMove();
	}
	if (Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK))
	{
		SetMode(Mode::Free);
		return;
	}
	bool clicked = Input::GetMouseLeftTrigger() && hover >= 0;
	if (clicked) m_DepartSel = hover;
	if (!(ConfirmPressed() || clicked)) return;

	if (menuSound) menuSound->PlayConfirm();
	if (m_DepartSel == 0 && m_DepartSecret)
	{
		// 古い祭壇: 欠片を捧げて、裏ボス「虚無の剣聖」との戦いへ
		m_DepartSecret = false;
		PauseMenu::SetBlocked(false);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.7f, 0.8f);
		if (!Manager::IsChangingScene())
		{
			Battle::SetSecret(true);
			LoadingScreen::Request("虚無の祭壇", Progress::HasVoidKey() ? "もう一度、剣聖に挑む" : "虚無の剣聖が待つ", LoadingScreen::ThemeVoid);
			Manager::ChangeScene<Battle>(1.0f);
		}
	}
	else if (m_DepartSel == 0)
	{
		// 出発: 戦闘シーンへ(GameFlowの今のステージ)
		PauseMenu::SetBlocked(false);
		BattleSound::PlayGlobal(BattleSe::Impact, 0.8f, 0.6f);
		if (!Manager::IsChangingScene()) LoadingScreen::RequestBattle(false);
		Manager::ChangeScene<Battle>(0.9f);
	}
	else
	{
		SetMode(Mode::Free);
	}
}

// ===========================================================================
// 描画
// ===========================================================================
void TownUI::DrawHud()
{
	// 左上: 現在の目的
	float a = Smooth((m_Time - 0.5f) / 0.8f);
	if (Progress::GetStory() == Progress::Prologue && !Progress::IsMayorHeard(Progress::Prologue)) a *= Smooth((m_Time - 10.0f) / 0.8f);
	if (a > 0.0f)
	{
		// 枠の幅は文の長さに合わせる(右上の持ち物の枠にかからない範囲で)
		float w = Hud::MeasureText(Progress::GetObjective(), 30.0f, 2) + 56.0f;
		if (w < 720.0f) w = 720.0f;
		if (w > 1360.0f) w = 1360.0f;
		Panel(40.0f, 40.0f, w, 96.0f, a);
		Hud::DrawTextColor("目的", 64.0f, 52.0f, 22.0f, 0, 0.85f, 0.55f, 0.30f, a, 2);
		Hud::DrawTextColor(Progress::GetObjective(), 64.0f, 84.0f, 30.0f, 0, 0.95f, 0.92f, 0.86f, a, 2);
	}

	// 右上: ルーン・持ち物・装備
	{
		const float x = SCREEN_WIDTH - 460.0f;
		Panel(x, 40.0f, 420.0f, 186.0f, 1.0f);
		char buf[64];
		// ルーンの結晶の印
		float ix = x + 34.0f, iy = 74.0f;
		float xs[4] = { ix, ix + 11.0f, ix, ix - 11.0f };
		float ys[4] = { iy - 16.0f, iy, iy + 16.0f, iy };
		Hud::DrawFilledPolygon(xs, ys, 4, 0.45f, 0.75f, 1.0f, 1.0f);
		sprintf_s(buf, "%d ルーン", Progress::GetRunes());
		Hud::DrawTextColor(buf, x + 60.0f, 56.0f, 34.0f, 0, 0.92f, 0.95f, 1.0f, 1.0f, 2);
		if (Progress::GetGainTimer() > 0.0f)
		{
			float ga = Saturate(Progress::GetGainTimer() / 0.4f);
			sprintf_s(buf, "+%d", Progress::GetLastGain());
			Hud::DrawTextColor(buf, x + 330.0f, 60.0f - (1.4f - Progress::GetGainTimer()) * 12.0f, 28.0f, 0, 0.55f, 0.85f, 1.0f, ga, 2);
		}
		sprintf_s(buf, "回復薬 %d　上級回復薬 %d", Progress::GetItemCount(Progress::Potion), Progress::GetItemCount(Progress::HiPotion));
		Hud::DrawTextColor(buf, x + 26.0f, 108.0f, 24.0f, 0, 0.85f, 0.82f, 0.78f, 1.0f, 2);
		int lv = Progress::GetWeaponLevel(Progress::GetEquipped());
		char plus[8] = "";
		if (lv > 0) sprintf_s(plus, " +%d", lv);
		sprintf_s(buf, "装備　%s%s　／　%s", Progress::GetEquippedInfo().name, plus, Progress::GetEquippedArmorInfo().name);
		Hud::DrawTextColor(buf, x + 26.0f, 144.0f, 24.0f, 0, 0.85f, 0.82f, 0.78f, 1.0f, 2);
		// 素材(鍛冶と依頼に使う)
		sprintf_s(buf, "鉄 %d　牙 %d　樹皮 %d　星屑 %d", Progress::GetMaterial(Progress::MatIron), Progress::GetMaterial(Progress::MatFang),
			Progress::GetMaterial(Progress::MatBark), Progress::GetMaterial(Progress::MatStardust));
		Hud::DrawTextColor(buf, x + 26.0f, 180.0f, 22.0f, 0, 0.78f, 0.74f, 0.66f, 0.95f, 2);
		// 称号(裏ボスを倒すと)
		if (Progress::GetTitle())
		{
			sprintf_s(buf, "称号「%s」", Progress::GetTitle());
			Hud::DrawTextColor(buf, x + 400.0f, 232.0f, 22.0f, 2, 0.75f, 0.85f, 1.0f, 0.9f, 2);
		}
	}

	// 右下: 操作
	if (m_Mode == Mode::Free)
	{
		Player* player = Manager::GetGameObject<Player>();
		bool field = player && !player->IsTownMode();
		const char* help = field ? "WASD 移動　マウス 視点　左クリック 攻撃　右クリック 強攻撃　Shift ガード　Space 回避　F 回復薬　E 調べる　I 持ち物　1～9 武器　M 地図"
			: "WASD 移動　マウス 視点　E 話す・調べる　Space 回避　I 持ち物　M 地図　ESC ポーズ";
		Hud::DrawTextColor(help, SCREEN_WIDTH - 40.0f, SCREEN_HEIGHT - 52.0f, 22.0f, 2, 0.80f, 0.78f, 0.74f, 0.55f, 0);
	}
}

void TownUI::DrawHealth()
{
	// 体力: 町の外にいる時と、減っている時だけ(左下)
	Player* player = Manager::GetGameObject<Player>();
	if (!player) return;
	float rate = Saturate(player->GetHp() / player->GetMaxHp());
	if (player->IsTownMode() && rate >= 0.999f) return;
	const float x = 60.0f, y = SCREEN_HEIGHT - 120.0f, w = 520.0f, h = 22.0f;
	Hud::DrawTextColor("HP", x, y - 36.0f, 24.0f, 0, 0.90f, 0.86f, 0.80f, 1.0f, 2);
	Hud::DrawFilledRect(x - 4.0f, y - 4.0f, w + 8.0f, h + 8.0f, 0.02f, 0.02f, 0.02f, 0.85f);
	float r = 0.80f, g = 0.18f, b = 0.12f;
	if (rate < 0.3f) { float pulse = 0.5f + 0.5f * sinf(m_Time * 8.0f); r = 0.9f + 0.1f * pulse; g = 0.15f + 0.15f * pulse; }
	Hud::DrawFilledRect(x, y, w * rate, h, r, g, b, 1.0f);
	char buf[32];
	sprintf_s(buf, "%d / %d", (int)(player->GetHp() + 0.5f), (int)player->GetMaxHp());
	Hud::DrawTextColor(buf, x + w, y - 34.0f, 22.0f, 2, 0.85f, 0.82f, 0.78f, 0.9f, 0);
}

void TownUI::DrawItemNotices()
{
	const float x = SCREEN_WIDTH - 460.0f;
	float y = Progress::GetTitle() ? 268.0f : 244.0f;
	for (const ItemNotice& n : s_ItemNotices)
	{
		if (n.timer <= 0.0f) continue;
		float a = Saturate(n.timer / 0.5f) * Saturate((3.2f - n.timer) / 0.15f + 0.2f);
		Hud::DrawFilledRect(x, y, 420.0f, 40.0f, 0.04f, 0.04f, 0.05f, 0.75f * a);
		Hud::DrawFilledRect(x, y, 6.0f, 40.0f, 0.95f, 0.75f, 0.35f, a);
		Hud::DrawTextColor(n.text, x + 22.0f, y + 6.0f, 26.0f, 0, 1.0f, 0.95f, 0.85f, a, 2);
		y += 46.0f;
	}
}

void TownUI::DrawAreaTitle()
{
	if (s_AreaTimer <= 0.0f || s_AreaTitle[0] == '\0') return;
	float a = Saturate(s_AreaTimer / 0.8f) * Saturate((3.2f - s_AreaTimer) / 0.5f);
	float w = Hud::MeasureText(s_AreaTitle, 54.0f, 2);
	float y = SCREEN_HEIGHT * 0.30f;
	Hud::DrawLine(SCREEN_WIDTH * 0.5f - w * 0.5f - 60.0f, y + 74.0f, SCREEN_WIDTH * 0.5f + w * 0.5f + 60.0f, y + 74.0f, 2.0f, 0.85f, 0.65f, 0.35f, 0.8f * a);
	Hud::DrawTextColor(s_AreaTitle, SCREEN_WIDTH * 0.5f, y, 54.0f, 1, 1.0f, 0.95f, 0.86f, a, 2);
	if (s_AreaSub[0] != '\0') Hud::DrawTextColor(s_AreaSub, SCREEN_WIDTH * 0.5f, y + 90.0f, 26.0f, 1, 0.85f, 0.82f, 0.76f, 0.9f * a, 2);
}

void TownUI::DrawInteractPrompt()
{
	if (m_Mode != Mode::Free || (m_InteractFocus < 0 && m_ExitFocus < 0)) return;
	const PropLayout* layout = FieldMap::GetActiveLayout();
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!layout || !camera) return;

	Vector3 at;
	const char* verb = nullptr;
	const char* name = nullptr;
	if (m_ExitFocus >= 0)
	{
		const PropLayout::Exit& e = layout->GetExits()[m_ExitFocus];
		at = Vector3(e.x, 1.6f + Player::GroundAt(e.x, e.z), e.z);
		verb = World::ExitPrompt(e.place, e.spawn);
		if (e.place == World::SealGate)
		{
			at.y = 2.4f;
			if (Progress::CanDepart()) name = GameFlow::GetAreaName(GameFlow::GetStage());
			else verb = "調べる";
		}
	}
	else
	{
		const PropLayout::Interact& it = layout->GetInteracts()[m_InteractFocus];
		const Loot::Entry* e = Loot::Find(it.id);
		if (!e) return;
		at = Vector3(it.position.x, it.position.y + 1.3f + Player::GroundAt(it.position.x, it.position.z), it.position.z);
		verb = Loot::Prompt(*e, Progress::IsLooted(e->id));
		name = e->name;
	}
	if (!verb) return;
	float sx, sy;
	if (!camera->WorldToScreen(at, sx, sy)) return;

	char buf[64];
	sprintf_s(buf, "E　%s", verb);
	float pulse = 0.85f + 0.15f * sinf(m_Time * 5.0f);
	float w = Hud::MeasureText(buf, 28.0f, 2);
	Hud::DrawFilledRect(sx - w * 0.5f - 16.0f, sy - 46.0f, w + 32.0f, 42.0f, 0.0f, 0.0f, 0.0f, 0.7f);
	Hud::DrawTextColor(buf, sx, sy - 42.0f, 28.0f, 1, 1.0f, 0.92f * pulse, 0.75f * pulse, 1.0f, 2);
	if (name) Hud::DrawTextColor(name, sx, sy - 80.0f, 22.0f, 1, 0.85f, 0.80f, 0.72f, 0.85f, 2);
}

void TownUI::DrawLabels()
{
	TownMap* map = Map();
	Camera* camera = Manager::GetGameObject<Camera>();
	Player* player = Manager::GetGameObject<Player>();
	if (!map || !camera || !player) return;
	Vector3 p = player->GetPosition();
	for (const TownMap::Label& l : map->GetLabels())
	{
		float dx = l.position.x - p.x, dz = l.position.z - p.z;
		float d = sqrtf(dx * dx + dz * dz);
		float a = 1.0f - Smooth((d - 10.0f) / 8.0f);
		if (a <= 0.0f) continue;
		float sx, sy;
		if (!camera->WorldToScreen(l.position, sx, sy)) continue;
		float w = Hud::MeasureText(l.text, 30.0f, 2);
		Hud::DrawFilledRect(sx - w * 0.5f - 18.0f, sy - 6.0f, w + 36.0f, 46.0f, 0.05f, 0.04f, 0.03f, 0.65f * a);
		Hud::DrawLine(sx - w * 0.5f - 18.0f, sy + 40.0f, sx + w * 0.5f + 18.0f, sy + 40.0f, 2.0f, 0.70f, 0.50f, 0.25f, 0.8f * a);
		Hud::DrawTextColor(l.text, sx, sy, 30.0f, 1, 0.98f, 0.92f, 0.80f, a, 2);
	}
}

void TownUI::DrawPrompt()
{
	if (m_Mode != Mode::Free || m_Focus < 0) return;
	TownMap* map = Map();
	Camera* camera = Manager::GetGameObject<Camera>();
	if (!map || !camera) return;
	const TownMap::Npc& n = map->GetNpcs()[m_Focus];
	float sx, sy;
	if (!camera->WorldToScreen(n.position + Vector3(0.0f, 2.35f * n.scale + 0.25f, 0.0f), sx, sy)) return;

	const char* verb = "話す";
	if (n.role == TownMap::Role::WeaponShop) verb = "武器を見る";
	else if (n.role == TownMap::Role::ArmorShop) verb = "防具を見る";
	else if (n.role == TownMap::Role::SkillMaster) verb = "技を習う";
	else if (n.role == TownMap::Role::Blacksmith) verb = "武器を鍛える";
	else if (n.role == TownMap::Role::Inn) verb = "休む";
	else if (n.role == TownMap::Role::QuestBoard) verb = "依頼を見る";
	else if (n.role == TownMap::Role::MaterialShop) verb = "素材を見る";
	else if (n.role == TownMap::Role::ItemShop && TownMap::GetCity() == 1) verb = "薬を買う";
	else if (n.role == TownMap::Role::ItemShop) verb = "道具を見る";

	char buf[64];
	sprintf_s(buf, "E　%s", verb);
	float pulse = 0.85f + 0.15f * sinf(m_Time * 5.0f);
	float w = Hud::MeasureText(buf, 28.0f, 2);
	Hud::DrawFilledRect(sx - w * 0.5f - 16.0f, sy - 46.0f, w + 32.0f, 42.0f, 0.0f, 0.0f, 0.0f, 0.7f);
	Hud::DrawTextColor(buf, sx, sy - 42.0f, 28.0f, 1, 1.0f, 0.92f * pulse, 0.75f * pulse, 1.0f, 2);
	Hud::DrawTextColor(n.name, sx, sy - 80.0f, 22.0f, 1, 0.85f, 0.80f, 0.72f, 0.85f, 2);
}

void TownUI::DrawTalk()
{
	if (m_Mode != Mode::Talk || m_LineIndex >= (int)m_Lines.size()) return;
	const Line& line = m_Lines[m_LineIndex];
	float a = Smooth(m_ModeTime / 0.15f);

	const float x = 260.0f, y = SCREEN_HEIGHT - 300.0f, w = SCREEN_WIDTH - 520.0f, h = 210.0f;
	Panel(x, y, w, h, a);
	// 名前の札
	if (line.speaker)
	{
		float nw = Hud::MeasureText(line.speaker, 28.0f, 2);
		Hud::DrawFilledRect(x + 30.0f, y - 26.0f, nw + 40.0f, 46.0f, 0.30f, 0.08f, 0.06f, 0.95f * a);
		Hud::DrawTextColor(line.speaker, x + 50.0f, y - 20.0f, 28.0f, 0, 1.0f, 0.92f, 0.82f, a, 2);
	}
	// 1文字ずつ表示。枠からはみ出さないよう、全文で折り返す位置を先に決める(表示の途中で行が跳ねない)
	const float kTextSize = 36.0f;
	int starts[3];
	int lineCount = WrapChars(line.text, kTextSize, w - 130.0f, starts, 3);
	int shown = (int)(m_TypeTime * 32.0f);
	int total = CountChars(line.text);
	for (int i = 0; i < lineCount; i++)
	{
		int begin = starts[i];
		int end = (i + 1 < lineCount) ? starts[i + 1] : total;
		if (shown <= begin) break;
		int count = ((shown < end) ? shown : end) - begin;
		// begin 文字目までのバイト位置
		const unsigned char* p = (const unsigned char*)line.text;
		for (int k = 0; k < begin && *p; k++) p += (IsLead(*p) && p[1]) ? 2 : 1;
		char buf[256];
		CopyChars(buf, sizeof(buf), (const char*)p, count);
		Hud::DrawTextColor(buf, x + 50.0f, y + 44.0f + i * 46.0f, kTextSize, 0, 0.96f, 0.94f, 0.90f, a, 2);
	}

	// 次へのしるし
	if (shown >= CountChars(line.text))
	{
		float bob = sinf(m_Time * 6.0f) * 4.0f;
		float bx = x + w - 56.0f, byy = y + h - 46.0f + bob;
		float xs[3] = { bx - 12.0f, bx + 12.0f, bx };
		float ys[3] = { byy, byy, byy + 14.0f };
		Hud::DrawFilledPolygon(xs, ys, 3, 0.95f, 0.75f, 0.45f, a);
	}
	char page[16];
	sprintf_s(page, "%d / %d", m_LineIndex + 1, (int)m_Lines.size());
	Hud::DrawTextColor(page, x + w - 160.0f, y + h - 44.0f, 20.0f, 0, 0.6f, 0.58f, 0.55f, 0.8f * a, 0);
}

void TownUI::DrawGearStats(float sy, float a) const
{
	// 性能(装備中の物と比べる)。武器 = 攻撃力と速さ / 防具 = 防御力と、受けるダメージの減り方
	char buf[64];
	auto bar = [&](const char* label, float y, float ratio, float r, float g, float b)
	{
		Hud::DrawTextColor(label, kShopRightX + 44.0f, y, 28.0f, 0, 0.80f, 0.76f, 0.70f, a, 2);
		Hud::DrawFilledRect(kShopRightX + 190.0f, y + 12.0f, 400.0f, 14.0f, 0.12f, 0.12f, 0.14f, 0.9f * a);
		Hud::DrawFilledRect(kShopRightX + 190.0f, y + 12.0f, 400.0f * Saturate(ratio), 14.0f, r, g, b, a);
	};
	auto diffText = [&](int diff, float y)
	{
		sprintf_s(buf, "(%s%d)", diff >= 0 ? "+" : "", diff);
		if (diff >= 0) Hud::DrawTextColor(buf, kShopRightX + 680.0f, y, 26.0f, 0, 0.55f, 0.95f, 0.55f, a, 2);
		else Hud::DrawTextColor(buf, kShopRightX + 680.0f, y, 26.0f, 0, 0.95f, 0.50f, 0.45f, a, 2);
	};
	if (m_ShopType == 3)
	{
		const Progress::SpecialInfo& sp = Progress::GetSpecialInfo(RowItem(m_ShopSel));
		bar("威力", sy, sp.power / 5.0f, 1.0f, 0.70f, 0.30f);
		static const char* const kStars[6] = { "", "★", "★★", "★★★", "★★★★", "★★★★★" };
		Hud::DrawTextColor(kStars[sp.power < 0 ? 0 : (sp.power > 5 ? 5 : sp.power)], kShopRightX + 610.0f, sy, 26.0f, 0, 1.0f, 0.85f, 0.40f, a, 2);
		Hud::DrawTextColor("戦闘中、ゲージがたまったら R で使う", kShopRightX + 44.0f, sy + 56.0f, 26.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
		return;
	}
	if (m_ShopType == 2)
	{
		const Progress::ArmorInfo& w = Progress::GetArmorInfo(RowItem(m_ShopSel));
		const Progress::ArmorInfo& cur = Progress::GetEquippedArmorInfo();
		bar("防御力", sy, w.defense / 40.0f, 0.55f, 0.80f, 0.95f);
		sprintf_s(buf, "%d", w.defense);
		Hud::DrawTextColor(buf, kShopRightX + 610.0f, sy, 28.0f, 0, 1.0f, 0.95f, 0.88f, a, 2);
		if (Progress::GetArmorEquipped() != RowItem(m_ShopSel)) diffText(w.defense - cur.defense, sy);
		sprintf_s(buf, "受けるダメージ　-%d%%", (int)(w.damageCut * 100.0f + 0.5f));
		Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy + 56.0f, 28.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
		return;
	}
	int index = RowItem(m_ShopSel);
	const Progress::WeaponInfo& w = Progress::GetWeaponInfo(index);
	int attack = Progress::GetEnhancedAttack(index);
	if (m_ShopType == 4)
	{
		// 鍛冶屋: 今の攻撃力 → 鍛えた後の攻撃力
		int lv = Progress::GetWeaponLevel(index);
		bar("攻撃力", sy, attack / 190.0f, 0.95f, 0.55f, 0.25f);
		if (lv < Progress::kMaxWeaponLevel)
		{
			int next = (int)(w.attack * (1.0f + 0.08f * (lv + 1)) + 0.5f);
			sprintf_s(buf, "%d → %d", attack, next);
		}
		else sprintf_s(buf, "%d (最大)", attack);
		Hud::DrawTextColor(buf, kShopRightX + 610.0f, sy, 28.0f, 0, 1.0f, 0.95f, 0.88f, a, 2);
		sprintf_s(buf, "鍛えた段階　+%d / +%d", lv, Progress::kMaxWeaponLevel);
		Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy + 56.0f, 28.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
		if (lv < Progress::kMaxWeaponLevel)
		{
			// 必要な素材(持っている数 / 要る数)。足りない物は赤
			Hud::DrawTextColor("必要な素材", kShopRightX + 44.0f, sy + 112.0f, 26.0f, 0, 0.80f, 0.76f, 0.70f, a, 2);
			Progress::EnhanceNeed need = Progress::GetEnhanceNeed(index);
			float x = kShopRightX + 210.0f, y = sy + 112.0f;
			for (int i = 0; i < Progress::MaterialCount; i++)
			{
				if (need.need[i] <= 0) continue;
				int have = Progress::GetMaterial(i);
				sprintf_s(buf, "%s %d/%d", Progress::GetMaterialInfo(i).name, have, need.need[i]);
				float w = Hud::MeasureText(buf, 26.0f, 2);
				if (x + w > kShopRightX + kShopRightW - 30.0f) { x = kShopRightX + 210.0f; y += 40.0f; }
				bool ok = have >= need.need[i] || s_DebugFree;
				Hud::DrawTextColor(buf, x, y, 26.0f, 0, ok ? 0.70f : 0.95f, ok ? 0.95f : 0.50f, ok ? 0.70f : 0.45f, a, 2);
				x += w + 28.0f;
			}
		}
		return;
	}
	bar("攻撃力", sy, attack / 190.0f, 0.95f, 0.55f, 0.25f);
	sprintf_s(buf, "%d", attack);
	Hud::DrawTextColor(buf, kShopRightX + 610.0f, sy, 28.0f, 0, 1.0f, 0.95f, 0.88f, a, 2);
	if (Progress::GetEquipped() != index) diffText(attack - Progress::GetEnhancedAttack(Progress::GetEquipped()), sy);
	bar("速さ", sy + 56.0f, w.speed / 1.5f, 0.45f, 0.75f, 1.0f);
	Hud::DrawTextColor(w.speedText, kShopRightX + 610.0f, sy + 56.0f, 28.0f, 0, 1.0f, 0.95f, 0.88f, a, 2);
}

void TownUI::DrawShop()
{
	if (m_Mode != Mode::Shop) return;
	float a = Smooth(m_ModeTime / 0.2f);
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.45f * a);

	// ---- 左: 商品一覧 ----
	Panel(kShopLeftX, kShopTopY, kShopLeftW, kShopH, a);
	const char* title = ShopTitle(m_ShopType);
	char keeper[48];
	sprintf_s(keeper, (m_ShopType == 3) ? "師範 %s" : "店主 %s", ShopKeeper(m_ShopType));
	Hud::DrawTextColor(title, kShopLeftX + 40.0f, kShopTopY + 28.0f, 48.0f, 0, 1.0f, 0.90f, 0.75f, a, 2);
	if (s_DebugFree) Hud::DrawTextColor("デバッグ: 無料", kShopLeftX + kShopLeftW - 40.0f, kShopTopY + 50.0f, 24.0f, 2, 0.45f, 1.0f, 0.55f, a, 2);
	Hud::DrawTextColor(keeper, kShopLeftX + 260.0f, kShopTopY + 50.0f, 24.0f, 0, 0.75f, 0.70f, 0.62f, a, 2);
	Hud::DrawLine(kShopLeftX + 30.0f, kShopTopY + 118.0f, kShopLeftX + kShopLeftW - 30.0f, kShopTopY + 118.0f, 1.0f, 0.55f, 0.42f, 0.26f, 0.7f * a);

	int count = ShopRowCount();
	for (int i = 0; i < count; i++)
	{
		float y = kRowY0 + kRowH * i;
		bool sel = (i == m_ShopSel);
		bool exitRow = (i == count - 1);
		bool locked = !exitRow && ShopRowLocked(i);
		const char* name = "店を出る";
		int price = 0;
		const char* tag = nullptr;
		bool affordable = true;
		if (!exitRow)
		{
			if (IsGearShop())
			{
				Gear w = GetGear(i);
				name = locked ? "？？？" : w.name;
				price = w.price;
				if (w.equipped) tag = "装備中";
				else if (w.owned) tag = "所持";
				else if (locked) tag = "入荷待ち";
				affordable = w.owned || Progress::GetRunes() >= price;
			}
			else if (IsMaterialShop())
			{
				const Progress::MaterialInfo& mi = Progress::GetMaterialInfo(RowItem(i));
				name = mi.name;
				price = ShopPrice(mi.price);
				affordable = Progress::GetRunes() >= price;
			}
			else
			{
				const Progress::ItemInfo& it = Progress::GetItemInfo(i);
				name = locked ? "？？？" : it.name;
				price = ShopPrice(it.price);
				if (locked) tag = "入荷待ち";
				affordable = Progress::GetRunes() >= price;
			}
		}

		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, kShopLeftW - 48.0f, kRowH - 14.0f, 0.32f, 0.09f, 0.06f, 0.85f * a);
		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, 4.0f, kRowH - 14.0f, 0.95f, 0.45f, 0.20f, a);
		float dim = (locked || !affordable) ? 0.45f : 1.0f;
		Hud::DrawTextColor(name, kShopLeftX + 56.0f, y + 6.0f, 34.0f, 0, 0.96f * dim, 0.92f * dim, 0.86f * dim, a, 2);
		if (!exitRow && m_ShopType == 4 && Progress::GetEnhanceCost(RowItem(i)) <= 0)
		{
			Hud::DrawTextColor("最大", kShopLeftX + kShopLeftW - 56.0f, y + 10.0f, 28.0f, 2, 0.95f, 0.80f, 0.40f, a, 2);
		}
		else if (!exitRow && !locked && !(IsGearShop() && GetGear(i).owned))
		{
			char buf[32];
			sprintf_s(buf, "%d ルーン", price);
			if (affordable) Hud::DrawTextColor(buf, kShopLeftX + kShopLeftW - 56.0f, y + 10.0f, 28.0f, 2, 0.70f, 0.88f, 1.0f, a, 2);
			else Hud::DrawTextColor(buf, kShopLeftX + kShopLeftW - 56.0f, y + 10.0f, 28.0f, 2, 0.85f, 0.40f, 0.35f, a, 2);
		}
		if (tag) Hud::DrawTextColor(tag, kShopLeftX + 330.0f, y + 14.0f, 22.0f, 0, 0.95f, 0.75f, 0.40f, 0.9f * a, 2);
		if (!exitRow && (m_ShopType == 1 || m_ShopType == 5) && !locked)
		{
			char buf[32];
			sprintf_s(buf, "所持 %d", m_ShopType == 5 ? Progress::GetMaterial(RowItem(i)) : Progress::GetItemCount(i));
			Hud::DrawTextColor(buf, kShopLeftX + 330.0f, y + 14.0f, 22.0f, 0, 0.75f, 0.72f, 0.68f, 0.9f * a, 2);
		}
	}

	// 所持ルーン
	{
		char buf[48];
		sprintf_s(buf, "所持　%d ルーン", Progress::GetRunes());
		Hud::DrawTextColor(buf, kShopLeftX + 40.0f, kShopTopY + kShopH - 70.0f, 32.0f, 0, 0.75f, 0.90f, 1.0f, a, 2);
	}

	// ---- 右: 説明 ----
	Panel(kShopRightX, kShopTopY, kShopRightW, kShopH, a);
	bool exitSel = (m_ShopSel == count - 1);
	if (!exitSel)
	{
		bool locked = ShopRowLocked(m_ShopSel);
		const char* name;
		const char* desc;
		if (IsGearShop())
		{
			Gear w = GetGear(m_ShopSel);
			name = locked ? "？？？" : w.name;
			desc = locked ? "まだ店に並んでいない。物語を進めると入荷する。" : w.desc;
		}
		else if (IsMaterialShop())
		{
			const Progress::MaterialInfo& mi = Progress::GetMaterialInfo(RowItem(m_ShopSel));
			name = mi.name;
			desc = mi.desc;
		}
		else
		{
			const Progress::ItemInfo& it = Progress::GetItemInfo(m_ShopSel);
			name = locked ? "？？？" : it.name;
			desc = locked ? "まだ店に並んでいない。物語を進めると入荷する。" : it.desc;
		}
		Hud::DrawTextColor(name, kShopRightX + 44.0f, kShopTopY + 34.0f, 52.0f, 0, 1.0f, 0.94f, 0.84f, a, 2);
		char lines[3][128];
		int n = SplitSentences(desc, lines, 3);
		for (int i = 0; i < n; i++) Hud::DrawTextColor(lines[i], kShopRightX + 44.0f, kShopTopY + 130.0f + i * 42.0f, 28.0f, 0, 0.86f, 0.83f, 0.78f, a, 2);

		float sy = kShopTopY + 290.0f;
		if (!locked && IsGearShop())
		{
			DrawGearStats(sy, a);
			if (m_ShopType == 0 && Progress::CanSellWeapon(RowItem(m_ShopSel)))
			{
				char buf[64];
				sprintf_s(buf, "売値　%d ルーン(X で売る)", Progress::GetWeaponInfo(RowItem(m_ShopSel)).price / 2);
				Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy + 112.0f, 28.0f, 0, 0.75f, 0.85f, 0.95f, a, 2);
			}
		}
		else if (IsMaterialShop())
		{
			int m = RowItem(m_ShopSel);
			char buf[64];
			sprintf_s(buf, "所持数　%d / %d", Progress::GetMaterial(m), Progress::kMaxMaterial);
			Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy, 30.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
			sprintf_s(buf, "売値　%d ルーン(X で1つ売る)", Progress::GetMaterialInfo(m).price / 2);
			Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy + 50.0f, 28.0f, 0, 0.75f, 0.85f, 0.95f, a, 2);
		}
		else if (!locked)
		{
			char buf[48];
			sprintf_s(buf, "所持数　%d / %d", Progress::GetItemCount(m_ShopSel), Progress::kMaxItems);
			Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy, 30.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
		}
	}

	// 店主のひとこと
	if (m_ShopMessage)
	{
		float my = kShopTopY + kShopH - 150.0f;
		Hud::DrawLine(kShopRightX + 30.0f, my - 20.0f, kShopRightX + kShopRightW - 30.0f, my - 20.0f, 1.0f, 0.55f, 0.42f, 0.26f, 0.6f * a);
		Hud::DrawTextColor(ShopKeeper(m_ShopType), kShopRightX + 44.0f, my, 22.0f, 0, 0.95f, 0.60f, 0.35f, a, 2);
		Hud::DrawTextColor(m_ShopMessage, kShopRightX + 44.0f, my + 36.0f, 30.0f, 0, 0.95f, 0.92f, 0.86f, a, 2);
	}

	const char* help = "W/S・マウス 選ぶ　　Enter・E・クリック 決定　　Esc 店を出る";
	if (m_ShopType == 2) help = "W/S・マウス 選ぶ　　Enter・E・クリック 決定　　T 外見を切り替え　　Esc 店を出る";
	else if (m_ShopType == 0) help = "W/S・マウス 選ぶ　　Enter・E・クリック 決定　　X 持っている武器を売る(半値)　　Esc 店を出る";
	else if (m_ShopType == 5) help = "W/S・マウス 選ぶ　　Enter・E・クリック 1つ買う　　X 1つ売る(半値)　　Esc 店を出る";
	Hud::DrawTextColor(help, SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 120.0f, 22.0f, 1, 0.80f, 0.78f, 0.74f, 0.6f * a, 0);
	if (m_ShopType == 2)
	{
		// 今の外見
		const char* outfit = (Progress::GetOutfit() == Progress::OutfitAwakened) ? "外見：黒鉄の最終形態" : "外見：防具の見た目";
		Hud::DrawTextColor(outfit, kShopRightX + kShopRightW - 40.0f, kShopTopY + 28.0f, 22.0f, 2, 0.80f, 0.70f, 0.60f, 0.9f * a, 2);
	}

	// ---- 確認 ----
	if (m_Confirm != 0)
	{
		const float bx = SCREEN_WIDTH * 0.5f - 360.0f, by = 470.0f;
		Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.35f);
		Panel(bx, by - 30.0f, 720.0f, 230.0f, 1.0f);
		char q[128];
		const char* yes = "はい";
		const char* no = "いいえ";
		if (m_Confirm == 4)
		{
			int w = RowItem(m_ShopSel);
			sprintf_s(q, "%s を %d ルーンで売りますか？", Progress::GetWeaponInfo(w).name, Progress::GetWeaponInfo(w).price / 2);
			yes = "売る"; no = "やめる";
		}
		else if (m_Confirm == 5)
		{
			const Progress::MaterialInfo& mi = Progress::GetMaterialInfo(RowItem(m_ShopSel));
			sprintf_s(q, "%s を1つ %d ルーンで売りますか？", mi.name, mi.price / 2);
		}
		else if (IsMaterialShop())
		{
			const Progress::MaterialInfo& mi = Progress::GetMaterialInfo(RowItem(m_ShopSel));
			sprintf_s(q, "%s を1つ %d ルーンで買いますか？", mi.name, ShopPrice(mi.price));
		}
		else if (IsGearShop())
		{
			Gear w = GetGear(m_ShopSel);
			if (m_Confirm == 1) sprintf_s(q, (m_ShopType == 4) ? "%s を %d ルーンと素材で鍛えますか？" : (m_ShopType == 3) ? "%s を %d ルーンで習いますか？" : "%s を %d ルーンで買いますか？", w.name, w.price);
			else if (m_ShopType == 3) { sprintf_s(q, "%s を必殺技にしますか？", w.name); yes = "これにする"; no = (m_Confirm == 3) ? "あとで" : "やめる"; }
			else { sprintf_s(q, "%s を装備しますか？", w.name); yes = "装備する"; no = (m_Confirm == 3) ? "あとで" : "やめる"; }
		}
		else
		{
			const Progress::ItemInfo& it = Progress::GetItemInfo(m_ShopSel);
			sprintf_s(q, "%s を %d ルーンで買いますか？", it.name, ShopPrice(it.price));
		}
		Hud::DrawTextColor(q, SCREEN_WIDTH * 0.5f, by + 10.0f, 34.0f, 1, 1.0f, 0.95f, 0.88f, 1.0f, 2);
		const char* opts[2] = { yes, no };
		for (int i = 0; i < 2; i++)
		{
			float x = bx + 120.0f + i * 300.0f;
			bool sel = (i == m_ConfirmSel);
			if (sel) Hud::DrawFilledRect(x - 20.0f, by + 110.0f, 240.0f, 60.0f, 0.32f, 0.09f, 0.06f, 0.9f);
			Hud::DrawTextColor(opts[i], x + 100.0f, by + 118.0f, 34.0f, 1, sel ? 1.0f : 0.65f, sel ? 0.94f : 0.62f, sel ? 0.86f : 0.60f, 1.0f, 2);
		}
	}
}

void TownUI::UpdateDebugStage()
{
	// デバッグ: AREA1 / AREA2 / FINAL / やめる(W/S で選んで Enter・E)
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (m_ModeTime < 0.1f) return;
	const int count = GameFlow::StageCount + 1;
	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP)) { m_DebugSel = (m_DebugSel + count - 1) % count; if (menuSound) menuSound->PlayMove(); }
	if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN)) { m_DebugSel = (m_DebugSel + 1) % count; if (menuSound) menuSound->PlayMove(); }
	if (Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK) || Input::GetKeyTrigger(VK_F10)) { SetMode(Mode::Free); return; }
	if (!ConfirmPressed()) return;
	if (menuSound) menuSound->PlayConfirm();
	if (m_DebugSel >= GameFlow::StageCount) { SetMode(Mode::Free); return; }

	// そのステージへ行ける物語の段階にしてから、戦闘へ
	GameFlow::DebugSetStage(m_DebugSel);
	int story = (m_DebugSel == GameFlow::Area1) ? Progress::ToStage1 : (m_DebugSel == GameFlow::Final ? Progress::ToFinal : Progress::ToStage2);
	Progress::DebugSetStory(story);
	for (int s = Progress::Prologue; s <= story; s++) Progress::MarkMayorHeard(s);
	PauseMenu::SetBlocked(false);
	BattleSound::PlayGlobal(BattleSe::Impact, 0.8f, 0.6f);
	if (!Manager::IsChangingScene()) LoadingScreen::RequestBattle(false);
	Manager::ChangeScene<Battle>(0.6f);
}

void TownUI::DrawDebugStage()
{
	if (m_Mode != Mode::DebugStage) return;
	float a = Smooth(m_ModeTime / 0.15f);
	const float bx = SCREEN_WIDTH * 0.5f - 360.0f, by = 300.0f;
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.45f * a);
	Panel(bx, by - 40.0f, 720.0f, 470.0f, a);
	Hud::DrawTextColor("デバッグ: ステージ選択", SCREEN_WIDTH * 0.5f, by - 10.0f, 36.0f, 1, 0.45f, 1.0f, 0.55f, a, 2);
	for (int i = 0; i <= GameFlow::StageCount; i++)
	{
		char buf[96];
		if (i < GameFlow::StageCount) sprintf_s(buf, "%s　%s", GameFlow::GetAreaLabel(i), GameFlow::GetAreaName(i));
		else strcpy_s(buf, "やめる");
		float y = by + 70.0f + i * 80.0f;
		bool sel = (i == m_DebugSel);
		if (sel) Hud::DrawFilledRect(bx + 40.0f, y - 8.0f, 640.0f, 62.0f, 0.32f, 0.09f, 0.06f, 0.9f * a);
		Hud::DrawTextColor(buf, SCREEN_WIDTH * 0.5f, y, 34.0f, 1, sel ? 1.0f : 0.65f, sel ? 0.94f : 0.62f, sel ? 0.86f : 0.60f, a, 2);
	}
	Hud::DrawTextColor("W/S 選ぶ　Enter・E 決定　Esc・F10 やめる", SCREEN_WIDTH * 0.5f, by + 390.0f, 22.0f, 1, 0.8f, 0.78f, 0.74f, 0.7f * a, 0);
}

void TownUI::DrawDepart()
{
	if (m_Mode != Mode::Depart) return;
	float a = Smooth(m_ModeTime / 0.2f);
	const float bx = SCREEN_WIDTH * 0.5f - 360.0f, by = 420.0f;
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.4f * a);
	Panel(bx, by - 40.0f, 720.0f, 290.0f, a);

	int stage = GameFlow::GetStage();
	char buf[128];
	if (m_DepartSecret)
	{
		// 古い祭壇(裏ボス)
		Hud::DrawTextColor("SECRET　虚無の剣聖", SCREEN_WIDTH * 0.5f, by - 6.0f, 40.0f, 1, 0.75f, 0.85f, 1.0f, a, 2);
		Hud::DrawTextColor("三つの欠片を祭壇に捧げますか？", SCREEN_WIDTH * 0.5f, by + 50.0f, 32.0f, 1, 0.92f, 0.90f, 0.86f, a, 2);
		Hud::DrawTextColor("※ 王国最強の剣士が待っています。支度を整えてから挑みましょう", SCREEN_WIDTH * 0.5f, by + 98.0f, 24.0f, 1, 0.80f, 0.60f, 1.0f, a, 2);
	}
	else
	{
		sprintf_s(buf, "%s　%s", GameFlow::GetAreaLabel(stage), GameFlow::GetAreaName(stage));
		Hud::DrawTextColor(buf, SCREEN_WIDTH * 0.5f, by - 6.0f, 40.0f, 1, 1.0f, 0.88f, 0.70f, a, 2);
		Hud::DrawTextColor("封印の門をくぐり、ここへ向かいますか？", SCREEN_WIDTH * 0.5f, by + 50.0f, 32.0f, 1, 0.92f, 0.90f, 0.86f, a, 2);
		Hud::DrawTextColor("※ 戦いが始まると、決着がつくまで町へは戻れません", SCREEN_WIDTH * 0.5f, by + 98.0f, 24.0f, 1, 0.95f, 0.55f, 0.45f, a, 2);
	}
	const char* opts[2] = { m_DepartSecret ? "欠片を捧げる" : "門をくぐる", "やめる" };
	for (int i = 0; i < 2; i++)
	{
		float x = bx + 120.0f + i * 300.0f;
		bool sel = (i == m_DepartSel);
		if (sel) Hud::DrawFilledRect(x - 20.0f, by + 150.0f, 240.0f, 60.0f, 0.32f, 0.09f, 0.06f, 0.9f * a);
		Hud::DrawTextColor(opts[i], x + 100.0f, by + 158.0f, 34.0f, 1, sel ? 1.0f : 0.65f, sel ? 0.94f : 0.62f, sel ? 0.86f : 0.60f, a, 2);
	}
}

void TownUI::Draw()
{
	Hud::Begin();

	DrawLabels();
	DrawHud();
	DrawQuestTracker();
	DrawHealth();
	DrawItemNotices();
	DrawAreaTitle();
	DrawPrompt();
	DrawInteractPrompt();
	DrawTalk();
	// 地図: 歩いている間は右下に小さく / M で全体
	{
		Player* p = Manager::GetGameObject<Player>();
		int place = World::GetHere();
		if (p && WorldMap::HasMap(place))
		{
			if (m_Mode == Mode::Free) WorldMap::DrawMini(place, p->GetPosition(), p->GetYaw());
			else if (m_Mode == Mode::Map) WorldMap::DrawFull(place, p->GetPosition(), p->GetYaw(), m_Time);
		}
	}
	if (m_Mode == Mode::Free) DrawHotbar();
	DrawShop();
	DrawQuest();
	DrawInventory();
	DrawDepart();
	DrawDebugStage();
	DrawRunTimer();

	// 中央の通知
	if (m_NoticeTimer > 0.0f && m_Notice[0] != '\0')
	{
		float a = Saturate(m_NoticeTimer / 0.4f);
		float w = Hud::MeasureText(m_Notice, 34.0f, 2);
		Hud::DrawFilledRect(SCREEN_WIDTH * 0.5f - w * 0.5f - 40.0f, 230.0f, w + 80.0f, 64.0f, 0.03f, 0.03f, 0.04f, 0.8f * a);
		Hud::DrawLine(SCREEN_WIDTH * 0.5f - w * 0.5f - 40.0f, 294.0f, SCREEN_WIDTH * 0.5f + w * 0.5f + 40.0f, 294.0f, 2.0f, 0.85f, 0.55f, 0.25f, a);
		Hud::DrawTextColor(m_Notice, SCREEN_WIDTH * 0.5f, 242.0f, 34.0f, 1, 1.0f, 0.94f, 0.84f, a, 2);
	}

	Subtitle::Draw(SCREEN_HEIGHT - 180.0f);

	PauseMenu* pause = Manager::GetGameObject<PauseMenu>();
	if (pause) pause->DrawUI();
	SettingsScreen* settings = Manager::GetGameObject<SettingsScreen>();
	if (settings) settings->DrawUI();

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());
	Hud::End();
}

// ===========================================================================
// 裏ボス・狭間の世界の調べ物(追加改修・最終強化指示書 9章)
//   33 古木のうろ(封印の欠片) / 34 古い祭壇(欠片を捧げて裏ボスへ) /
//   35～37 記憶の結晶 / 38 星の祭壇(結晶を還すと星霜の外套)
// ===========================================================================
bool TownUI::InteractSecret(int id)
{
	static Line lines[6];
	static char textBuf[3][160];
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();

	if (id == 33)
	{
		if (Progress::IsLooted(id)) return true;
		Progress::MarkLooted(id);
		lines[0] = { "古木のうろ", "光る花をたどった先、古木のうろの奥で、指先に冷たい物が触れた。" };
		sprintf_s(textBuf[0], "紫に透ける小さなかけら……封印の欠片だ。(%d/3)", Progress::GetShardCount());
		lines[1] = { "古木のうろ", textBuf[0] };
		BeginLines(lines, 2, After::None);
		sprintf_s(textBuf[1], "封印の欠片を手に入れた(%d/3)", Progress::GetShardCount());
		PushItemNotice(textBuf[1]);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.2f, 0.6f);
		return true;
	}

	if (id == 34)
	{
		if (menuSound) menuSound->PlayConfirm();
		int shards = Progress::GetShardCount();
		int n = 0;
		lines[n++] = { "古い祭壇", "苔むした石の祭壇。三つのくぼみがあり、縁に古い文字が刻まれている。" };
		if (Progress::HasVoidKey())
		{
			lines[n++] = { "古い祭壇", "欠片はもう光を失っている。祭壇の奥では、狭間の扉が静かに渦を巻いている。" };
			lines[n++] = { "古い祭壇", "……祭壇に手をかざせば、虚無の剣聖の気配をもう一度呼び起こせそうだ。" };
			BeginLines(lines, n, After::SecretConfirm);
			return true;
		}
		lines[n++] = { "古い祭壇", "「三つの欠片をそろえし者、虚無の剣の前に立つべし」" };
		sprintf_s(textBuf[0], "持っている封印の欠片は %d/3 。", shards);
		lines[n++] = { "古い祭壇", textBuf[0] };
		if (shards < 3)
		{
			// 足りない欠片の手がかり
			textBuf[1][0] = '\0';
			if (!Progress::IsLooted(Progress::FlagKidReward)) strcat_s(textBuf[1], "交易都市の子どもが、何か光る物を拾ったらしい。");
			if (!Progress::IsLooted(Progress::FlagShardForest)) strcat_s(textBuf[1], "森の南西の光る花の先が気になる。");
			if (!Progress::IsLooted(Progress::FlagShardElite)) strcat_s(textBuf[1], Progress::GetStory() < Progress::ToStage2 ? "森の東の奥から、獣のような気配がする。" : "森の東に陣を張る、ゴブリンの王……。");
			lines[n++] = { "古い祭壇", textBuf[1] };
			BeginLines(lines, n, After::None);
			return true;
		}
		if (Progress::GetStory() < Progress::Ending)
		{
			lines[n++] = { "古い祭壇", "欠片は共鳴しているが、祭壇は応えない。……まだ、その時ではないようだ。" };
			lines[n++] = { "古い祭壇", "(王国を救った後に、もう一度来てみよう)" };
			BeginLines(lines, n, After::None);
			return true;
		}
		if (AnyGoblinFighting())
		{
			ShowNotice("敵に狙われている。先に追い払おう", 2.0f);
			PlaySoundNg();
			return true;
		}
		lines[n++] = { "古い祭壇", "三つの欠片が強く共鳴している……！ 祭壇の奥で、何かが目を覚まそうとしている。" };
		BeginLines(lines, n, After::SecretConfirm);
		return true;
	}

	if (id >= 35 && id <= 37)
	{
		if (Progress::IsLooted(id)) return true;
		Progress::MarkLooted(id);
		static const char* const kMemories[3] =
		{
			"結晶の中に、にぎやかな王都の市場が見える。……ルインに呑まれる前の、最後の春の日。",
			"結晶の中で、若い騎士たちが剣を掲げて誓いを立てている。その中に、虚無の剣聖の姿があった。",
			"結晶の中で、小さな灯がともる。最後の町に、初めて明かりが入った夜の記憶だ。",
		};
		lines[0] = { "記憶の結晶", kMemories[id - 35] };
		sprintf_s(textBuf[0], "記憶の結晶を手に入れた(%d/3)。星の祭壇へ還そう。", Progress::GetRiftCrystalCount());
		lines[1] = { "記憶の結晶", textBuf[0] };
		BeginLines(lines, 2, After::None);
		sprintf_s(textBuf[1], "記憶の結晶(%d/3)", Progress::GetRiftCrystalCount());
		PushItemNotice(textBuf[1]);
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.4f, 0.5f);
		return true;
	}

	if (id == 38)
	{
		if (menuSound) menuSound->PlayConfirm();
		int c = Progress::GetRiftCrystalCount();
		if (Progress::IsLooted(Progress::FlagRiftArmor))
		{
			lines[0] = { "星の祭壇", "三つの結晶が、星のように静かに瞬いている。" };
			BeginLines(lines, 1, After::None);
			return true;
		}
		if (c < 3)
		{
			lines[0] = { "星の祭壇", "星をかたどった祭壇。三つの結晶をはめるくぼみがある。" };
			sprintf_s(textBuf[0], "記憶の結晶が足りない(%d/3)。浮島のどこかにあるはずだ。", c);
			lines[1] = { "星の祭壇", textBuf[0] };
			BeginLines(lines, 2, After::None);
			return true;
		}
		// 三つそろった: 星霜の外套
		Progress::MarkLooted(Progress::FlagRiftArmor);
		Progress::GiveArmor(Progress::StarCloak);
		lines[0] = { "星の祭壇", "結晶をはめると、祭壇から星の光があふれ出した。" };
		lines[1] = { "星の祭壇", "光は一枚の外套になって、そっと肩にかかった。……星霜の外套を手に入れた。" };
		lines[2] = { "星の祭壇", "(防具屋で、いつでも着替えられる)" };
		BeginLines(lines, 3, After::None);
		PushItemNotice("星霜の外套を手に入れた");
		BattleSound::PlayGlobal(BattleSe::Ultimate, 0.9f, 0.8f);
		EffectManager* effects = EffectManager::Get();
		Player* player = Manager::GetGameObject<Player>();
		if (effects && player) effects->SpawnColoredFlash(player->GetPosition() + Vector3(0.0f, 1.2f, 0.0f), 3.0f, XMFLOAT3(0.55f, 0.80f, 1.0f), 0.7f);
		return true;
	}
	return false;
}

// ===========================================================================
// 素材の採れる場所・依頼の宝(追加改修・最終強化指示書 4-2章・4-3章)
// ===========================================================================
bool TownUI::InteractGather(int index)
{
	const PropLayout* layout = FieldMap::GetActiveLayout();
	if (!layout) return false;
	const PropLayout::Interact& it = layout->GetInteracts()[index];
	const int id = it.id;
	static Line lines[3];
	static char textBuf[2][128];
	EffectManager* effects = EffectManager::Get();
	Vector3 at(it.position.x, it.position.y + 0.6f, it.position.z);

	if (id == Loot::TreasureId)
	{
		// 依頼「草原に眠る宝」: 二本の枯れ木の間を掘る
		if (Quest::GetState(Quest::Treasure) != Progress::QuestActive || Progress::IsLooted(id)) return true;
		Progress::MarkLooted(id);
		Quest::OnTreasureFound();
		Progress::AddRunes(300);
		PushItemNotice("ルーン +300");
		if (Progress::GetItemCount(Progress::HiPotion) < Progress::kMaxItems)
		{
			Progress::AddItem(Progress::HiPotion, 1);
			PushItemNotice("上級回復薬 ×1");
		}
		lines[0] = { "柔らかい土", "土を掘り返すと、鉄の帯を巻いた小さな木箱が出てきた。" };
		lines[1] = { "柔らかい土", "中には、ルーンの詰まった革袋と上級回復薬。……依頼所へ報告しよう。" };
		BeginLines(lines, 2, After::None);
		if (effects)
		{
			effects->SpawnDust(Vector3(it.position.x, 0.0f, it.position.z), 10, 0.8f);
			effects->SpawnColoredFlash(at, 1.6f, XMFLOAT3(1.0f, 0.85f, 0.45f), 0.5f);
		}
		BattleSound::PlayGlobal(BattleSe::Impact, 1.6f, 0.5f);
		return true;
	}
	if (!Loot::IsGatherPoint(id)) return false;
	if (Loot::IsGathered(id)) return true;
	if (AnyGoblinFighting())
	{
		// 戦っている最中は採れない(採っている間に殴られないように)
		ShowNotice("敵に狙われている。先に追い払おう", 2.0f);
		PlaySoundNg();
		return true;
	}
	Loot::MarkGathered(id);
	int mat = Loot::GatherMaterial(id);
	int count = (mat == Progress::MatIron) ? 1 + rand() % 2 : 1;
	if (mat == Progress::MatStardust && rand() % 100 < 30) count = 2;
	Progress::AddMaterial(mat, count);
	sprintf_s(textBuf[0], "%s ×%d", Progress::GetMaterialInfo(mat).name, count);
	PushItemNotice(textBuf[0]);
	const char* verb = (mat == Progress::MatIron) ? "%sを掘り出した" : (mat == Progress::MatBark) ? "%sをはがした" : "%sを拾った";
	sprintf_s(textBuf[1], verb, Progress::GetMaterialInfo(mat).name);
	ShowNotice(textBuf[1], 1.8f);
	if (effects)
	{
		XMFLOAT4 col = (mat == Progress::MatIron) ? XMFLOAT4(0.45f, 0.40f, 0.38f, 1.0f)
			: (mat == Progress::MatBark) ? XMFLOAT4(0.90f, 0.88f, 0.78f, 1.0f) : XMFLOAT4(0.55f, 0.80f, 1.0f, 1.0f);
		XMFLOAT3 glow = (mat == Progress::MatStardust) ? XMFLOAT3(0.3f, 0.5f, 0.8f) : XMFLOAT3(0.0f, 0.0f, 0.0f);
		effects->SpawnColoredDebris(at, 10, 0.7f, col, glow, 1.0f);
		if (mat == Progress::MatIron) effects->SpawnSparks(at, Vector3(0.0f, 1.0f, 0.0f), 10, SparkStyle::Normal, 0.6f);
	}
	if (mat == Progress::MatIron) BattleSound::PlayGlobal(BattleSe::Guard, RandomRange(0.9f, 1.0f), 0.6f);
	else if (mat == Progress::MatBark) BattleSound::PlayGlobal(BattleSe::Dodge, 0.8f, 0.5f);
	else BattleSound::PlayGlobal(BattleSe::Ultimate, 1.8f, 0.35f);
	return true;
}

// ===========================================================================
// 依頼「森の駆け抜け」: 森の北の入口から封印の門まで
// ===========================================================================
void TownUI::UpdateRunQuest()
{
	Player* player = Manager::GetGameObject<Player>();
	if (!player || player->IsDead()) return;
	int ev = Quest::UpdateRun(1.0f / 60.0f, World::GetHere(), player->GetPosition());
	char buf[96];
	switch (ev)
	{
	case Quest::RunStarted:
		sprintf_s(buf, "森の駆け抜け　開始！　封印の門まで %d 秒", (int)Quest::kRunLimit);
		ShowNotice(buf, 1.8f);
		BattleSound::PlayGlobal(BattleSe::Impact, 1.4f, 0.4f);
		break;
	case Quest::RunCleared:
		sprintf_s(buf, "森の駆け抜け　達成！　記録 %.1f 秒", Quest::GetRunTime());
		ShowNotice(buf, 3.0f);
		PushItemNotice("依頼達成「森の駆け抜け」");
		PlaySoundOk();
		break;
	case Quest::RunFailed:
		ShowNotice("時間切れ……　森に入り直せば、もう一度挑める", 3.0f);
		PlaySoundNg();
		break;
	default:
		break;
	}
}

void TownUI::DrawRunTimer()
{
	if (!Quest::IsRunning()) return;
	float t = Quest::GetRunTime();
	float left = Quest::kRunLimit - t;
	char buf[48];
	sprintf_s(buf, "%.1f", left < 0.0f ? 0.0f : left);
	const float cx = SCREEN_WIDTH * 0.5f, y = 320.0f;
	Hud::DrawFilledRect(cx - 150.0f, y - 8.0f, 300.0f, 96.0f, 0.03f, 0.03f, 0.04f, 0.65f);
	Hud::DrawTextColor("森の駆け抜け　残り", cx, y, 22.0f, 1, 0.85f, 0.80f, 0.70f, 0.9f, 2);
	bool hurry = left < 10.0f;
	float pulse = hurry ? 0.75f + 0.25f * sinf(m_Time * 10.0f) : 1.0f;
	Hud::DrawTextColor(buf, cx, y + 30.0f, 46.0f, 1, 1.0f, hurry ? 0.45f * pulse : 0.92f, hurry ? 0.35f * pulse : 0.80f, 1.0f, 2);
}

// 受けている依頼(左上の目的の下)。進み具合を小さく出す
void TownUI::DrawQuestTracker()
{
	if (m_Mode != Mode::Free) return;
	int shown = 0;
	char buf[160], prog[96];
	float y = 150.0f;
	for (int q = 0; q < Quest::Count && shown < 3; q++)
	{
		int s = Quest::GetState(q);
		if (s != Progress::QuestActive && s != Progress::QuestCleared) continue;
		Quest::GetProgressText(q, prog, sizeof(prog));
		sprintf_s(buf, "%s　%s", Quest::Get(q).name, prog);
		float w = Hud::MeasureText(buf, 22.0f, 2);
		bool done = Quest::CanReport(q);
		Hud::DrawFilledRect(40.0f, y, w + 60.0f, 34.0f, 0.03f, 0.03f, 0.04f, 0.6f);
		Hud::DrawFilledRect(40.0f, y, 5.0f, 34.0f, done ? 0.45f : 0.85f, done ? 0.95f : 0.65f, done ? 0.55f : 0.30f, 0.9f);
		Hud::DrawTextColor(buf, 62.0f, y + 5.0f, 22.0f, 0, done ? 0.70f : 0.92f, done ? 1.0f : 0.88f, done ? 0.75f : 0.80f, 0.95f, 2);
		y += 40.0f;
		shown++;
	}
}

// ===========================================================================
// 依頼所の掲示板(受付リナ)
// ===========================================================================
namespace
{
	// 文を枠の幅で折り返して描く(「。」の後ろでも改行する)。描いた行数を返す
	int DrawWrapped(const char* text, float x, float y, float size, float maxWidth, float lineH, int maxLines,
		float r, float g, float b, float a)
	{
		char line[256];
		size_t len = 0;
		int lines = 0;
		const unsigned char* p = (const unsigned char*)text;
		auto flush = [&]()
		{
			line[len] = '\0';
			if (len > 0 && lines < maxLines) Hud::DrawTextColor(line, x, y + lines * lineH, size, 0, r, g, b, a, 2);
			lines++;
			len = 0;
		};
		while (*p && lines < maxLines)
		{
			size_t n = (IsLead(*p) && p[1]) ? 2 : 1;
			if (len + n >= sizeof(line) - 1) flush();
			memcpy(line + len, p, n);
			line[len + n] = '\0';
			if (len > 0 && Hud::MeasureText(line, size, 2) > maxWidth && !NoLineHead(p))
			{
				flush();
				memcpy(line, p, n);
			}
			len += n;
			bool period = (n == 2 && p[0] == 0x81 && p[1] == 0x42);   // 「。」
			p += n;
			if (period && *p) flush();
		}
		if (len > 0) flush();
		return lines;
	}
}

void TownUI::OpenQuestBoard()
{
	m_QuestSel = 0;
	m_QuestMessage = (Quest::CountReportable() > 0) ? kQuestGreetingReport : kQuestGreeting;
	// 報告できる依頼があれば、そこを選んでおく
	for (int q = 0; q < Quest::Count; q++) if (Quest::CanReport(q)) { m_QuestSel = q; break; }
	SetMode(Mode::Quest);
}

void TownUI::QuestSelect()
{
	if (m_QuestSel >= Quest::Count)
	{
		SetMode(Mode::Free);
		return;
	}
	int q = m_QuestSel;
	int s = Quest::GetState(q);
	if (!Quest::IsUnlocked(q))
	{
		m_QuestMessage = "それはまだ、あなたには頼めないの。もう少し名を上げてからね。";
		PlaySoundNg();
		return;
	}
	if (Quest::CanReport(q))
	{
		Quest::Report(q);
		static char msg[128];
		sprintf_s(msg, "おつかれさま！「%s」の報酬よ、受け取って。", Quest::Get(q).name);
		m_QuestMessage = msg;
		PlaySoundOk();
		BattleSound::PlayGlobal(BattleSe::Ultimate, 1.6f, 0.4f);
		return;
	}
	if (s == Progress::QuestNone)
	{
		Quest::Accept(q);
		static char note[96];
		sprintf_s(note, "依頼を受けた「%s」", Quest::Get(q).name);
		PushItemNotice(note);
		m_QuestMessage = Quest::CanReport(q) ? "あら、もう片付けてあるじゃない！ そのまま報告できるわよ。" : "受注したわ！ 無理はしないでね。";
		PlaySoundOk();
		return;
	}
	if (s == Progress::QuestDone)
	{
		m_QuestMessage = "その依頼はもう片付いたわ。本当にありがとう！";
		PlaySoundNg();
		return;
	}
	m_QuestMessage = (q == Quest::IronDelivery || q == Quest::HerbHelp) ? "素材がそろったら、また声をかけて。" : "まだ途中みたいね。終わったら報告に来て。";
	PlaySoundNg();
}

void TownUI::UpdateQuest()
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (m_ModeTime < 0.1f) return;
	int mx = Input::GetMouseX();
	int my = Input::GetMouseY();
	bool mouseMoved = (abs(mx - m_LastMouseX) > 2 || abs(my - m_LastMouseY) > 2);
	m_LastMouseX = mx;
	m_LastMouseY = my;
	bool click = Input::GetMouseLeftTrigger();
	const int count = Quest::Count + 1;   // 依頼 + 「閉じる」
	for (int i = 0; i < count; i++)
	{
		float y = kRowY0 + kRowH * i;
		bool over = mx >= kShopLeftX && mx <= kShopLeftX + kShopLeftW && my >= y - 8 && my <= y + kRowH - 14;
		if (over && mouseMoved && m_QuestSel != i) { m_QuestSel = i; if (menuSound) menuSound->PlayMove(); }
		if (over && click)
		{
			m_QuestSel = i;
			if (menuSound) menuSound->PlayConfirm();
			QuestSelect();
			return;
		}
	}
	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP)) { m_QuestSel = (m_QuestSel + count - 1) % count; if (menuSound) menuSound->PlayMove(); }
	if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN)) { m_QuestSel = (m_QuestSel + 1) % count; if (menuSound) menuSound->PlayMove(); }
	if (Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger('Q') || Input::GetKeyTrigger(VK_BACK))
	{
		SetMode(Mode::Free);
		return;
	}
	if (ConfirmPressed())
	{
		if (menuSound) menuSound->PlayConfirm();
		QuestSelect();
	}
}

void TownUI::DrawQuest()
{
	if (m_Mode != Mode::Quest) return;
	float a = Smooth(m_ModeTime / 0.2f);
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.45f * a);

	// ---- 左: 依頼の一覧 ----
	Panel(kShopLeftX, kShopTopY, kShopLeftW, kShopH, a);
	Hud::DrawTextColor("依頼所", kShopLeftX + 40.0f, kShopTopY + 28.0f, 48.0f, 0, 1.0f, 0.90f, 0.75f, a, 2);
	Hud::DrawTextColor(kQuestKeeper, kShopLeftX + 220.0f, kShopTopY + 50.0f, 24.0f, 0, 0.75f, 0.70f, 0.62f, a, 2);
	{
		char buf[48];
		int done = 0;
		for (int q = 0; q < Quest::Count; q++) if (Quest::GetState(q) == Progress::QuestDone) done++;
		sprintf_s(buf, "達成 %d / %d", done, (int)Quest::Count);
		Hud::DrawTextColor(buf, kShopLeftX + kShopLeftW - 40.0f, kShopTopY + 50.0f, 24.0f, 2, 0.75f, 0.85f, 0.95f, a, 2);
	}
	Hud::DrawLine(kShopLeftX + 30.0f, kShopTopY + 118.0f, kShopLeftX + kShopLeftW - 30.0f, kShopTopY + 118.0f, 1.0f, 0.55f, 0.42f, 0.26f, 0.7f * a);

	const int count = Quest::Count + 1;
	for (int i = 0; i < count; i++)
	{
		float y = kRowY0 + kRowH * i;
		bool sel = (i == m_QuestSel);
		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, kShopLeftW - 48.0f, kRowH - 14.0f, 0.32f, 0.09f, 0.06f, 0.85f * a);
		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, 4.0f, kRowH - 14.0f, 0.95f, 0.45f, 0.20f, a);
		if (i == count - 1)
		{
			Hud::DrawTextColor("閉じる", kShopLeftX + 56.0f, y + 6.0f, 34.0f, 0, 0.96f, 0.92f, 0.86f, a, 2);
			continue;
		}
		const Quest::Info& info = Quest::Get(i);
		bool unlocked = Quest::IsUnlocked(i);
		int s = Quest::GetState(i);
		// 種類の札
		float tw = Hud::MeasureText(info.type, 22.0f, 2);
		Hud::DrawFilledRect(kShopLeftX + 52.0f, y + 6.0f, tw + 20.0f, 34.0f, 0.22f, 0.16f, 0.10f, 0.9f * a);
		Hud::DrawTextColor(info.type, kShopLeftX + 62.0f, y + 11.0f, 22.0f, 0, 0.95f, 0.80f, 0.50f, a, 2);
		float dim = (!unlocked || s == Progress::QuestDone) ? 0.45f : 1.0f;
		Hud::DrawTextColor(unlocked ? info.name : "？？？", kShopLeftX + 150.0f, y + 6.0f, 32.0f, 0, 0.96f * dim, 0.92f * dim, 0.86f * dim, a, 2);
		const char* tag = !unlocked ? "まだ受けられない" : Quest::CanReport(i) ? "報告できる" : (s == Progress::QuestActive) ? "受注中" : (s == Progress::QuestDone) ? "完了" : "";
		if (tag[0])
		{
			bool good = Quest::CanReport(i);
			Hud::DrawTextColor(tag, kShopLeftX + kShopLeftW - 56.0f, y + 12.0f, 24.0f, 2, good ? 0.55f : 0.95f, good ? 1.0f : 0.75f, good ? 0.60f : 0.40f, 0.95f * a, 2);
		}
	}

	// ---- 右: 依頼の中身 ----
	Panel(kShopRightX, kShopTopY, kShopRightW, kShopH, a);
	if (m_QuestSel < Quest::Count)
	{
		int q = m_QuestSel;
		const Quest::Info& info = Quest::Get(q);
		bool unlocked = Quest::IsUnlocked(q);
		Hud::DrawTextColor(unlocked ? info.name : "？？？", kShopRightX + 44.0f, kShopTopY + 34.0f, 48.0f, 0, 1.0f, 0.94f, 0.84f, a, 2);
		char buf[160];
		sprintf_s(buf, "依頼主　%s", unlocked ? info.client : "？？？");
		Hud::DrawTextColor(buf, kShopRightX + 44.0f, kShopTopY + 104.0f, 24.0f, 0, 0.80f, 0.70f, 0.55f, a, 2);
		const char* desc = unlocked ? info.desc : "まだ掲示板に貼られていない。物語を進めると受けられるようになる。";
		DrawWrapped(desc, kShopRightX + 44.0f, kShopTopY + 150.0f, 27.0f, kShopRightW - 90.0f, 40.0f, 5, 0.88f, 0.85f, 0.80f, a);
		if (unlocked)
		{
			float sy = kShopTopY + 370.0f;
			Hud::DrawLine(kShopRightX + 30.0f, sy - 14.0f, kShopRightX + kShopRightW - 30.0f, sy - 14.0f, 1.0f, 0.45f, 0.35f, 0.22f, 0.5f * a);
			char prog[96];
			Quest::GetProgressText(q, prog, sizeof(prog));
			sprintf_s(buf, "進み具合　%s", prog);
			Hud::DrawTextColor(buf, kShopRightX + 44.0f, sy, 28.0f, 0, 0.90f, 0.88f, 0.82f, a, 2);
			// 報酬
			char reward[128];
			if (q == Quest::Treasure) sprintf_s(reward, "報酬　宝の中身 ＋ %d ルーン", info.runes);
			else sprintf_s(reward, "報酬　%d ルーン", info.runes);
			if (info.potions > 0) { sprintf_s(buf, "　回復薬 ×%d", info.potions); strcat_s(reward, buf); }
			if (info.hiPotions > 0) { sprintf_s(buf, "　上級回復薬 ×%d", info.hiPotions); strcat_s(reward, buf); }
			Hud::DrawTextColor(reward, kShopRightX + 44.0f, sy + 50.0f, 28.0f, 0, 0.70f, 0.88f, 1.0f, a, 2);
			const char* act = Quest::CanReport(q) ? "E・クリック　報告する" : (Quest::GetState(q) == Progress::QuestNone) ? "E・クリック　受ける" : nullptr;
			if (act) Hud::DrawTextColor(act, kShopRightX + 44.0f, sy + 110.0f, 30.0f, 0, 1.0f, 0.85f, 0.45f, (0.75f + 0.25f * sinf(m_Time * 4.0f)) * a, 2);
		}
	}
	if (m_QuestMessage)
	{
		float my = kShopTopY + kShopH - 150.0f;
		Hud::DrawLine(kShopRightX + 30.0f, my - 20.0f, kShopRightX + kShopRightW - 30.0f, my - 20.0f, 1.0f, 0.55f, 0.42f, 0.26f, 0.6f * a);
		Hud::DrawTextColor(kQuestKeeper, kShopRightX + 44.0f, my, 22.0f, 0, 0.95f, 0.60f, 0.35f, a, 2);
		DrawWrapped(m_QuestMessage, kShopRightX + 44.0f, my + 36.0f, 28.0f, kShopRightW - 90.0f, 38.0f, 2, 0.95f, 0.92f, 0.86f, a);
	}
	Hud::DrawTextColor("W/S・マウス 選ぶ　　Enter・E・クリック 受ける・報告する　　Esc 閉じる", SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 120.0f, 22.0f, 1,
		0.80f, 0.78f, 0.74f, 0.6f * a, 0);
}

// ===========================================================================
// 森のギミック(追加改修・最終強化指示書 4-1章)
//   50 倒木: 押すと根元を軸に回って、すき間が開く(奥に古いレバー)
//   51 壊れた橋: 鉄鉱石2つで釘を作って直す(東の沢の奥へ渡れる)
//   52 古いレバー: 引くと、森の西の岩壁の岩戸(53)が沈んで隠し洞窟が開く
// ===========================================================================
bool TownUI::InteractGimmick(int id)
{
	if (id < 50 || id > 53) return false;
	static Line lines[3];
	static char textBuf[128];
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (AnyGoblinFighting() && id != 53)
	{
		ShowNotice("敵に狙われている。先に追い払おう", 2.0f);
		PlaySoundNg();
		return true;
	}
	switch (id)
	{
	case 50:
		if (Progress::IsLooted(50)) return true;
		Progress::MarkLooted(50);
		FieldMap::StartGimmick(50);
		ShowNotice("倒木を押しのけた。奥に何かある……", 2.2f);
		return true;
	case 51:
		if (Progress::IsLooted(51)) return true;
		if (Progress::GetMaterial(Progress::MatIron) < 2)
		{
			lines[0] = { "壊れた橋", "真ん中の板が外れて、川を渡れない。板そのものは岸に残っている。" };
			sprintf_s(textBuf, "鉄鉱石が2つあれば、釘を作って直せそうだ。(持っている鉄鉱石 %d)", Progress::GetMaterial(Progress::MatIron));
			lines[1] = { "壊れた橋", textBuf };
			BeginLines(lines, 2, After::None);
			if (menuSound) menuSound->PlayConfirm();
			return true;
		}
		Progress::SpendMaterial(Progress::MatIron, 2);
		Progress::MarkLooted(51);
		FieldMap::StartGimmick(51);
		PushItemNotice("鉄鉱石 ×2 を使った");
		lines[0] = { "壊れた橋", "鉄鉱石を石で叩いて釘にし、岸に残っていた板を打ちつけた。" };
		lines[1] = { "壊れた橋", "……これで向こう岸へ渡れる。沢の奥に、何かが光って見える。" };
		BeginLines(lines, 2, After::None);
		PlaySoundOk();
		return true;
	case 52:
		if (Progress::IsLooted(52)) return true;
		Progress::MarkLooted(52);
		FieldMap::StartGimmick(52);
		lines[0] = { "古いレバー", "錆びたレバーを力いっぱい引いた。" };
		lines[1] = { "古いレバー", "……ゴゴゴ、と西の岩壁の方で、重い石の動く音がした。" };
		BeginLines(lines, 2, After::None);
		BattleSound::PlayGlobal(BattleSe::Guard, 0.55f, 0.7f);
		return true;
	default:
		return false;   // 53 岩戸: 閉じている間は「調べる」で文章を出す(ふつうの見る物と同じ)
	}
}

// ===========================================================================
// 持ち物(I キー)と、武器の持ち替え(1～9 キー)
// ===========================================================================
namespace
{
	const char* const kInvTabs[5] = { "武器", "防具", "道具", "素材", "大切な物" };
	// 大切な物(持っている物だけ並べる)
	struct KeyItem { const char* name; const char* desc; };
	int GetKeyItems(KeyItem* out, char (*counts)[48])
	{
		int n = 0;
		auto add = [&](const char* desc) { out[n].name = counts[n]; out[n].desc = desc; n++; };
		int shards = Progress::GetShardCount();
		if (shards > 0 && !Progress::HasVoidKey())
		{
			sprintf_s(counts[n], 48, "封印の欠片(%d/3)", shards);
			add("紫に透ける小さなかけら。三つそろえて、森の古い祭壇へ。");
		}
		if (Progress::HasVoidKey())
		{
			strcpy_s(counts[n], 48, "虚ろの鍵");
			add("虚無の剣聖を倒して手に入れた鍵。森の祭壇の奥、狭間の扉を開く。");
		}
		int crystals = Progress::GetRiftCrystalCount();
		if (crystals > 0 && !Progress::IsLooted(Progress::FlagRiftArmor))
		{
			sprintf_s(counts[n], 48, "記憶の結晶(%d/3)", crystals);
			add("滅びた国の記憶が宿る結晶。狭間の世界の星の祭壇へ還そう。");
		}
		int stones = 0;
		for (int i = 27; i <= 31; i++) if (Progress::IsLooted(i)) stones++;
		if (stones > 0 && !Progress::IsLooted(Progress::FlagKidReward))
		{
			sprintf_s(counts[n], 48, "光る石(%d/5)", stones);
			add("交易都市の少年ティムの宝物。全部見つけたら届けてあげよう。");
		}
		if (Progress::GetTitle())
		{
			sprintf_s(counts[n], 48, "称号「%s」", Progress::GetTitle());
			add("王国最強の剣士を越えた証。");
		}
		return n;
	}
}

void TownUI::BuildInventoryRows()
{
	m_InvRowN = 0;
	auto push = [&](int i) { if (m_InvRowN < 16) m_InvRows[m_InvRowN++] = i; };
	switch (m_InvTab)
	{
	case 0: for (int i = 0; i < Progress::WeaponCount; i++) if (Progress::IsOwned(i)) push(i); break;
	case 1: for (int i = 0; i < Progress::ArmorCount; i++) if (Progress::IsArmorOwned(i)) push(i); break;
	case 2: for (int i = 0; i < Progress::ItemCount; i++) push(i); break;
	case 3: for (int i = 0; i < Progress::MaterialCount; i++) push(i); break;
	default:
	{
		KeyItem items[8];
		char counts[8][48];
		int n = GetKeyItems(items, counts);
		for (int i = 0; i < n; i++) push(i);
		break;
	}
	}
	if (m_InvSel >= m_InvRowN) m_InvSel = (m_InvRowN > 0) ? m_InvRowN - 1 : 0;
}

void TownUI::InventorySelect()
{
	if (m_InvSel < 0 || m_InvSel >= m_InvRowN) return;
	int index = m_InvRows[m_InvSel];
	char buf[96];
	if (m_InvTab == 0)
	{
		if (Progress::GetEquipped() == index) { PlaySoundNg(); return; }
		Progress::Equip(index);
		sprintf_s(buf, "%s を装備した", Progress::GetWeaponInfo(index).name);
		ShowNotice(buf, 1.6f);
		PlaySoundOk();
	}
	else if (m_InvTab == 1)
	{
		if (Progress::GetArmorEquipped() == index) { PlaySoundNg(); return; }
		Progress::EquipArmor(index);
		sprintf_s(buf, "%s を装備した", Progress::GetArmorInfo(index).name);
		ShowNotice(buf, 1.6f);
		PlaySoundOk();
	}
}

void TownUI::UpdateInventory()
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();
	if (m_ModeTime < 0.1f) return;
	if (Input::GetKeyTrigger('I') || Input::GetKeyTrigger(VK_ESCAPE) || Input::GetKeyTrigger(VK_BACK))
	{
		if (menuSound) menuSound->PlayMove();
		SetMode(Mode::Free);
		return;
	}
	int mx = Input::GetMouseX(), my = Input::GetMouseY();
	bool mouseMoved = (abs(mx - m_LastMouseX) > 2 || abs(my - m_LastMouseY) > 2);
	m_LastMouseX = mx;
	m_LastMouseY = my;
	bool click = Input::GetMouseLeftTrigger();
	// 札(タブ): A/D・←→・クリック
	int tab = m_InvTab;
	if (Input::GetKeyTrigger('A') || Input::GetKeyTrigger(VK_LEFT)) tab = (tab + 4) % 5;
	if (Input::GetKeyTrigger('D') || Input::GetKeyTrigger(VK_RIGHT)) tab = (tab + 1) % 5;
	for (int i = 0; i < 5; i++)
	{
		float x = kShopLeftX + 30.0f + i * 148.0f, y = kShopTopY + 96.0f;
		if (click && mx >= x && mx <= x + 140.0f && my >= y && my <= y + 48.0f) tab = i;
	}
	if (tab != m_InvTab)
	{
		m_InvTab = tab;
		m_InvSel = 0;
		BuildInventoryRows();
		if (menuSound) menuSound->PlayMove();
		return;
	}
	BuildInventoryRows();   // 持ち替え・数の変化をすぐ映す
	// 一覧: W/S・マウス
	for (int i = 0; i < m_InvRowN; i++)
	{
		float y = kRowY0 + 20.0f + kRowH * i;
		bool over = mx >= kShopLeftX && mx <= kShopLeftX + kShopLeftW && my >= y - 8 && my <= y + kRowH - 14;
		if (over && mouseMoved && m_InvSel != i) { m_InvSel = i; if (menuSound) menuSound->PlayMove(); }
		if (over && click) { m_InvSel = i; InventorySelect(); return; }
	}
	if (m_InvRowN > 0)
	{
		if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP)) { m_InvSel = (m_InvSel + m_InvRowN - 1) % m_InvRowN; if (menuSound) menuSound->PlayMove(); }
		if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN)) { m_InvSel = (m_InvSel + 1) % m_InvRowN; if (menuSound) menuSound->PlayMove(); }
	}
	if (ConfirmPressed()) InventorySelect();
	// T: 外見(最終形態 / 防具の見た目)
	if (Input::GetKeyTrigger('T'))
	{
		if (Progress::IsFinalArmor(Progress::GetArmorEquipped()))
		{
			ShowNotice("最終装備を着ている間は、黒鉄の最終形態の姿", 1.8f);
			PlaySoundNg();
		}
		else if (!Progress::IsAwakenedOutfitUnlocked())
		{
			ShowNotice("最終形態の姿は、最終装備を着るかクリア後に選べる", 1.8f);
			PlaySoundNg();
		}
		else
		{
			bool awaken = Progress::GetOutfit() != Progress::OutfitAwakened;
			Progress::SetOutfit(awaken ? Progress::OutfitAwakened : Progress::OutfitArmor);
			ShowNotice(awaken ? "外見：黒鉄の最終形態" : "外見：防具の見た目", 1.4f);
			if (menuSound) menuSound->PlayConfirm();
		}
	}
}

void TownUI::DrawInventory()
{
	if (m_Mode != Mode::Inventory) return;
	float a = Smooth(m_ModeTime / 0.2f);
	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, 0.5f * a);
	char buf[128];

	// ---- 左: 札と一覧 ----
	Panel(kShopLeftX, kShopTopY, kShopLeftW, kShopH, a);
	Hud::DrawTextColor("持ち物", kShopLeftX + 40.0f, kShopTopY + 24.0f, 44.0f, 0, 1.0f, 0.90f, 0.75f, a, 2);
	sprintf_s(buf, "%d ルーン", Progress::GetRunes());
	Hud::DrawTextColor(buf, kShopLeftX + kShopLeftW - 40.0f, kShopTopY + 40.0f, 28.0f, 2, 0.70f, 0.88f, 1.0f, a, 2);
	for (int i = 0; i < 5; i++)
	{
		float x = kShopLeftX + 30.0f + i * 148.0f, y = kShopTopY + 96.0f;
		bool sel = (i == m_InvTab);
		Hud::DrawFilledRect(x, y, 140.0f, 48.0f, sel ? 0.32f : 0.10f, sel ? 0.09f : 0.09f, sel ? 0.06f : 0.10f, 0.9f * a);
		Hud::DrawTextColor(kInvTabs[i], x + 70.0f, y + 9.0f, 26.0f, 1, sel ? 1.0f : 0.65f, sel ? 0.92f : 0.62f, sel ? 0.80f : 0.58f, a, 2);
	}
	KeyItem keys[8];
	char counts[8][48];
	int keyN = (m_InvTab == 4) ? GetKeyItems(keys, counts) : 0;
	if (m_InvRowN == 0)
	{
		Hud::DrawTextColor(m_InvTab == 4 ? "まだ何も持っていない" : "なし", kShopLeftX + 56.0f, kRowY0 + 26.0f, 30.0f, 0, 0.6f, 0.6f, 0.6f, a, 2);
	}
	for (int i = 0; i < m_InvRowN; i++)
	{
		int index = m_InvRows[i];
		float y = kRowY0 + 20.0f + kRowH * i;
		bool sel = (i == m_InvSel);
		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, kShopLeftW - 48.0f, kRowH - 14.0f, 0.32f, 0.09f, 0.06f, 0.85f * a);
		if (sel) Hud::DrawFilledRect(kShopLeftX + 24.0f, y - 8.0f, 4.0f, kRowH - 14.0f, 0.95f, 0.45f, 0.20f, a);
		const char* tag = nullptr;
		char right[48] = "";
		if (m_InvTab == 0)
		{
			int lv = Progress::GetWeaponLevel(index);
			if (lv > 0) sprintf_s(buf, "%s +%d", Progress::GetWeaponInfo(index).name, lv);
			else strcpy_s(buf, Progress::GetWeaponInfo(index).name);
			sprintf_s(right, "攻撃 %d", Progress::GetEnhancedAttack(index));
			if (Progress::GetEquipped() == index) tag = "装備中";
			// 持ち替えのキー(1～9)
			char num[8];
			sprintf_s(num, "%d", i + 1);
			Hud::DrawTextColor(num, kShopLeftX + 40.0f, y + 12.0f, 22.0f, 1, 0.75f, 0.70f, 0.60f, 0.8f * a, 2);
		}
		else if (m_InvTab == 1)
		{
			strcpy_s(buf, Progress::GetArmorInfo(index).name);
			sprintf_s(right, "防御 %d", Progress::GetArmorInfo(index).defense);
			if (Progress::GetArmorEquipped() == index) tag = "装備中";
		}
		else if (m_InvTab == 2) { strcpy_s(buf, Progress::GetItemInfo(index).name); sprintf_s(right, "×%d", Progress::GetItemCount(index)); }
		else if (m_InvTab == 3) { strcpy_s(buf, Progress::GetMaterialInfo(index).name); sprintf_s(right, "×%d", Progress::GetMaterial(index)); }
		else strcpy_s(buf, index < keyN ? keys[index].name : "");
		Hud::DrawTextColor(buf, kShopLeftX + 64.0f, y + 6.0f, 32.0f, 0, 0.96f, 0.92f, 0.86f, a, 2);
		if (right[0]) Hud::DrawTextColor(right, kShopLeftX + kShopLeftW - 56.0f, y + 10.0f, 28.0f, 2, 0.70f, 0.88f, 1.0f, a, 2);
		if (tag) Hud::DrawTextColor(tag, kShopLeftX + 440.0f, y + 14.0f, 22.0f, 0, 0.95f, 0.75f, 0.40f, 0.9f * a, 2);
	}

	// ---- 右: いまの装備と、選んだ物の説明 ----
	Panel(kShopRightX, kShopTopY, kShopRightW, kShopH, a);
	Hud::DrawTextColor("いまの装備", kShopRightX + 44.0f, kShopTopY + 28.0f, 26.0f, 0, 0.85f, 0.55f, 0.30f, a, 2);
	int ew = Progress::GetEquipped();
	int lv = Progress::GetWeaponLevel(ew);
	if (lv > 0) sprintf_s(buf, "武器　%s +%d　(攻撃 %d)", Progress::GetWeaponInfo(ew).name, lv, Progress::GetEnhancedAttack(ew));
	else sprintf_s(buf, "武器　%s　(攻撃 %d)", Progress::GetWeaponInfo(ew).name, Progress::GetEnhancedAttack(ew));
	Hud::DrawTextColor(buf, kShopRightX + 44.0f, kShopTopY + 70.0f, 30.0f, 0, 0.96f, 0.92f, 0.86f, a, 2);
	const Progress::ArmorInfo& ea = Progress::GetEquippedArmorInfo();
	sprintf_s(buf, "防具　%s　(防御 %d / ダメージ -%d%%)", ea.name, ea.defense, (int)(ea.damageCut * 100.0f + 0.5f));
	Hud::DrawTextColor(buf, kShopRightX + 44.0f, kShopTopY + 114.0f, 30.0f, 0, 0.96f, 0.92f, 0.86f, a, 2);
	sprintf_s(buf, "必殺技　%s", Progress::GetSpecialInfo(Progress::GetSelectedSpecial()).name);
	Hud::DrawTextColor(buf, kShopRightX + 44.0f, kShopTopY + 158.0f, 26.0f, 0, 0.85f, 0.82f, 0.76f, a, 2);
	sprintf_s(buf, "外見　%s(T で切り替え)", Progress::GetOutfit() == Progress::OutfitAwakened ? "黒鉄の最終形態" : "防具の見た目");
	Hud::DrawTextColor(buf, kShopRightX + 44.0f, kShopTopY + 198.0f, 26.0f, 0, 0.85f, 0.82f, 0.76f, a, 2);
	Hud::DrawLine(kShopRightX + 30.0f, kShopTopY + 250.0f, kShopRightX + kShopRightW - 30.0f, kShopTopY + 250.0f, 1.0f, 0.55f, 0.42f, 0.26f, 0.6f * a);
	if (m_InvSel < m_InvRowN)
	{
		int index = m_InvRows[m_InvSel];
		const char* name = "";
		const char* desc = "";
		if (m_InvTab == 0) { name = Progress::GetWeaponInfo(index).name; desc = Progress::GetWeaponInfo(index).desc; }
		else if (m_InvTab == 1) { name = Progress::GetArmorInfo(index).name; desc = Progress::GetArmorInfo(index).desc; }
		else if (m_InvTab == 2) { name = Progress::GetItemInfo(index).name; desc = Progress::GetItemInfo(index).desc; }
		else if (m_InvTab == 3) { name = Progress::GetMaterialInfo(index).name; desc = Progress::GetMaterialInfo(index).desc; }
		else if (index < keyN) { name = keys[index].name; desc = keys[index].desc; }
		Hud::DrawTextColor(name, kShopRightX + 44.0f, kShopTopY + 280.0f, 44.0f, 0, 1.0f, 0.94f, 0.84f, a, 2);
		char lines[3][128];
		int n = SplitSentences(desc, lines, 3);
		for (int i = 0; i < n; i++) Hud::DrawTextColor(lines[i], kShopRightX + 44.0f, kShopTopY + 360.0f + i * 42.0f, 28.0f, 0, 0.86f, 0.83f, 0.78f, a, 2);
		if (m_InvTab <= 1)
		{
			bool equipped = (m_InvTab == 0) ? Progress::GetEquipped() == index : Progress::GetArmorEquipped() == index;
			Hud::DrawTextColor(equipped ? "装備中" : "E・クリック　すぐに装備する", kShopRightX + 44.0f, kShopTopY + 520.0f, 30.0f, 0,
				equipped ? 0.95f : 1.0f, equipped ? 0.75f : 0.85f, equipped ? 0.40f : 0.45f, a, 2);
		}
	}
	Hud::DrawTextColor("A/D 札を切り替え　　W/S・マウス 選ぶ　　E・クリック 装備　　T 外見　　I・Esc 閉じる",
		SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 120.0f, 22.0f, 1, 0.80f, 0.78f, 0.74f, 0.6f * a, 0);
}

void TownUI::UpdateHotbar()
{
	// 1～9: 持っている武器の n 番目に持ち替える(攻撃の途中でも次の一振りから)
	int owned[16], n = 0;
	for (int i = 0; i < Progress::WeaponCount && n < 16; i++) if (Progress::IsOwned(i)) owned[n++] = i;
	for (int k = 0; k < 9 && k < n; k++)
	{
		if (!Input::GetKeyTrigger('1' + k)) continue;
		if (Progress::GetEquipped() == owned[k]) return;
		Progress::Equip(owned[k]);
		char buf[64];
		sprintf_s(buf, "%s に持ち替えた", Progress::GetWeaponInfo(owned[k]).name);
		ShowNotice(buf, 1.2f);
		BattleSound::PlayGlobal(BattleSe::Guard, 1.5f, 0.3f);
		return;
	}
}

namespace
{
	// 持ち物の列の剣の絵(武器ごとの刃・縁・鍔の色と太さ。Player の剣の色と同じ)
	struct WeaponIcon { XMFLOAT3 blade, edge, guard; float width; };
	const WeaponIcon kWeaponIcons[] =
	{
		{ { 0.86f, 0.88f, 0.92f }, { 0.98f, 0.99f, 1.00f }, { 0.62f, 0.44f, 0.20f }, 4.0f },   // 剣
		{ { 0.82f, 0.86f, 0.94f }, { 0.98f, 0.99f, 1.00f }, { 0.85f, 0.68f, 0.22f }, 6.5f },   // 大剣
		{ { 0.80f, 0.86f, 0.98f }, { 0.75f, 0.85f, 1.00f }, { 0.92f, 0.74f, 0.28f }, 4.5f },   // 騎士の長剣
		{ { 0.22f, 0.20f, 0.23f }, { 0.95f, 0.30f, 0.15f }, { 0.35f, 0.31f, 0.33f }, 7.0f },   // 黒鉄の大剣
		{ { 0.95f, 0.93f, 0.82f }, { 1.00f, 0.92f, 0.60f }, { 0.98f, 0.80f, 0.30f }, 5.0f },   // 聖剣アストレア
		{ { 0.40f, 0.39f, 0.42f }, { 1.00f, 0.55f, 0.15f }, { 0.40f, 0.35f, 0.30f }, 7.5f },   // 破城の大剣
		{ { 0.16f, 0.12f, 0.26f }, { 0.70f, 0.70f, 1.00f }, { 0.78f, 0.74f, 0.96f }, 5.0f },   // 虚空剣ヌル
	};

	// 斜め(左下 → 右上)の剣を描く。s = 大きさ(1 で 74px の枠に収まる)
	void DrawSwordIcon(int weapon, float cx, float cy, float s, float alpha)
	{
		const WeaponIcon& ic = kWeaponIcons[(weapon >= 0 && weapon < 7) ? weapon : 0];
		const float dx = 0.7071f, dy = -0.7071f;   // 刃の向き(右上)
		const float nx = 0.7071f, ny = 0.7071f;    // 横
		float w = ic.width * s;
		float bx = cx - dx * 9.0f * s, by = cy - dy * 9.0f * s;     // 刃の根元
		float tx = cx + dx * 22.0f * s, ty = cy + dy * 22.0f * s;   // 刃の先の手前
		float xs[5] = { bx + nx * w, tx + nx * w * 0.8f, tx + dx * 7.0f * s, tx - nx * w * 0.8f, bx - nx * w };
		float ys[5] = { by + ny * w, ty + ny * w * 0.8f, ty + dy * 7.0f * s, ty - ny * w * 0.8f, by - ny * w };
		Hud::DrawFilledPolygon(xs, ys, 5, ic.blade.x, ic.blade.y, ic.blade.z, alpha);
		Hud::DrawLine(bx, by, tx + dx * 6.0f * s, ty + dy * 6.0f * s, 1.6f * s, ic.edge.x, ic.edge.y, ic.edge.z, alpha);
		// 鍔・柄・柄頭
		Hud::DrawLine(bx + nx * 10.0f * s, by + ny * 10.0f * s, bx - nx * 10.0f * s, by - ny * 10.0f * s, 4.0f * s, ic.guard.x, ic.guard.y, ic.guard.z, alpha);
		float gx = bx - dx * 12.0f * s, gy = by - dy * 12.0f * s;
		Hud::DrawLine(bx, by, gx, gy, 4.0f * s, 0.30f, 0.18f, 0.10f, alpha);
		Hud::DrawFilledEllipse(gx - dx * 2.0f * s, gy - dy * 2.0f * s, 3.2f * s, 3.2f * s, ic.guard.x, ic.guard.y, ic.guard.z, alpha);
	}
}

void TownUI::DrawHotbar()
{
	// 画面の下の真ん中: 持っている武器の列(マイクラの持ち物の列のように)。番号キーで持ち替え、装備中の枠は金色
	int owned[16], n = 0;
	for (int i = 0; i < Progress::WeaponCount && n < 9; i++) if (Progress::IsOwned(i)) owned[n++] = i;
	if (n <= 1) return;
	const float slot = 74.0f, gap = 6.0f;
	float total = n * slot + (n - 1) * gap;
	float x0 = SCREEN_WIDTH * 0.5f - total * 0.5f, y = SCREEN_HEIGHT - 134.0f;
	// 列の下地
	Hud::DrawFilledRect(x0 - 8.0f, y - 8.0f, total + 16.0f, slot + 16.0f, 0.02f, 0.02f, 0.03f, 0.55f);
	int equippedSlot = -1;
	for (int k = 0; k < n; k++)
	{
		bool eq = Progress::GetEquipped() == owned[k];
		if (eq) equippedSlot = k;
		float sx = x0 + k * (slot + gap);
		Hud::DrawFilledRect(sx, y, slot, slot, eq ? 0.22f : 0.08f, eq ? 0.14f : 0.08f, eq ? 0.08f : 0.09f, eq ? 0.92f : 0.80f);
		// 枠(装備中は金色で太く)
		float lw = eq ? 3.0f : 1.0f;
		float r = eq ? 1.0f : 0.45f, g = eq ? 0.78f : 0.38f, b = eq ? 0.32f : 0.30f;
		Hud::DrawLine(sx, y, sx + slot, y, lw, r, g, b, 1.0f);
		Hud::DrawLine(sx, y + slot, sx + slot, y + slot, lw, r, g, b, 1.0f);
		Hud::DrawLine(sx, y, sx, y + slot, lw, r, g, b, 1.0f);
		Hud::DrawLine(sx + slot, y, sx + slot, y + slot, lw, r, g, b, 1.0f);
		DrawSwordIcon(owned[k], sx + slot * 0.5f + 2.0f, y + slot * 0.5f + 2.0f, 0.95f, eq ? 1.0f : 0.75f);
		char num[8];
		sprintf_s(num, "%d", k + 1);
		Hud::DrawTextColor(num, sx + 6.0f, y + 2.0f, 18.0f, 0, 0.92f, 0.86f, 0.70f, 0.9f, 0);
		int lv = Progress::GetWeaponLevel(owned[k]);
		if (lv > 0)
		{
			sprintf_s(num, "+%d", lv);
			Hud::DrawTextColor(num, sx + slot - 6.0f, y + slot - 24.0f, 18.0f, 2, 0.60f, 0.90f, 1.0f, 0.95f, 0);
		}
	}
	// 装備中の武器の名前(列の上)
	if (equippedSlot >= 0)
	{
		char buf[64];
		int w = owned[equippedSlot];
		int lv = Progress::GetWeaponLevel(w);
		if (lv > 0) sprintf_s(buf, "%s +%d", Progress::GetWeaponInfo(w).name, lv);
		else sprintf_s(buf, "%s", Progress::GetWeaponInfo(w).name);
		Hud::DrawTextColor(buf, SCREEN_WIDTH * 0.5f, y - 44.0f, 24.0f, 1, 1.0f, 0.92f, 0.80f, 0.95f, 2);
	}
}
