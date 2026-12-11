// titleSet.h
// DREADBLADE: タイトル画面専用の3D演出(タイトル画面・ロゴ演出仕様書 4章・5章)。
// 戦闘用の闘技場(Arena)はそのまま使い、その上にタイトル画面だけの物を足す:
//  - 奥: 巨大な門と、ボスが立つ三段の祭壇(両脇にかがり火)
//  - 床: 円形の紋章がゆっくり回りながら赤橙色に明滅
//  - 光: プレイヤーとボスの背後からのリムライト、手前からの弱い補助光
//  - 粒子: 画面の手前と奥を漂う火の粉
//  - 霧: 遠景に薄い霧の層を重ねて奥行きを出す
//  - 遠雷: 数秒に一度、遠くに光の柱が立ち、全体が一瞬照らされる
// 戦闘のAIや当たり判定は一切動かさない、見た目だけの軽い処理。
// 門・祭壇・かがり火の台は3Dモデル(propModel)を箱の大きさに合わせて描き、炎と火の粉は光の粒(FireFx)。
#pragma once

#include "gameObject.h"
#include "propModel.h"
#include <vector>

class TitleSet : public GameObject
{
public:
	// 配置(title.cppのキャラクター配置と合わせる)
	static constexpr float kDaisX = 0.4f;
	static constexpr float kDaisZ = 7.5f;
	static constexpr float kDaisTop = 1.0f;   // ボスが立つ高さ
	static constexpr float kGateZ = 16.8f;

private:
	struct Prop
	{
		XMFLOAT3 center;
		XMFLOAT3 size;
		XMFLOAT4 color;
		XMFLOAT3 emission;
		const PropModel::Mesh* mesh;   // nullptr ならブロック(光る紋様など)
	};

	struct Ember
	{
		Vector3 position;
		Vector3 velocity;
		float life;
		float maxLife;
		float size;
		float phase;
	};

	struct FogLayer
	{
		XMFLOAT3 center;
		XMFLOAT3 size;
		float alpha;
		float drift;
	};

	std::vector<Prop> m_Props;
	std::vector<Ember> m_Embers;
	std::vector<FogLayer> m_Fog;
	float m_Time = 0.0f;

	// 遠雷
	float m_NextLightning = 5.0f;
	float m_LightningTime = -1.0f;   // 負数=光っていない
	float m_LightningX = 0.0f;
	bool m_SecondFlashDone = false;
	bool m_ThunderDone = false;
	bool m_AutoLightning = true;
	float m_EmblemBoost = 1.0f;

	void AddProp(const XMFLOAT3& center, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission, const char* model = nullptr);
	void BuildGate();
	void BuildDais();
	void SpawnEmber(bool anywhere);
	void UpdateLightning(float dt);

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// オープニング用: 遠雷を自動で出さず、好きな瞬間に落とす / 紋章の明るさを変える
	void SetAutoLightning(bool enabled) { m_AutoLightning = enabled; }
	void TriggerLightning(float x);
	void SetEmblemBoost(float boost) { m_EmblemBoost = boost; }
};
