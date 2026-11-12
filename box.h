#pragma once

#include "gameObject.h"

class Box : public GameObject
{
private:
	Vector3 m_Velocity{ 0,0,0 };

	ID3D11InputLayout* m_VertexLayout;
	ID3D11VertexShader* m_VertexShader;
	ID3D11PixelShader* m_PixelShader;

	bool m_Blocking = true;

public:
	void Init()override;
	void Uninit()override;
	void Update()override;
	void Draw()override;

	virtual bool IsBlocking() const { return m_Blocking; }

	// STEP: Box::Draw()はtranslateを(pos.x, pos.y - scale.y, pos.z)にして
	// 描画している(頂点モデルはワールド-1..1前提)ため、実際に見えている
	// 箱のY方向の中心はpos.yそのものではなくpos.y - scale.yになる。
	// Player.cppの当たり判定はこの「見た目の中心Y」を使う必要があるが、
	// Door(door.h)は自前のDraw()でオフセット無しのpos.yをそのまま中心として
	// 描いているため、サブクラスごとに値を変えられるよう仮想関数にする。
	virtual float GetCollisionCenterY() const { return m_Position.y - m_Scale.y; }

	// STEP51: walls/ceiling/door-frames -- never cull. These are exactly the
	// large, structural pieces a generic fixed-radius cull sphere can't
	// safely approximate (see gameObject.h IsCullable()).
	bool IsCullable() const override { return false; }

	void SetBlocking(bool blocking) { m_Blocking = blocking; }

	// STEP02(stage2)-detail: lets a subclass swap the model file Init()
	// loads (see undergroundWall.h) without touching Init()/Uninit()/Draw()
	// or any of the collision plumbing -- Manager::GetGameObjects<Box>()
	// finds subclass instances via dynamic_cast, so a subclass still blocks
	// the player exactly like a plain Box.
	virtual const char* GetModelPath() const { return "model\\box.obj"; }
};
