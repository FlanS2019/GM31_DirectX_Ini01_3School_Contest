// townUI.h
// DREADBLADE: 町の操作と画面表示(ストーリー・町・装備成長システム仕様書 4章・7章・11章)。
//   - 自由行動: 近くの人に「E 話す」。建物の名前を頭上に表示。左上に目的、右上にルーン・持ち物・装備
//   - 会話: 下の窓に名前と台詞(1文字ずつ表示)。E・Enter・クリックで次へ
//   - 店: 左に商品一覧、右に説明・性能・価格。ルーンが足りない品は暗く表示。購入の確認 → 装備するか選ぶ
//   - 門番: 出発の確認(はい/いいえ) → 戦闘シーンへ
// 町長の話や店の品ぞろえは、物語の段階(Progress::GetStory())で変わる。
// DREADBLADE(探索): 町の外・森・家の中でも使う。宝箱・棚・本を「E 調べる」、出入口を「E 入る」。
//   拾った物は画面の右に小さく出す。場所が変わると場所の名前を出す。町の外では体力も出す。
#pragma once

#include "gameObject.h"
#include "townMap.h"
#include <vector>

class TownUI : public GameObject
{
public:
	enum class Mode
	{
		Free,     // 歩き回れる
		Talk,     // 会話中
		Shop,     // 店
		Depart,   // 出発の確認
		DebugStage, // デバッグ: ステージを選んでボス戦へ(F10)
		Quest,    // 依頼所の掲示板(依頼を受ける・報告する)
		Map,      // 全体の地図(M キー)
		Inventory,// 持ち物(I キー): 武器・防具をすぐ持ち替えられる
	};

	// 会話が終わった後にすること
	enum class After
	{
		None,
		MayorPrologue,   // 支度金を受け取り、出発できるようになる
		MayorReport,     // その段階の報告を聞いた
		OpenWeaponShop,
		OpenItemShop,
		DepartConfirm,
		InnRest,         // 宿屋で休む(記録する)
		KidReward,       // 少年ティムのお礼(光る石を全部届けた)
		SecretConfirm,   // 古い祭壇: 欠片がそろった → 裏ボスへ挑むか確かめる
	};

	struct Line
	{
		const char* speaker;
		const char* text;
	};

private:
	Mode m_Mode = Mode::Free;
	float m_Time = 0.0f;
	float m_ModeTime = 0.0f;
	float m_EscCooldown = 0.0f;   // 店を閉じた直後にポーズが開かないように

	// 近くで話しかけられる人(-1 = いない)
	int m_Focus = -1;
	// 近くの調べられる物・出入口(配置ファイルの番号。-1 = ない)
	int m_InteractFocus = -1;
	int m_ExitFocus = -1;
	float m_DeadTimer = 0.0f;

	// 会話
	std::vector<Line> m_Lines;
	int m_LineIndex = 0;
	float m_TypeTime = 0.0f;
	After m_After = After::None;

	// 店
	int m_ShopType = 0;          // 0=武器屋 / 1=道具屋 / 2=防具屋 / 3=剣術師範 / 4=鍛冶屋 / 5=珍品商(素材)
	int m_ShopSel = 0;
	int m_Confirm = 0;           // 0=なし / 1=買う? / 2=装備する? / 3=買った後に装備する? / 4=武器を売る? / 5=素材を売る?
	int m_ConfirmSel = 0;
	const char* m_ShopMessage = nullptr;
	int m_LastMouseX = -1;
	int m_LastMouseY = -1;

	// 出発の確認
	int m_DepartSel = 1;
	int m_DebugSel = 0;
	bool m_DepartFromGate = false;   // 森の奥の封印の門から(false = 町の門番の近道)
	bool m_DepartSecret = false;     // 古い祭壇: 裏ボス「虚無の剣聖」へ挑む確認

	// 持ち物(0 武器 / 1 防具 / 2 道具 / 3 素材 / 4 大切な物)
	int m_InvTab = 0;
	int m_InvSel = 0;
	int m_InvRows[16] = {};
	int m_InvRowN = 0;
	void BuildInventoryRows();
	void UpdateInventory();
	void DrawInventory();
	void InventorySelect();
	void UpdateHotbar();       // 1～9 キーで武器を持ち替える(マイクラの持ち物の列のように)
	void DrawHotbar();

	// 依頼所
	int m_QuestSel = 0;
	const char* m_QuestMessage = nullptr;

	// 画面中央の通知
	char m_Notice[96] = {};
	float m_NoticeTimer = 0.0f;

	static char s_Arrival[96];   // 町に戻った時に出す一言(戦闘シーンから設定する)

	// 拾った物の通知(右側に縦に並べる)
	struct ItemNotice { char text[64]; float timer; };
	static ItemNotice s_ItemNotices[5];
	// 場所の名前
	static char s_AreaTitle[64];
	static char s_AreaSub[96];
	static float s_AreaTimer;

	void FindInteraction();
	void Interact(int index);
	bool InteractSecret(int id);   // 裏ボス・狭間の世界の調べ物(扱ったら true)
	bool InteractGather(int index);   // 素材の採れる場所・依頼の宝(扱ったら true)
	bool InteractGimmick(int id);     // 森のギミック: 倒木・壊れた橋・古いレバー・岩戸(扱ったら true)
	void UpdateRunQuest();         // 依頼「森の駆け抜け」の計測
	void DrawRunTimer();
	void DrawQuestTracker();
	void DrawInteractPrompt();
	void DrawItemNotices();
	void DrawAreaTitle();
	void DrawHealth();

	TownMap* Map() const;
	void SetMode(Mode mode);
	void UpdateFree();
	void UpdateTalk();
	void UpdateShop();
	void UpdateDepart();
	void UpdateDebugStage();
	void OpenQuestBoard();
	void UpdateQuest();
	void DrawQuest();
	void QuestSelect();
	void StartTalk(const TownMap::Npc& npc);
	void BeginLines(const Line* lines, int count, After after);
	void FinishTalk();
	// 武器屋(0)・防具屋(2)の品物を同じ形で扱う(道具屋は 1)
	struct Gear
	{
		const char* name;
		const char* desc;
		int price;
		int unlockStory;
		bool owned;
		bool equipped;
	};
	bool IsGearShop() const { return m_ShopType != 1 && m_ShopType != 5; }
	bool IsMaterialShop() const { return m_ShopType == 5; }
	// 店に並べる品(表の番号)。街ごとに品ぞろえが違う。鍛冶屋は持っている武器
	int m_ShopRows[16] = {};
	int m_ShopRowN = 0;
	int RowItem(int row) const { return (row >= 0 && row < m_ShopRowN) ? m_ShopRows[row] : 0; }
	Gear GetGear(int row) const;
	void GiveGear(int row);
	void EquipGear(int row);
	void DrawGearStats(float sy, float a) const;
	void OpenShop(int type);
	int ShopRowCount() const;
	bool ShopRowLocked(int row) const;
	void ShopSelect();
	void ShowNotice(const char* text, float duration);
	static bool AnyGoblinFighting();   // 戦っている(追ってくる・攻撃中の)ゴブリンがいるか
	bool ConfirmPressed() const;

	void DrawHud();
	void DrawLabels();
	void DrawPrompt();
	void DrawTalk();
	void DrawShop();
	void DrawDepart();
	void DrawDebugStage();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	Mode GetMode() const { return m_Mode; }
	static void SetArrivalMessage(const char* text);
	static void PushItemNotice(const char* text);
	static void ShowAreaTitle(const char* title, const char* sub);
};
