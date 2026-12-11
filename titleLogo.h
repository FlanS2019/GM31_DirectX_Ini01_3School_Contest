// titleLogo.h
// DREADBLADE: タイトルロゴ「DREADBLADE」を、ゲームと同じブロックで組んだ立体の文字にする。
//  - 文字は5x7マスのドット文字。1マス=1ブロック。下に、ブロックで組んだ大剣を1本寝かせる
//  - 「DREAD」は焼けた黒鉄、「BLADE」は鋼。ブロックごとに色・奥行き・大きさを少しずつ変えて手作り感を出す
//  - 起動時: ブロックが1つずつ上から落ちてきて、バネ(減衰振動)で弾みながら所定の位置に収まる
//            → 最後に大剣が左から滑り込んで、金属音とともにロゴが完成する
//  - 待機中: ロゴ全体がゆっくり傾いて立体だと分かる。ときどき控えめな光が横切る
//  画面の左上に固定するため、専用のカメラ(行列)で描き、描いた後でシーンのカメラに戻す
//  ネタ演出: ロゴをクリックすると、主人公が画面のこちら側へ剣を振り、ロゴが斜めに斬れて崩れ落ちる
//            → しばらくするとブロックが降ってきて、何事もなかったように組み直される
#pragma once

#include "gameObject.h"
#include <vector>

class TitleLogo : public GameObject
{
private:
	struct Block
	{
		Vector3 home;       // 組み上がった時の位置(ロゴ空間。1ブロック=1)
		XMFLOAT3 size;
		XMFLOAT4 color;
		XMFLOAT3 ember;     // 焼けた鉄のくすぶり(ごく弱い発光)
		float start;        // 落ち始める時刻(秒)
		bool sword;         // 大剣のブロック(落ちずに左から滑り込む)
		float phase;

		// ---- ネタ演出(ロゴ斬り)中の動き ----
		Vector3 off{ 0, 0, 0 };   // 組み上がった位置からのずれ
		Vector3 vel{ 0, 0, 0 };
		float rot = 0.0f;
		float rotVel = 0.0f;
		bool upper = false;       // 斬った線より上(すぐ滑り落ちる)
		bool loose = false;       // 落下中
		float fallTime = 0.0f;    // 下側が崩れ始める時刻
	};
	std::vector<Block> m_Blocks;
	Vector3 m_Center{ 0, 0, 0 };
	float m_MinX = 0.0f;
	float m_MaxX = 1.0f;

	float m_GagTime = -1.0f;  // ロゴ斬りの経過時間(-1 = していない)
	bool m_GagCutDone = false;
	int m_GagSound = 0;

	void Build();
	void BeginCut();
	void UpdateGag(float dt);

public:
	void Init() override;
	void Uninit() override;
	void Update() override;
	void Draw() override;

	bool IsCullable() const override { return false; }

	// 画面座標(1920x1080)がロゴの上か
	bool HitTest(int mx, int my) const;
	// ロゴ斬りを始める(演出中なら何もしない)
	bool StartGag();
	bool IsGagActive() const { return m_GagTime >= 0.0f; }
	float GetGagTime() const { return m_GagTime; }
};
