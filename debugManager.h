#pragma once
#include "gameObject.h"

// STEP08(仕様書13): 開発用デバッグパネルの基礎部分。F1で開閉(_DEBUGビルドの
// み有効 -- 13.3「安全設計」)。Game/Undergroundそれぞれのロード手順
// (loadingScreen.cpp / undergroundLoadingScreen.cpp)から1つだけ追加される
// 想定。今回はFPS・座標・向き・カメラ方向の表示と、シーン即時移動(確認
// 付き)のみ -- アイテム生成・電池操作・ホラーイベント発生・描画切替・
// ログなど残りの機能はSTEP09「デバッグ機能拡張」で追加する。
class DebugManager : public GameObject
{
public:
	enum class State
	{
		Closed,
		Root,       // シーン移動の項目一覧
		ConfirmJump, // 選んだ移動先でよいかの確認
	};

private:
	State m_State = State::Closed;
	int m_Selected = 0;
	int m_JumpTarget = 0; // ConfirmJump中、Rootのどの行から来たか

	// STEP08(仕様書13.3): 一度でも使われたら、通常プレイ記録と混同しないよう
	// 「DEBUG」をHUDに出し続ける(このプレイ内だけのフラグ。セーブはしない)。
	static bool s_Open;
	static bool s_Used;

	void Open();
	void Close();
	void ExecuteJump(int target);

public:
	void Init() override;
	void Uninit() override {}
	void Update() override;
	void Draw() override;

	bool UpdatesWhilePaused() const override { return true; }

	static bool IsOpen() { return s_Open; }
	static bool HasBeenUsed() { return s_Used; }
};
