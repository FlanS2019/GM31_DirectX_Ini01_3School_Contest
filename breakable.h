// breakable.h
// DREADBLADE: 壊せる木箱・樽(追加改修・最終強化指示書 4-2章)。
//   配置ファイルの「g 5 x z 向き」(木箱) / 「g 6 x z 向き」(樽) で置く(FieldMap::SpawnGoblins が作る)。
//   剣で叩くと揺れ、木箱は1回・樽は2回で壊れる。中からルーン・素材・まれに回復薬。
//   壊れるまではプレイヤーとゴブリンの通り道をふさぐ(PushOut)。その場所に来るたびに元に戻る。
#pragma once

#include "gameObject.h"
#include "main.h"
#include <vector>

class Breakable : public GameObject
{
public:
	enum class Kind { Crate = 0, Barrel = 1 };

private:
	Kind m_Kind = Kind::Crate;
	float m_Yaw = 0.0f;
	int m_Hp = 1;
	int m_LastHitId = -1;
	bool m_Broken = false;
	float m_Shake = 0.0f;       // 叩かれた時の揺れ(秒)
	int m_Zone = 0;             // 落とす素材: 0 = 森・草原 / 1 = 狭間の世界

	static std::vector<Breakable*> s_List;   // 今の場所にある箱・樽(当たりを毎フレーム探さないように)

	void Break(const Vector3& from);
	float HalfSize() const { return (m_Kind == Kind::Crate) ? 0.45f : 0.38f; }

public:
	void Setup(Kind kind, const Vector3& position, float yaw, int zone);
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsBroken() const { return m_Broken; }
	// 剣が当たった(同じ攻撃では1回だけ)。当たったら true
	bool TakeHit(int hitId, const Vector3& from, bool heavy);
	void GetHurtCapsule(Vector3& outA, Vector3& outB, float& outRadius) const;

	// 壊れていない箱・樽から押し出す(プレイヤー・ゴブリンの移動の後に呼ぶ)
	static void PushOut(Vector3& position, float radius);
	static const std::vector<Breakable*>& GetAll() { return s_List; }
};
