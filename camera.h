// camera.h
// BLOCK BREAKER: 3人称バトルカメラ(仕様書13章)。
//  - Battleモード: プレイヤーの背後から、ボスも画面内に収める(ロックオン)。
//    マウスで少しだけ視点をずらせる。Tab/中クリックでロックオン解除(自由視点)。
//  - Orbitモード: タイトル画面用。アリーナの周りをゆっくり回る。
//  - AddShake()でカメラ振動、AddFovKick()で一瞬のズーム(強攻撃の重さ)。
// manager.cpp が Camera::kFovY / kFarClip / GetForward() / Draw() を使うので名前は維持。
#pragma once
#include "gameObject.h"

class Camera : public GameObject
{
public:
	static constexpr float kFovY = 1.0f;     // 縦の視野角(ラジアン)
	static constexpr float kNearClip = 0.1f;
	static constexpr float kFarClip = 160.0f;

	enum class Mode
	{
		Battle,
		Orbit,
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

	// Orbit
	Vector3 m_OrbitCenter{ 0, 0, 0 };
	float m_OrbitRadius = 14.0f;
	float m_OrbitHeight = 4.5f;
	float m_OrbitSpeed = 0.08f;
	float m_OrbitAngle = 0.0f;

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
	void UpdateEffects(float dt);
	Vector3 ResolvePillarCollision(const Vector3& focus, const Vector3& desired) const;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	void SetMode(Mode mode) { m_Mode = mode; m_Initialized = false; }
	Mode GetMode() const { return m_Mode; }
	void SetOrbit(const Vector3& center, float radius, float height, float speed)
	{
		m_OrbitCenter = center; m_OrbitRadius = radius; m_OrbitHeight = height; m_OrbitSpeed = speed;
	}

	void SetLockOn(bool lockOn) { m_LockOn = lockOn; }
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
