// progress.h
// DREADBLADE: 冒険の進み具合と持ち物(ストーリー・町・装備成長システム仕様書 6章・8章・10章)。
//   - 通貨「ルーン」: 敵を倒す・中ボス・ステージクリアで増え、町の店で使う
//   - 回復薬: 道具屋で買う / 敵がまれに落とす。戦闘中に F キーで使う
//   - 武器: 剣(初期装備)・大剣(武器屋で購入)。武器ごとに攻撃速度・威力・見た目が変わる
//   - 物語の段階: 町長との会話やステージクリアで進み、町の台詞・店の品ぞろえ・行き先が変わる
// 今回は1回のプレイの中だけで持つ(セーブ・ロードは次の段階で追加する)。
#pragma once

class Progress
{
public:
	// ---- 武器 ----
	enum Weapon
	{
		Sword = 0,   // 剣: 攻撃速度と威力のバランスが良い(初期武器)
		Greatsword,  // 大剣: 遅いが高威力、体勢を崩しやすい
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
	static int s_Story;
	static bool s_MayorHeard[Ending + 1];  // その段階の町長の話を聞いたか(報酬の二重受け取り防止にも使う)
	static bool s_Looted[64];              // 開けた宝箱・調べた棚(番号は loot.cpp の表)
	static bool s_Discovered[8];           // 訪れた場所(初めて来た時だけ名前を大きく出す)
	static int s_LastGain;                 // 直前に増えたルーン(画面の「+N」用)
	static float s_GainTimer;

public:
	static void NewGame();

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

	// 物語
	static int GetStory() { return s_Story; }
	static void SetStory(int story) { if (story > s_Story) s_Story = story; }
	static bool IsMayorHeard(int story) { return story >= 0 && story <= Ending && s_MayorHeard[story]; }
	static void MarkMayorHeard(int story) { if (story >= 0 && story <= Ending) s_MayorHeard[story] = true; }
	// 町の門から出られるか(プロローグで町長の話を聞くまでは出られない)
	static bool CanDepart() { return s_Story >= ToStage1 && s_Story < Ending; }
	// 現在の目的(町の画面左上に出す)
	static const char* GetObjective();

	// 探索: 一度取った物は二度と取れない / 訪れた場所
	static bool IsLooted(int id) { return id >= 0 && id < 64 && s_Looted[id]; }
	static void MarkLooted(int id) { if (id >= 0 && id < 64) s_Looted[id] = true; }
	static bool IsDiscovered(int area) { return area >= 0 && area < 8 && s_Discovered[area]; }
	static void MarkDiscovered(int area) { if (area >= 0 && area < 8) s_Discovered[area] = true; }
};
