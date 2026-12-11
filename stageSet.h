// stageSet.h
// DREADBLADE: エリア1・2の背景の追加物とステージ間の演出(ゲーム展開案 3章・4章)。
//  - 奥の門(エリア1・2): 赤い封印の亀裂。エリア1のクリア後に封印が解けて扉が開く(OpenGate)
//  - 古代鍛冶場(エリア2): 闘技場を囲む溶岩の溝、四方の炉(開始演出で順に火が入る: Ignite)、金床
//  - 黒鉄の紋章(エリア2のクリア後): 宙に浮かぶ赤い紋章が現れる(ShowCrest)
// 動ける範囲の外側だけに置くので、戦闘の当たり判定には関わらない。
// 石・木・鉄の部分は3Dモデル(propModel)を箱の大きさに合わせて描く。光る紋様・溶岩・結晶はブロックの発光のまま。
#pragma once

#include "gameObject.h"
#include "propModel.h"
#include <vector>

class StageSet : public GameObject
{
public:
	static constexpr float kGateZ = 20.0f;
	static const int kFurnaceCount = 4;

private:
	struct Prop
	{
		XMFLOAT3 center;
		XMFLOAT3 size;
		XMFLOAT4 color;
		XMFLOAT3 emission;
		const PropModel::Mesh* mesh;   // nullptr ならブロック
		XMFLOAT3 rotation;             // モデルの回転(ピッチ・ヨー・ロール)
	};

	int m_Theme = 1;
	std::vector<Prop> m_Props;
	float m_Time = 0.0f;

	// 門
	float m_GateOpen = -1.0f;      // 負数=閉じている。開き始めてからの時間
	// 炉
	float m_FurnaceLit[kFurnaceCount] = {};
	bool m_FurnaceIgniting[kFurnaceCount] = {};
	float m_EmberTimer = 0.0f;
	// 紋章
	float m_CrestTime = -1.0f;

	void AddProp(const XMFLOAT3& center, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission,
		const char* model = nullptr, const XMFLOAT3& rotation = XMFLOAT3(0.0f, 0.0f, 0.0f));
	void BuildGate();
	void BuildForge();
	void BuildMine();     // STAGE1 崩れた採掘場: 坑木の枠・トロッコの線路・ルインの結晶・岩の山
	void BuildTemple();   // STAGE2 古代遺跡の神殿: 紋様の光る石柱・崩れた像
	void DrawGate();
	void DrawForge();
	void DrawCrest();
	void DrawModels();    // 3Dモデルの置物(propModel)
	static void FurnacePosition(int index, float& outX, float& outZ, float& outYaw);

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void OpenGate();
	bool IsGateOpen() const { return m_GateOpen >= 0.0f; }
	void Ignite(int index);
	void IgniteAll();
	void ShowCrest();
	static Vector3 GetCrestPosition() { return Vector3(0.0f, 7.5f, 9.0f); }
	static Vector3 GetFurnaceMouth(int index);
};
