// battleSound.h
// BLOCK BREAKER: 戦闘SE(仕様書18章)とBGM。
// 同じ音が連続して重なっても途切れないよう、SEごとに数個のボイスを
// 持ってローテーションで鳴らす。ピッチを毎回少しずらして単調さを消す。
//
// 音声ファイルは「専用ファイルがあればそれ、無ければ既存ファイルで代用」。
// audio\SE に下の名前でファイルを置くだけで差し替わる(battleSound.cpp の表参照)。
// どちらも無い場合はその音だけ鳴らない(assertで止まらない)。
#pragma once

#include "gameObject.h"

enum class BattleSe
{
	Swing = 0,     // 剣を振る音
	SwingHeavy,    // 強攻撃・3段目の振り
	Hit,           // 敵への命中音
	HitHeavy,      // 強攻撃の命中
	Impact,        // 地面への叩きつけ・衝撃波
	BossFlinch,    // ボスがひるむ/体勢崩し
	Guard,         // ガード(剣同士の衝突・金属音)
	Parry,         // ジャストパリィ
	Dodge,         // 回避の風切り音
	PlayerHit,     // プレイヤーの被弾
	BossSwing,     // ボスの攻撃の振り
	Roar,          // ボスの咆哮(フェーズ2移行)
	Ultimate,      // 必殺技の発動
	Count
};

class BattleSound : public GameObject
{
private:
	static const int kVoicesPerSe = 3;

	class Audio* m_Voices[(int)BattleSe::Count][kVoicesPerSe] = {};
	float m_BaseVolume[(int)BattleSe::Count] = {};
	int m_Next[(int)BattleSe::Count] = {};

public:
	void Init() override;
	void Uninit() override;
	void Update() override {}
	void Draw() override {}

	bool IsCullable() const override { return false; }

	void Play(BattleSe se, float pitch = 1.0f, float volume = 1.0f);

	// どこからでも呼べるショートカット(BattleSoundが居ないシーンでは何もしない)
	static void PlayGlobal(BattleSe se, float pitch = 1.0f, float volume = 1.0f);

	// 指定パスのファイルが存在するか
	static bool FileExists(const char* path);
};

// 戦闘BGM(ループ)。ステージごとに曲を変える(audio\BGM\ のフリーBGM):
//   STAGE1 = stage1.mp3「運命の果てに」 / STAGE2 = stage2.mp3「降臨せし破滅の象徴」
//   STAGE3 = stage3.mp3「終焉の果てに見る夢」(ステージ追加時に使う) / FINAL = final_boss.mp3「Bound to Fate」
//   曲が無ければ battle.mp3 → bgm.wav で代用
class BattleBgm : public GameObject
{
private:
	class Audio* m_Bgm = nullptr;
	// 曲の切り替え(ラスボスの最終フェーズ): 今の曲を小さくしてから次の曲を少しずつ大きくする
	const char* m_NextPath = nullptr;
	int m_FadeState = 0;      // 0=なし 1=消えていく 2=次の曲が大きくなる
	float m_FadeTime = 0.0f;

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	// 戦闘中に曲を変える(ファイルが無ければ何もしない)
	static void ChangeTrack(const char* path);
	void Draw() override {}
	bool IsCullable() const override { return false; }
};
