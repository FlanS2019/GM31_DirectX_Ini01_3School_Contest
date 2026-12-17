// progress.h
// DREADBLADE: 冒険の進み具合と持ち物(ストーリー・町・装備成長システム仕様書 6章・8章・10章)。
//   - 通貨「ルーン」: 敵を倒す・中ボス・ステージクリアで増え、町の店で使う
//   - 回復薬: 道具屋で買う / 敵がまれに落とす。戦闘中に F キーで使う
//   - 武器: 剣(初期装備)・大剣(武器屋で購入)。武器ごとに攻撃速度・威力・見た目が変わる
//   - 物語の段階: 町長との会話やステージクリアで進み、町の台詞・店の品ぞろえ・行き先が変わる
// 今回は1回のプレイの中だけで持つ(セーブ・ロードは次の段階で追加する)。
#pragma once

#include "main.h"

class Progress
{
public:
	// ---- 武器 ----
	enum Weapon
	{
		Sword = 0,   // 剣: 攻撃速度と威力のバランスが良い(初期武器)
		Greatsword,  // 大剣: 遅いが高威力、体勢を崩しやすい
		KnightSword, // 騎士の長剣: 剣の上位(神殿へ向かう頃に入荷)
		BlackCleaver,// 黒鉄の大剣: 大剣の上位(封印の間へ向かう頃に入荷)
		HolySword,   // 聖剣アストレア: 交易都市の最上位の剣(ラスボス戦向け)
		SiegeBlade,  // 破城の大剣: 交易都市の最上位の大剣(ラスボス戦向け)
		VoidSword,   // 虚空剣ヌル: 裏ボス「虚無の剣聖」を倒すと手に入る限定の剣(店には並ばない)
		WeaponCount
	};
	struct WeaponInfo
	{
		const char* name;
		const char* desc;
		int price;
		int attack;          // 画面に出す攻撃力の目安
		float speed;         // 攻撃モーションの速さ(1.0=大剣の基準)
		float damage;        // ダメージ倍率
		float breakMul;      // 体勢崩し倍率
		float bladeLength;   // 見た目(当たり判定も刃の長さで変わる)
		float bladeWidth;
		float bladeThickness;
		float gripLength;
		const char* speedText;
		int unlockStory;     // 店に並ぶ物語の段階(Story)
		bool heavy;          // 大剣の仲間(見た目・今後の必殺技の演出の分け方に使う)
		int shopMask;        // 並ぶ店: 1 = 最後の町 / 2 = 交易都市 / 3 = 両方
	};

	// ---- 防具(追加改修・最終強化指示書 5章) ----
	enum Armor
	{
		TravelerClothes = 0, // 旅人の服(初期)
		LeatherArmor,        // 革の鎧
		ChainMail,           // 鋼の鎖帷子
		KnightPlate,         // 騎士の鎧
		DragonScale,         // 竜鱗の鎧(交易都市)
		HolyPlate,           // 聖騎士の鎧(交易都市・ラスボス戦向け)
		StarCloak,           // 星霜の外套: 狭間の世界の祭壇で手に入る限定の防具(店には並ばない)
		ArmorCount
	};
	struct ArmorInfo
	{
		const char* name;
		const char* desc;
		int price;
		int defense;         // 画面に出す防御力
		float damageCut;     // 受けるダメージを減らす割合(0.2 = 20%減)
		int unlockStory;
		// 見た目(ブロックの色)
		XMFLOAT4 torso, sleeve, trim, legs, boots;
		int shopMask;        // 並ぶ店: 1 = 最後の町 / 2 = 交易都市 / 3 = 両方
	};

	// ---- 道具 ----
	enum Item
	{
		Potion = 0,  // 回復薬: 最大HPの35%回復
		HiPotion,    // 上級回復薬: 最大HPの70%回復
		ItemCount
	};
	struct ItemInfo
	{
		const char* name;
		const char* desc;
		int price;
		float healRatio;
	};

	// ---- 素材(追加改修・最終強化指示書 4-2・4-4・5章)。採掘・壊せる木箱・ゴブリン・狭間の世界で手に入り、鍛冶と依頼に使う ----
	enum Material
	{
		MatIron = 0,    // 鉄鉱石: 森や草原の岩から掘る
		MatFang,        // ゴブリンの牙: ゴブリンが落とす
		MatBark,        // 霊木の樹皮: 森の奥の白い大樹から剥がす
		MatStardust,    // 星屑の結晶: 狭間の世界で手に入る
		MaterialCount
	};
	struct MaterialInfo
	{
		const char* name;
		const char* desc;
		int price;      // 珍品商で買う値段
	};

	// ---- 必殺技(R キー)。剣術師範から習い、1つを選んで使う(追加改修・最終強化指示書 6章) ----
	enum Special
	{
		SpecialBasic = 0,    // 黒鉄の連斬: 今までの必殺技(初期)
		SpecialPlus,         // 黒鉄の連斬・極: 今までの技の強化版(追い打ちの斬撃と衝撃波が加わる)
		SpecialRuinBreak,    // ルイン・ブレイク: 剣のエネルギー体で囲んで貫き、最後に一閃
		SpecialCannon,       // 星墜の砲撃: 頭上の空に巨大な砲台を呼び、標的へ光線を撃ち下ろす
		SpecialCount
	};
	struct SpecialInfo
	{
		const char* name;
		const char* desc;
		int price;
		int unlockStory;
		int power;           // 画面に出す威力の目安(1～5)
	};

	// ---- 物語の段階(町長との会話・ステージクリアで進む) ----
	enum Story
	{
		Prologue = 0,      // 町で目覚めた。町長に話を聞く
		ToStage1,          // 崩れた採掘場へ
		ToStage2,          // 採掘場の核を取り戻した → 古代遺跡の神殿へ
		ToFinal,           // 神殿の核を取り戻した → 封印の間へ
		Ending,            // ラスボスを倒した
	};

private:
	static int s_Runes;
	static int s_Items[ItemCount];
	static bool s_Owned[WeaponCount];
	static int s_Equipped;
	static bool s_ArmorOwned[ArmorCount];
	static int s_WeaponLevel[WeaponCount];   // 鍛冶屋で鍛えた段階(0～kMaxWeaponLevel)
	static bool s_SpecialOwned[SpecialCount];
	static int s_SpecialSelected;
	static int s_Outfit;                    // 外見: 0 = 防具の見た目 / 1 = 黒鉄の最終形態(クリア後に T で選べる。最終装備は着るといつもこの姿)
	static int s_Materials[MaterialCount];  // 素材の数
	static int s_Quests[8];                 // 依頼の状態(QuestState)
	static int s_QuestKills;                // 討伐の依頼を受けてから倒したゴブリンの数
	static int s_ArmorEquipped;
	static int s_Story;
	static bool s_MayorHeard[Ending + 1];  // その段階の町長の話を聞いたか(報酬の二重受け取り防止にも使う)
	static bool s_Looted[64];              // 開けた宝箱・調べた棚(番号は loot.cpp の表)
	static bool s_Discovered[8];           // 訪れた場所(初めて来た時だけ名前を大きく出す)
	static int s_LastGain;                 // 直前に増えたルーン(画面の「+N」用)
	static float s_PlayTime;               // 遊んだ時間(秒。セーブに残す)
	static float s_GainTimer;

public:
	static void NewGame();

	// ---- セーブ・ロード(save.cpp)。中身は数と配列だけ(形を変えたら save.cpp の版番号を上げる) ----
	struct Snapshot
	{
		int runes;
		int items[8];
		bool owned[16];
		int equipped;
		bool armorOwned[16];
		int armorEquipped;
		bool specialOwned[16];
		int specialSelected;
		int story;
		bool mayorHeard[8];
		bool looted[64];
		bool discovered[8];
		float playTime;
	};
	static void Export(Snapshot& out);
	static void Import(const Snapshot& in);   // 範囲外の値は直して取り込む(壊れたデータで落ちないように)
	// セーブの版2で増えた分(版1のデータを読んだ時は全部 0)
	struct SnapshotExt
	{
		int weaponLevel[16];
		int reserved[16];
	};
	static void ExportExt(SnapshotExt& out);
	static void ImportExt(const SnapshotExt& in);
	static float GetPlayTime() { return s_PlayTime; }
	static void AddPlayTime(float dt) { s_PlayTime += dt; }
	// デバッグ: 物語の段階を直接決める(ステージ選択用)
	static void DebugSetStory(int story) { s_Story = (story < Prologue) ? Prologue : (story > Ending ? Ending : story); }

	// ルーン
	static int GetRunes() { return s_Runes; }
	static void AddRunes(int amount);
	// 残高を確認してから減らす。足りなければ何もしないで false
	static bool SpendRunes(int amount);
	static int GetLastGain() { return s_LastGain; }
	static float GetGainTimer() { return s_GainTimer; }
	static void UpdateTimers(float dt);

	// 道具
	static int GetItemCount(int item) { return (item >= 0 && item < ItemCount) ? s_Items[item] : 0; }
	static void AddItem(int item, int count);
	static bool UseItem(int item);
	static const ItemInfo& GetItemInfo(int item);
	static const int kMaxItems = 9; // 1種類あたりの所持上限

	// 武器
	static bool IsOwned(int weapon) { return weapon >= 0 && weapon < WeaponCount && s_Owned[weapon]; }
	static void GiveWeapon(int weapon) { if (weapon >= 0 && weapon < WeaponCount) s_Owned[weapon] = true; }
	static int GetEquipped() { return s_Equipped; }
	static void Equip(int weapon) { if (IsOwned(weapon)) s_Equipped = weapon; }
	static const WeaponInfo& GetWeaponInfo(int weapon);
	static const WeaponInfo& GetEquippedInfo() { return GetWeaponInfo(s_Equipped); }

	// 鍛冶屋: 武器を鍛える(1段ごとに威力 +8%)
	static const int kMaxWeaponLevel = 3;
	static int GetWeaponLevel(int weapon) { return (weapon >= 0 && weapon < WeaponCount) ? s_WeaponLevel[weapon] : 0; }
	static int GetEnhanceCost(int weapon);          // 次の段階へ鍛える値段(最大なら 0)
	static bool EnhanceWeapon(int weapon);          // 1段上げる(値段は呼ぶ側で払う)
	static float GetEquippedDamageMul() { return GetEquippedInfo().damage * (1.0f + 0.08f * GetWeaponLevel(s_Equipped)); }
	static int GetEnhancedAttack(int weapon) { return (int)(GetWeaponInfo(weapon).attack * (1.0f + 0.08f * GetWeaponLevel(weapon)) + 0.5f); }

	// 防具
	static bool IsArmorOwned(int armor) { return armor >= 0 && armor < ArmorCount && s_ArmorOwned[armor]; }
	static void GiveArmor(int armor) { if (armor >= 0 && armor < ArmorCount) s_ArmorOwned[armor] = true; }
	static int GetArmorEquipped() { return s_ArmorEquipped; }
	static void EquipArmor(int armor) { if (IsArmorOwned(armor)) s_ArmorEquipped = armor; }
	static const ArmorInfo& GetArmorInfo(int armor);
	static const ArmorInfo& GetEquippedArmorInfo() { return GetArmorInfo(s_ArmorEquipped); }
	// 受けるダメージに掛ける倍率(防具で減る)
	static float GetDamageTakenMul() { return 1.0f - GetEquippedArmorInfo().damageCut; }

	// 必殺技
	static bool IsSpecialOwned(int sp) { return sp >= 0 && sp < SpecialCount && s_SpecialOwned[sp]; }
	static void GiveSpecial(int sp) { if (sp >= 0 && sp < SpecialCount) s_SpecialOwned[sp] = true; }
	static int GetSelectedSpecial() { return s_SpecialSelected; }
	static void SelectSpecial(int sp) { if (IsSpecialOwned(sp)) s_SpecialSelected = sp; }
	static const SpecialInfo& GetSpecialInfo(int sp);

	// 素材
	static const int kMaxMaterial = 99;
	static int GetMaterial(int m) { return (m >= 0 && m < MaterialCount) ? s_Materials[m] : 0; }
	static void AddMaterial(int m, int count);
	static bool SpendMaterial(int m, int count);
	static const MaterialInfo& GetMaterialInfo(int m);
	// 鍛冶屋: 次の段階へ鍛えるのに要る素材(足りなければ鍛えられない)
	struct EnhanceNeed { int need[MaterialCount]; };
	static EnhanceNeed GetEnhanceNeed(int weapon);
	static bool HasEnhanceMaterials(int weapon);
	static void SpendEnhanceMaterials(int weapon);
	// 武器を売る(装備中・初期の剣は売れない)
	static bool CanSellWeapon(int weapon) { return IsOwned(weapon) && weapon != s_Equipped && weapon != Sword && GetWeaponInfo(weapon).price > 0; }
	static void TakeWeapon(int weapon) { if (weapon >= 0 && weapon < WeaponCount && weapon != Sword) { s_Owned[weapon] = false; s_WeaponLevel[weapon] = 0; } }

	// 依頼(交易都市の依頼所)。中身は quest.cpp
	enum QuestState { QuestNone = 0, QuestActive, QuestCleared, QuestDone };
	static int GetQuestState(int q) { return (q >= 0 && q < 8) ? s_Quests[q] : 0; }
	static void SetQuestState(int q, int state) { if (q >= 0 && q < 8) s_Quests[q] = state; }
	static int GetQuestKills() { return s_QuestKills; }
	static void SetQuestKills(int n) { s_QuestKills = n; }

	// 外見(見た目だけ。性能は装備中の防具のまま)。防具屋で切り替える
	enum Outfit { OutfitArmor = 0, OutfitAwakened = 1 };
	// 最終装備(聖騎士の鎧・星霜の外套)を着ている間は、いつも黒鉄の最終形態の姿。
	// それ以外の防具でも、王国を救った後(クリア後)は T で最終形態の姿を選べる
	static bool IsFinalArmor(int armor) { return armor == HolyPlate || armor == StarCloak; }
	static bool IsAwakenedOutfitUnlocked() { return s_Story >= Ending; }
	static int GetOutfit() { return (IsFinalArmor(s_ArmorEquipped) || (s_Outfit == OutfitAwakened && IsAwakenedOutfitUnlocked())) ? OutfitAwakened : OutfitArmor; }
	static void SetOutfit(int outfit) { s_Outfit = (outfit == OutfitAwakened && IsAwakenedOutfitUnlocked()) ? OutfitAwakened : OutfitArmor; }

	// 物語
	static int GetStory() { return s_Story; }
	static void SetStory(int story) { if (story > s_Story) s_Story = story; }
	static bool IsMayorHeard(int story) { return story >= 0 && story <= Ending && s_MayorHeard[story]; }
	static void MarkMayorHeard(int story) { if (story >= 0 && story <= Ending) s_MayorHeard[story] = true; }
	// 町の門から出られるか(プロローグで町長の話を聞くまでは出られない)
	static bool CanDepart() { return s_Story >= ToStage1 && s_Story < Ending; }
	// 現在の目的(町の画面左上に出す)
	static const char* GetObjective();

	// ---- 裏ボス・別の世界(追加改修・最終強化指示書 9章)。印は looted の番号を使う(セーブにそのまま残る) ----
	enum SecretFlag
	{
		FlagShardForest = 33,   // 封印の欠片: 森の古木のうろ(探索)
		FlagKidReward = 40,     // 封印の欠片: 交易都市の少年ティムのお礼(サブクエスト)
		FlagShardElite = 42,    // 封印の欠片: 森のゴブリン王を倒した(特定の敵の討伐)
		FlagSecretBoss = 43,    // 裏ボス「虚無の剣聖」を倒した(虚空剣・虚ろの鍵・称号)
		FlagRiftArmor = 45,     // 狭間の世界の祭壇で星霜の外套を受け取った
	};
	static int GetShardCount() { return (IsLooted(FlagShardForest) ? 1 : 0) + (IsLooted(FlagKidReward) ? 1 : 0) + (IsLooted(FlagShardElite) ? 1 : 0); }
	static bool HasVoidKey() { return IsLooted(FlagSecretBoss); }       // 狭間の世界へ行ける
	static const char* GetTitle() { return HasVoidKey() ? "虚無を斬りし者" : nullptr; }   // 称号
	static int GetRiftCrystalCount() { return (IsLooted(35) ? 1 : 0) + (IsLooted(36) ? 1 : 0) + (IsLooted(37) ? 1 : 0); }

	// 探索: 一度取った物は二度と取れない / 訪れた場所
	static bool IsLooted(int id) { return id >= 0 && id < 64 && s_Looted[id]; }
	static void MarkLooted(int id) { if (id >= 0 && id < 64) s_Looted[id] = true; }
	static bool IsDiscovered(int area) { return area >= 0 && area < 8 && s_Discovered[area]; }
	static void MarkDiscovered(int area) { if (area >= 0 && area < 8) s_Discovered[area] = true; }
};
