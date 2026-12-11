#include "main.h"
#include "hud.h"
#include "renderer.h"

#include <d2d1.h>
#include <dwrite.h>
#include <vector>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace
{
	ID2D1Factory* g_D2DFactory = nullptr;
	ID2D1RenderTarget* g_D2DRenderTarget = nullptr;
	IDWriteFactory* g_DWriteFactory = nullptr;
	IDWriteTextFormat* g_TextFormat = nullptr;
	IDWriteTextFormat* g_DisplayFormat = nullptr; // DREADBLADE: ロゴ用のセリフ体
	IDWriteTextFormat* g_MinchoFormat = nullptr;  // DREADBLADE: タイトルのメニュー用の明朝体
	ID2D1SolidColorBrush* g_TextBrush = nullptr;
	ID2D1SolidColorBrush* g_ShadowBrush = nullptr;
	ID2D1SolidColorBrush* g_PanelBrush = nullptr;
	ID2D1RadialGradientBrush* g_VignetteBrush = nullptr; // STEP15 -- see Hud::DrawVignette()

	bool g_Ready = false; // stays false (DrawText becomes a silent no-op) if any of the setup below fails
}

void Hud::Init()
{
	HRESULT hr;

	hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_D2DFactory);
	if (FAILED(hr)) return;

	IDXGISurface* backBufferSurface = nullptr;
	hr = Renderer::GetSwapChain()->GetBuffer(0, __uuidof(IDXGISurface), (void**)&backBufferSurface);
	if (FAILED(hr)) return;

	D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
		D2D1_RENDER_TARGET_TYPE_DEFAULT,
		D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED));

	hr = g_D2DFactory->CreateDxgiSurfaceRenderTarget(backBufferSurface, &props, &g_D2DRenderTarget);
	backBufferSurface->Release();
	if (FAILED(hr)) return;

	hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&g_DWriteFactory);
	if (FAILED(hr)) return;

	hr = g_DWriteFactory->CreateTextFormat(
		L"MS Gothic", nullptr,
		DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
		22.0f, L"ja-jp", &g_TextFormat);
	if (FAILED(hr)) return;

	g_TextFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
	g_TextFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

	// DREADBLADE: ロゴ用の太いセリフ体。作れなければ通常フォントで代用する
	hr = g_DWriteFactory->CreateTextFormat(
		L"Georgia", nullptr,
		DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
		22.0f, L"en-us", &g_DisplayFormat);
	if (SUCCEEDED(hr) && g_DisplayFormat)
	{
		g_DisplayFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
		g_DisplayFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
		g_DisplayFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
	}
	else
	{
		g_DisplayFormat = nullptr;
	}

	// DREADBLADE: タイトルのメニュー用の明朝体(游明朝。無いPCではDirectWriteが代わりのフォントを使う)
	hr = g_DWriteFactory->CreateTextFormat(
		L"Yu Mincho", nullptr,
		DWRITE_FONT_WEIGHT_DEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
		22.0f, L"ja-jp", &g_MinchoFormat);
	if (SUCCEEDED(hr) && g_MinchoFormat)
	{
		g_MinchoFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
		g_MinchoFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
		g_MinchoFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
	}
	else
	{
		g_MinchoFormat = nullptr;
	}

	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &g_TextBrush);
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), &g_ShadowBrush);
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black, 0.55f), &g_PanelBrush);

	// STEP15: vignette brush -- built once here, reused every frame by
	// DrawVignette(). Non-fatal if this fails (g_VignetteBrush just stays
	// null and DrawVignette() silently no-ops) -- the rest of the HUD
	// (prompts/hotbar) doesn't depend on it.
	{
		D2D1_GRADIENT_STOP gradStops[2] = {};
		gradStops[0].position = 0.0f;
		gradStops[0].color = D2D1::ColorF(D2D1::ColorF::Black, 0.0f);
		gradStops[1].position = 1.0f;
		gradStops[1].color = D2D1::ColorF(D2D1::ColorF::Black, 1.0f);

		ID2D1GradientStopCollection* vignetteStops = nullptr;
		HRESULT vhr = g_D2DRenderTarget->CreateGradientStopCollection(gradStops, 2, &vignetteStops);
		if (SUCCEEDED(vhr))
		{
			D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES gradProps = D2D1::RadialGradientBrushProperties(
				D2D1::Point2F(SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f),
				D2D1::Point2F(0.0f, 0.0f),
				SCREEN_WIDTH * 0.62f, SCREEN_HEIGHT * 0.62f);
			g_D2DRenderTarget->CreateRadialGradientBrush(gradProps, vignetteStops, &g_VignetteBrush);
			vignetteStops->Release();
		}
	}

	g_Ready = true;
}

void Hud::Uninit()
{
	g_Ready = false;

	if (g_VignetteBrush) { g_VignetteBrush->Release(); g_VignetteBrush = nullptr; }
	if (g_PanelBrush) { g_PanelBrush->Release();      g_PanelBrush = nullptr; }
	if (g_ShadowBrush) { g_ShadowBrush->Release();     g_ShadowBrush = nullptr; }
	if (g_TextBrush) { g_TextBrush->Release();       g_TextBrush = nullptr; }
	if (g_DisplayFormat) { g_DisplayFormat->Release(); g_DisplayFormat = nullptr; }
	if (g_MinchoFormat) { g_MinchoFormat->Release(); g_MinchoFormat = nullptr; }
	if (g_TextFormat) { g_TextFormat->Release();      g_TextFormat = nullptr; }
	if (g_DWriteFactory) { g_DWriteFactory->Release();   g_DWriteFactory = nullptr; }
	if (g_D2DRenderTarget) { g_D2DRenderTarget->Release(); g_D2DRenderTarget = nullptr; }
	if (g_D2DFactory) { g_D2DFactory->Release();      g_D2DFactory = nullptr; }
}

void Hud::Begin()
{
	if (!g_Ready) return;
	g_D2DRenderTarget->BeginDraw();
}

void Hud::End()
{
	if (!g_Ready) return;

	g_D2DRenderTarget->EndDraw();
}

void Hud::DrawText(const char* text, float x, float y, float size, bool centered)
{
	if (!g_Ready || !text || !text[0]) return;

	int wlen = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
	if (wlen <= 0) return;

	std::vector<wchar_t> wide((size_t)wlen);
	MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), wlen);
	UINT32 length = (UINT32)(wlen - 1); // DWrite's length excludes the null terminator

	IDWriteTextLayout* layout = nullptr;
	HRESULT hr = g_DWriteFactory->CreateTextLayout(wide.data(), length, g_TextFormat,
		1000.0f, size * 1.6f, &layout);
	if (FAILED(hr) || !layout) return;

	DWRITE_TEXT_RANGE fullRange = { 0, length };
	layout->SetFontSize(size, fullRange);

	DWRITE_TEXT_METRICS metrics{};
	layout->GetMetrics(&metrics);

	float left = centered ? (x - metrics.width * 0.5f) : x;

	const float padX = 10.0f, padY = 6.0f;
	D2D1_ROUNDED_RECT panel = D2D1::RoundedRect(
		D2D1::RectF(left - padX, y - padY, left + metrics.width + padX, y + metrics.height + padY),
		4.0f, 4.0f);
	g_D2DRenderTarget->FillRoundedRectangle(panel, g_PanelBrush);

	// 1px drop shadow, then the real text on top -- cheap stand-in for a
	// proper outline/stroke pass.
	g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left + 1.0f, y + 1.0f), layout, g_ShadowBrush);
	g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left, y), layout, g_TextBrush);

	layout->Release();
}

void Hud::DrawTextAlpha(const char* text, float x, float y, float size, bool centered, float alpha)
{
	if (!g_Ready || !text || !text[0]) return;

	if (alpha < 0.0f) alpha = 0.0f;
	if (alpha > 1.0f) alpha = 1.0f;
	if (alpha <= 0.0f) return; // 完全に透明なら描画コストごと省く

	int wlen = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
	if (wlen <= 0) return;

	std::vector<wchar_t> wide((size_t)wlen);
	MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), wlen);
	UINT32 length = (UINT32)(wlen - 1);

	IDWriteTextLayout* layout = nullptr;
	HRESULT hr = g_DWriteFactory->CreateTextLayout(wide.data(), length, g_TextFormat,
		1000.0f, size * 1.6f, &layout);
	if (FAILED(hr) || !layout) return;

	DWRITE_TEXT_RANGE fullRange = { 0, length };
	layout->SetFontSize(size, fullRange);

	DWRITE_TEXT_METRICS metrics{};
	layout->GetMetrics(&metrics);

	float left = centered ? (x - metrics.width * 0.5f) : x;

	// STEP32: g_TextBrush/g_ShadowBrushは他のDrawText()呼び出しとも共有
	// しているstaticなブラシなので、ここで変えた不透明度は描画後に必ず
	// 1.0へ戻す(でないと同じフレーム内の他のテキストまで薄くなる)。
	g_TextBrush->SetOpacity(alpha);
	g_ShadowBrush->SetOpacity(alpha);

	g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left + 1.0f, y + 1.0f), layout, g_ShadowBrush);
	g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left, y), layout, g_TextBrush);

	g_TextBrush->SetOpacity(1.0f);
	g_ShadowBrush->SetOpacity(1.0f);

	layout->Release();
}

void Hud::DrawPanel(float x, float y, float width, float height)
{
	if (!g_Ready) return;

	D2D1_ROUNDED_RECT panel = D2D1::RoundedRect(
		D2D1::RectF(x, y, x + width, y + height),
		6.0f, 6.0f);
	g_D2DRenderTarget->FillRoundedRectangle(panel, g_PanelBrush);
}

void Hud::DrawVignette(float strength)
{
	if (!g_Ready || !g_VignetteBrush || strength <= 0.0f) return;

	g_VignetteBrush->SetOpacity(strength);
	g_D2DRenderTarget->FillRectangle(D2D1::RectF(0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT), g_VignetteBrush);
}

void Hud::DrawFullScreenTint(float r, float g, float b, float a)
{
	if (!g_Ready || a <= 0.0f) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (!brush) return;

	g_D2DRenderTarget->FillRectangle(D2D1::RectF(0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT), brush);
	brush->Release();
}

void Hud::DrawFilledRect(float x, float y, float w, float h, float r, float g, float b, float a)
{
	if (!g_Ready) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (!brush) return;

	g_D2DRenderTarget->FillRectangle(D2D1::RectF(x, y, x + w, y + h), brush);
	brush->Release();
}

void Hud::DrawFilledEllipse(float cx, float cy, float radiusX, float radiusY, float r, float g, float b, float a)
{
	if (!g_Ready) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (!brush) return;

	g_D2DRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radiusX, radiusY), brush);
	brush->Release();
}

void Hud::DrawRingEllipse(float cx, float cy, float radiusX, float radiusY, float strokeWidth, float r, float g, float b, float a)
{
	if (!g_Ready) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (!brush) return;

	g_D2DRenderTarget->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radiusX, radiusY), brush, strokeWidth);
	brush->Release();
}

void Hud::DrawFilledPolygon(const float* xs, const float* ys, int count, float r, float g, float b, float a)
{
	if (!g_Ready || count < 3) return;

	ID2D1PathGeometry* geometry = nullptr;
	if (FAILED(g_D2DFactory->CreatePathGeometry(&geometry)) || !geometry) return;

	ID2D1GeometrySink* sink = nullptr;
	if (FAILED(geometry->Open(&sink)) || !sink) { geometry->Release(); return; }

	sink->BeginFigure(D2D1::Point2F(xs[0], ys[0]), D2D1_FIGURE_BEGIN_FILLED);
	for (int i = 1; i < count; i++)
		sink->AddLine(D2D1::Point2F(xs[i], ys[i]));
	sink->EndFigure(D2D1_FIGURE_END_CLOSED);
	sink->Close();
	sink->Release();

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (brush)
	{
		g_D2DRenderTarget->FillGeometry(geometry, brush);
		brush->Release();
	}

	geometry->Release();
}
// ---------------------------------------------------------------------------
// DREADBLADE: タイトルロゴ・メニュー用
// ---------------------------------------------------------------------------
namespace
{
	// 文字列から描画用レイアウトを作る(折り返しなし)。失敗したらnullptr
	IDWriteTextLayout* CreateLayout(const char* text, float size, int font, DWRITE_TEXT_METRICS& outMetrics)
	{
		if (!g_Ready || !text || !text[0]) return nullptr;

		int wlen = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
		if (wlen <= 0) return nullptr;
		std::vector<wchar_t> wide((size_t)wlen);
		MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), wlen);
		UINT32 length = (UINT32)(wlen - 1);

		IDWriteTextFormat* format = g_TextFormat;
		if (font == 1 && g_DisplayFormat) format = g_DisplayFormat;
		else if (font == 2 && g_MinchoFormat) format = g_MinchoFormat;
		IDWriteTextLayout* layout = nullptr;
		HRESULT hr = g_DWriteFactory->CreateTextLayout(wide.data(), length, format, 4000.0f, size * 1.6f, &layout);
		if (FAILED(hr) || !layout) return nullptr;

		DWRITE_TEXT_RANGE fullRange = { 0, length };
		layout->SetFontSize(size, fullRange);
		layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
		layout->GetMetrics(&outMetrics);
		return layout;
	}

	float AlignLeft(float x, float width, int align)
	{
		if (align == 1) return x - width * 0.5f;
		if (align == 2) return x - width;
		return x;
	}

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
}

float Hud::MeasureText(const char* text, float size, int font)
{
	DWRITE_TEXT_METRICS metrics{};
	IDWriteTextLayout* layout = CreateLayout(text, size, font, metrics);
	if (!layout) return 0.0f;
	layout->Release();
	return metrics.widthIncludingTrailingWhitespace;
}

void Hud::DrawTextColor(const char* text, float x, float y, float size, int align,
	float r, float g, float b, float a, int font)
{
	a = Clamp01(a);
	if (a <= 0.0f) return;

	DWRITE_TEXT_METRICS metrics{};
	IDWriteTextLayout* layout = CreateLayout(text, size, font, metrics);
	if (!layout) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (brush)
	{
		float left = AlignLeft(x, metrics.width, align);
		g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left, y), layout, brush);
		brush->Release();
	}
	layout->Release();
}

void Hud::DrawTextMetal(const char* text, float x, float y, float size, int align, float alpha, int font)
{
	alpha = Clamp01(alpha);
	if (alpha <= 0.0f) return;

	DWRITE_TEXT_METRICS metrics{};
	IDWriteTextLayout* layout = CreateLayout(text, size, font, metrics);
	if (!layout) return;

	float left = AlignLeft(x, metrics.width, align);
	float top = y + metrics.height * 0.18f;
	float bottom = y + metrics.height * 0.82f;

	// 黒鉄: 上は鈍く光り、中央で一度暗く落ち、下側に赤みのある反射
	D2D1_GRADIENT_STOP stops[5] = {};
	stops[0].position = 0.00f; stops[0].color = D2D1::ColorF(0.86f, 0.86f, 0.88f, alpha);
	stops[1].position = 0.42f; stops[1].color = D2D1::ColorF(0.46f, 0.46f, 0.50f, alpha);
	stops[2].position = 0.52f; stops[2].color = D2D1::ColorF(0.20f, 0.20f, 0.23f, alpha);
	stops[3].position = 0.70f; stops[3].color = D2D1::ColorF(0.38f, 0.33f, 0.33f, alpha);
	stops[4].position = 1.00f; stops[4].color = D2D1::ColorF(0.62f, 0.30f, 0.18f, alpha);

	ID2D1GradientStopCollection* collection = nullptr;
	if (SUCCEEDED(g_D2DRenderTarget->CreateGradientStopCollection(stops, 5, &collection)) && collection)
	{
		ID2D1LinearGradientBrush* brush = nullptr;
		g_D2DRenderTarget->CreateLinearGradientBrush(
			D2D1::LinearGradientBrushProperties(D2D1::Point2F(left, top), D2D1::Point2F(left, bottom)),
			collection, &brush);
		if (brush)
		{
			g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left, y), layout, brush);
			brush->Release();
		}
		collection->Release();
	}
	layout->Release();
}

void Hud::DrawTextShine(const char* text, float x, float y, float size, int align,
	float shineX, float bandWidth, float alpha, int font)
{
	alpha = Clamp01(alpha);
	if (alpha <= 0.0f || bandWidth <= 1.0f) return;

	DWRITE_TEXT_METRICS metrics{};
	IDWriteTextLayout* layout = CreateLayout(text, size, font, metrics);
	if (!layout) return;

	float left = AlignLeft(x, metrics.width, align);
	float top = y;
	float bottom = y + metrics.height;

	// 斜めの光の帯(帯の外は透明)
	D2D1_GRADIENT_STOP stops[3] = {};
	stops[0].position = 0.0f; stops[0].color = D2D1::ColorF(1.0f, 0.95f, 0.85f, 0.0f);
	stops[1].position = 0.5f; stops[1].color = D2D1::ColorF(1.0f, 0.95f, 0.85f, alpha);
	stops[2].position = 1.0f; stops[2].color = D2D1::ColorF(1.0f, 0.95f, 0.85f, 0.0f);

	ID2D1GradientStopCollection* collection = nullptr;
	if (SUCCEEDED(g_D2DRenderTarget->CreateGradientStopCollection(stops, 3, &collection)) && collection)
	{
		ID2D1LinearGradientBrush* brush = nullptr;
		// 勾配の向きを少し下向きに傾けると、帯は「/」の形に斜めになる
		float midY = (top + bottom) * 0.5f;
		g_D2DRenderTarget->CreateLinearGradientBrush(
			D2D1::LinearGradientBrushProperties(
				D2D1::Point2F(shineX - bandWidth * 0.5f, midY - bandWidth * 0.18f),
				D2D1::Point2F(shineX + bandWidth * 0.5f, midY + bandWidth * 0.18f)),
			collection, &brush);
		if (brush)
		{
			g_D2DRenderTarget->DrawTextLayout(D2D1::Point2F(left, y), layout, brush);
			brush->Release();
		}
		collection->Release();
	}
	layout->Release();
}

void Hud::DrawLine(float x0, float y0, float x1, float y1, float width, float r, float g, float b, float a)
{
	if (!g_Ready || a <= 0.0f) return;

	ID2D1SolidColorBrush* brush = nullptr;
	g_D2DRenderTarget->CreateSolidColorBrush(D2D1::ColorF(r, g, b, a), &brush);
	if (!brush) return;
	g_D2DRenderTarget->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), brush, width);
	brush->Release();
}
