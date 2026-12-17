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

	// DREADBLADE: 中ボスの見た目の違い
	bool dualBlade = false;  // 左手にも同じ剣を持つ(双刃の執行者)
	bool shield = false;     // 左腕に大盾(守門兵)
	XMFLOAT4 shieldColor{ 0.30f, 0.26f, 0.22f, 1.0f };
	XMFLOAT4 shieldTrim{ 0.60f, 0.45f, 0.20f, 1.0f };
	XMFLOAT3 shieldEmission{ 0.0f, 0.0f, 0.0f };

	// DREADBLADE: 覚醒(最終形態)。0=通常 → 1=黒鉄の鎧。鎧の亀裂から赤い光が漏れる
	//   awaken が大きくなるほど、胸から腕・脚へ亀裂が広がる(BlockCharacter::MakeAwakenedStyle()で作る)
	float awaken = 0.0f;
	XMFLOAT4 crackColor{ 1.0f, 0.32f, 0.10f, 1.0f };
	XMFLOAT3 crackEmission{ 0.0f, 0.0f, 0.0f };
	bool sweptHorns = false; // 兜の角を後ろへ流す(覚醒したプレイヤー用。ボスの横に張り出す角と区別)

	// DREADBLADE: 裏ボス「虚無の剣聖」の見た目(ほかのキャラクターは使わない)
	bool hood = false;       // 兜の代わりに頭巾と白い仮面(目の位置に一本の光の筋)
	XMFLOAT4 hoodColor{ 0.10f, 0.08f, 0.14f, 1.0f };
	XMFLOAT4 maskColor{ 0.90f, 0.88f, 0.94f, 1.0f };
	bool cape = false;       // 肩から背中へ長い外套(3枚つなぎで、なびく)
	XMFLOAT4 capeColor{ 0.07f, 0.05f, 0.11f, 1.0f };
	XMFLOAT4 capeLining{ 0.30f, 0.10f, 0.45f, 1.0f };
	XMFLOAT3 capeLiningEmission{ 0.10f, 0.02f, 0.18f };
	float capeSway = 0.0f;   // 左右・前後の揺れ(外から毎フレーム渡す)
	float capeLift = 0.0f;   // 0..1 走る・跳ぶと後ろへ持ち上がる
	bool halo = false;       // 頭の後ろの欠けた光輪
	XMFLOAT4 haloColor{ 0.55f, 0.45f, 0.95f, 1.0f };
	XMFLOAT3 haloEmission{ 0.55f, 0.40f, 1.20f };
	float haloSpin = 0.0f;   // 回転(外から毎フレーム渡す)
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
	XMFLOAT4X4 m_WeaponLFrame; // 左手の剣(dualBladeの時だけ使う)

	XMFLOAT3 m_BladeBase{};
	XMFLOAT3 m_BladeTip{};

	void DrawPart(const XMFLOAT4X4& frame, const XMFLOAT3& offset, const XMFLOAT3& size, const XMFLOAT4& color, const XMFLOAT3& emission) const;
	void DrawWeapon(const XMFLOAT4X4& frame, const XMFLOAT3& flash) const;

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

	// DREADBLADE: 通常の見た目 base を、覚醒の度合い k(0..1) で黒鉄の最終形態へ寄せた見た目を返す。
	//   pulse(0..1)は亀裂の光の脈動。タイトル画面の覚醒演出で使い、後でラスボス戦でも同じ見た目を使う
	static BlockStyle MakeAwakenedStyle(const BlockStyle& base, float k, float pulse);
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

	// DREADBLADE: シャドウ行列で床へ投影した影を、全パーツ1色で描く(ステンシルシャドウ用)
	void DrawShadow(const XMMATRIX& shadowMatrix, const XMFLOAT4& color) const;

	XMFLOAT3 GetBladeBase() const { return m_BladeBase; }
	XMFLOAT3 GetBladeTip() const { return m_BladeTip; }
	float GetBladeRadius() const { return (m_Style.bladeWidth * 0.5f) * m_Scale; }

	XMFLOAT3 GetHeadPosition() const;
	XMFLOAT3 GetChestPosition() const;
	// 胴体のローカル座標(腰が原点、+Yが上、+Zが前)をワールド座標へ(マントを背中に留める位置などに使う)
	XMFLOAT3 GetBodyPoint(const XMFLOAT3& local) const;
	float GetHeight() const { return (kLegLength + kBodyHeight + kHeadSize) * m_Scale; }
};
