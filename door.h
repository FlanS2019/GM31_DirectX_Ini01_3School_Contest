#pragma once

#include "box.h"
#include "interactable.h"

class ModelRenderer;
class Audio;

class Door : public Box, public Interactable
{
private:
	int m_RequiredKeyId = -1; 
	bool m_Open = false;
	float m_OpenT = 0.0f;
	bool m_IsExit = false;
	bool m_ClearTriggered = false;

	// STEP: どのステージの扉が「クリア」として記録されるかをハードコードせず
	// 扉ごとに持たせる(監査レポート参照 -- 以前はresult.cppがどの扉から来た
	// かに関係なく常にSetStageCleared(0)を呼んでいた。地下に専用の終了扉が
	// 追加された際に0のまま固定されてしまう問題を今のうちに塞いでおく)。
	int m_ExitStageIndex = 0;

	// STEP01-fix(stage2) DEBUG: how long R has been held while eligible for
	// the debug key-grant (see door.cpp's Update()). Resets to 0 the moment
	// the conditions stop holding.
	float m_DebugKeyHoldTime = 0.0f;

	bool m_SwitchOnly = false;

	Audio* m_OpenSE = nullptr;

	ID3D11InputLayout* m_VertexLayout = nullptr;
	ID3D11VertexShader* m_VertexShader = nullptr;
	ID3D11PixelShader* m_PixelShader = nullptr;

	ModelRenderer* m_FrameRenderer = nullptr;
	ModelRenderer* m_LeftLeafRenderer = nullptr;
	ModelRenderer* m_RightLeafRenderer = nullptr;

public:
	void Init()override;
	void Uninit()override;
	void Update()override;
	void Draw()override;

	bool IsBlocking() const override { return m_OpenT < 1.0f; }

	// STEP: Door::Draw()はBox::Draw()と違い、オフセット無しのpos.yを
	// そのまま中心として描画している(door.cpp BuildWorld()参照)ため、
	// 当たり判定側もそれに合わせる(box.h GetCollisionCenterY()参照)。
	float GetCollisionCenterY() const override { return m_Position.y; }

	const char* GetInteractText() override;
	void Interact() override;
	bool CanInteract() override { return !m_SwitchOnly && m_OpenT < 1.0f; } 

	void SetRequiredKey(int keyId) { m_RequiredKeyId = keyId; }
	void SetSwitchOnly(bool switchOnly) { m_SwitchOnly = switchOnly; }

	void Open(); 
	bool IsOpen() const { return m_OpenT >= 1.0f; }

	void SetIsExit(bool isExit) { m_IsExit = isExit; }

	// STEP: このExitドアをクリアしたときにGameSettings::SetStageCleared()へ
	// 渡すステージ番号。未設定なら0(廃墟/ステージ1)のまま -- 既存の呼び出し
	// 側(Map.cppのSetIsExit(true)のみの箇所)は挙動が変わらない。
	void SetExitStageIndex(int stageIndex) { m_ExitStageIndex = stageIndex; }
};
