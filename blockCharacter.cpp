// blockCharacter.cpp
#include "main.h"
#include "blockCharacter.h"
#include "blockMesh.h"

namespace
{
	float LerpF(float a, float b, float t) { return a + (b - a) * t; }

	XMFLOAT3 Lerp3(const XMFLOAT3& a, const XMFLOAT3& b, float t)
	{
		return XMFLOAT3(LerpF(a.x, b.x, t), LerpF(a.y, b.y, t), LerpF(a.z, b.z, t));
	}

	XMMATRIX Rot(const XMFLOAT3& r)
	{
		return XMMatrixRotationRollPitchYaw(r.x, r.y, r.z);
	}

	XMFLOAT3 Add3(const XMFLOAT3& a, const XMFLOAT3& b)
	{
		return XMFLOAT3(a.x + b.x, a.y + b.y, a.z + b.z);
	}

	XMFLOAT4 Bright(const XMFLOAT4& c, float k)
	{
		return XMFLOAT4(c.x * k, c.y * k, c.z * k, c.w);
	}

	// 残像描画中は全パーツをこの色で塗る(DrawGhost()の間だけtrue)
	bool g_GhostMode = false;
	XMFLOAT4 g_GhostColor(1.0f, 1.0f, 1.0f, 1.0f);

	void EmitBox(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT3& emission)
	{
		if (g_GhostMode) BlockMesh::Draw(world, g_GhostColor, XMFLOAT3(0.0f, 0.0f, 0.0f));
		else BlockMesh::Draw(world, color, emission);
	}
}

BlockPose BlockPose::Lerp(const BlockPose& a, const BlockPose& b, float t)
{
	BlockPose p;
	p.body = Lerp3(a.body, b.body, t);
	p.head = Lerp3(a.head, b.head, t);
	p.armL = Lerp3(a.armL, b.armL, t);
	p.armR = Lerp3(a.armR, b.armR, t);
	p.legL = Lerp3(a.legL, b.legL, t);
	p.legR = Lerp3(a.legR, b.legR, t);
	p.weapon = Lerp3(a.weapon, b.weapon, t);
	p.bodyY = LerpF(a.bodyY, b.bodyY, t);
	p.bodyForward = LerpF(a.bodyForward, b.bodyForward, t);
	return p;
}

void BlockCharacter::SetTransform(const XMFLOAT3& position, float yaw, float scale)
{
	m_Position = position;
	m_Yaw = yaw;
	m_Scale = scale;
}

void BlockCharacter::UpdateMatrices()
{
	XMMATRIX root = XMMatrixScaling(m_Scale, m_Scale, m_Scale)
		* XMMatrixRotationRollPitchYaw(m_TiltPitch, m_Yaw, m_TiltRoll)
		* XMMatrixTranslation(m_Position.x, m_Position.y, m_Position.z);

	XMMATRIX body = Rot(m_Pose.body)
		* XMMatrixTranslation(0.0f, kLegLength + m_Pose.bodyY, m_Pose.bodyForward)
		* root;

	XMMATRIX head = Rot(m_Pose.head)
		* XMMatrixTranslation(0.0f, kBodyHeight, 0.0f)
		* body;

	const float shoulderX = kBodyWidth * 0.5f + kArmWidth * 0.5f;
	const float shoulderY = kBodyHeight - 0.08f;

	XMMATRIX armR = Rot(m_Pose.armR)
		* XMMatrixTranslation(shoulderX, shoulderY, 0.0f)
		* body;

	XMMATRIX armL = Rot(m_Pose.armL)
		* XMMatrixTranslation(-shoulderX, shoulderY, 0.0f)
		* body;

	const float hipX = kLegWidth * 0.5f + 0.005f;
	const float hipY = kLegLength + m_Pose.bodyY * 0.6f;

	XMMATRIX legR = Rot(m_Pose.legR)
		* XMMatrixTranslation(hipX, hipY, m_Pose.bodyForward * 0.5f)
		* root;

	XMMATRIX legL = Rot(m_Pose.legL)
		* XMMatrixTranslation(-hipX, hipY, m_Pose.bodyForward * 0.5f)
		* root;

	XMMATRIX weapon = Rot(m_Pose.weapon)
		* XMMatrixTranslation(0.0f, -kArmLength + 0.08f, 0.0f)
		* armR;

	XMStoreFloat4x4(&m_RootFrame, root);
	XMStoreFloat4x4(&m_BodyFrame, body);
	XMStoreFloat4x4(&m_HeadFrame, head);
	XMStoreFloat4x4(&m_ArmRFrame, armR);
	XMStoreFloat4x4(&m_ArmLFrame, armL);
	XMStoreFloat4x4(&m_LegRFrame, legR);
	XMStoreFloat4x4(&m_LegLFrame, legL);
	XMStoreFloat4x4(&m_WeaponFrame, weapon);

	// 刃の根元と先端(当たり判定・斬撃軌跡で使う)
	float baseY = m_Style.gripLength - 0.05f;
	XMVECTOR base = XMVector3TransformCoord(XMVectorSet(0.0f, baseY, 0.0f, 1.0f), weapon);
	XMVECTOR tip = XMVector3TransformCoord(XMVectorSet(0.0f, baseY + m_Style.bladeLength, 0.0f, 1.0f), weapon);
	XMStoreFloat3(&m_BladeBase, base);
	XMStoreFloat3(&m_BladeTip, tip);
}

void BlockCharacter::DrawPart(const XMFLOAT4X4& frame, const XMFLOAT3& offset, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission) const
{
	XMMATRIX world = XMMatrixScaling(size.x, size.y, size.z)
		* XMMatrixTranslation(offset.x, offset.y, offset.z)
		* XMLoadFloat4x4(&frame);
	EmitBox(world, color, emission);
}

void BlockCharacter::Draw(const XMFLOAT3& flash, bool drawWeapon) const
{
	BlockMesh::Begin();

	const BlockStyle& s = m_Style;

	// ---- 胴体 ----
	DrawPart(m_BodyFrame, XMFLOAT3(0.0f, kBodyHeight * 0.5f, 0.0f), XMFLOAT3(kBodyWidth, kBodyHeight, kBodyDepth), s.torso, flash);
	// ベルト
	DrawPart(m_BodyFrame, XMFLOAT3(0.0f, 0.07f, 0.0f), XMFLOAT3(kBodyWidth + 0.03f, 0.10f, kBodyDepth + 0.03f), s.trim, flash);
	// 胸当て(前面のアクセント)
	DrawPart(m_BodyFrame, XMFLOAT3(0.0f, kBodyHeight * 0.62f, kBodyDepth * 0.5f + 0.01f), XMFLOAT3(kBodyWidth * 0.55f, kBodyHeight * 0.38f, 0.04f), Bright(s.torso, 0.75f), flash);

	// ---- 頭 ----
	if (s.helmet)
	{
		const float h = kHeadSize + 0.06f;
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.5f, 0.0f), XMFLOAT3(h, h, h), s.helmetColor, flash);
		// 目のスリット(発光)
		DrawPart(m_HeadFrame, XMFLOAT3(-0.11f, kHeadSize * 0.52f, h * 0.5f + 0.005f), XMFLOAT3(0.12f, 0.05f, 0.02f), s.eye, Add3(s.eyeEmission, flash));
		DrawPart(m_HeadFrame, XMFLOAT3(0.11f, kHeadSize * 0.52f, h * 0.5f + 0.005f), XMFLOAT3(0.12f, 0.05f, 0.02f), s.eye, Add3(s.eyeEmission, flash));
		// とさか
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, h + 0.02f, -0.02f), XMFLOAT3(0.07f, 0.12f, h * 0.9f), s.trim, flash);

		// 角(左右に斜めに伸ばす)
		for (int side = -1; side <= 1; side += 2)
		{
			XMMATRIX horn = XMMatrixScaling(0.10f, 0.38f, 0.10f)
				* XMMatrixTranslation(0.0f, 0.19f, 0.0f)
				* XMMatrixRotationZ(-0.75f * side)
				* XMMatrixTranslation(side * h * 0.5f, kHeadSize * 0.75f, 0.0f)
				* XMLoadFloat4x4(&m_HeadFrame);
			EmitBox(horn, s.trim, flash);
		}
	}
	else
	{
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.5f, 0.0f), XMFLOAT3(kHeadSize, kHeadSize, kHeadSize), s.skin, flash);
		// 髪(上と後ろ)
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize - 0.04f, -0.02f), XMFLOAT3(kHeadSize + 0.04f, 0.12f, kHeadSize + 0.04f), s.hair, flash);
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.6f, -kHeadSize * 0.5f), XMFLOAT3(kHeadSize + 0.04f, kHeadSize * 0.7f, 0.06f), s.hair, flash);
		// 目
		DrawPart(m_HeadFrame, XMFLOAT3(-0.10f, kHeadSize * 0.48f, kHeadSize * 0.5f + 0.005f), XMFLOAT3(0.07f, 0.08f, 0.02f), s.eye, Add3(s.eyeEmission, flash));
		DrawPart(m_HeadFrame, XMFLOAT3(0.10f, kHeadSize * 0.48f, kHeadSize * 0.5f + 0.005f), XMFLOAT3(0.07f, 0.08f, 0.02f), s.eye, Add3(s.eyeEmission, flash));
	}

	// ---- 腕(袖+手) ----
	DrawPart(m_ArmRFrame, XMFLOAT3(0.0f, -kArmLength * 0.35f, 0.0f), XMFLOAT3(kArmWidth, kArmLength * 0.70f, kArmWidth), s.sleeve, flash);
	DrawPart(m_ArmRFrame, XMFLOAT3(0.0f, -kArmLength * 0.84f, 0.0f), XMFLOAT3(kArmWidth * 0.95f, kArmLength * 0.32f, kArmWidth * 0.95f), s.hand, flash);
	DrawPart(m_ArmLFrame, XMFLOAT3(0.0f, -kArmLength * 0.35f, 0.0f), XMFLOAT3(kArmWidth, kArmLength * 0.70f, kArmWidth), s.sleeve, flash);
	DrawPart(m_ArmLFrame, XMFLOAT3(0.0f, -kArmLength * 0.84f, 0.0f), XMFLOAT3(kArmWidth * 0.95f, kArmLength * 0.32f, kArmWidth * 0.95f), s.hand, flash);
	// 肩当て
	DrawPart(m_ArmRFrame, XMFLOAT3(0.02f, -0.06f, 0.0f), XMFLOAT3(kArmWidth + 0.06f, 0.14f, kArmWidth + 0.06f), s.trim, flash);
	DrawPart(m_ArmLFrame, XMFLOAT3(-0.02f, -0.06f, 0.0f), XMFLOAT3(kArmWidth + 0.06f, 0.14f, kArmWidth + 0.06f), s.trim, flash);

	// ---- 脚(ズボン+ブーツ) ----
	DrawPart(m_LegRFrame, XMFLOAT3(0.0f, -kLegLength * 0.40f, 0.0f), XMFLOAT3(kLegWidth, kLegLength * 0.80f, kLegWidth), s.legs, flash);
	DrawPart(m_LegRFrame, XMFLOAT3(0.0f, -kLegLength * 0.88f, 0.02f), XMFLOAT3(kLegWidth + 0.02f, kLegLength * 0.24f, kLegWidth + 0.06f), s.boots, flash);
	DrawPart(m_LegLFrame, XMFLOAT3(0.0f, -kLegLength * 0.40f, 0.0f), XMFLOAT3(kLegWidth, kLegLength * 0.80f, kLegWidth), s.legs, flash);
	DrawPart(m_LegLFrame, XMFLOAT3(0.0f, -kLegLength * 0.88f, 0.02f), XMFLOAT3(kLegWidth + 0.02f, kLegLength * 0.24f, kLegWidth + 0.06f), s.boots, flash);

	if (!drawWeapon) return;

	// ---- 武器(柄・鍔・刃) ----
	const float g = s.gripLength;
	const float baseY = g - 0.05f;
	DrawPart(m_WeaponFrame, XMFLOAT3(0.0f, g * 0.5f - 0.10f, 0.0f), XMFLOAT3(0.06f, g, 0.06f), s.grip, flash);
	DrawPart(m_WeaponFrame, XMFLOAT3(0.0f, -0.13f, 0.0f), XMFLOAT3(0.09f, 0.09f, 0.09f), s.guard, flash);
	DrawPart(m_WeaponFrame, XMFLOAT3(0.0f, g - 0.10f, 0.0f), XMFLOAT3(s.bladeWidth * 2.3f, 0.07f, 0.11f), s.guard, flash);
	// 刃(中心+縁の2層で、少しだけ光らせる)
	DrawPart(m_WeaponFrame, XMFLOAT3(0.0f, baseY + s.bladeLength * 0.5f, 0.0f), XMFLOAT3(s.bladeWidth * 1.10f, s.bladeLength * 0.98f, s.bladeThickness * 0.55f), s.bladeEdge, Add3(s.bladeEdgeEmission, flash));
	DrawPart(m_WeaponFrame, XMFLOAT3(0.0f, baseY + s.bladeLength * 0.5f, 0.0f), XMFLOAT3(s.bladeWidth * 0.70f, s.bladeLength, s.bladeThickness), s.blade, Add3(s.bladeEmission, flash));
	// 切っ先(45度回したブロックで尖らせる)
	{
		XMMATRIX tip = XMMatrixScaling(s.bladeWidth * 0.78f, s.bladeWidth * 0.78f, s.bladeThickness * 0.55f)
			* XMMatrixRotationZ(XM_PIDIV4)
			* XMMatrixTranslation(0.0f, baseY + s.bladeLength, 0.0f)
			* XMLoadFloat4x4(&m_WeaponFrame);
		EmitBox(tip, s.bladeEdge, Add3(s.bladeEdgeEmission, flash));
	}
}

void BlockCharacter::DrawGhost(const XMFLOAT4& color) const
{
	g_GhostMode = true;
	g_GhostColor = color;
	Draw(XMFLOAT3(0.0f, 0.0f, 0.0f), true);
	g_GhostMode = false;
}

XMFLOAT3 BlockCharacter::GetHeadPosition() const
{
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3TransformCoord(XMVectorSet(0.0f, kHeadSize * 0.5f, 0.0f, 1.0f), XMLoadFloat4x4(&m_HeadFrame)));
	return out;
}

XMFLOAT3 BlockCharacter::GetChestPosition() const
{
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3TransformCoord(XMVectorSet(0.0f, kBodyHeight * 0.6f, 0.0f, 1.0f), XMLoadFloat4x4(&m_BodyFrame)));
	return out;
}
