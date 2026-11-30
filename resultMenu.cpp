#include "main.h"
#include "resultMenu.h"
#include "manager.h"
#include "Input.h"
#include "hud.h"
#include "gameStats.h"
#include "title.h"
#include "menuSound.h"
#include <cstdio>

namespace
{
	const int kItemCount = 1;
	const char* kLabels[kItemCount] = { "タイトルへ戻る" };

	const float kCenterX = SCREEN_WIDTH * 0.5f;

	// STEP-Result(2列タイル表示への変更): ユーザーが外部ツールで作った
	// モックアップに合わせ、プレイ時間/取得アイテム/.../探索率の8項目を
	// 縦一列の文字列から「ラベル+数値」の2列x4行タイルへ変更した。情報量は
	// 変えず(8項目全部出す)、見た目の密度だけ下げるのが狙い。
	const float kCardWidth = 900.0f;
	const float kCardPadding = 40.0f;

	const float kTileGapX = 24.0f;
	const float kTileGapY = 20.0f;
	const float kTileWidth = (kCardWidth - kTileGapX) * 0.5f;
	const float kTileHeight = 110.0f;
	const int kTileCols = 2;
	const int kTileRows = 4;
	const float kGridHeight = kTileRows * kTileHeight + (kTileRows - 1) * kTileGapY;

	const float kLeftColX = kCenterX - kCardWidth * 0.5f;
	const float kRightColX = kLeftColX + kTileWidth + kTileGapX;

	// 見出し+サブタイトル+メッセージ(または失敗理由)の3行分。
	const float kHeaderLineH = 54.0f;
	const float kHeaderBlockH = kHeaderLineH * 3.0f;
	const float kHeaderToGridGap = 30.0f;
	const float kGridToFlavorGap = 30.0f;
	const float kFlavorLineH = 40.0f;
	const float kFlavorToButtonGap = 20.0f;
	const float kButtonHeight = 64.0f;

	const float kContentTopY = 140.0f;
	const float kGridTopY = kContentTopY + kHeaderBlockH + kHeaderToGridGap;
	const float kFlavorY = kGridTopY + kGridHeight + kGridToFlavorGap;
	// STEP-Result: Draw()とUpdate()(マウス当たり判定)の両方がこの値を使う --
	// 片方だけ直して食い違うと、ボタンの見た目の位置とクリック判定がズレる
	// (このファイルの他の関数が気をつけている過去バグと同種)。
	const float kFirstButtonY = kFlavorY + kFlavorLineH + kFlavorToButtonGap;

	const float kCardLeft = kCenterX - kCardWidth * 0.5f - kCardPadding;
	const float kCardTop = kContentTopY - kCardPadding;
	const float kCardTotalWidth = kCardWidth + kCardPadding * 2.0f;
	const float kCardBottom = kFirstButtonY + kButtonHeight * kItemCount + kCardPadding;
	const float kCardTotalHeight = kCardBottom - kCardTop;
}

void ResultMenu::Update()
{
	MenuSound* menuSound = Manager::GetGameObject<MenuSound>();

	bool mouseConfirm = false;
	{
		int mx = Input::GetMouseX();
		int my = Input::GetMouseY();

		float y = kFirstButtonY;

		for (int i = 0; i < kItemCount; i++)
		{
			float top = y;
			float bottom = top + kButtonHeight;
			if (mx >= (kCenterX - kCardWidth * 0.5f) && mx <= (kCenterX + kCardWidth * 0.5f) && my >= top && my <= bottom)
			{
				if (m_Selected != i)
				{
					m_Selected = i;
					if (menuSound) menuSound->PlayMove();
				}
				if (Input::GetMouseLeftTrigger())
				{
					mouseConfirm = true;
				}
			}
			y += kButtonHeight;
		}
	}

	if (Input::GetKeyTrigger('W') || Input::GetKeyTrigger(VK_UP))
	{
		m_Selected = (m_Selected + kItemCount - 1) % kItemCount;
		if (menuSound) menuSound->PlayMove();
	}
	else if (Input::GetKeyTrigger('S') || Input::GetKeyTrigger(VK_DOWN))
	{
		m_Selected = (m_Selected + 1) % kItemCount;
		if (menuSound) menuSound->PlayMove();
	}

	if (Input::GetKeyTrigger(VK_RETURN) || Input::GetKeyTrigger(VK_ESCAPE) || mouseConfirm)
	{
		if (menuSound) menuSound->PlayConfirm();

		if (m_Selected == 0)
		{
			Manager::ChangeScene<Title>();
		}
	}
}

namespace
{
	struct ResultTile
	{
		const char* label;
		const char* value;
	};

	// タイル1枚分(背景+ラベル+数値)。DrawText()は呼び出すたびに自分で
	// 小さな角丸パネルを描いてしまう(hud.cpp参照)ので、タイルの背景と
	// 二重に重ならないよう、ここではDrawTextAlpha()(パネル無し)を使う。
	void DrawResultTile(float x, float y, const ResultTile& tile)
	{
		Hud::DrawFilledRect(x, y, kTileWidth, kTileHeight, 0.14f, 0.14f, 0.16f, 0.9f);

		float centerX = x + kTileWidth * 0.5f;
		Hud::DrawTextAlpha(tile.label, centerX, y + 20.0f, 20.0f, true, 0.65f);
		Hud::DrawTextAlpha(tile.value, centerX, y + 54.0f, 32.0f, true, 1.0f);
	}
}

void ResultMenu::Draw()
{
	Hud::Begin();

	bool failed = GameStats::IsOutcomeFailed();

	// カード背景(モックアップに合わせた、全体を一段暗い色の板の上に乗せる見た目)。
	Hud::DrawFilledRect(kCardLeft, kCardTop, kCardTotalWidth, kCardTotalHeight, 0.05f, 0.05f, 0.06f, 0.82f);

	float y = kContentTopY;

	// STEP-Result(リザルト画面仕様書 6-1/7-1): 成功/失敗で見出し・サブタイトル・
	// メッセージを切り替える。配色や3D背景の切替、フェード段階表示、異常演出
	// (仕様書STEP02以降)はまだ未着手。
	if (failed)
	{
		Hud::DrawText("探索失敗", kCenterX, y, 54.0f, true);
		y += kHeaderLineH;

		Hud::DrawText("GAME OVER", kCenterX, y, 24.0f, true);
		y += kHeaderLineH;

		const char* reason = GameStats::GetFailureReason();
		if (reason && reason[0] != '\0')
		{
			Hud::DrawText(reason, kCenterX, y, 24.0f, true);
		}
		y += kHeaderLineH;
	}
	else
	{
		Hud::DrawText("脱出成功", kCenterX, y, 54.0f, true);
		y += kHeaderLineH;

		Hud::DrawText("ESCAPE", kCenterX, y, 24.0f, true);
		y += kHeaderLineH;

		Hud::DrawText("あなたは廃墟から脱出した。……本当に？", kCenterX, y, 24.0f, true);
		y += kHeaderLineH;
	}

	// データ8項目。STEP-Result: 「発見記録」専用の集計はまだ無いため取得
	// アイテム数を代用、「探索率」は地下の踏破セル数からの簡易近似値
	// (ユーザー確認済み -- undergroundMap.cpp参照)。
	int elapsedTotalSeconds = (int)GameStats::GetElapsedSeconds();
	int minutes = elapsedTotalSeconds / 60;
	int seconds = elapsedTotalSeconds % 60;
	char timeBuf[64];
	sprintf_s(timeBuf, "%d分%02d秒", minutes, seconds);

	char keyBuf[64];
	sprintf_s(keyBuf, "%d / %d個", GameStats::GetKeysCollected(), GameStats::GetTotalKeys());

	char itemBuf[64];
	sprintf_s(itemBuf, "%d / %d個", GameStats::GetItemsCollected(), GameStats::GetTotalItems());

	char recordBuf[64];
	sprintf_s(recordBuf, "%d / %d件", GameStats::GetItemsCollected(), GameStats::GetTotalItems());

	char batteryBuf[64];
	sprintf_s(batteryBuf, "%d%%", (int)GameStats::GetFinalBatteryPercent());

	char fearBuf[64];
	sprintf_s(fearBuf, "遭遇 %d回", GameStats::GetFearEventCount());

	char locationBuf[96];
	sprintf_s(locationBuf, "%s", GameStats::GetFinalLocation());

	char explorationBuf[64];
	sprintf_s(explorationBuf, "%d%%", (int)GameStats::GetExplorationRate());

	ResultTile tiles[kTileRows * kTileCols] =
	{
		{ "プレイ時間",     timeBuf },
		{ "鍵の発見",       keyBuf },
		{ "取得アイテム",   itemBuf },
		{ "発見記録",       recordBuf },
		{ "懐中電灯残量",   batteryBuf },
		{ "恐怖イベント",   fearBuf },
		{ "最終地点",       locationBuf },
		{ "探索率",         explorationBuf },
	};

	for (int row = 0; row < kTileRows; row++)
	{
		float tileY = kGridTopY + row * (kTileHeight + kTileGapY);
		DrawResultTile(kLeftColX, tileY, tiles[row * kTileCols + 0]);
		DrawResultTile(kRightColX, tileY, tiles[row * kTileCols + 1]);
	}

	// STEP-Result: モックアップにあった、データ欄の下の一言(余韻)。
	Hud::DrawText(failed ? "何かが、すぐそばにいる気がする。" : "あなたの後ろに、何かがいる。", kCenterX, kFlavorY, 26.0f, true);

	// ボタン(今はタイトルへ戻るのみ -- リトライボタンは仕様書STEP08で追加予定)。
	{
		float buttonY = kFirstButtonY;
		for (int i = 0; i < kItemCount; i++)
		{
			bool selected = (i == m_Selected);
			float r = selected ? 0.30f : 0.16f;
			float g = selected ? 0.30f : 0.16f;
			float b = selected ? 0.32f : 0.18f;
			Hud::DrawFilledRect(kCenterX - kCardWidth * 0.5f, buttonY, kCardWidth, kButtonHeight, r, g, b, 0.92f);

			char buf[32];
			sprintf_s(buf, "%s%s", selected ? "> " : "  ", kLabels[i]);
			Hud::DrawTextAlpha(buf, kCenterX, buttonY + kButtonHeight * 0.5f - 18.0f, 32.0f, true, 1.0f);

			buttonY += kButtonHeight;
		}
	}

	Hud::DrawFullScreenTint(0.0f, 0.0f, 0.0f, Manager::GetFadeAlpha());

	Hud::End();
}
