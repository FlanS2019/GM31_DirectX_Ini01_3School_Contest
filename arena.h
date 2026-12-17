// arena.h
// BLOCK BREAKER: 戦闘ステージ(仕様書3章)。円形のアリーナ。
//  - 中央: 石畳の主戦闘エリア(半径GetPlayRadius()以内しか動けない = 見えない壁)
//  - 外周: 低い石の縁 + 松明付きの柱
//  - 背景: 遠くに崖のようなブロックの壁
// 石畳・柱・縁石・崖は3Dモデル(propModel。フリー素材 CC0)を箱の大きさに合わせて描く。
// 星空・惑星・結界の光など、光そのものの表現はブロックのまま。
//
// フェーズ2(ボスの咆哮)で「宇宙へ転移」する:
//   地鳴り(外側が揺れる)→ 白い閃光 → 闘技場の外側・柱・崖が崩れて宇宙へ散っていく
//   → 中央の石畳だけが浮島として残り、星空・星雲・惑星・太陽・小惑星が現れる
//   → 浮島の縁に光の結界。動ける範囲も少し広くなる
//
// DREADBLADE: ステージごとの見た目(テーマ)。Arenaを作る前に Arena::SetTheme() で決める
//   0 = 封印の間(ラスボス戦・タイトル。今までどおり)
//   1 = 崩れた闘技場(エリア1): 夕暮れ色の石、折れた柱だらけ
//   2 = 古代鍛冶場(エリア2): 黒鉄の床、煙突のような柱、赤黒い岩壁
#pragma once

#include "gameObject.h"
#include "propModel.h"
#include <vector>

class Arena : public GameObject
{
public:
	static constexpr float kPlayRadius = 13.5f;       // 通常時、キャラクターが動ける半径
	static constexpr float kSpacePlayRadius = 16.0f;  // 宇宙の浮島で動ける半径
	static constexpr float kIslandRadius = 17.0f;     // 浮島として残る石畳の半径
	static constexpr float kRimRadius = 14.6f;   // 石の縁
	static constexpr float kPillarRadius = 18.5f; // 柱の並ぶ半径

	static const int kPillarCount = 10;
	static const int kTorchCount = 6; // 点光源の上限(16)を食いつぶさないよう一部の柱だけ

private:
	struct Tile
	{
		XMFLOAT3 center;
		XMFLOAT3 size;
		XMFLOAT4 color;
		bool island;      // 宇宙に転移しても残る(浮島の石畳)
		int kind;         // 0=床 1=縁 2=柱 3=崖 4=地面
		const PropModel::Mesh* mesh = nullptr;   // 箱の代わりに描くモデル(nullptrならブロック)
		float yaw = 0.0f;
	};

	// 崩れて宇宙へ散っていくブロック
	struct Falling
	{
		Vector3 center;
		Vector3 velocity;
		Vector3 rotation;
		Vector3 spin;
		XMFLOAT3 size;
		XMFLOAT4 color;
		float life;
		float maxLife;
		const PropModel::Mesh* mesh;
		float yaw;
	};

	// 宇宙の背景
	struct Star
	{
		XMFLOAT3 position;
		float size;
		XMFLOAT3 color;
		float phase;
		float rate;
	};
	struct SkyBox
	{
		XMFLOAT3 position;
		XMFLOAT3 size;
		XMFLOAT3 rotation;
		XMFLOAT4 color;
		XMFLOAT3 emission;
		const PropModel::Mesh* mesh = nullptr;   // 岩のモデル(nullptrならブロック。光る結晶など)
	};
	struct Asteroid
	{
		float radius;
		float angle;
		float speed;
		float height;
		float size;
		float spin;
		float phase;
		XMFLOAT4 color;
		const PropModel::Mesh* mesh;
	};

	std::vector<Tile> m_Tiles;     // 床・縁・崖などの静的なブロック
	std::vector<Falling> m_Falling;
	std::vector<Star> m_Stars;
	std::vector<SkyBox> m_Nebula;    // 半透明の星雲(深度なしで一番奥に描く)
	std::vector<SkyBox> m_Underside; // 浮島の裏側の岩
	std::vector<Asteroid> m_Asteroids;
	float m_Time = 0.0f;

	// 宇宙への転移
	float m_TransitionTime = -1.0f;  // 負数=まだ始まっていない
	bool m_Switched = false;

	static bool s_Space;
	static bool s_Town;   // 町にいる間(アリーナが無い)。カメラの柱よけをしない
	static int s_Theme;
	static float s_SpaceFade;     // 0→1 宇宙の背景が現れる
	static float s_PlayRadius;
	static float s_Size;   // 闘技場の大きさの倍率(封印の間 = ラスボス戦は広い)

	void BuildFloor();
	void BuildRim();
	void BuildPillars();
	void BuildBackdrop();
	void BuildSpace();

	void SwitchToSpace();
	void DrawSpaceSky();
	void DrawPiece(const PropModel::Mesh* mesh, const XMFLOAT3& size, const XMMATRIX& rotationAndPosition, const XMFLOAT4& color, bool& blockReady);
	void DrawTorch(const XMFLOAT3& wallPoint, float nx, float nz, int index);
	void DrawIsland();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// フェーズ2の咆哮で呼ぶ(地鳴り→閃光→宇宙へ)
	void BeginSpaceTransition();
	bool IsTransitioning() const { return m_TransitionTime >= 0.0f && !m_Switched; }

	static bool IsSpace() { return s_Space; }

	// 3 = 虚無の祭壇(裏ボス戦): 最初から星の海に浮かぶ浮島。黒い渦と紫の結界
	enum Theme { ThemeSeal = 0, ThemeRuins = 1, ThemeForge = 2, ThemeVoid = 3 };
	static void SetTheme(int theme) { s_Theme = theme; }
	static int GetTheme() { return s_Theme; }
	// 奥の門と重なる柱は置かない(エリア1・2)
	static bool PillarActive(int index);
	static float GetPlayRadius() { return s_PlayRadius; }
	static float GetSize() { return s_Size; }

	// 円形の見えない壁: posをアリーナの内側に押し戻す(radiusはキャラクターの太さ)
	static void ClampToArena(Vector3& pos, float radius);

	// カメラの柱よけ用。宇宙では柱が無いので0
	static int GetPillarCount() { return (s_Space || s_Town) ? 0 : kPillarCount; }
	static void SetTown(bool town) { s_Town = town; }
	static void GetPillar(int index, Vector3& outCenter, float& outRadius);
};
