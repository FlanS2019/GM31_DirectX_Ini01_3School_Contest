#pragma once

#include "gameObject.h"

// STEP02 (懐中電灯バッテリー仕様書 6.1章): 拾うとLightのバッテリー残量を
// 回復するピックアップ。Key(近づくだけで自動回収)と全く同じ挽いで、
// Map.cppのg_Grid上に'V'で配置する(case 'V'参照)。
class BatteryItem : public GameObject
{
private:
	ID3D11InputLayout* m_VertexLayout = nullptr;
	ID3D11VertexShader* m_VertexShader = nullptr;
	ID3D11PixelShader* m_PixelShader = nullptr;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;
};
