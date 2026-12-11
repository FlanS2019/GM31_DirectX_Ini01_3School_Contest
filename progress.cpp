// progress.cpp
#include "main.h"
#include "progress.h"

int Progress::s_Runes = 0;
int Progress::s_Items[Progress::ItemCount] = {};
bool Progress::s_Owned[Progress::WeaponCount] = {};
int Progress::s_Equipped = Progress::Sword;
int Progress::s_Story = Progress::Prologue;
bool Progress::s_MayorHeard[Progress::Ending + 1] = {};
int Progress::s_LastGain = 0;
float Progress::s_GainTimer = 0.0f;

namespace
{
	// 武器の性能表(調整しやすいようにここにまとめる)。大剣の値が今までの戦闘の基準
	const Progress::WeaponInfo kWeapons[Progress::WeaponCount] =
	{
		{ "剣", "振りが速く扱いやすい片手剣。連続攻撃で手数を稼げる。", 0,
			72, 1.32f, 0.70f, 0.70f, 0.98f, 0.13f, 0.040f, 0.22f, "速い" },
		{ "大剣", "重く遅いが、一撃が重い両手剣。敵の体勢を大きく崩す。", 320,
			100, 1.00f, 1.00f, 1.00f, 1.35f, 0.20f, 0.050f, 0.30f, "遅い" },
	};

	const Progress::ItemInfo kItems[Progress::ItemCount] =
	{
		{ "回復薬", "体力を最大値の35%回復する。戦闘中に F キーで使う。", 30, 0.35f },
		{ "上級回復薬", "体力を最大値の70%回復する。戦闘中に F キーで使う(回復薬が無い時)。", 80, 0.70f },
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
	s_Story = Prologue;
	for (int i = 0; i <= Ending; i++) s_MayorHeard[i] = false;
	for (int i = 0; i < 64; i++) s_Looted[i] = false;
	for (int i = 0; i < 8; i++) s_Discovered[i] = false;
	s_LastGain = 0;
	s_GainTimer = 0.0f;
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
	default:       return "災厄は去った";
	}
}
