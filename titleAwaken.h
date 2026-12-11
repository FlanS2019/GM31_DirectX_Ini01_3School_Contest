// titleAwaken.h
// DREADBLADE: タイトル画面の特殊演出「覚醒の一閃」。
//   メニュー以外の場所をクリックすると、主人公が最終形態(黒鉄の鎧+赤い亀裂+マント)に覚醒し、
//   巨大な光の刃でラスボスを斬って、元のタイトル画面に戻る(約7秒)。
//
//   使っている処理:
//    - 布の挙動      : 覚醒と同時に背中へマントが現れ、質点とバネで風になびく(肩に留めた上端は体と一緒に動く)
//    - パラメトリック曲線: 集まる火の粉、床の亀裂、浮き上がる瓦礫の軌道
//    - パーティクル / アルファブレンド(加算): 光の刃・刃の軌跡・光の柱・床の光輪
//   覚醒した見た目そのものは BlockCharacter::MakeAwakenedStyle()(後でラスボス戦でも使う)
#pragma once

#include "gameObject.h"
#include <vector>

class TitleAwaken : public GameObject
{
private:
	// ---- マント(布) ----
	struct Cape
	{
		bool active = false;
		int cols = 0;
		int rows = 0;
		std::vector<Vector3> pos;
		std::vector<Vector3> prev;
		struct Spring { int a; int b; float rest; };
		std::vector<Spring> springs;
	};
	Cape m_Cape;

	// ---- 浮き上がる瓦礫 ----
	struct Rock
	{
		Vector3 base;      // 床の上の出発点
		Vector3 pos;
		Vector3 vel;
		float size;
		float spin;
		float rise;        // 浮き上がる高さ
		float delay;
		bool flying;       // 衝撃で吹き飛んだ後
	};
	std::vector<Rock> m_Rocks;

	// ---- 床の亀裂(主人公の周り / ボスへ走る一直線) ----
	struct Fissure
	{
		std::vector<Vector3> points;
		float startTime;   // 伸び始める時刻
		float growTime;    // 伸びきるまでの時間
	};
	std::vector<Fissure> m_Rings;   // 主人公の足元から放射状
	Fissure m_Cleave;               // 主人公からボスへ

	// ---- 光の刃の軌跡 ----
	struct TrailSample { Vector3 base; Vector3 tip; float time; };
	std::vector<TrailSample> m_Trail;

	bool m_Active = false;
	float m_Time = 0.0f;
	float m_Awaken = 0.0f;
	float m_BladeGrow = 0.0f;   // 光の刃の伸び(0..1)
	float m_Heat = 0.0f;        // 床の亀裂の熱(1=白熱 → 0=冷えた)
	float m_PillarTime = -1.0f; // 光の柱(ボスに命中してからの時間)
	float m_FlashWhite = 0.0f;  // 画面の白い閃光(TitleMenuが描く)
	float m_FlashRed = 0.0f;
	float m_StartYaw = 0.0f;
	float m_EmberTimer = 0.0f;
	float m_RumbleTimer = 0.0f;
	int m_Step = 0;             // 一度だけ鳴らす音・出す演出の進み具合

	Vector3 m_PlayerPos{ 0, 0, 0 };
	Vector3 m_BossPos{ 0, 0, 0 };
	Vector3 m_BladeBase{ 0, 0, 0 };
	Vector3 m_BladeEnd{ 0, 0, 0 };

	ID3D11Buffer* m_DynamicBuffer = nullptr;
	ID3D11BlendState* m_AdditiveBlend = nullptr;
	ID3D11DepthStencilState* m_NoWriteState = nullptr;

	void Begin();
	void Finish();
	void UpdateTimeline(float dt);
	void UpdateCamera();

	void SpawnCape();
	void UpdateCape(float dt);
	void BreakCape();

	void BuildFissures();
	void SpawnRocks();
	void UpdateRocks(float dt);

	float BossYaw() const;
	Vector3 ToBoss() const;

	void BindBuffer(D3D11_PRIMITIVE_TOPOLOGY topology);
	void SetAdditive(bool on);
	void DrawCape();
	void DrawBlade();
	void DrawTrail();
	void DrawFissure(const Fissure& f, float width);
	void DrawGroundRing();
	void DrawPillar();
	void DrawRocks();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// メニュー以外がクリックされた時に呼ぶ(演出中は無視)
	bool Trigger();
	bool IsActive() const { return m_Active; }

	// 画面の飾り(TitleMenu)用: UIを隠す度合い・上下の黒帯・閃光
	float GetUiHide() const;
	float GetLetterbox() const;
	float GetFlashWhite() const { return m_FlashWhite; }
	float GetFlashRed() const { return m_FlashRed; }
};
