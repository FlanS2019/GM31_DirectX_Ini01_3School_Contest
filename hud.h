#pragma once

class Hud
{
public:
	static void Init();
	static void Uninit();

	static void Begin(); // call once, right before the first DrawText() this frame
	static void End();   // call once, right after the last DrawText() this frame

	static void DrawText(const char* text, float x, float y,
		float size = 22.0f, bool centered = false);

	static void DrawTextAlpha(const char* text, float x, float y,
		float size, bool centered, float alpha);

	static void DrawPanel(float x, float y, float width, float height);

	static void DrawVignette(float strength);

	static void DrawFullScreenTint(float r, float g, float b, float a);

	static void DrawFilledRect(float x, float y, float w, float h, float r, float g, float b, float a = 1.0f);
	static void DrawFilledEllipse(float cx, float cy, float radiusX, float radiusY, float r, float g, float b, float a = 1.0f);
	static void DrawRingEllipse(float cx, float cy, float radiusX, float radiusY, float strokeWidth, float r, float g, float b, float a = 1.0f);
	static void DrawFilledPolygon(const float* xs, const float* ys, int count, float r, float g, float b, float a = 1.0f);

	// ---- DREADBLADE: タイトルロゴ・メニュー用 ----
	// font: 0 = 通常(MS Gothic) / 1 = ロゴ用のセリフ体(Georgia Bold。日本語は自動で代替フォント) / 2 = 明朝体(游明朝)
	// align: 0 = 左揃え / 1 = 中央 / 2 = 右揃え
	static float MeasureText(const char* text, float size, int font = 0);
	static void DrawTextColor(const char* text, float x, float y, float size, int align,
		float r, float g, float b, float a, int font = 0);
	// 黒鉄のような縦グラデーションで文字を塗る(ロゴ)
	static void DrawTextMetal(const char* text, float x, float y, float size, int align, float alpha, int font = 1);
	// 文字の上を斜めの光の帯が走る(shineX = 帯の中心の画面X座標)
	static void DrawTextShine(const char* text, float x, float y, float size, int align,
		float shineX, float bandWidth, float alpha, int font = 1);
	static void DrawLine(float x0, float y0, float x1, float y1, float width, float r, float g, float b, float a = 1.0f);
};