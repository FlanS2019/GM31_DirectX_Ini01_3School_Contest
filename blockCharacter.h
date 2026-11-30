// blockCharacter.h
// BLOCK BREAKER: Minecraft風ブロック型キャラクター(仕様書4.1)。
// 頭/胴体/左腕/右腕/左脚/右脚/武器 の7パーツを、ポーズ(各関節の回転)
// だけで動かす。アニメーションファイルは使わず、Player/Bossがコードで
// ポーズを作って SetPose() する(仕様書4.1「プログラムで制御」)。
//
// 座標系: キャラクターはローカル+Z方向を向く。yaw=0で+Z、yaw>0で+X側へ回る
//         (前方ベクトル = (sin yaw, 0, cos yaw))。
// 関節の回転(x=pitch, y=yaw, z=roll。XMMatrixRotationRollPitchYawと同じ並び):
//   腕/脚: 垂れ下がった状態が0。pitchをマイナスにすると前へ振り上がる
//          (-PI/2で真正面、-PIで真上)。rollはプラスで+X側へ開く。
//   胴体: pitchプラスで前傾、yawで上半身をひねる。
//   武器: 手に対する回転。pitch=PIで「腕の延長線上に刃が伸びる」、
//          PI/2で「腕に対して直角(腕のローカル+Z方向)に刃が向く」。
#pragma once

#include "main.h"

struct BlockPose
{
	XMFLOAT3 body{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 head{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 armL{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 armR{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 legL{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 legR{ 0.0f, 0.0f, 0.0f };
	XMFLOAT3 weapon{ XM_PIDIV2, 0.0f, 0.0f };
	float bodyY = 0.0f;      // 上下オフセット(しゃがみ・呼吸)
	float bodyForward = 0.0f; // 前後オフセット(踏み込み)

	static BlockPose Lerp(const BlockPose& a, const BlockPose& b, float t);
};

struct BlockStyle
{
	XMFLOAT4 skin{ 0.93f, 0.76f, 0.60f, 1.0f };
	XMFLOAT4 hair{ 0.25f, 0.16f, 0.10f, 1.0f };
	XMFLOAT4 torso{ 0.20f, 0.36f, 0.78f, 1.0f };
	XMFLOAT4 trim{ 0.85f, 0.70f, 0.25f, 1.0f };
	XMFLOAT4 sleeve{ 0.20f, 0.36f, 0.78f, 1.0f };
	XMFLOAT4 hand{ 0.93f, 0.76f, 0.60f, 1.0f };
	XMFLOAT4 legs{ 0.16f, 0.16f, 0.24f, 1.0f };
	XMFLOAT4 boots{ 0.30f, 0.20f, 0.12f, 1.0f };
	XMFLOAT4 eye{ 0.10f, 0.10f, 0.15f, 1.0f };
	XMFLOAT3 eyeEmission{ 0.0f, 0.0f, 0.0f };

	bool helmet = false; // trueなら頭を兜で覆い、角を付ける(ボス用)
	XMFLOAT4 helmetColor{ 0.3f, 0.3f, 0.35f, 1.0f };

	// 武器
	XMFLOAT4 blade{ 0.82f, 0.86f, 0.94f, 1.0f };
	XMFLOAT3 bladeEmission{ 0.04f, 0.05f, 0.07f };
	XMFLOAT4 bladeEdge{ 0.95f, 0.97f, 1.0f, 1.0f };
	XMFLOAT3 bladeEdgeEmission{ 0.10f, 0.12f, 0.16f };
	XMFLOAT4 guard{ 0.85f, 0.68f, 0.22f, 1.0f };
	XMFLOAT4 grip{ 0.35f, 0.20f, 0.10f, 1.0f };
	float gripLength = 0.30f;
	float bladeLength = 1.35f;
	float bladeWidth = 0.20f;
	float bladeThickness = 0.05f;
};

class BlockCharacter
{
private:
	BlockStyle m_Style;
	BlockPose m_Pose;

	XMFLOAT3 m_Position{ 0.0f, 0.0f, 0.0f };
	float m_Yaw = 0.0f;
	float m_Scale = 1.0f;
	float m_TiltPitch = 0.0f; // 体全体の傾き(倒れる演出用)。足元を軸に回る
	float m_TiltRoll = 0.0f;

	// UpdateMatrices()で計算される各関節フレーム(パーツ寸法を掛ける前)
	XMFLOAT4X4 m_RootFrame;
	XMFLOAT4X4 m_BodyFrame;
	XMFLOAT4X4 m_HeadFrame;
	XMFLOAT4X4 m_ArmLFrame;
	XMFLOAT4X4 m_ArmRFrame;
	XMFLOAT4X4 m_LegLFrame;
	XMFLOAT4X4 m_LegRFrame;
	XMFLOAT4X4 m_WeaponFrame;

	XMFLOAT3 m_BladeBase{};
	XMFLOAT3 m_BladeTip{};

	void DrawPart(const XMFLOAT4X4& frame, const XMFLOAT3& offset, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission) const;

public:
	// 寸法(scale=1.0の時。Minecraft風の比率、身長およそ1.95)
	static constexpr float kLegLength = 0.75f;
	static constexpr float kLegWidth = 0.25f;
	static constexpr float kBodyHeight = 0.75f;
	static constexpr float kBodyWidth = 0.50f;
	static constexpr float kBodyDepth = 0.28f;
	static constexpr float kHeadSize = 0.45f;
	static constexpr float kArmLength = 0.72f;
	static constexpr float kArmWidth = 0.22f;

	void SetStyle(const BlockStyle& style) { m_Style = style; }
	const BlockStyle& GetStyle() const { return m_Style; }

	void SetTransform(const XMFLOAT3& position, float yaw, float scale);
	void SetTilt(float pitch, float roll) { m_TiltPitch = pitch; m_TiltRoll = roll; }
	void SetPose(const BlockPose& pose) { m_Pose = pose; }
	const BlockPose& GetPose() const { return m_Pose; }

	void UpdateMatrices();

	// flashEmission: 被弾フラッシュ等で全パーツに加算する発光色
	void Draw(const XMFLOAT3& flashEmission = XMFLOAT3(0.0f, 0.0f, 0.0f), bool drawWeapon = true) const;

	// 残像用: 全パーツを1色(半透明)で描く(仕様書7章「残像」)
	void DrawGhost(const XMFLOAT4& color) const;

	XMFLOAT3 GetBladeBase() const { return m_BladeBase; }
	XMFLOAT3 GetBladeTip() const { return m_BladeTip; }
	float GetBladeRadius() const { return (m_Style.bladeWidth * 0.5f) * m_Scale; }

	XMFLOAT3 GetHeadPosition() const;
	XMFLOAT3 GetChestPosition() const;
	float GetHeight() const { return (kLegLength + kBodyHeight + kHeadSize) * m_Scale; }
};
