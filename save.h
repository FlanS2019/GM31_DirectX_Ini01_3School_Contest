// save.h
// DREADBLADE: セーブ・ロード・データ削除(追加改修・最終強化指示書 10章)。
//   - 3つのスロット(save\slot1.dat ～ slot3.dat)。タイトルの「はじめる」でスロットを選ぶ
//   - 町・草原・森・家の中に入るたびに、選んだスロットへ自動で記録する(ボス戦の後は町へ戻った時)
//   - ファイルの先頭に目印・版・大きさ・検査値を書き、合わないデータは「壊れている」として読まない(落ちない)
//   - 書き込みはいったん別名(.tmp)に書いてから置き換える(途中で止まっても前のデータが残る)
#pragma once

class SaveSystem
{
public:
	static const int kSlotCount = 3;

	struct SlotInfo
	{
		bool exists = false;   // ファイルがある
		bool broken = false;   // あるが読めない(壊れている・版が違う)
		int story = 0;         // Progress::Story
		int runes = 0;
		float playTime = 0.0f; // 秒
		char savedAt[32] = {}; // 「2026/12/14 17:05」
	};

	// 今遊んでいるスロット(-1 = まだ選んでいない。タイトルの GAME START 前など)
	static int GetSlot() { return s_Slot; }
	static void SetSlot(int slot) { s_Slot = (slot >= 0 && slot < kSlotCount) ? slot : -1; }

	static bool Save();                 // 今のスロットへ記録。失敗したら false
	static bool Load(int slot);         // 読めたら Progress・GameFlow に入れて true
	static bool Delete(int slot);
	static SlotInfo GetInfo(int slot);

	// 表示用の文字(章の名前・遊んだ時間)
	static const char* StoryLabel(int story);
	static void FormatPlayTime(float seconds, char* out, int outSize);

private:
	static int s_Slot;
	static bool s_Busy;   // 記録・読み込みの途中(二重に動かさない)
};
