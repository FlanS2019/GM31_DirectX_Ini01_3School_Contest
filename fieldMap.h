// fieldMap.h
// DREADBLADE: 町の外の場所(深い森・家の中)の地図(オープンワールド・探索追加仕様書 19章・21章)。
//   置物・当たり・明かり・炎・調べられる物・出入口・ゴブリンは、すべて配置ファイル(PropLayout)から。
//   町(TownMap)と同じ道具を使うので、宝箱の描画とゴブリンの出現はここの static 関数を共有する。
#pragma once

#include "gameObject.h"
#include "propLayout.h"
#include "Player.h"
#include <vector>

class FieldMap : public GameObject
{
public:
	// 共通: 宝箱(開けた箱はふたが開いたまま)を描く / ゴブリンを置く / 宝箱を開ける演出
	static void DrawChests(const PropLayout& layout, float time);
	static void SpawnGoblins(const PropLayout& layout);
	static void OpenChest(int id);
	static void ResetChestAnims();
	static void UpdateChestAnims(float dt);
	// 裏ボス・狭間の世界: 祭壇の欠片の光・狭間の扉の渦(町・森・狭間の世界の描画で呼ぶ)
	static void DrawSecretFx(const PropLayout& layout, float time);
	// 夕暮れの空のドーム。カメラについて動かし、深度は書かない(どこまで歩いても空が途切れない)
	static void DrawSkyDome(const XMFLOAT3& eye);
	static constexpr float kOutdoorFarClip = 240.0f;   // 町・草原・森の描画距離(空のドームと大岩が見える距離)
	// カメラの位置と向き(置物の描画で、画面の外の物を省くのに使う)
	static void GetEye(XMFLOAT3& outEye, XMFLOAT3& outForward);
	// 今いる場所の配置(TownUI が調べられる物・出入口を探すのに使う)
	static const PropLayout* GetActiveLayout() { return s_Active; }
	static void SetActiveLayout(const PropLayout* layout) { s_Active = layout; }
	// 森のギミック(配置ファイルの調べられる物の番号): 50 倒木 / 51 壊れた橋 / 52 古いレバー / 53 岩戸(レバーで開く)
	//   TownUI が調べて条件を満たした時に呼ぶ(動き出す)。開いたかどうかは Progress の looted に残る
	static void StartGimmick(int id);

private:
	static const PropLayout* s_Active;
	static FieldMap* s_Instance;

	struct Gimmick
	{
		int id;
		XMFLOAT3 pos;
		float yaw;
		int collider;     // m_Colliders の番号(-1 = なし)
		float anim;       // 0 = 閉じている → 1 = 開き終わった
		bool open;
	};
	std::vector<Gimmick> m_Gimmicks;
	void InitGimmicks();
	void UpdateGimmicks(float dt);
	void DrawGimmicks() const;
	void SetGimmickCollider(const Gimmick& g);
	static float s_LidOpen[64];   // 宝箱を開けてからの時間(-1 = 開ける前)
	static const char* s_NextFile;
	static bool s_NextSky;

	PropLayout m_Layout;
	std::vector<Player::Collider> m_Colliders;
	const char* m_File = nullptr;
	bool m_Sky = true;
	float m_Time = 0.0f;

public:
	// 作る前に呼ぶ(Init で読み込むため)。file: 配置ファイル / sky: 空のドームを描くか(家の中は描かない)
	static void Prepare(const char* file, bool sky) { s_NextFile = file; s_NextSky = sky; }

	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;
	bool IsCullable() const override { return false; }
};
