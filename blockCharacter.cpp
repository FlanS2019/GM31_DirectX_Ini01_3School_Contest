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
	// 影の描画中はワールド行列の後ろにシャドウ行列を掛ける(DrawShadow()の間だけtrue)
	bool g_ShadowMode = false;
	XMFLOAT4X4 g_ShadowMatrix;

	void EmitBox(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT3& emission)
	{
		if (g_ShadowMode) BlockMesh::Draw(world * XMLoadFloat4x4(&g_ShadowMatrix), g_GhostColor, XMFLOAT3(0.0f, 0.0f, 0.0f));
		else if (g_GhostMode) BlockMesh::Draw(world, g_GhostColor, XMFLOAT3(0.0f, 0.0f, 0.0f));
		else BlockMesh::Draw(world, color, emission);
	}

	XMFLOAT4 Mix4(const XMFLOAT4& a, const XMFLOAT4& b, float t)
	{
		return XMFLOAT4(LerpF(a.x, b.x, t), LerpF(a.y, b.y, t), LerpF(a.z, b.z, t), LerpF(a.w, b.w, t));
	}

	float Sat01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	// ---- 覚醒の亀裂 ----
	// パーツの面の上に引く折れ線。(x0,y0)→(x1,y1) はパーツのローカル座標、z はその面の位置。
	// th = 亀裂が伸び始める覚醒度(胸が0で、腕・脚ほど遅い → 胸から全身へ広がって見える)
	struct CrackSeg { float x0, y0, x1, y1, z, th; };

	const CrackSeg kChestCracks[] =
	{
		// 胸当ての上(z=胸当ての前面)
		{ 0.00f, 0.47f, -0.06f, 0.53f, 0.177f, 0.00f },
		{ -0.06f, 0.53f, -0.04f, 0.59f, 0.177f, 0.10f },
		{ 0.00f, 0.47f, 0.07f, 0.44f, 0.177f, 0.05f },
		{ 0.07f, 0.44f, 0.12f, 0.50f, 0.177f, 0.15f },
		{ 0.00f, 0.47f, 0.02f, 0.38f, 0.177f, 0.08f },
		{ 0.02f, 0.38f, -0.05f, 0.34f, 0.177f, 0.20f },
		// 胸当ての下(胴体の前面)
		{ 0.02f, 0.31f, 0.06f, 0.23f, 0.146f, 0.25f },
		{ 0.06f, 0.23f, 0.01f, 0.13f, 0.146f, 0.35f },
		{ -0.04f, 0.30f, -0.12f, 0.22f, 0.146f, 0.30f },
		// 背中
		{ 0.00f, 0.62f, 0.08f, 0.46f, -0.146f, 0.20f },
		{ 0.08f, 0.46f, -0.03f, 0.31f, -0.146f, 0.30f },
		{ -0.03f, 0.31f, 0.04f, 0.15f, -0.146f, 0.40f },
	};
	const CrackSeg kArmCracks[] =
	{
		{ 0.00f, -0.10f, 0.03f, -0.23f, 0.116f, 0.30f },
		{ 0.03f, -0.23f, -0.02f, -0.36f, 0.116f, 0.42f },
		{ -0.02f, -0.36f, 0.02f, -0.49f, 0.116f, 0.52f },
	};
	const CrackSeg kLegCracks[] =
	{
		{ 0.02f, -0.07f, -0.02f, -0.21f, 0.131f, 0.45f },
		{ -0.02f, -0.21f, 0.03f, -0.37f, 0.131f, 0.58f },
		{ 0.03f, -0.37f, -0.01f, -0.52f, 0.131f, 0.68f },
	};

	void DrawCracks(const XMFLOAT4X4& frame, const CrackSeg* segs, int count, float awaken, float mirrorX,
		const XMFLOAT4& color, const XMFLOAT3& emission)
	{
		for (int i = 0; i < count; i++)
		{
			const CrackSeg& c = segs[i];
			float grow = Sat01((awaken - c.th) / 0.3f);
			if (grow <= 0.0f) continue;
			float x0 = c.x0 * mirrorX;
			float x1 = c.x1 * mirrorX;
			float dx = (x1 - x0) * grow;
			float dy = (c.y1 - c.y0) * grow;
			float len = sqrtf(dx * dx + dy * dy);
			if (len < 0.001f) continue;
			XMMATRIX world = XMMatrixScaling(len + 0.012f, 0.022f, 0.012f)
				* XMMatrixRotationZ(atan2f(dy, dx))
				* XMMatrixTranslation(x0 + dx * 0.5f, c.y0 + dy * 0.5f, c.z)
				* XMLoadFloat4x4(&frame);
			EmitBox(world, color, emission);
		}
	}
}

BlockStyle BlockCharacter::MakeAwakenedStyle(const BlockStyle& base, float k, float pulse)
{
	k = Sat01(k);
	BlockStyle s = base;
	const XMFLOAT4 iron(0.085f, 0.080f, 0.088f, 1.0f);     // 焼けた黒鉄
	const XMFLOAT4 ironLight(0.15f, 0.14f, 0.15f, 1.0f);
	const XMFLOAT4 bronze(0.32f, 0.21f, 0.12f, 1.0f);      // くすんだ青銅の縁取り

	s.torso = Mix4(base.torso, iron, k);
	s.sleeve = Mix4(base.sleeve, iron, k);
	s.hand = Mix4(base.hand, ironLight, k);
	s.legs = Mix4(base.legs, iron, k);
	s.boots = Mix4(base.boots, ironLight, k);
	s.trim = Mix4(base.trim, bronze, k);
	s.guard = Mix4(base.guard, bronze, k);
	s.blade = Mix4(base.blade, XMFLOAT4(0.10f, 0.09f, 0.10f, 1.0f), k);
	s.bladeEdge = Mix4(base.bladeEdge, XMFLOAT4(0.95f, 0.28f, 0.10f, 1.0f), k);

	float glow = k * (0.75f + 0.25f * pulse);
	s.bladeEmission = Lerp3(base.bladeEmission, XMFLOAT3(0.10f, 0.01f, 0.0f), k);
	s.bladeEdgeEmission = Lerp3(base.bladeEdgeEmission, XMFLOAT3(1.5f * glow, 0.22f * glow, 0.04f * glow), k);

	// 兜は覚醒の途中(閃光の瞬間)で切り替える
	s.helmet = (k >= 0.5f) || base.helmet;
	s.helmetColor = ironLight;
	s.sweptHorns = true;
	s.eye = XMFLOAT4(1.0f, 0.30f, 0.08f, 1.0f);
	s.eyeEmission = XMFLOAT3(2.4f * glow, 0.40f * glow, 0.06f * glow);

	s.awaken = k;
	s.crackEmission = XMFLOAT3(2.2f * glow, 0.42f * glow, 0.07f * glow);
	return s;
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

	// 左手の剣: 右手の剣の向きを左右反転して左腕に付ける
	XMFLOAT3 wl(m_Pose.weapon.x, -m_Pose.weapon.y, -m_Pose.weapon.z);
	XMMATRIX weaponL = Rot(wl)
		* XMMatrixTranslation(0.0f, -kArmLength + 0.08f, 0.0f)
		* armL;
	XMStoreFloat4x4(&m_WeaponLFrame, weaponL);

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
	if (s.hood)
	{
		// 頭巾と白い仮面(虚無の剣聖)。目の位置に横一本の光の筋と、縦に走るひび
		const float h = kHeadSize + 0.06f;
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.52f, -0.02f), XMFLOAT3(h + 0.04f, h + 0.02f, h + 0.04f), s.hoodColor, flash);
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, h + 0.01f, h * 0.30f), XMFLOAT3(h + 0.08f, 0.09f, h * 0.55f), Bright(s.hoodColor, 1.3f), flash);   // ひさし
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.20f, -h * 0.55f), XMFLOAT3(h + 0.02f, kHeadSize * 0.75f, 0.10f), s.hoodColor, flash);  // 後ろへ垂れる布
		const float fz = h * 0.5f + 0.03f;
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.46f, fz), XMFLOAT3(kHeadSize * 0.80f, kHeadSize * 0.78f, 0.04f), s.maskColor, flash);
		DrawPart(m_HeadFrame, XMFLOAT3(0.0f, kHeadSize * 0.56f, fz + 0.025f), XMFLOAT3(kHeadSize * 0.66f, 0.035f, 0.02f), s.eye, Add3(s.eyeEmission, flash));
		DrawPart(m_HeadFrame, XMFLOAT3(kHeadSize * 0.16f, kHeadSize * 0.34f, fz + 0.022f), XMFLOAT3(0.022f, kHeadSize * 0.34f, 0.015f), s.trim,
			Add3(XMFLOAT3(s.haloEmission.x * 0.5f, s.haloEmission.y * 0.5f, s.haloEmission.z * 0.5f), flash));
	}
	else if (s.helmet)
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
			if (s.sweptHorns)
			{
				// 覚醒: 後ろへ流れる2段の角
				XMMATRIX root = XMMatrixRotationX(-0.95f) * XMMatrixRotationZ(-0.30f * side)
					* XMMatrixTranslation(side * h * 0.40f, kHeadSize * 0.80f, 0.02f) * XMLoadFloat4x4(&m_HeadFrame);
				EmitBox(XMMatrixScaling(0.09f, 0.30f, 0.09f) * XMMatrixTranslation(0.0f, 0.15f, 0.0f) * root, s.trim, flash);
				EmitBox(XMMatrixScaling(0.06f, 0.24f, 0.06f) * XMMatrixTranslation(0.0f, 0.12f, 0.0f)
					* XMMatrixRotationX(-0.55f) * XMMatrixTranslation(0.0f, 0.28f, 0.0f) * root, s.trim, flash);
				continue;
			}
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

	// ---- 外套(肩から背中へ。3枚をつないで、なびく) ----
	if (s.cape)
	{
		const float len = 0.48f;
		const float w0 = kBodyWidth + 0.20f;
		// 体の前後の傾きを打ち消して、いつも下へ垂れるように
		float lift = s.capeLift < 0.0f ? 0.0f : (s.capeLift > 1.0f ? 1.0f : s.capeLift);
		XMMATRIX frame = XMMatrixRotationZ(s.capeSway * 0.35f) * XMMatrixRotationX(-m_Pose.body.x * 0.8f + 0.10f + 0.35f * lift + s.capeSway * 0.5f)
			* XMMatrixTranslation(0.0f, kBodyHeight - 0.03f, -kBodyDepth * 0.5f - 0.03f) * XMLoadFloat4x4(&m_BodyFrame);
		// 肩の留め具
		EmitBox(XMMatrixScaling(w0 + 0.04f, 0.08f, 0.08f) * XMMatrixTranslation(0.0f, 0.0f, 0.02f) * frame, s.trim, flash);
		for (int i = 0; i < 3; i++)
		{
			float w = w0 - 0.06f * (float)i;
			EmitBox(XMMatrixScaling(w, len + 0.02f, 0.045f) * XMMatrixTranslation(0.0f, -len * 0.5f, 0.0f) * frame, s.capeColor, flash);
			EmitBox(XMMatrixScaling(w - 0.06f, len, 0.02f) * XMMatrixTranslation(0.0f, -len * 0.5f, 0.03f) * frame, s.capeLining, Add3(s.capeLiningEmission, flash));
			if (i == 2)
			{
				// すその縁取り(切れ込みのあるすそ)
				EmitBox(XMMatrixScaling(w + 0.01f, 0.05f, 0.06f) * XMMatrixTranslation(0.0f, -len + 0.03f, 0.0f) * frame, s.trim, flash);
				for (int k = -1; k <= 1; k += 2)
					EmitBox(XMMatrixScaling(w * 0.30f, 0.12f, 0.045f) * XMMatrixTranslation(k * w * 0.30f, -len - 0.06f, 0.0f) * frame, s.capeColor, flash);
			}
			// 次の1枚: 下へ行くほど大きく揺れ、持ち上がる
			float bend = 0.06f + 0.22f * lift + s.capeSway * (0.45f + 0.25f * (float)i);
			frame = XMMatrixRotationX(bend) * XMMatrixTranslation(0.0f, -len, 0.0f) * frame;
		}
	}

	// ---- 光輪(頭の後ろ。欠けた円がゆっくり回る) ----
	if (s.halo)
	{
		const int n = 16;
		const float r = 0.42f;
		XMMATRIX center = XMMatrixRotationZ(s.haloSpin) * XMMatrixTranslation(0.0f, kHeadSize * 0.62f, -(kHeadSize + 0.06f) * 0.5f - 0.20f) * XMLoadFloat4x4(&m_HeadFrame);
		for (int i = 0; i < n; i++)
		{
			if (i == 3 || i == 4 || i == 11) continue;   // 欠けた所
			float a = (float)i / (float)n * XM_2PI;
			EmitBox(XMMatrixScaling(0.15f, 0.05f, 0.04f) * XMMatrixRotationZ(a + XM_PIDIV2) * XMMatrixTranslation(cosf(a) * r, sinf(a) * r, 0.0f) * center,
				s.haloColor, Add3(s.haloEmission, flash));
		}
		// 内側の細い輪(逆に回る)
		XMMATRIX inner = XMMatrixRotationZ(-s.haloSpin * 1.7f) * XMMatrixTranslation(0.0f, kHeadSize * 0.62f, -(kHeadSize + 0.06f) * 0.5f - 0.22f) * XMLoadFloat4x4(&m_HeadFrame);
		for (int i = 0; i < 8; i++)
		{
			float a = (float)i / 8.0f * XM_2PI;
			EmitBox(XMMatrixScaling(0.05f, 0.05f, 0.03f) * XMMatrixTranslation(cosf(a) * r * 0.62f, sinf(a) * r * 0.62f, 0.0f) * inner,
				s.haloColor, Add3(XMFLOAT3(s.haloEmission.x * 1.3f, s.haloEmission.y * 1.3f, s.haloEmission.z * 1.3f), flash));
		}
	}

	// ---- 覚醒: 大きな肩鎧と棘、全身の亀裂 ----
	if (s.awaken > 0.001f)
	{
		float a = s.awaken;
		XMFLOAT4 plate = Bright(s.sleeve, 1.6f);
		for (int side = -1; side <= 1; side += 2)
		{
			const XMFLOAT4X4& arm = (side > 0) ? m_ArmRFrame : m_ArmLFrame;
			float w = kArmWidth + 0.06f + 0.10f * a;
			DrawPart(arm, XMFLOAT3(0.04f * side, -0.03f, 0.0f), XMFLOAT3(w, 0.10f + 0.08f * a, w), plate, flash);
			XMMATRIX spike = XMMatrixScaling(0.07f * a, 0.26f * a, 0.07f * a)
				* XMMatrixTranslation(0.0f, 0.13f * a, 0.0f)
				* XMMatrixRotationZ(-0.65f * side)
				* XMMatrixTranslation(0.09f * side, 0.04f, -0.02f)
				* XMLoadFloat4x4(&arm);
			EmitBox(spike, s.trim, flash);
		}

		XMFLOAT3 ce = Add3(s.crackEmission, flash);
		DrawCracks(m_BodyFrame, kChestCracks, sizeof(kChestCracks) / sizeof(kChestCracks[0]), a, 1.0f, s.crackColor, ce);
		DrawCracks(m_ArmRFrame, kArmCracks, 3, a, 1.0f, s.crackColor, ce);
		DrawCracks(m_ArmLFrame, kArmCracks, 3, a, -1.0f, s.crackColor, ce);
		DrawCracks(m_LegRFrame, kLegCracks, 3, a, 1.0f, s.crackColor, ce);
		DrawCracks(m_LegLFrame, kLegCracks, 3, a, -1.0f, s.crackColor, ce);
	}

	// 大盾(左腕の外側)
	if (s.shield)
	{
		DrawPart(m_ArmLFrame, XMFLOAT3(-kArmWidth * 0.5f - 0.06f, -kArmLength * 0.60f, 0.05f), XMFLOAT3(0.08f, 0.95f, 0.70f), s.shieldColor, flash);
		DrawPart(m_ArmLFrame, XMFLOAT3(-kArmWidth * 0.5f - 0.10f, -kArmLength * 0.60f, 0.05f), XMFLOAT3(0.03f, 1.00f, 0.08f), s.shieldTrim, flash);
		DrawPart(m_ArmLFrame, XMFLOAT3(-kArmWidth * 0.5f - 0.10f, -kArmLength * 0.60f, 0.05f), XMFLOAT3(0.03f, 0.08f, 0.74f), s.shieldTrim, flash);
		DrawPart(m_ArmLFrame, XMFLOAT3(-kArmWidth * 0.5f - 0.11f, -kArmLength * 0.60f, 0.05f), XMFLOAT3(0.03f, 0.16f, 0.16f), s.shieldTrim, Add3(s.shieldEmission, flash));
	}

	if (!drawWeapon) return;

	DrawWeapon(m_WeaponFrame, flash);
	if (s.dualBlade) DrawWeapon(m_WeaponLFrame, flash);
}

void BlockCharacter::DrawWeapon(const XMFLOAT4X4& frame, const XMFLOAT3& flash) const
{
	const BlockStyle& s = m_Style;

	// ---- 武器(柄・鍔・刃) ----
	const float g = s.gripLength;
	const float baseY = g - 0.05f;
	DrawPart(frame, XMFLOAT3(0.0f, g * 0.5f - 0.10f, 0.0f), XMFLOAT3(0.06f, g, 0.06f), s.grip, flash);
	DrawPart(frame, XMFLOAT3(0.0f, -0.13f, 0.0f), XMFLOAT3(0.09f, 0.09f, 0.09f), s.guard, flash);
	DrawPart(frame, XMFLOAT3(0.0f, g - 0.10f, 0.0f), XMFLOAT3(s.bladeWidth * 2.3f, 0.07f, 0.11f), s.guard, flash);
	// 刃(中心+縁の2層で、少しだけ光らせる)
	DrawPart(frame, XMFLOAT3(0.0f, baseY + s.bladeLength * 0.5f, 0.0f), XMFLOAT3(s.bladeWidth * 1.10f, s.bladeLength * 0.98f, s.bladeThickness * 0.55f), s.bladeEdge, Add3(s.bladeEdgeEmission, flash));
	DrawPart(frame, XMFLOAT3(0.0f, baseY + s.bladeLength * 0.5f, 0.0f), XMFLOAT3(s.bladeWidth * 0.70f, s.bladeLength, s.bladeThickness), s.blade, Add3(s.bladeEmission, flash));
	// 切っ先(45度回したブロックで尖らせる)
	{
		XMMATRIX tip = XMMatrixScaling(s.bladeWidth * 0.78f, s.bladeWidth * 0.78f, s.bladeThickness * 0.55f)
			* XMMatrixRotationZ(XM_PIDIV4)
			* XMMatrixTranslation(0.0f, baseY + s.bladeLength, 0.0f)
			* XMLoadFloat4x4(&frame);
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

void BlockCharacter::DrawShadow(const XMMATRIX& shadowMatrix, const XMFLOAT4& color) const
{
	g_ShadowMode = true;
	XMStoreFloat4x4(&g_ShadowMatrix, shadowMatrix);
	g_GhostColor = color;
	Draw(XMFLOAT3(0.0f, 0.0f, 0.0f), true);
	g_ShadowMode = false;
}

XMFLOAT3 BlockCharacter::GetHeadPosition() const
{
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3TransformCoord(XMVectorSet(0.0f, kHeadSize * 0.5f, 0.0f, 1.0f), XMLoadFloat4x4(&m_HeadFrame)));
	return out;
}

XMFLOAT3 BlockCharacter::GetBodyPoint(const XMFLOAT3& local) const
{
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3TransformCoord(XMVectorSet(local.x, local.y, local.z, 1.0f), XMLoadFloat4x4(&m_BodyFrame)));
	return out;
}

XMFLOAT3 BlockCharacter::GetChestPosition() const
{
	XMFLOAT3 out;
	XMStoreFloat3(&out, XMVector3TransformCoord(XMVectorSet(0.0f, kBodyHeight * 0.6f, 0.0f, 1.0f), XMLoadFloat4x4(&m_BodyFrame)));
	return out;
}
