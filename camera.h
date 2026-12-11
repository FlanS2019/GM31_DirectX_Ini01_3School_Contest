// camera.h
// BLOCK BREAKER: 3人称バトルカメラ(仕様書13章)。
//  - Battleモード: プレイヤーの背後から、ボスも画面内に収める(ロックオン)。
//    マウスで少しだけ視点をずらせる。Tab/中クリックでロックオン解除(自由視点)。
//  - Orbitモード: タイトル画面用。アリーナの周りをゆっくり回る。
//  - AddShake()でカメラ振動、AddFovKick()で一瞬のズーム(強攻撃の重さ)。
// manager.cpp が Camera::kFovY / kFarClip / GetForward() / Draw() を使うので名前は維持。
#pragma once

#include <vector>
#include "gameObject.h"

class Camera : public GameObject
{
public:
	static constexpr float kFovY = 1.0f;     // 縦の視野角(ラジアン)
	static constexpr float kNearClip = 0.1f;
	static constexpr float kFarClip = 160.0f;

	// カメラが入り込めない箱(町の家・外周の壁など)。注視点からカメラまでの間にあれば手前へ寄せる
	struct Blocker { float minX, minY, minZ, maxX, maxY, maxZ; };
	static void SetBlockers(const std::vector<Blocker>* blockers) { s_Blockers = blockers; }
	// 描画する一番遠い距離(町・草原・森は広いので遠くまで。場所を出る時に kFarClip へ戻す)
	static void SetFarClip(float farClip) { s_FarClip = farClip; }
	static float GetFarClip() { return s_FarClip; }

	enum class Mode
	{
		Battle,
		Orbit,
		Showcase, // DREADBLADE: タイトル画面。決めた構図から左右にゆっくりスライドするだけ
		Script,   // DREADBLADE: オープニング。位置と注視点を毎フレーム外から指定(カット割りで瞬時に切り替わる)
	};

protected:
	Vector3 m_Target{ 0, 0, 0 };

	XMMATRIX m_ViewMatrix;
	XMMATRIX m_ProjectionMatrix;

private:
	Mode m_Mode = Mode::Battle;

	// Battle
	bool m_LockOn = true;
	float m_Yaw = 0.0f;          // 実際に使っている水平角
	float m_Pitch = 0.30f;       // 見下ろし角
	float m_YawOffset = 0.0f;    // ロックオン中にマウスで足したずれ(放っておくと0へ戻る)
	float m_IdleTimer = 0.0f;    // マウス無操作時間
	float m_Distance = 7.0f;
	Vector3 m_SmoothPosition{ 0, 0, 0 };
	Vector3 m_SmoothTarget{ 0, 0, 0 };
	bool m_Initialized = false;
	float m_DistanceScale = 1.0f;

	// Orbit
	Vector3 m_OrbitCenter{ 0, 0, 0 };
	float m_OrbitRadius = 14.0f;
	float m_OrbitHeight = 4.5f;
	float m_OrbitSpeed = 0.08f;
	float m_OrbitAngle = 0.0f;

	// Showcase(タイトル画面)
	Vector3 m_ShowPosition{ 0, 0, 0 };
	Vector3 m_ShowTarget{ 0, 0, 0 };
	Vector3 m_ShowSway{ 0, 0, 0 };   // 左右(と上下)に揺れる幅
	float m_ShowPeriod = 24.0f;      // 一往復の秒数
	float m_ShowTime = 0.0f;
	static const int kMaxPathPoints = 8;
	Vector3 m_ShowPath[kMaxPathPoints];  // Showcaseの移動経路(閉じたCatmull-Rom曲線の制御点)
	int m_ShowPathCount = 0;
	// Showcase中に一時的に別の構図へ寄せる(タイトルの覚醒演出)。weight=0で通常の経路
	Vector3 m_OverridePosition{ 0, 0, 0 };
	Vector3 m_OverrideTarget{ 0, 0, 0 };
	float m_OverrideWeight = 0.0f;
	float m_OverrideFov = 0.0f;

	// Script(オープニング)
	Vector3 m_ScriptPosition{ 0, 0, -10 };
	Vector3 m_ScriptTarget{ 0, 0, 0 };
	float m_ScriptFov = 0.0f;  // 画角の追加分(ラジアン。マイナスで望遠)

	// 特殊カメラ(仕様書13.3: 必殺技など特別な瞬間だけ切り替える)
	int m_Cinematic = 0;

	// 演出
	float m_ShakeStrength = 0.0f;
	float m_ShakeTime = 0.0f;
	float m_ShakeDuration = 0.0f;
	Vector3 m_ShakeOffset{ 0, 0, 0 };
	float m_FovOffset = 0.0f;

	void UpdateBattle(float dt);
	void UpdateOrbit(float dt);
	void UpdateShowcase(float dt);
	void UpdateEffects(float dt);
	Vector3 ResolvePillarCollision(const Vector3& focus, const Vector3& desired) const;
	static Vector3 ResolveBlockers(const Vector3& focus, const Vector3& desired);
	static const std::vector<Blocker>* s_Blockers;
	static float s_FarClip;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetMode(Mode mode) { m_Mode = mode; m_Initialized = false; }
	Mode GetMode() const { return m_Mode; }
	void SetScriptView(const Vector3& position, const Vector3& target, float fovOffset = 0.0f)
	{
		m_ScriptPosition = position; m_ScriptTarget = target; m_ScriptFov = fovOffset;
	}
	// 決めの構図から、閉じたCatmull-Rom曲線(制御点はpositionからのずれ)に沿ってゆっくり動く
	void SetShowcasePath(const Vector3* offsets, int count)
	{
		m_ShowPathCount = (count > kMaxPathPoints) ? kMaxPathPoints : count;
		for (int i = 0; i < m_ShowPathCount; i++) m_ShowPath[i] = offsets[i];
	}
	void SetShowcaseOverride(const Vector3& position, const Vector3& target, float weight, float fovOffset)
	{
		m_OverridePosition = position; m_OverrideTarget = target; m_OverrideWeight = weight; m_OverrideFov = fovOffset;
	}
	void SetShowcase(const Vector3& position, const Vector3& target, const Vector3& sway, float period)
	{
		m_ShowPosition = position; m_ShowTarget = target; m_ShowSway = sway; m_ShowPeriod = period;
	}
	void SetOrbit(const Vector3& center, float radius, float height, float speed)
	{
		m_OrbitCenter = center; m_OrbitRadius = radius; m_OrbitHeight = height; m_OrbitSpeed = speed;
	}

	void SetLockOn(bool lockOn) { m_LockOn = lockOn; }
	// 後ろから見る向き(場所を移動した直後に、プレイヤーの背中側へ置く)
	void SetFollowYaw(float yaw) { m_Yaw = yaw; m_Initialized = false; }
	// カメラの距離の倍率(家の中は近くから)
	void SetDistanceScale(float scale) { m_DistanceScale = scale; }
	bool IsLockOn() const { return m_LockOn; }

	// 0=通常 / 1=必殺技の溜め(プレイヤーを正面から寄りで映す) / 2=必殺技の連撃(近めの戦闘カメラ)
	void SetCinematic(int mode) { m_Cinematic = mode; }
	int GetCinematic() const { return m_Cinematic; }

	void AddShake(float strength, float duration);
	void AddFovKick(float amount); // マイナスでズームイン

	Vector3 GetTarget() const { return m_Target; }

	// 移動入力をカメラ基準にするための水平前方ベクトル
	Vector3 GetFlatForward() const;
	Vector3 GetFlatRight() const;

	XMMATRIX GetViewMatrix() { return m_ViewMatrix; }
	XMMATRIX GetProjectionMatrix() { return m_ProjectionMatrix; }

	Vector3 GetForward()
	{
		Vector3 forward = m_Target - m_Position;
		forward.normalize();
		return forward;
	}

	// ワールド座標→画面座標(1920x1080)。カメラの後ろならfalse。
	bool WorldToScreen(const Vector3& world, float& outX, float& outY);
};
