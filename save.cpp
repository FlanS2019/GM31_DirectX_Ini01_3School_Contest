// save.cpp
#include "main.h"
#include "save.h"
#include "progress.h"
#include "world.h"
#include "gameFlow.h"
#include "worldMap.h"
#include <cstdio>
#include <cstring>

int SaveSystem::s_Slot = -1;
bool SaveSystem::s_Busy = false;

namespace
{
	const char kMagic[4] = { 'D', 'B', 'S', 'V' };
	const unsigned int kVersion = 4;   // 中身の形を変えたら上げる。版1(鍛冶の段階が無い)・版2(再開の場所が無い)・版3(地図・時刻が無い)も読める

	struct Header
	{
		char magic[4];
		unsigned int version;
		unsigned int size;      // Payload の大きさ
		unsigned int checksum;  // Payload の検査値
	};

	struct Payload
	{
		Progress::Snapshot progress;
		GameFlow::Snapshot flow;
		char savedAt[32];
		Progress::SnapshotExt ext;   // 版2から
		World::Location resume;      // 版3から: 続きから遊ぶ場所
		WorldMap::Snapshot map;      // 版4から: 歩いた所(地図)と昼夜の時刻
	};
	const size_t kSizeV3 = sizeof(Payload) - sizeof(WorldMap::Snapshot);
	const size_t kSizeV2 = kSizeV3 - sizeof(World::Location);
	const size_t kSizeV1 = kSizeV2 - sizeof(Progress::SnapshotExt);

	unsigned int Checksum(const void* data, size_t size)
	{
		// FNV-1a
		const unsigned char* p = (const unsigned char*)data;
		unsigned int h = 2166136261u;
		for (size_t i = 0; i < size; i++) { h ^= p[i]; h *= 16777619u; }
		return h;
	}

	void SlotPath(int slot, char* out, size_t size, bool temp)
	{
		sprintf_s(out, size, "save\\slot%d.dat%s", slot + 1, temp ? ".tmp" : "");
	}

	// ファイルを読んで中身を確かめる。正しければ true
	bool ReadSlot(int slot, Payload& out, bool& exists)
	{
		exists = false;
		char path[MAX_PATH];
		SlotPath(slot, path, sizeof(path), false);
		FILE* file = nullptr;
		if (fopen_s(&file, path, "rb") != 0 || !file) return false;
		exists = true;
		Header h{};
		out = Payload{};
		bool ok = fread(&h, sizeof(h), 1, file) == 1 && memcmp(h.magic, kMagic, 4) == 0;
		size_t size = 0;
		if (ok && h.version == kVersion && h.size == sizeof(Payload)) size = sizeof(Payload);
		else if (ok && h.version == 3 && h.size == kSizeV3) size = kSizeV3;   // 地図・時刻は無し(valid = 0)
		else if (ok && h.version == 2 && h.size == kSizeV2) size = kSizeV2;   // 古い版: 後ろの拡張部分は 0 のまま
		else if (ok && h.version == 1 && h.size == kSizeV1) size = kSizeV1;
		ok = ok && size > 0 && fread(&out, size, 1, file) == 1 && Checksum(&out, size) == h.checksum;
		fclose(file);
		if (ok) out.savedAt[sizeof(out.savedAt) - 1] = '\0';
		return ok;
	}
}

bool SaveSystem::Save()
{
	if (s_Slot < 0 || s_Busy) return false;
	s_Busy = true;

	Payload data{};
	Progress::Export(data.progress);
	GameFlow::Export(data.flow);
	Progress::ExportExt(data.ext);
	World::CaptureLocation();          // 歩ける場所にいれば、今の位置を「再開する場所」に
	data.resume = World::GetResume();
	WorldMap::Export(data.map);
	SYSTEMTIME st;
	GetLocalTime(&st);
	sprintf_s(data.savedAt, "%04d/%02d/%02d %02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);

	Header h{};
	memcpy(h.magic, kMagic, 4);
	h.version = kVersion;
	h.size = sizeof(Payload);
	h.checksum = Checksum(&data, sizeof(Payload));

	CreateDirectoryA("save", nullptr);
	char path[MAX_PATH], temp[MAX_PATH];
	SlotPath(s_Slot, path, sizeof(path), false);
	SlotPath(s_Slot, temp, sizeof(temp), true);

	bool ok = false;
	FILE* file = nullptr;
	if (fopen_s(&file, temp, "wb") == 0 && file)
	{
		ok = fwrite(&h, sizeof(h), 1, file) == 1 && fwrite(&data, sizeof(data), 1, file) == 1;
		ok = (fclose(file) == 0) && ok;
	}
	// 書き終えてから置き換える(書き込みに失敗しても前のデータは残る)
	if (ok) ok = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
	if (!ok) DeleteFileA(temp);

	s_Busy = false;
	return ok;
}

bool SaveSystem::Load(int slot)
{
	if (slot < 0 || slot >= kSlotCount || s_Busy) return false;
	s_Busy = true;
	Payload data{};
	bool exists = false;
	bool ok = ReadSlot(slot, data, exists);
	if (ok)
	{
		Progress::Import(data.progress);
		Progress::ImportExt(data.ext);
		GameFlow::Import(data.flow);
		World::SetResume(data.resume);    // 古い版は valid = 0(町の広場から)
		WorldMap::Import(data.map);       // 古い版は valid = 0(地図はまっさら・時刻ははじめと同じ)
		s_Slot = slot;
	}
	s_Busy = false;
	return ok;
}

bool SaveSystem::Delete(int slot)
{
	if (slot < 0 || slot >= kSlotCount || s_Busy) return false;
	char path[MAX_PATH];
	SlotPath(slot, path, sizeof(path), false);
	bool ok = DeleteFileA(path) != 0 || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES;
	if (ok && s_Slot == slot) s_Slot = -1;
	return ok;
}

SaveSystem::SlotInfo SaveSystem::GetInfo(int slot)
{
	SlotInfo info;
	if (slot < 0 || slot >= kSlotCount) return info;
	Payload data{};
	bool exists = false;
	bool ok = ReadSlot(slot, data, exists);
	info.exists = exists;
	info.broken = exists && !ok;
	if (ok)
	{
		info.story = data.progress.story;
		info.runes = data.progress.runes;
		info.playTime = data.progress.playTime;
		strcpy_s(info.savedAt, data.savedAt);
	}
	return info;
}

const char* SaveSystem::StoryLabel(int story)
{
	switch (story)
	{
	case Progress::Prologue: return "序章　最後の町";
	case Progress::ToStage1: return "第一章　崩れた採掘場へ";
	case Progress::ToStage2: return "第二章　古代遺跡の神殿へ";
	case Progress::ToFinal:  return "終章　封印の間へ";
	default:                 return "災厄の後";
	}
}

void SaveSystem::FormatPlayTime(float seconds, char* out, int outSize)
{
	int total = (int)seconds;
	if (total < 0) total = 0;
	sprintf_s(out, outSize, "%d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
}
