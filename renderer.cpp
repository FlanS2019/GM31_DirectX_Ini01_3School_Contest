
#include "main.h"
#include "renderer.h"
#include "hud.h"
#include "gameSettings.h" // STEP48: for SetInternalResolution()'s initial read
#include <io.h>
#include <dxgi.h>
#pragma comment (lib, "dxgi.lib")

// ノートPCなどのハイブリッドGPU環境で、Windowsが内蔵GPUをデフォルトに
// 選んでしまうのを防ぐため、NVIDIA/AMDのドライバが直接見ているこの
// エクスポート変数で「専用(ディスクリート)GPUを使ってほしい」と伝える。
extern "C"
{
	__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}


D3D_FEATURE_LEVEL       Renderer::m_FeatureLevel = D3D_FEATURE_LEVEL_11_0;

ID3D11Device*           Renderer::m_Device{};
ID3D11DeviceContext*    Renderer::m_DeviceContext{};
IDXGISwapChain*         Renderer::m_SwapChain{};
ID3D11RenderTargetView* Renderer::m_RenderTargetView{};
ID3D11DepthStencilView* Renderer::m_DepthStencilView{};

ID3D11Buffer*			Renderer::m_WorldBuffer{};
ID3D11Buffer*			Renderer::m_ViewBuffer{};
ID3D11Buffer*			Renderer::m_ProjectionBuffer{};
ID3D11Buffer*			Renderer::m_MaterialBuffer{};
ID3D11Buffer*			Renderer::m_LightBuffer{};
LIGHT					Renderer::m_CurrentLight{}; // STEP42
ID3D11Buffer* Renderer::m_PointLightBuffer{};
POINT_LIGHT				Renderer::m_PendingPointLights[MAX_POINT_LIGHTS]{};
int						Renderer::m_PendingPointLightCount = 0;
ID3D11Buffer*			Renderer::m_TilingBuffer{};

ID3D11DepthStencilState* Renderer::m_DepthStateEnable{};
ID3D11DepthStencilState* Renderer::m_DepthStateDisable{};


ID3D11BlendState*		Renderer::m_BlendState{};
ID3D11BlendState*		Renderer::m_BlendStateATC{};
ID3D11BlendState*		Renderer::m_BlendStateOpaque{}; // STEP49

// STEP48
ID3D11Texture2D*          Renderer::m_SceneColorTexture{};
ID3D11RenderTargetView*   Renderer::m_SceneRenderTargetView{};
ID3D11ShaderResourceView* Renderer::m_SceneShaderResourceView{};
ID3D11Texture2D*          Renderer::m_SceneDepthTexture{};
ID3D11DepthStencilView*   Renderer::m_SceneDepthStencilView{};
int                       Renderer::m_RenderWidth = 0;
int                       Renderer::m_RenderHeight = 0;
ID3D11Buffer*             Renderer::m_BlitVertexBuffer{};
ID3D11VertexShader*       Renderer::m_BlitVertexShader{};
ID3D11InputLayout*        Renderer::m_BlitVertexLayout{};
ID3D11PixelShader*        Renderer::m_BlitPixelShader{};

// デバッグ用のFPS計測
int    Renderer::m_FrameCount = 0;
DWORD  Renderer::m_FpsTimerMs = 0;
float  Renderer::m_CurrentFps = 0.0f;



void Renderer::Init()
{
	HRESULT hr = S_OK;

	// デバイス、スワップチェーン作成
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	// STEP: バッファが1枚(シングルバッファ)だと、画面に表示されている
	// のと同じバッファに直接描き込むことになり、FPS無制限で描画が速く
	// なるほどPresent()のタイミングでディスプレイ/録画ソフトが描画中の
	// バッファを捉えてしまいやすくなる(画面のちらつき/録画時の黒フラッシュ
	// の原因になりやすい)。バッファを2枚(ダブルバッファ)にして、表示用と
	// 描画用を分離する。
	swapChainDesc.BufferCount = 2;
	swapChainDesc.BufferDesc.Width = SCREEN_WIDTH;
	swapChainDesc.BufferDesc.Height = SCREEN_HEIGHT;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.OutputWindow = GetWindow();
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.Windowed = TRUE;

	// GPU選択については、スワップチェーンを特定のアダプタに直接紐付ける
	// 方式(IDXGIAdapterを列挙してD3D11CreateDeviceAndSwapChainに渡す)を
	// 試したが、ウィンドウが実際に表示されているモニターを駆動している
	// アダプタと選んだアダプタが一致しない環境でクロスアダプタ提示が
	// 発生し、FPS無制限時にGPU/ドライバがTDRでタイムアウトして
	// "D3D11: Removing Device"からの_com_error連鎖クラッシュを引き起こした。
	// そのため元のpAdapter=NULL/D3D_DRIVER_TYPE_HARDWAREに戻し、GPU選択は
	// ファイル先頭のNvOptimusEnablement/AmdPowerXpressRequestHighPerformance
	// (ドライバが直接見るエクスポート変数)だけに任せる --
	// これはクロスアダプタ提示を発生させない、業界で広く使われている安全な方法。
	hr = D3D11CreateDeviceAndSwapChain( NULL,
										D3D_DRIVER_TYPE_HARDWARE,
										NULL,
										D3D11_CREATE_DEVICE_BGRA_SUPPORT,
										NULL,
										0,
										D3D11_SDK_VERSION,
										&swapChainDesc,
										&m_SwapChain,
										&m_Device,
										&m_FeatureLevel,
										&m_DeviceContext );






	// レンダーターゲットビュー作成
	ID3D11Texture2D* renderTarget{};
	m_SwapChain->GetBuffer( 0, __uuidof( ID3D11Texture2D ), ( LPVOID* )&renderTarget );
	m_Device->CreateRenderTargetView( renderTarget, NULL, &m_RenderTargetView );
	renderTarget->Release();


	// デプスステンシルバッファ作成
	ID3D11Texture2D* depthStencile{};
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = swapChainDesc.BufferDesc.Width;
	textureDesc.Height = swapChainDesc.BufferDesc.Height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // DREADBLADE: ステンシルシャドウのためステンシル付き
	textureDesc.SampleDesc = swapChainDesc.SampleDesc;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.MiscFlags = 0;
	m_Device->CreateTexture2D(&textureDesc, NULL, &depthStencile);

	// デプスステンシルビュー作成
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Flags = 0;
	m_Device->CreateDepthStencilView(depthStencile, &depthStencilViewDesc, &m_DepthStencilView);
	depthStencile->Release();


	m_DeviceContext->OMSetRenderTargets(1, &m_RenderTargetView, m_DepthStencilView);

	// ビューポート設定
	D3D11_VIEWPORT viewport;
	viewport.Width = (FLOAT)SCREEN_WIDTH;
	viewport.Height = (FLOAT)SCREEN_HEIGHT;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	m_DeviceContext->RSSetViewports( 1, &viewport );



	// ラスタライザステート設定
	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID; 
	rasterizerDesc.CullMode = D3D11_CULL_NONE; 
	rasterizerDesc.DepthClipEnable = TRUE; 
	rasterizerDesc.MultisampleEnable = FALSE; 

	ID3D11RasterizerState *rs;
	m_Device->CreateRasterizerState( &rasterizerDesc, &rs );

	m_DeviceContext->RSSetState( rs );




	// ブレンドステート設定
	D3D11_BLEND_DESC blendDesc{};
	blendDesc.AlphaToCoverageEnable = FALSE;
	blendDesc.IndependentBlendEnable = FALSE;
	blendDesc.RenderTarget[0].BlendEnable = TRUE;
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	m_Device->CreateBlendState( &blendDesc, &m_BlendState );

	blendDesc.AlphaToCoverageEnable = TRUE;
	m_Device->CreateBlendState( &blendDesc, &m_BlendStateATC );

	// STEP49: opaque variant for BlitSceneToBackBuffer() -- that pass must
	// fully replace the backbuffer, never blend with whatever was left in
	// it from a previous frame.
	D3D11_BLEND_DESC opaqueBlendDesc{};
	opaqueBlendDesc.AlphaToCoverageEnable = FALSE;
	opaqueBlendDesc.IndependentBlendEnable = FALSE;
	opaqueBlendDesc.RenderTarget[0].BlendEnable = FALSE;
	opaqueBlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	opaqueBlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ZERO;
	opaqueBlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	opaqueBlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	opaqueBlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	opaqueBlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	opaqueBlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	m_Device->CreateBlendState( &opaqueBlendDesc, &m_BlendStateOpaque );

	float blendFactor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	m_DeviceContext->OMSetBlendState(m_BlendState, blendFactor, 0xffffffff );

	// デプスステンシルステート設定
	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
	depthStencilDesc.DepthEnable = TRUE;
	depthStencilDesc.DepthWriteMask	= D3D11_DEPTH_WRITE_MASK_ALL;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depthStencilDesc.StencilEnable = FALSE;

	m_Device->CreateDepthStencilState( &depthStencilDesc, &m_DepthStateEnable );//深度有効ステート

	//depthStencilDesc.DepthEnable = FALSE;
	depthStencilDesc.DepthWriteMask	= D3D11_DEPTH_WRITE_MASK_ZERO;
	m_Device->CreateDepthStencilState( &depthStencilDesc, &m_DepthStateDisable );//深度無効ステート

	m_DeviceContext->OMSetDepthStencilState( m_DepthStateEnable, NULL );

	// サンプラーステート設定
	D3D11_SAMPLER_DESC samplerDesc{};
	samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.MaxAnisotropy = 4;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	ID3D11SamplerState* samplerState{};
	m_Device->CreateSamplerState( &samplerDesc, &samplerState );

	m_DeviceContext->PSSetSamplers( 0, 1, &samplerState );

	// 定数バッファ生成
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(XMFLOAT4X4);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = sizeof(float);

	m_Device->CreateBuffer( &bufferDesc, NULL, &m_WorldBuffer );
	m_DeviceContext->VSSetConstantBuffers( 0, 1, &m_WorldBuffer);

	m_Device->CreateBuffer( &bufferDesc, NULL, &m_ViewBuffer );
	m_DeviceContext->VSSetConstantBuffers( 1, 1, &m_ViewBuffer );

	m_Device->CreateBuffer( &bufferDesc, NULL, &m_ProjectionBuffer );
	m_DeviceContext->VSSetConstantBuffers( 2, 1, &m_ProjectionBuffer );


	bufferDesc.ByteWidth = sizeof(MATERIAL);

	m_Device->CreateBuffer( &bufferDesc, NULL, &m_MaterialBuffer );
	m_DeviceContext->VSSetConstantBuffers( 3, 1, &m_MaterialBuffer );
	m_DeviceContext->PSSetConstantBuffers( 3, 1, &m_MaterialBuffer );


	bufferDesc.ByteWidth = sizeof(LIGHT);

	m_Device->CreateBuffer( &bufferDesc, NULL, &m_LightBuffer );
	m_DeviceContext->VSSetConstantBuffers( 4, 1, &m_LightBuffer );
	m_DeviceContext->PSSetConstantBuffers( 4, 1, &m_LightBuffer );
	bufferDesc.ByteWidth = sizeof(POINT_LIGHT) * MAX_POINT_LIGHTS + 16; // 配列 + (int Count + float3 Pad)

	m_Device->CreateBuffer(&bufferDesc, NULL, &m_PointLightBuffer);
	m_DeviceContext->VSSetConstantBuffers(6, 1, &m_PointLightBuffer);
	m_DeviceContext->PSSetConstantBuffers(6, 1, &m_PointLightBuffer);

	bufferDesc.ByteWidth = sizeof(UV_TILING);

	m_Device->CreateBuffer(&bufferDesc, NULL, &m_TilingBuffer);
	m_DeviceContext->VSSetConstantBuffers(7, 1, &m_TilingBuffer);

	// ライト初期化
	LIGHT light{};
	light.Enable = true;
	light.Direction = XMFLOAT4(0.0f, -1.0f, 0.0f, 0.0f);
	light.Ambient = XMFLOAT4(0.1f, 0.1f, 0.1f, 1.0f);
	light.Diffuse = XMFLOAT4(1.5f, 1.5f, 1.5f, 1.0f);
	SetLight(light);



	// マテリアル初期化
	MATERIAL material{};
	material.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	material.Ambient = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	SetMaterial(material);

	// タイリングもデフォルト(1,1)で初期化 -- box.cpp以外は常にこのまま
	SetUVTiling(1.0f, 1.0f);

	// STEP48: build the fullscreen blit quad once, reusing the existing
	// unlit-texture shader pair (same setup Polygon2D::Init() already uses
	// for its own screen-space rectangles) -- no new .cso needed.
	CreateVertexShader(&m_BlitVertexShader, &m_BlitVertexLayout, "shader\\unlitTextureVS.cso");
	CreatePixelShader(&m_BlitPixelShader, "shader\\unlitTexturePS.cso");

	{
		VERTEX_3D quad[4];
		quad[0].Position = XMFLOAT3(0.0f, 0.0f, 0.0f);
		quad[0].Normal = XMFLOAT3(0.0f, 0.0f, -1.0f);
		quad[0].Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		quad[0].TexCoord = XMFLOAT2(0.0f, 0.0f);

		quad[1].Position = XMFLOAT3((float)SCREEN_WIDTH, 0.0f, 0.0f);
		quad[1].Normal = XMFLOAT3(0.0f, 0.0f, 0.0f);
		quad[1].Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		quad[1].TexCoord = XMFLOAT2(1.0f, 0.0f);

		quad[2].Position = XMFLOAT3(0.0f, (float)SCREEN_HEIGHT, 0.0f);
		quad[2].Normal = XMFLOAT3(0.0f, 0.0f, 0.0f);
		quad[2].Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		quad[2].TexCoord = XMFLOAT2(0.0f, 1.0f);

		quad[3].Position = XMFLOAT3((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT, 0.0f);
		quad[3].Normal = XMFLOAT3(0.0f, 0.0f, 0.0f);
		quad[3].Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		quad[3].TexCoord = XMFLOAT2(1.0f, 1.0f);

		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(VERTEX_3D) * 4;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		bd.CPUAccessFlags = 0;

		D3D11_SUBRESOURCE_DATA sd{};
		sd.pSysMem = quad;
		m_Device->CreateBuffer(&bd, &sd, &m_BlitVertexBuffer);
	}

	// STEP48: build the first offscreen scene target from whatever
	// resolution settings.ini already loaded (GameSettings::Init() already
	// ran by this point -- see manager.cpp).
	SetInternalResolution(GameSettings::GetResolutionIndex());

	Hud::Init();
}



void Renderer::Uninit()
{
	Hud::Uninit();

	m_WorldBuffer->Release();
	m_ViewBuffer->Release();
	m_ProjectionBuffer->Release();
	m_LightBuffer->Release();
	m_MaterialBuffer->Release();
	m_PointLightBuffer->Release();
	m_TilingBuffer->Release();

	// STEP48
	if (m_BlendStateOpaque) { m_BlendStateOpaque->Release(); m_BlendStateOpaque = nullptr; }
	if (m_BlitVertexBuffer) { m_BlitVertexBuffer->Release(); m_BlitVertexBuffer = nullptr; }
	if (m_BlitVertexLayout) { m_BlitVertexLayout->Release(); m_BlitVertexLayout = nullptr; }
	if (m_BlitVertexShader) { m_BlitVertexShader->Release(); m_BlitVertexShader = nullptr; }
	if (m_BlitPixelShader) { m_BlitPixelShader->Release(); m_BlitPixelShader = nullptr; }
	if (m_SceneShaderResourceView) { m_SceneShaderResourceView->Release(); m_SceneShaderResourceView = nullptr; }
	if (m_SceneRenderTargetView) { m_SceneRenderTargetView->Release(); m_SceneRenderTargetView = nullptr; }
	if (m_SceneColorTexture) { m_SceneColorTexture->Release(); m_SceneColorTexture = nullptr; }
	if (m_SceneDepthStencilView) { m_SceneDepthStencilView->Release(); m_SceneDepthStencilView = nullptr; }
	if (m_SceneDepthTexture) { m_SceneDepthTexture->Release(); m_SceneDepthTexture = nullptr; }

	m_DeviceContext->ClearState();
	m_RenderTargetView->Release();
	m_SwapChain->Release();
	m_DeviceContext->Release();
	m_Device->Release();

}




void Renderer::Begin()
{
	// STEP48: the 3D scene now draws into the offscreen scene target (at
	// the internal render resolution), not the real backbuffer directly.
	// BlitSceneToBackBuffer() later stretches it onto the real backbuffer
	// at window size, right before layer 10 (Hud + menus) -- see manager.cpp.
	m_DeviceContext->OMSetRenderTargets(1, &m_SceneRenderTargetView, m_SceneDepthStencilView);

	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_DeviceContext->ClearRenderTargetView(m_SceneRenderTargetView, clearColor);
	m_DeviceContext->ClearDepthStencilView(m_SceneDepthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

	D3D11_VIEWPORT sceneViewport{};
	sceneViewport.Width = (FLOAT)m_RenderWidth;
	sceneViewport.Height = (FLOAT)m_RenderHeight;
	sceneViewport.MinDepth = 0.0f;
	sceneViewport.MaxDepth = 1.0f;
	sceneViewport.TopLeftX = 0.0f;
	sceneViewport.TopLeftY = 0.0f;
	m_DeviceContext->RSSetViewports(1, &sceneViewport);

	struct POINT_LIGHT_BUFFER
	{
		POINT_LIGHT Lights[MAX_POINT_LIGHTS];
		int Count;
		XMFLOAT3 Pad;
	};

	POINT_LIGHT_BUFFER buf{};
	for (int i = 0; i < m_PendingPointLightCount; i++)
		buf.Lights[i] = m_PendingPointLights[i];
	buf.Count = m_PendingPointLightCount;

	m_DeviceContext->UpdateSubresource(m_PointLightBuffer, 0, NULL, &buf, 0, 0);

	m_PendingPointLightCount = 0;
}


void Renderer::End()
{
	// STEP07(仕様書7): 設定の垂直同期(VSync)トグル。OFFの時は
	// SyncInterval=0(テアリングを許容してすぐにPresent)。
	m_SwapChain->Present( GameSettings::GetVSync() ? 1 : 0, 0 );

#if _DEBUG
	// デバッグ用:直近1秒あたりに実際にPresent()された回数からFPSを算出する。
	// main.cppの固定60Hz更新や描画のfpsキャップとは別物 -- 実際に画面が
	// 何fpsで更新されているかをここで直接測る。
	m_FrameCount++;
	DWORD now = timeGetTime();
	if (m_FpsTimerMs == 0)
	{
		m_FpsTimerMs = now;
	}
	else if (now - m_FpsTimerMs >= 1000)
	{
		m_CurrentFps = m_FrameCount * 1000.0f / (float)(now - m_FpsTimerMs);
		m_FrameCount = 0;
		m_FpsTimerMs = now;
	}
#endif
}




void Renderer::SetDepthEnable( bool Enable )
{
	if( Enable )
		m_DeviceContext->OMSetDepthStencilState( m_DepthStateEnable, NULL );
	else
		m_DeviceContext->OMSetDepthStencilState( m_DepthStateDisable, NULL );

}



void Renderer::SetATCEnable( bool Enable )
{
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (Enable)
		m_DeviceContext->OMSetBlendState(m_BlendStateATC, blendFactor, 0xffffffff);
	else
		m_DeviceContext->OMSetBlendState(m_BlendState, blendFactor, 0xffffffff);

}

// STEP48: resolutionIndex (0=144p,1=360p,2=480p,3=1080p,4=4K) -> pixel size.
// 144p/360p/1080p/4K are exact 16:9. 480p alone uses YouTube's own 854x480,
// which is only ~0.07% off exact 16:9 (853.33...) -- not visible.
namespace
{
	const int kResolutionWidths[5] = { 256, 640, 854, 1920, 3840 };
	const int kResolutionHeights[5] = { 144, 360, 480, 1080, 2160 };
}

void Renderer::SetInternalResolution(int resolutionIndex)
{
	int index = resolutionIndex;
	if (index < 0) index = 0;
	if (index > 4) index = 4;

	int width = kResolutionWidths[index];
	int height = kResolutionHeights[index];

	if (width == m_RenderWidth && height == m_RenderHeight && m_SceneRenderTargetView)
		return; // already at this resolution -- nothing to rebuild

	// STEP50: unbind the old scene render target / depth-stencil / shader
	// resource from the pipeline (Begin() and BlitSceneToBackBuffer() both
	// bind these every frame) and flush, so the GPU is done with them
	// before they're released and replaced below -- otherwise a second
	// resolution change in the same session can land on top of a pipeline
	// slot the driver hasn't fully settled from the first change yet.
	{
		ID3D11RenderTargetView* nullRTV = nullptr;
		ID3D11ShaderResourceView* nullSRV = nullptr;
		m_DeviceContext->OMSetRenderTargets(1, &nullRTV, nullptr);
		m_DeviceContext->PSSetShaderResources(0, 1, &nullSRV);
		m_DeviceContext->Flush();
	}

	if (m_SceneShaderResourceView) { m_SceneShaderResourceView->Release(); m_SceneShaderResourceView = nullptr; }
	if (m_SceneRenderTargetView) { m_SceneRenderTargetView->Release(); m_SceneRenderTargetView = nullptr; }
	if (m_SceneColorTexture) { m_SceneColorTexture->Release(); m_SceneColorTexture = nullptr; }
	if (m_SceneDepthStencilView) { m_SceneDepthStencilView->Release(); m_SceneDepthStencilView = nullptr; }
	if (m_SceneDepthTexture) { m_SceneDepthTexture->Release(); m_SceneDepthTexture = nullptr; }

	D3D11_TEXTURE2D_DESC colorDesc{};
	colorDesc.Width = width;
	colorDesc.Height = height;
	colorDesc.MipLevels = 1;
	colorDesc.ArraySize = 1;
	colorDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	colorDesc.SampleDesc.Count = 1;
	colorDesc.SampleDesc.Quality = 0;
	colorDesc.Usage = D3D11_USAGE_DEFAULT;
	colorDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	colorDesc.CPUAccessFlags = 0;
	colorDesc.MiscFlags = 0;
	m_Device->CreateTexture2D(&colorDesc, nullptr, &m_SceneColorTexture);
	m_Device->CreateRenderTargetView(m_SceneColorTexture, nullptr, &m_SceneRenderTargetView);
	m_Device->CreateShaderResourceView(m_SceneColorTexture, nullptr, &m_SceneShaderResourceView);

	D3D11_TEXTURE2D_DESC depthDesc{};
	depthDesc.Width = width;
	depthDesc.Height = height;
	depthDesc.MipLevels = 1;
	depthDesc.ArraySize = 1;
	depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // DREADBLADE: ステンシルシャドウのためステンシル付き
	depthDesc.SampleDesc.Count = 1;
	depthDesc.SampleDesc.Quality = 0;
	depthDesc.Usage = D3D11_USAGE_DEFAULT;
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	depthDesc.CPUAccessFlags = 0;
	depthDesc.MiscFlags = 0;
	m_Device->CreateTexture2D(&depthDesc, nullptr, &m_SceneDepthTexture);

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = depthDesc.Format;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	dsvDesc.Flags = 0;
	m_Device->CreateDepthStencilView(m_SceneDepthTexture, &dsvDesc, &m_SceneDepthStencilView);

	m_RenderWidth = width;
	m_RenderHeight = height;
}

// STEP48: called once per frame from manager.cpp's Draw(), right before
// layer 10 (Hud + all menus) draws. Stretches the offscreen scene texture
// (m_SceneShaderResourceView) onto the real backbuffer (m_RenderTargetView).
// Everything drawn after this (Hud::Begin() etc.) lands on top at native
// window resolution, so text/UI never gets soft.
void Renderer::BlitSceneToBackBuffer()
{
	m_DeviceContext->OMSetRenderTargets(1, &m_RenderTargetView, nullptr);

	// STEP49: the real backbuffer is never cleared anywhere else now (Begin()
	// clears the offscreen scene target instead), and this blit used to draw
	// with alpha blending still enabled -- so any pixel that wasn't fully
	// opaque in the scene texture let old backbuffer content (a previous
	// frame's HUD text, stale swap-chain contents, ...) show through. Clear
	// it explicitly, and force fully opaque below, so that can't happen.
	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_DeviceContext->ClearRenderTargetView(m_RenderTargetView, clearColor);

	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	m_DeviceContext->OMSetBlendState(m_BlendStateOpaque, blendFactor, 0xffffffff);

	D3D11_VIEWPORT windowViewport{};
	windowViewport.Width = (FLOAT)SCREEN_WIDTH;
	windowViewport.Height = (FLOAT)SCREEN_HEIGHT;
	windowViewport.MinDepth = 0.0f;
	windowViewport.MaxDepth = 1.0f;
	windowViewport.TopLeftX = 0.0f;
	windowViewport.TopLeftY = 0.0f;
	m_DeviceContext->RSSetViewports(1, &windowViewport);

	// Same reasoning as Polygon2D::Draw() (STEP42): unlitTexturePS.hlsl
	// still applies the scene's current lighting despite its name when
	// Light.Enable==true, so this quad temporarily disables lighting for
	// its one draw call and restores it right after.
	LIGHT savedLight = m_CurrentLight;
	LIGHT unlitLight{};
	SetLight(unlitLight);

	m_DeviceContext->IASetInputLayout(m_BlitVertexLayout);
	m_DeviceContext->VSSetShader(m_BlitVertexShader, NULL, 0);
	m_DeviceContext->PSSetShader(m_BlitPixelShader, NULL, 0);

	m_DeviceContext->PSSetShaderResources(0, 1, &m_SceneShaderResourceView);

	SetWorldViewProjection2D();
	SetWorldMatrix(XMMatrixIdentity());

	MATERIAL material{};
	material.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	material.TextureEnable = TRUE;
	SetMaterial(material);

	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	m_DeviceContext->IASetVertexBuffers(0, 1, &m_BlitVertexBuffer, &stride, &offset);
	m_DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	m_DeviceContext->Draw(4, 0);

	SetLight(savedLight);

	// STEP49: restore the normal alpha-blend state -- next frame's scene
	// pass (trees/windows/decorations etc. that rely on blending) must see
	// exactly the same blend state Init() originally set up, not the opaque
	// one this draw just used.
	m_DeviceContext->OMSetBlendState(m_BlendState, blendFactor, 0xffffffff);
}

void Renderer::SetWorldViewProjection2D()
{
	SetWorldMatrix(XMMatrixIdentity());
	SetViewMatrix(XMMatrixIdentity());

	XMMATRIX projection;
	projection = XMMatrixOrthographicOffCenterLH(0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f, 0.0f, 1.0f);
	SetProjectionMatrix(projection);
}


void Renderer::SetWorldMatrix(XMMATRIX WorldMatrix)
{
	XMFLOAT4X4 worldf;
	XMStoreFloat4x4(&worldf, XMMatrixTranspose(WorldMatrix));
	m_DeviceContext->UpdateSubresource(m_WorldBuffer, 0, NULL, &worldf, 0, 0);

	// 毎回デフォルト(1,1)にリセット -- Box::Draw()だけがこの直後に上書きする
	SetUVTiling(1.0f, 1.0f);
}

void Renderer::SetWorldMatrixTransposed(const XMFLOAT4X4& transposed)
{
	m_DeviceContext->UpdateSubresource(m_WorldBuffer, 0, NULL, &transposed, 0, 0);
}

void Renderer::SetViewMatrix(XMMATRIX ViewMatrix)
{
	XMFLOAT4X4 viewf;
	XMStoreFloat4x4(&viewf, XMMatrixTranspose(ViewMatrix));
	m_DeviceContext->UpdateSubresource(m_ViewBuffer, 0, NULL, &viewf, 0, 0);
}

void Renderer::SetProjectionMatrix(XMMATRIX ProjectionMatrix)
{
	XMFLOAT4X4 projectionf;
	XMStoreFloat4x4(&projectionf, XMMatrixTranspose(ProjectionMatrix));
	m_DeviceContext->UpdateSubresource(m_ProjectionBuffer, 0, NULL, &projectionf, 0, 0);

}



void Renderer::SetMaterial( MATERIAL Material )
{
	m_DeviceContext->UpdateSubresource( m_MaterialBuffer, 0, NULL, &Material, 0, 0 );
}

void Renderer::SetUVTiling(float U, float V)
{
	UV_TILING tiling{ U, V, 0.0f, 0.0f };
	m_DeviceContext->UpdateSubresource(m_TilingBuffer, 0, NULL, &tiling, 0, 0);
}

void Renderer::SetLight( LIGHT Light )
{
	m_CurrentLight = Light; // STEP42: cache so Polygon2D::Draw() can save/restore around its own unlit override
	m_DeviceContext->UpdateSubresource(m_LightBuffer, 0, NULL, &Light, 0, 0);
}

void Renderer::AddPointLight(XMFLOAT3 position, XMFLOAT3 color, float range)
{
	if (m_PendingPointLightCount >= MAX_POINT_LIGHTS)
		return; // 上限超えたら黙って無視(蛍光灯を増やしすぎた時の保険)

	POINT_LIGHT& light = m_PendingPointLights[m_PendingPointLightCount];
	light.Position = XMFLOAT4(position.x, position.y, position.z, 1.0f);
	light.Color = XMFLOAT4(color.x, color.y, color.z, 1.0f);
	light.Params = XMFLOAT4(range, 0.0f, 0.0f, 0.0f);
	m_PendingPointLightCount++;
}

void Renderer::CreateVertexShader( ID3D11VertexShader** VertexShader, ID3D11InputLayout** VertexLayout, const char* FileName )
{

	FILE* file;
	long int fsize;

	file = fopen(FileName, "rb");
	if (!file)
	{
		// STEP12: assert() alone is compiled out in Release, so a missing/
		// misnamed .cso used to fall straight through into _fileno(NULL) and
		// a garbage-sized new[] -- undefined behaviour that can crash deep
		// inside the GPU driver instead of failing cleanly here.
		assert(file);
		*VertexShader = nullptr;
		*VertexLayout = nullptr;
		return;
	}

	fsize = _filelength(_fileno(file));
	unsigned char* buffer = new unsigned char[fsize];
	fread(buffer, fsize, 1, file);
	fclose(file);

	m_Device->CreateVertexShader(buffer, fsize, NULL, VertexShader);


	D3D11_INPUT_ELEMENT_DESC layout[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 4 * 3, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 4 * 6, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 4 * 10, D3D11_INPUT_PER_VERTEX_DATA, 0 }
	};
	UINT numElements = ARRAYSIZE(layout);

	m_Device->CreateInputLayout(layout,
		numElements,
		buffer,
		fsize,
		VertexLayout);

	delete[] buffer;
}



void Renderer::CreatePixelShader( ID3D11PixelShader** PixelShader, const char* FileName )
{
	FILE* file;
	long int fsize;

	file = fopen(FileName, "rb");
	if (!file)
	{
		assert(file);
		*PixelShader = nullptr;
		return;
	}

	fsize = _filelength(_fileno(file));
	unsigned char* buffer = new unsigned char[fsize];
	fread(buffer, fsize, 1, file);
	fclose(file);

	m_Device->CreatePixelShader(buffer, fsize, NULL, PixelShader);

	delete[] buffer;
}


