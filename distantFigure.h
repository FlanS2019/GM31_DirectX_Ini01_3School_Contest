#pragma once
#include "gameObject.h"

// STEP-fix(ホラー追加・仕様書外): 「特定の部屋で懐中電灯/電灯が消えて、
// 視点の遠くを何かが通る」演出のための使い捨てオブジェクト(horror.cpp参照)。
// 既存のplayer.objモデルをそのまま使い、指定した2点の間をゆっくり横切ら
// せるだけ。生成からm_Duration秒後に自動でSetDestroy(true)する。
class DistantFigure : public GameObject
{
private:
	ID3D11InputLayout* m_VertexLayout = nullptr;
	ID3D11VertexShader* m_VertexShader = nullptr;
	ID3D11PixelShader* m_PixelShader = nullptr;

	Vector3 m_StartPos{};
	Vector3 m_EndPos{};
	float m_Life = 0.0f;
	float m_Duration = 3.0f;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	// start/endの間をduration秒かけて直線移動する(呼んだ時点のm_Positionを
	// startへ合わせる)。
	void SetPath(const Vector3& start, const Vector3& end, float duration)
	{
		m_StartPos = start;
		m_EndPos = end;
		m_Duration = duration;
		m_Position = start;
	}
};
