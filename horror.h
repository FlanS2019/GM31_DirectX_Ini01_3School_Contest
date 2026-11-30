#pragma once

#include "gameObject.h"

class Audio;

class Horror : public GameObject
{
private:
	Audio* m_Heartbeat = nullptr;
	bool m_HeartbeatPlaying = false;

	Audio* m_ScareSting = nullptr;
	float m_FlashTimer = 0.0f;
	const float m_FlashDuration = 0.35f;

	Audio* m_AmbientLaugh = nullptr;
	float m_AmbientLaughTimer = 0.0f;

	Audio* m_DragSE = nullptr;
	float m_DragTimer = 0.0f;

	// STEP: (14,-12)/(14,4)はステージ1(廃墟)のMap.cppの部屋"C"/"N"の座標
	// (CellCenter基準)で、地下(Underground)側のグリッド座標空間には存在
	// しない -- 地下でHorrorを生成した場合はこの2つの近接ジャンプスケアを
	// 完全にスキップする(監査レポート参照。到達不能な判定を毎フレーム
	// 回し続けるだけの無意味なコードだったため)。
	bool m_IsUnderground = false;

	bool m_ScaredRoomC = false;
	bool m_ScaredRoomN = false;
	void CheckProximityScares();

	bool m_GlitchActive = false;
	int m_GlitchPhasesRemaining = 0;
	bool m_GlitchDarkPhase = false;
	float m_GlitchPhaseTimer = 0.0f;
	float m_GlitchTimer = 0.0f;
	void UpdateGlitchEvent();

	// STEP-fix(ホラー追加・仕様書外): 地下の発電機室限定、「懐中電灯が消えて
	// 視点の遠くを何かが通る」演出。1プレイで1回だけ(m_BlackoutTriggered)。
	bool m_BlackoutTriggered = false;
	bool m_BlackoutActive = false;
	float m_BlackoutTimer = 0.0f;
	bool m_BlackoutPrevFlashlightOn = false;
	// STEP-fix(地下発電機室・演出わかりにくい対策): 人影は停電開始から少し
	// 遅らせて出すため、1プレイで1回だけ出すためのラッチを別で持つ。
	bool m_BlackoutFigureSpawned = false;
	void CheckBlackoutTrigger();
	void UpdateBlackoutEvent();

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override {} 

	void TriggerJumpScare();

	void DrawScreenEffects();

	// STEP: undergroundLoadingScreen.cppから生成時に呼ばれる -- ステージ1
	// 専用の近接ジャンプスケア座標を地下では無効化するためのフラグ。
	void SetUnderground(bool isUnderground) { m_IsUnderground = isUnderground; }
};
