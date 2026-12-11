// effectManager.h
// BLOCK BREAKER: ヒット演出のまとめ役(仕様書12章)。
//  - 火花(12.1)        : 攻撃方向に飛び散る、発光する細長いブロック
//  - 斬撃エフェクト(12.2): 剣の軌跡に沿った光の帯(SlashTrail)
//  - 衝撃波(12.3)      : 地面に広がるリング + 飛び散る石のブロック + 砂ぼこり
//  - インパクトの閃光   : 当たった瞬間の光(点光源つき)
//  - ダメージ数値       : 位置だけ管理(描画はBattleHud)
//  - 足元の丸影
// 半透明・加算合成なので、不透明なキャラクター/ステージより後(レイヤー3)に描く。
#pragma once

#include "gameObject.h"
#include "blockCharacter.h"
#include <vector>

// 火花の色の系統
enum class SparkStyle
{
	Normal = 0, // 通常攻撃: 白→黄→橙
	Heavy,      // 強攻撃: 少し赤みが強い
	Parry,      // パリィ: 白→青
	Damage,     // プレイヤーの被弾: 白→赤
	Heal,       // ボスの再生(フェーズ2): 白→緑
	Void,       // 雑魚敵(虚無の兵): 白→紫
};

class SlashTrail
{
public:
	struct Sample
	{
		Vector3 base;
		Vector3 tip;
		float time;
	};

	static const int kMaxSamples = 48;

private:
	Sample m_Samples[kMaxSamples];
	int m_Count = 0;
	float m_Life = 0.13f;
	XMFLOAT3 m_Color{ 0.75f, 0.88f, 1.0f };
	float m_Intensity = 1.0f;

public:
	void Clear() { m_Count = 0; }
	void SetStyle(const XMFLOAT3& color, float intensity, float life) { m_Color = color; m_Intensity = intensity; m_Life = life; }
	void AddSample(const Vector3& base, const Vector3& tip, float time);
	void RemoveOld(float now);

	int GetCount() const { return m_Count; }
	const Sample& GetSample(int i) const { return m_Samples[i]; }
	float GetLife() const { return m_Life; }
	const XMFLOAT3& GetColor() const { return m_Color; }
	float GetIntensity() const { return m_Intensity; }
};

class EffectManager : public GameObject
{
public:
	struct DamageNumber
	{
		Vector3 position;
		int value;
		float life;
		float maxLife;
		bool heavy;
		bool heal;    // true: 回復量(「+123」と表示)
	};

private:
	struct Spark
	{
		Vector3 position;
		Vector3 velocity;
		float life;
		float maxLife;
		float width;
		float lengthScale;
		SparkStyle style;
		float gravity;   // 1=普通に落ちる / 0=無重力 / マイナス=舞い上がる(火の粉)
		float drag;
	};

	struct Debris
	{
		Vector3 position;
		Vector3 velocity;
		Vector3 rotation;
		Vector3 spin;
		float size;
		float life;
		float maxLife;
		XMFLOAT4 color;
		XMFLOAT3 emission;
		float gravity;   // 1=普通に落ちる / 0=無重力(宇宙)
	};

	struct Dust
	{
		Vector3 position;
		Vector3 velocity;
		float size;
		float life;
		float maxLife;
	};

	struct Ring
	{
		Vector3 center;
		float maxRadius;
		float life;
		float maxLife;
		XMFLOAT3 color;
		bool linear;   // true: 一定速度で広がる細いリング(ボスの大技。見た目と当たり判定を一致させる)
		float speed;
		bool marker = false; // true: 着地点の予告(外から縮んでくる細いリング)
	};

	struct Flash
	{
		Vector3 position;
		float size;
		float life;
		float maxLife;
		XMFLOAT3 color;
		float spin;
	};

	// 回避の残像(キャラクターの姿をそのままコピーして半透明で描く)
	struct AfterImage
	{
		BlockCharacter model;
		XMFLOAT3 color;
		float life;
		float maxLife;
	};

	std::vector<Spark> m_Sparks;
	std::vector<Debris> m_Debris;
	std::vector<Dust> m_Dust;
	std::vector<Ring> m_Rings;
	std::vector<Flash> m_Flashes;
	std::vector<DamageNumber> m_DamageNumbers;
	std::vector<AfterImage> m_AfterImages;

	static bool s_BlobShadows;

	SlashTrail m_PlayerTrail;
	SlashTrail m_BossTrail;

	ID3D11BlendState* m_AdditiveBlend = nullptr;
	ID3D11Buffer* m_RingBuffer = nullptr;    // 単位リング(三角形ストリップ)
	ID3D11Buffer* m_ThinRingBuffer = nullptr; // 細い単位リング(大技の衝撃波)
	ID3D11Buffer* m_DiscBuffer = nullptr;    // 単位円盤(丸影用、三角形リスト)
	ID3D11Buffer* m_TrailBuffer = nullptr;   // 斬撃軌跡(毎フレーム書き換え)
	int m_RingVertexCount = 0;
	int m_DiscVertexCount = 0;

	static const int kTrailMaxVertices = 1024;

	void CreateMeshes();
	void DrawRing(const Vector3& center, float radius, const XMFLOAT4& color, bool thin = false);
	void DrawDisc(const Vector3& center, float radius, const XMFLOAT4& color);
	void DrawTrail(const SlashTrail& trail, float innerT, float outerT, float innerAlpha, float outerAlpha, const XMFLOAT3& color);
	void BindCustomBuffer(ID3D11Buffer* buffer, D3D11_PRIMITIVE_TOPOLOGY topology);

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	static EffectManager* Get();

	// 足元の丸影を描くか(タイトル画面ではステンシルシャドウを使うのでOFF)
	static void SetBlobShadows(bool enabled) { s_BlobShadows = enabled; }

	void SpawnHitSparks(const Vector3& position, const Vector3& direction, int count, bool heavy);
	void SpawnSparks(const Vector3& position, const Vector3& direction, int count, SparkStyle style, float speedScale = 1.0f);
	void SpawnImpactFlash(const Vector3& position, float size, bool heavy);
	void SpawnColoredFlash(const Vector3& position, float size, const XMFLOAT3& color, float life);
	void SpawnAfterImage(const BlockCharacter& model, const XMFLOAT3& color, float life);

	// 火の粉: ゆっくり舞い上がる小さな火花(フェーズ2のボスの体・必殺技)
	void SpawnEmbers(const Vector3& center, int count, float radius, SparkStyle style);
	// 収束: 周りから一点に吸い込まれる光(必殺技の「武器にエネルギー集中」)
	void SpawnConverge(const Vector3& target, int count, float radius, SparkStyle style);
	// 一定速度で広がる危険なリング(ボスの大技)。ボス側の当たり判定と同じ速さにする
	void SpawnDangerRing(const Vector3& center, float speed, float maxRadius, const XMFLOAT3& color);
	void SpawnShockwave(const Vector3& groundPosition, float radius, bool heavy);
	// 攻撃が来る場所の予告(ボスの跳躍叩きつけの着地点)。lifeの間に外から縮んでくる
	void SpawnTargetMarker(const Vector3& center, float radius, float life, const XMFLOAT3& color);
	void SpawnDebris(const Vector3& position, int count, float power);
	// 色つき・発光する破片(雑魚敵の撃破など)。gravity=0なら無重力でふわっと散る
	void SpawnColoredDebris(const Vector3& position, int count, float power, const XMFLOAT4& color, const XMFLOAT3& emission, float gravity = 1.0f);
	// fromからtoへ一直線に流れる光(雑魚敵→ボスへの「再生の糸」など)
	void SpawnStream(const Vector3& from, const Vector3& to, int count, SparkStyle style, float travelTime = 0.55f);
	void SpawnDust(const Vector3& position, int count, float spread);
	void SpawnDamageNumber(const Vector3& position, int value, bool heavy);
	void SpawnHealNumber(const Vector3& position, int value);

	SlashTrail& GetPlayerTrail() { return m_PlayerTrail; }
	SlashTrail& GetBossTrail() { return m_BossTrail; }
	const std::vector<DamageNumber>& GetDamageNumbers() const { return m_DamageNumbers; }
};
