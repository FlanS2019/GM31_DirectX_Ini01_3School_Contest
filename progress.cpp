// progress.cpp
#include "main.h"
#include "progress.h"
#include "worldMap.h"
#include <cstdio>

int Progress::s_Runes = 0;
int Progress::s_Items[Progress::ItemCount] = {};
bool Progress::s_Owned[Progress::WeaponCount] = {};
int Progress::s_Equipped = Progress::Sword;
bool Progress::s_ArmorOwned[Progress::ArmorCount] = {};
int Progress::s_WeaponLevel[Progress::WeaponCount] = {};
int Progress::s_ArmorEquipped = Progress::TravelerClothes;
bool Progress::s_SpecialOwned[Progress::SpecialCount] = {};
int Progress::s_SpecialSelected = Progress::SpecialBasic;
int Progress::s_Outfit = Progress::OutfitArmor;
int Progress::s_Materials[Progress::MaterialCount] = {};
int Progress::s_Quests[8] = {};
int Progress::s_QuestKills = 0;
int Progress::s_Story = Progress::Prologue;
bool Progress::s_MayorHeard[Progress::Ending + 1] = {};
int Progress::s_LastGain = 0;
float Progress::s_GainTimer = 0.0f;
float Progress::s_PlayTime = 0.0f;

namespace
{
	// 武器の性能表(調整しやすいようにここにまとめる)。大剣の値が今までの戦闘の基準
	const Progress::WeaponInfo kWeapons[Progress::WeaponCount] =
	{
		{ "剣", "振りが速く扱いやすい片手剣。連続攻撃で手数を稼げる。", 0,
			72, 1.32f, 0.70f, 0.70f, 0.98f, 0.13f, 0.040f, 0.22f, "速い", Progress::Prologue, false, 1 },
		{ "大剣", "重く遅いが、一撃が重い両手剣。敵の体勢を大きく崩す。", 320,
			100, 1.00f, 1.00f, 1.00f, 1.35f, 0.20f, 0.050f, 0.30f, "遅い", Progress::ToStage2, true, 3 },
		{ "騎士の長剣", "王国騎士団の正式な長剣。剣の速さのまま、一撃が重くなった。", 650,
			90, 1.24f, 0.88f, 0.85f, 1.12f, 0.14f, 0.045f, 0.24f, "やや速い", Progress::ToStage2, false, 3 },
		{ "黒鉄の大剣", "封印の騎士団が鍛えた黒鉄の大剣。大剣より重いが、敵を一撃で砕く。", 1500,
			130, 0.92f, 1.32f, 1.30f, 1.50f, 0.23f, 0.055f, 0.32f, "とても遅い", Progress::ToFinal, true, 1 },
		{ "聖剣アストレア", "交易都市に伝わる、王家の聖剣。剣の速さのまま、黒鉄の大剣を超える威力を持つ。", 2600,
			150, 1.20f, 1.50f, 1.10f, 1.25f, 0.15f, 0.045f, 0.26f, "速い", Progress::ToFinal, false, 2 },
		{ "破城の大剣", "城門ごと敵を叩き割るための巨大な剣。最も重く、最も強い。", 3000,
			175, 0.88f, 1.75f, 1.60f, 1.65f, 0.26f, 0.060f, 0.34f, "とても遅い", Progress::ToFinal, true, 2 },
		{ "虚空剣ヌル", "虚無の剣聖が遺した、光を呑む剣。剣の速さで、どの大剣よりも重く斬る。", 0,
			190, 1.28f, 1.85f, 1.25f, 1.38f, 0.13f, 0.040f, 0.26f, "速い", Progress::Ending, false, 0 },
	};

	// 防具の性能表。色はブロックの胴・袖・縁取り・脚・靴
	const Progress::ArmorInfo kArmors[Progress::ArmorCount] =
	{
		{ "旅人の服", "町で目覚めた時から着ている服。動きやすいが、守りは無いに等しい。", 0, 0, 0.0f, Progress::Prologue,
			XMFLOAT4(0.20f, 0.36f, 0.78f, 1.0f), XMFLOAT4(0.20f, 0.36f, 0.78f, 1.0f), XMFLOAT4(0.85f, 0.70f, 0.25f, 1.0f),
			XMFLOAT4(0.16f, 0.16f, 0.24f, 1.0f), XMFLOAT4(0.30f, 0.20f, 0.12f, 1.0f), 1 },
		{ "革の鎧", "なめした革を重ねた軽い鎧。受けるダメージを1割減らす。", 180, 10, 0.10f, Progress::ToStage1,
			XMFLOAT4(0.45f, 0.29f, 0.16f, 1.0f), XMFLOAT4(0.36f, 0.24f, 0.14f, 1.0f), XMFLOAT4(0.22f, 0.14f, 0.08f, 1.0f),
			XMFLOAT4(0.26f, 0.20f, 0.15f, 1.0f), XMFLOAT4(0.20f, 0.13f, 0.08f, 1.0f), 3 },
		{ "鋼の鎖帷子", "細かな鋼の輪を編んだ鎧。受けるダメージを2割減らす。", 520, 20, 0.20f, Progress::ToStage2,
			XMFLOAT4(0.55f, 0.57f, 0.62f, 1.0f), XMFLOAT4(0.44f, 0.46f, 0.51f, 1.0f), XMFLOAT4(0.30f, 0.22f, 0.15f, 1.0f),
			XMFLOAT4(0.20f, 0.20f, 0.24f, 1.0f), XMFLOAT4(0.18f, 0.15f, 0.13f, 1.0f), 3 },
		{ "騎士の鎧", "王国騎士の板金鎧。重いが、受けるダメージを3割減らす。", 1200, 32, 0.30f, Progress::ToFinal,
			XMFLOAT4(0.76f, 0.78f, 0.84f, 1.0f), XMFLOAT4(0.66f, 0.68f, 0.74f, 1.0f), XMFLOAT4(0.86f, 0.70f, 0.26f, 1.0f),
			XMFLOAT4(0.45f, 0.46f, 0.52f, 1.0f), XMFLOAT4(0.30f, 0.30f, 0.34f, 1.0f), 1 },
		{ "竜鱗の鎧", "南の山に棲んでいた竜の鱗を綴じた鎧。軽く、受けるダメージを2割5分減らす。", 900, 26, 0.25f, Progress::ToStage2,
			XMFLOAT4(0.18f, 0.40f, 0.30f, 1.0f), XMFLOAT4(0.14f, 0.32f, 0.25f, 1.0f), XMFLOAT4(0.75f, 0.62f, 0.30f, 1.0f),
			XMFLOAT4(0.12f, 0.20f, 0.18f, 1.0f), XMFLOAT4(0.16f, 0.12f, 0.08f, 1.0f), 2 },
		{ "聖騎士の鎧", "白銀に金の縁取りを施した聖騎士の鎧。受けるダメージを4割減らす。", 2800, 44, 0.40f, Progress::ToFinal,
			XMFLOAT4(0.92f, 0.92f, 0.95f, 1.0f), XMFLOAT4(0.82f, 0.83f, 0.88f, 1.0f), XMFLOAT4(0.95f, 0.76f, 0.28f, 1.0f),
			XMFLOAT4(0.70f, 0.70f, 0.76f, 1.0f), XMFLOAT4(0.55f, 0.48f, 0.30f, 1.0f), 2 },
		{ "星霜の外套", "狭間の世界の星々を織りこんだ外套。軽いのに、受けるダメージを4割5分減らす。", 0, 50, 0.45f, Progress::Ending,
			XMFLOAT4(0.10f, 0.12f, 0.28f, 1.0f), XMFLOAT4(0.14f, 0.16f, 0.36f, 1.0f), XMFLOAT4(0.78f, 0.86f, 1.00f, 1.0f),
			XMFLOAT4(0.08f, 0.09f, 0.20f, 1.0f), XMFLOAT4(0.20f, 0.22f, 0.40f, 1.0f), 0 },
	};

	// 必殺技の表
	const Progress::SpecialInfo kSpecials[Progress::SpecialCount] =
	{
		{ "黒鉄の連斬", "踏み込んで斬撃を浴びせ、渾身の一撃で締める。最初から使える技。", 0, Progress::Prologue, 3 },
		{ "黒鉄の連斬・極", "連斬の強化版。とどめの後に追い打ちの斬撃と衝撃波が三度走る。", 600, Progress::ToStage2, 4 },
		{ "ルイン・ブレイク", "剣のエネルギー体で敵を囲み、次々と貫いてから巨大な一閃で締める。剣の種類で色が変わる。", 900, Progress::ToStage2, 4 },
		{ "星墜の砲撃", "頭上の空に巨大な砲台を呼び、標的へ光線を撃ち下ろす。周りの敵もまとめて吹き飛ばす。", 1400, Progress::ToFinal, 5 },
	};

	const Progress::ItemInfo kItems[Progress::ItemCount] =
	{
		{ "回復薬", "体力を最大値の35%回復する。戦闘中に F キーで使う。", 30, 0.35f },
		{ "上級回復薬", "体力を最大値の70%回復する。戦闘中に F キーで使う(回復薬が無い時)。", 80, 0.70f },
	};
}

namespace
{
	const Progress::MaterialInfo kMaterials[Progress::MaterialCount] =
	{
		{ "鉄鉱石", "森や草原の岩から掘れる鉄の鉱石。鍛冶に使う。", 60 },
		{ "ゴブリンの牙", "ゴブリンが落とす鋭い牙。刃の仕上げに使う。", 50 },
		{ "霊木の樹皮", "森の奥の白い大樹から剥がした樹皮。薬にも鍛冶にも使える。", 80 },
		{ "星屑の結晶", "狭間の世界の星のかけら。虚空剣を鍛えるのに要る。", 240 },
	};
}

bool Progress::s_Looted[64] = {};
bool Progress::s_Discovered[8] = {};

void Progress::NewGame()
{
	s_Runes = 0;
	for (int i = 0; i < ItemCount; i++) s_Items[i] = 0;
	for (int i = 0; i < WeaponCount; i++) s_Owned[i] = false;
	s_Owned[Sword] = true;
	s_Equipped = Sword;
	for (int i = 0; i < ArmorCount; i++) s_ArmorOwned[i] = false;
	for (int i = 0; i < WeaponCount; i++) s_WeaponLevel[i] = 0;
	s_ArmorOwned[TravelerClothes] = true;
	s_ArmorEquipped = TravelerClothes;
	for (int i = 0; i < SpecialCount; i++) s_SpecialOwned[i] = false;
	s_SpecialOwned[SpecialBasic] = true;
	s_SpecialSelected = SpecialBasic;
	s_Outfit = OutfitArmor;   // はじめは防具(旅人の服)の見た目
	for (int i = 0; i < MaterialCount; i++) s_Materials[i] = 0;
	for (int i = 0; i < 8; i++) s_Quests[i] = QuestNone;
	s_QuestKills = 0;
	WorldMap::Reset();   // 地図はまっさら・時刻は夕方から
	s_Story = Prologue;
	for (int i = 0; i <= Ending; i++) s_MayorHeard[i] = false;
	for (int i = 0; i < 64; i++) s_Looted[i] = false;
	for (int i = 0; i < 8; i++) s_Discovered[i] = false;
	s_LastGain = 0;
	s_GainTimer = 0.0f;
	s_PlayTime = 0.0f;
}

void Progress::AddRunes(int amount)
{
	if (amount <= 0) return;
	s_Runes += amount;
	if (s_Runes > 99999) s_Runes = 99999;
	// 続けて拾った分はまとめて「+N」と出す
	s_LastGain = (s_GainTimer > 0.0f) ? s_LastGain + amount : amount;
	s_GainTimer = 1.4f;
}

bool Progress::SpendRunes(int amount)
{
	if (amount < 0 || s_Runes < amount) return false;
	s_Runes -= amount;
	return true;
}

void Progress::UpdateTimers(float dt)
{
	if (s_GainTimer > 0.0f) s_GainTimer -= dt;
}

void Progress::AddItem(int item, int count)
{
	if (item < 0 || item >= ItemCount) return;
	s_Items[item] += count;
	if (s_Items[item] > kMaxItems) s_Items[item] = kMaxItems;
	if (s_Items[item] < 0) s_Items[item] = 0;
}

bool Progress::UseItem(int item)
{
	if (item < 0 || item >= ItemCount || s_Items[item] <= 0) return false;
	s_Items[item]--;
	return true;
}

const Progress::ItemInfo& Progress::GetItemInfo(int item)
{
	if (item < 0 || item >= ItemCount) item = 0;
	return kItems[item];
}

const Progress::WeaponInfo& Progress::GetWeaponInfo(int weapon)
{
	if (weapon < 0 || weapon >= WeaponCount) weapon = 0;
	return kWeapons[weapon];
}

const char* Progress::GetObjective()
{
	switch (s_Story)
	{
	case Prologue: return "町長の館で、町長に話を聞く";
	case ToStage1: return "深い森の奥の封印の門から「崩れた採掘場」へ向かう";
	case ToStage2: return "深い森の奥の封印の門から「古代遺跡の神殿」へ向かう";
	case ToFinal:  return "深い森の奥の封印の門から「封印の間」へ向かう";
	default:
	{
		// クリア後: 裏ボスと別の世界への道しるべ
		static char buf[96];
		int shards = GetShardCount();
		if (!HasVoidKey() && shards < 3) { sprintf_s(buf, "封印の欠片を探す(%d/3)", shards); return buf; }
		if (!HasVoidKey()) return "深い森の「古い祭壇」に、三つの欠片を捧げる";
		if (!IsLooted(FlagRiftArmor)) { sprintf_s(buf, "狭間の世界で「記憶の結晶」を探す(%d/3)", GetRiftCrystalCount()); return buf; }
		return "災厄は去った ── 旅は続く";
	}
	}
}

const Progress::ArmorInfo& Progress::GetArmorInfo(int armor)
{
	if (armor < 0 || armor >= ArmorCount) armor = 0;
	return kArmors[armor];
}

const Progress::SpecialInfo& Progress::GetSpecialInfo(int sp)
{
	if (sp < 0 || sp >= SpecialCount) sp = 0;
	return kSpecials[sp];
}

// ---------------------------------------------------------------------------
// セーブ・ロード用
// ---------------------------------------------------------------------------
void Progress::Export(Snapshot& out)
{
	out = Snapshot{};
	out.runes = s_Runes;
	for (int i = 0; i < ItemCount && i < 8; i++) out.items[i] = s_Items[i];
	for (int i = 0; i < WeaponCount && i < 16; i++) out.owned[i] = s_Owned[i];
	out.equipped = s_Equipped;
	for (int i = 0; i < ArmorCount && i < 16; i++) out.armorOwned[i] = s_ArmorOwned[i];
	out.armorEquipped = s_ArmorEquipped;
	for (int i = 0; i < SpecialCount && i < 16; i++) out.specialOwned[i] = s_SpecialOwned[i];
	out.specialSelected = s_SpecialSelected;
	out.story = s_Story;
	for (int i = 0; i <= Ending && i < 8; i++) out.mayorHeard[i] = s_MayorHeard[i];
	for (int i = 0; i < 64; i++) out.looted[i] = s_Looted[i];
	for (int i = 0; i < 8; i++) out.discovered[i] = s_Discovered[i];
	out.playTime = s_PlayTime;
}

void Progress::Import(const Snapshot& in)
{
	NewGame();
	s_Runes = (in.runes < 0) ? 0 : (in.runes > 99999 ? 99999 : in.runes);
	for (int i = 0; i < ItemCount && i < 8; i++) s_Items[i] = (in.items[i] < 0) ? 0 : (in.items[i] > kMaxItems ? kMaxItems : in.items[i]);
	for (int i = 0; i < WeaponCount && i < 16; i++) s_Owned[i] = in.owned[i];
	s_Owned[Sword] = true;
	s_Equipped = (in.equipped >= 0 && in.equipped < WeaponCount && s_Owned[in.equipped]) ? in.equipped : Sword;
	for (int i = 0; i < ArmorCount && i < 16; i++) s_ArmorOwned[i] = in.armorOwned[i];
	s_ArmorOwned[TravelerClothes] = true;
	s_ArmorEquipped = (in.armorEquipped >= 0 && in.armorEquipped < ArmorCount && s_ArmorOwned[in.armorEquipped]) ? in.armorEquipped : TravelerClothes;
	for (int i = 0; i < SpecialCount && i < 16; i++) s_SpecialOwned[i] = in.specialOwned[i];
	s_SpecialOwned[SpecialBasic] = true;
	s_SpecialSelected = (in.specialSelected >= 0 && in.specialSelected < SpecialCount && s_SpecialOwned[in.specialSelected]) ? in.specialSelected : SpecialBasic;
	s_Story = (in.story < Prologue) ? Prologue : (in.story > Ending ? Ending : in.story);
	for (int i = 0; i <= Ending && i < 8; i++) s_MayorHeard[i] = in.mayorHeard[i];
	for (int i = 0; i < 64; i++) s_Looted[i] = in.looted[i];
	for (int i = 0; i < 8; i++) s_Discovered[i] = in.discovered[i];
	s_PlayTime = (in.playTime >= 0.0f && in.playTime < 3600.0f * 9999.0f) ? in.playTime : 0.0f;
}

int Progress::GetEnhanceCost(int weapon)
{
	static const int kCost[kMaxWeaponLevel] = { 300, 650, 1100 };
	int lv = GetWeaponLevel(weapon);
	return (lv >= 0 && lv < kMaxWeaponLevel) ? kCost[lv] : 0;
}

Progress::EnhanceNeed Progress::GetEnhanceNeed(int weapon)
{
	// 段階が上がるほど多くの素材が要る(虚空剣は星屑の結晶も)
	EnhanceNeed n{};
	int lv = GetWeaponLevel(weapon);
	if (lv >= kMaxWeaponLevel) return n;
	static const int kIron[kMaxWeaponLevel] = { 2, 4, 6 };
	static const int kFang[kMaxWeaponLevel] = { 0, 2, 3 };
	static const int kBark[kMaxWeaponLevel] = { 0, 0, 2 };
	n.need[MatIron] = kIron[lv];
	n.need[MatFang] = kFang[lv];
	n.need[MatBark] = kBark[lv];
	if (weapon == VoidSword) n.need[MatStardust] = lv + 1;
	return n;
}

bool Progress::HasEnhanceMaterials(int weapon)
{
	EnhanceNeed n = GetEnhanceNeed(weapon);
	for (int i = 0; i < MaterialCount; i++) if (s_Materials[i] < n.need[i]) return false;
	return true;
}

void Progress::SpendEnhanceMaterials(int weapon)
{
	EnhanceNeed n = GetEnhanceNeed(weapon);
	for (int i = 0; i < MaterialCount; i++) SpendMaterial(i, n.need[i]);
}

void Progress::AddMaterial(int m, int count)
{
	if (m < 0 || m >= MaterialCount) return;
	s_Materials[m] += count;
	if (s_Materials[m] > kMaxMaterial) s_Materials[m] = kMaxMaterial;
	if (s_Materials[m] < 0) s_Materials[m] = 0;
}

bool Progress::SpendMaterial(int m, int count)
{
	if (m < 0 || m >= MaterialCount || s_Materials[m] < count) return false;
	s_Materials[m] -= count;
	return true;
}

const Progress::MaterialInfo& Progress::GetMaterialInfo(int m)
{
	if (m < 0 || m >= MaterialCount) m = 0;
	return kMaterials[m];
}

bool Progress::EnhanceWeapon(int weapon)
{
	if (weapon < 0 || weapon >= WeaponCount || s_WeaponLevel[weapon] >= kMaxWeaponLevel) return false;
	s_WeaponLevel[weapon]++;
	return true;
}

void Progress::ExportExt(SnapshotExt& out)
{
	out = SnapshotExt{};
	for (int i = 0; i < WeaponCount && i < 16; i++) out.weaponLevel[i] = s_WeaponLevel[i];
	out.reserved[0] = s_Outfit;   // 外見(版2の予備の場所を使う。古いデータは 0 = 防具の見た目)
	for (int i = 0; i < MaterialCount; i++) out.reserved[1 + i] = s_Materials[i];   // 素材 [1]～[4]
	for (int i = 0; i < 6; i++) out.reserved[5 + i] = s_Quests[i];                  // 依頼 [5]～[10]
	out.reserved[11] = s_QuestKills;                                                 // 討伐の数 [11]
}

void Progress::ImportExt(const SnapshotExt& in)
{
	for (int i = 0; i < WeaponCount && i < 16; i++)
	{
		int lv = in.weaponLevel[i];
		s_WeaponLevel[i] = (lv < 0) ? 0 : (lv > kMaxWeaponLevel ? kMaxWeaponLevel : lv);
	}
	s_Outfit = (in.reserved[0] == OutfitAwakened) ? OutfitAwakened : OutfitArmor;
	for (int i = 0; i < MaterialCount; i++)
	{
		int v = in.reserved[1 + i];
		s_Materials[i] = (v < 0) ? 0 : (v > kMaxMaterial ? kMaxMaterial : v);
	}
	for (int i = 0; i < 8; i++) s_Quests[i] = QuestNone;
	for (int i = 0; i < 6; i++)
	{
		int s = in.reserved[5 + i];
		s_Quests[i] = (s < QuestNone || s > QuestDone) ? QuestNone : s;
	}
	s_QuestKills = (in.reserved[11] < 0) ? 0 : in.reserved[11];
}
