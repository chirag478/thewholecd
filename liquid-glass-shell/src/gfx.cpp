// Direct3D 11 renderer: desktop capture, scene composition, glass panels.
#include "app.h"
#include <d3dcompiler.h>
#include <dcomp.h>
#include <wincodec.h>
#include <cstring>

namespace gfx {
ComPtr<ID3D11Device> dev;
ComPtr<ID2D1DeviceContext> dc;
Texture scene;

namespace {
struct GlassCB { float rect[4], shape[4], optic[4], tint[4], light[4], screen[4], origin[4], ripple[4]; };
struct SceneCB { float dest[4], target[4], uv[4]; };
static_assert(sizeof(GlassCB) % 16 == 0 && sizeof(SceneCB) % 16 == 0, "constant buffers are 16-byte aligned");

ComPtr<ID3D11DeviceContext> ctx;
ComPtr<IDXGIFactory2> factory;
ComPtr<IDXGIOutput1> output;
ComPtr<ID2D1Factory1> d2d;
ComPtr<ID2D1Device> d2dDevice;
ComPtr<IDCompositionDevice> dcomp;
std::vector<ComPtr<IUnknown>> compositionTree;   // keeps targets and visuals alive
ComPtr<ID3D11VertexShader> vsGlass, vsQuad;
ComPtr<ID3D11PixelShader> psGlass, psCopy, psOpaque, psDunes, psReel;
ComPtr<ID3D11Buffer> glassCB, sceneCB;
ComPtr<ID3D11SamplerState> sampler;
ComPtr<ID3D11BlendState> blendOver;
ComPtr<ID3D11RasterizerState> raster;
Texture captured, wallpaper;
wstring wallpaperPath;
FILETIME wallpaperTime{};
ComPtr<IDXGIOutputDuplication> dup;
int rotation = 0;
bool haveFrame = false;
ULONGLONG retryAt = 0;
RECT outputRect{};

bool compile(const char* source, size_t size, const char* name, const char* entry, const char* target,
             ComPtr<ID3DBlob>& blob, wstring& error) {
    ComPtr<ID3DBlob> log;
    HRESULT hr = D3DCompile(source, size, name, nullptr, nullptr, entry, target,
                            D3DCOMPILE_OPTIMIZATION_LEVEL3 | D3DCOMPILE_ENABLE_STRICTNESS, 0, &blob, &log);
    if (SUCCEEDED(hr)) return true;
    std::string msg = log ? std::string((const char*)log->GetBufferPointer(), log->GetBufferSize()) : "";
    error = L"Shader " + wstring(entry, entry + strlen(entry)) + L" did not compile:\n" + wstring(msg.begin(), msg.end());
    return false;
}

bool resource(const wchar_t* name, const char*& data, size_t& size) {
    HRSRC r = FindResourceW(nullptr, name, RT_RCDATA);
    if (!r) return false;
    data = (const char*)LockResource(LoadResource(nullptr, r));
    size = SizeofResource(nullptr, r);
    return data && size;
}

bool makeTexture(Texture& t, int w, int h, bool mips, bool target) {
    t = {};
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w; d.Height = h;
    d.MipLevels = mips ? 0 : 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (target ? D3D11_BIND_RENDER_TARGET : 0);
    d.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    if (FAILED(dev->CreateTexture2D(&d, nullptr, &t.tex))) return false;
    if (target && FAILED(dev->CreateRenderTargetView(t.tex.Get(), nullptr, &t.rtv))) return false;
    if (FAILED(dev->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv))) return false;
    t.w = w; t.h = h;
    return true;
}

template <class T> void upload(ID3D11Buffer* b, const T& v) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        memcpy(m.pData, &v, sizeof v);
        ctx->Unmap(b, 0);
    }
}

// Direct2D shares this context, so every pass sets all the state it needs.
void beginPass(ID3D11RenderTargetView* rtv, int w, int h, bool blend) {
    ID3D11ShaderResourceView* none = nullptr;
    ctx->PSSetShaderResources(0, 1, &none);
    ctx->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp{0, 0, (float)w, (float)h, 0, 1};
    ctx->RSSetViewports(1, &vp);
    D3D11_RECT all{0, 0, w, h};
    ctx->RSSetScissorRects(1, &all);
    ctx->RSSetState(raster.Get());
    ctx->OMSetBlendState(blend ? blendOver.Get() : nullptr, nullptr, 0xffffffff);
    ctx->OMSetDepthStencilState(nullptr, 0);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ctx->GSSetShader(nullptr, nullptr, 0);
    ctx->HSSetShader(nullptr, nullptr, 0);
    ctx->DSSetShader(nullptr, nullptr, 0);
    ctx->PSSetSamplers(0, 1, sampler.GetAddressOf());
}

void quad(ID3D11PixelShader* ps, ID3D11ShaderResourceView* srv, const SceneCB& cb) {
    upload(sceneCB.Get(), cb);
    ctx->VSSetShader(vsQuad.Get(), nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, sceneCB.GetAddressOf());
    ctx->PSSetConstantBuffers(0, 1, sceneCB.GetAddressOf());
    ctx->PSSetShaderResources(0, 1, &srv);
    ctx->Draw(4, 0);
}

void endPass() {
    ID3D11ShaderResourceView* none = nullptr;
    ctx->PSSetShaderResources(0, 1, &none);
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
}

void loadWallpaper() {
    wchar_t path[MAX_PATH]{};
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path, 0);
    WIN32_FILE_ATTRIBUTE_DATA info{};
    GetFileAttributesExW(path, GetFileExInfoStandard, &info);
    if (wallpaperPath == path && CompareFileTime(&info.ftLastWriteTime, &wallpaperTime) == 0) return;
    wallpaperPath = path;
    wallpaperTime = info.ftLastWriteTime;
    wallpaper = {};
    if (!path[0]) return;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
        FAILED(wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame))) return;
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (!w || !h) return;
    float k = std::min(1.f, 4096.f / std::max(w, h));
    w = std::max(1u, (UINT)(w * k)); h = std::max(1u, (UINT)(h * k));
    if (FAILED(wic->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(frame.Get(), w, h, WICBitmapInterpolationModeFant)) ||
        FAILED(wic->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(scaler.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                WICBitmapPaletteTypeCustom))) return;
    std::vector<BYTE> px((size_t)w * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data()))) return;
    if (makeTexture(wallpaper, w, h, true, true)) {
        ctx->UpdateSubresource(wallpaper.tex.Get(), 0, nullptr, px.data(), w * 4, 0);
        ctx->GenerateMips(wallpaper.srv.Get());
    }
}

bool startCapture() {
    if (dup) return true;
    if (!output || GetTickCount64() < retryAt) return false;
    // Fails with E_ACCESSDENIED on the secure desktop (UAC, lock screen): retry.
    if (FAILED(output->DuplicateOutput(dev.Get(), &dup))) {
        dup = nullptr;
        retryAt = GetTickCount64() + 700;
        return false;
    }
    DXGI_OUTDUPL_DESC d;
    dup->GetDesc(&d);
    rotation = std::max(0, (int)d.Rotation - 1);
    haveFrame = false;
    return true;
}
}  // namespace

bool init(HMONITOR monitor, bool warpOk, wstring& error) {
    ComPtr<IDXGIFactory1> f1;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f1))) || FAILED(f1.As(&factory))) {
        error = L"DXGI 1.2 is not available.";
        return false;
    }
    // Desktop Duplication needs a device on the adapter that drives the screen,
    // which on hybrid-graphics laptops is not always adapter 0.
    ComPtr<IDXGIAdapter1> chosen, a;
    for (UINT i = 0; factory->EnumAdapters1(i, &a) == S_OK; i++) {
        ComPtr<IDXGIOutput> o;
        for (UINT j = 0; a->EnumOutputs(j, &o) == S_OK; j++) {
            DXGI_OUTPUT_DESC d;
            if (SUCCEEDED(o->GetDesc(&d)) && d.Monitor == monitor) {
                chosen = a;
                o.As(&output);
                outputRect = d.DesktopCoordinates;
            }
            o.Reset();
        }
        a.Reset();
    }
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = D3D11CreateDevice(chosen.Get(), chosen ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                   flags, levels, 1, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    if (FAILED(hr) && warpOk) {
        output = nullptr;
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 1, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    }
    if (FAILED(hr)) {
        error = L"This PC has no Direct3D 11 (feature level 11.0) graphics device.";
        return false;
    }
    ComPtr<IDXGIDevice1> dxgi;
    dev.As(&dxgi);
    dxgi->SetMaximumFrameLatency(1);

    D2D1_FACTORY_OPTIONS opt{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opt, (void**)d2d.GetAddressOf())) ||
        FAILED(d2d->CreateDevice(dxgi.Get(), &d2dDevice)) ||
        FAILED(d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) {
        error = L"Direct2D 1.1 is not available.";
        return false;
    }

    const char *glassSrc, *sceneSrc;
    size_t glassLen, sceneLen;
    if (!resource(L"GLASS_HLSL", glassSrc, glassLen) || !resource(L"SCENE_HLSL", sceneSrc, sceneLen)) {
        error = L"Shader resources are missing from the program file.";
        return false;
    }
    ComPtr<ID3DBlob> b;
    auto vs = [&](const char* src, size_t n, const char* file, const char* entry, ComPtr<ID3D11VertexShader>& out) {
        return compile(src, n, file, entry, "vs_5_0", b, error) &&
               SUCCEEDED(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &out));
    };
    auto ps = [&](const char* src, size_t n, const char* file, const char* entry, ComPtr<ID3D11PixelShader>& out) {
        return compile(src, n, file, entry, "ps_5_0", b, error) &&
               SUCCEEDED(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &out));
    };
    if (!vs(glassSrc, glassLen, "glass.hlsl", "VSMain", vsGlass) || !ps(glassSrc, glassLen, "glass.hlsl", "PSMain", psGlass) ||
        !vs(sceneSrc, sceneLen, "scene.hlsl", "VSQuad", vsQuad) || !ps(sceneSrc, sceneLen, "scene.hlsl", "PSCopy", psCopy) ||
        !ps(sceneSrc, sceneLen, "scene.hlsl", "PSOpaque", psOpaque) || !ps(sceneSrc, sceneLen, "scene.hlsl", "PSDunes", psDunes) ||
        !ps(sceneSrc, sceneLen, "scene.hlsl", "PSReel", psReel)) {
        if (error.empty()) error = L"The graphics driver refused a shader.";
        return false;
    }

    D3D11_BUFFER_DESC bd{};
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    bd.ByteWidth = sizeof(GlassCB);
    dev->CreateBuffer(&bd, nullptr, &glassCB);
    bd.ByteWidth = sizeof(SceneCB);
    dev->CreateBuffer(&bd, nullptr, &sceneCB);

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    dev->CreateSamplerState(&sd, &sampler);

    D3D11_BLEND_DESC bl{};   // premultiplied "over"
    bl.RenderTarget[0] = {TRUE, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
                          D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL};
    dev->CreateBlendState(&bl, &blendOver);

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.ScissorEnable = TRUE;
    rd.DepthClipEnable = TRUE;
    dev->CreateRasterizerState(&rd, &raster);
    return glassCB && sceneCB && sampler && blendOver && raster;
}

void resizeScene(int w, int h) { if (scene.w != w || scene.h != h) makeTexture(scene, w, h, true, true); }

void resizeSurface(Surface& s, int w, int h) {
    w = std::max(w, 8); h = std::max(h, 8);
    s.dirty = true;
    if (s.w == w && s.h == h && s.out.tex) return;
    s.w = w; s.h = h;
    dc->SetTarget(nullptr);
    s.uiTarget = nullptr;
    makeTexture(s.ui, w, h, false, true);
    makeTexture(s.out, w, h, false, true);
    ComPtr<IDXGISurface> surf;
    s.ui.tex.As(&surf);
    D2D1_BITMAP_PROPERTIES1 bp{};
    bp.pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED};
    bp.dpiX = bp.dpiY = 96 * s.scale;
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
    dc->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &s.uiTarget);
    if (s.swap) s.swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
}

bool makeSwapChain(Surface& s, HWND hwnd, bool composition, wstring& error) {
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.Width = s.w; d.Height = s.h;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.Scaling = DXGI_SCALING_STRETCH;                 // required for composition
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;  // required for composition
    if (!composition) {
        if (FAILED(factory->CreateSwapChainForHwnd(dev.Get(), hwnd, &d, nullptr, nullptr, &s.swap))) {
            error = L"Could not create a swap chain for the demo window.";
            return false;
        }
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        return true;
    }
    d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    ComPtr<IDXGIDevice> dxgi;
    dev.As(&dxgi);
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual> visual;
    if ((!dcomp && FAILED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&dcomp)))) ||
        FAILED(factory->CreateSwapChainForComposition(dev.Get(), &d, nullptr, &s.swap)) ||
        FAILED(dcomp->CreateTargetForHwnd(hwnd, TRUE, &target)) || FAILED(dcomp->CreateVisual(&visual)) ||
        FAILED(visual->SetContent(s.swap.Get())) || FAILED(target->SetRoot(visual.Get())) || FAILED(dcomp->Commit())) {
        error = L"DirectComposition could not create a transparent overlay.";
        return false;
    }
    compositionTree.push_back(target);
    compositionTree.push_back(visual);
    return true;
}

// ------------------------------------------------------------------ capture
bool liveAvailable() { return output && sys::build() >= 19041; }
bool captureRunning() { return haveFrame; }
void stopCapture() { dup = nullptr; haveFrame = false; captured = {}; }

bool pollCapture(const std::vector<RECT>& interest) {
    if (!startCapture()) return false;
    DXGI_OUTDUPL_FRAME_INFO info{};
    ComPtr<IDXGIResource> res;
    HRESULT hr = dup->AcquireNextFrame(0, &info, &res);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) return false;
    if (FAILED(hr)) {   // DXGI_ERROR_ACCESS_LOST: mode change, UAC prompt, full-screen switch
        dup = nullptr;
        return false;
    }
    bool relevant = false;
    if (info.LastPresentTime.QuadPart != 0) {   // zero means only the mouse pointer moved
        relevant = !haveFrame;
        if (!relevant) {
            // Skip the redraw when nothing changed near any glass.
            UINT size = info.TotalMetadataBufferSize, got = 0;
            static std::vector<BYTE> meta;
            meta.resize(std::max(size, 1u));
            auto test = [&](const RECT& r) {
                RECT x;
                for (auto& i : interest) if (IntersectRect(&x, &r, &i)) relevant = true;
            };
            if (size == 0 || rotation != 0) relevant = true;
            else {
                if (SUCCEEDED(dup->GetFrameMoveRects(size, (DXGI_OUTDUPL_MOVE_RECT*)meta.data(), &got)))
                    for (UINT i = 0; i < got / sizeof(DXGI_OUTDUPL_MOVE_RECT); i++)
                        test(((DXGI_OUTDUPL_MOVE_RECT*)meta.data())[i].DestinationRect);
                else relevant = true;
                if (SUCCEEDED(dup->GetFrameDirtyRects(size, (RECT*)meta.data(), &got)))
                    for (UINT i = 0; i < got / sizeof(RECT); i++) test(((RECT*)meta.data())[i]);
                else relevant = true;
            }
        }
        ComPtr<ID3D11Texture2D> frame;
        if (SUCCEEDED(res.As(&frame))) {
            D3D11_TEXTURE2D_DESC d;
            frame->GetDesc(&d);
            if (captured.w != (int)d.Width || captured.h != (int)d.Height) makeTexture(captured, d.Width, d.Height, false, false);
            if (d.Format == DXGI_FORMAT_B8G8R8A8_UNORM && captured.tex) {
                ctx->CopyResource(captured.tex.Get(), frame.Get());
                haveFrame = true;
            }
        }
    }
    dup->ReleaseFrame();
    return relevant;
}

// -------------------------------------------------------------------- scene
void drawBackdrop(int backdrop, float time) {
    beginPass(scene.rtv.Get(), scene.w, scene.h, false);
    float W = (float)scene.w, H = (float)scene.h;
    SceneCB cb{{0, 0, W, H}, {W, H, time, 0}, {0, 0, 1, 1}};
    if (backdrop == kLive && haveFrame) {
        cb.target[3] = (float)rotation;
        quad(psOpaque.Get(), captured.srv.Get(), cb);
    } else if (backdrop == kLive || backdrop == kWallpaper) {
        static ULONGLONG checked = 0;
        if (!checked || GetTickCount64() - checked > 3000) { loadWallpaper(); checked = GetTickCount64(); }
        if (wallpaper.tex) {
            float k = std::max(W / wallpaper.w, H / wallpaper.h);   // "Fill" placement
            float uw = W / (wallpaper.w * k), uh = H / (wallpaper.h * k);
            cb.uv[0] = (1 - uw) / 2; cb.uv[1] = (1 - uh) / 2; cb.uv[2] = uw; cb.uv[3] = uh;
            quad(psOpaque.Get(), wallpaper.srv.Get(), cb);
        } else {
            DWORD c = GetSysColor(COLOR_DESKTOP);
            float col[4] = {GetRValue(c) / 255.f, GetGValue(c) / 255.f, GetBValue(c) / 255.f, 1};
            ctx->ClearRenderTargetView(scene.rtv.Get(), col);
        }
    } else {
        quad(backdrop == kReel ? psReel.Get() : psDunes.Get(), nullptr, cb);
    }
    endPass();
    ctx->GenerateMips(scene.srv.Get());
}

void compositeToScene(const Surface& s, const std::vector<RECT>* clip) {
    beginPass(scene.rtv.Get(), scene.w, scene.h, true);
    SceneCB cb{{(float)s.x, (float)s.y, (float)s.w, (float)s.h}, {(float)scene.w, (float)scene.h, 0, 0}, {0, 0, 1, 1}};
    if (!clip) quad(psCopy.Get(), s.out.srv.Get(), cb);
    else for (auto& r : *clip) {
        ctx->RSSetScissorRects(1, &r);
        quad(psCopy.Get(), s.out.srv.Get(), cb);
    }
    endPass();
    ctx->GenerateMips(scene.srv.Get());
}

// ------------------------------------------------------------------- layers
void drawUi(Surface& s) {
    s.panels.clear();
    s.hits.clear();
    s.input.clear();
    s.dirty = false;
    g.building = &s;
    dc->SetTarget(s.uiTarget.Get());
    dc->SetDpi(96 * s.scale, 96 * s.scale);
    dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);   // ClearType needs an opaque target
    dc->BeginDraw();
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    ui::setOpacity(1);
    if (s.build) s.build(s);
    dc->EndDraw();
    dc->SetTarget(nullptr);
}

void drawSurface(Surface& s, float time) {
    const float clear[4] = {};
    beginPass(s.out.rtv.Get(), s.w, s.h, true);
    ctx->ClearRenderTargetView(s.out.rtv.Get(), clear);
    const Look& l = g.set.look;
    float k = s.scale;
    ctx->VSSetShader(vsGlass.Get(), nullptr, 0);
    ctx->PSSetShader(psGlass.Get(), nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, glassCB.GetAddressOf());
    ctx->PSSetConstantBuffers(0, 1, glassCB.GetAddressOf());
    ctx->PSSetShaderResources(0, 1, scene.srv.GetAddressOf());
    float age = time - g.rippleStart;
    for (auto& p : s.panels) {
        if (p.opacity <= 0.003f || p.r.w < 1 || p.r.h < 1) continue;
        GlassCB c{};
        float v[8][4] = {
            {p.r.cx() * k, p.r.cy() * k, p.r.w * k / 2, p.r.h * k / 2},
            {p.radius * k, (p.rim >= 0 ? p.rim : l.rim) * k, l.refraction, l.dispersion},
            {std::max(l.blur, p.blur) * k, l.saturation, p.magnify * l.refraction, p.opacity},
            {g.th.glass.r, g.th.glass.g, g.th.glass.b, p.tint >= 0 ? p.tint : l.tint},
            {g.mx - s.x, g.my - s.y, l.highlight, l.shadow * p.shadow},
            {(float)scene.w, (float)scene.h, k, g.th.dark ? 1.f : 0.f},
            {(float)s.x, (float)s.y, (float)s.w, (float)s.h},
            {g.rippleX - s.x, g.rippleY - s.y, age < 1.6f ? age : -1.f, 0.55f}};
        memcpy(&c, v, sizeof c);
        upload(glassCB.Get(), c);
        ctx->Draw(4, 0);
    }
    SceneCB cb{{0, 0, (float)s.w, (float)s.h}, {(float)s.w, (float)s.h, 0, 0}, {0, 0, 1, 1}};
    quad(psCopy.Get(), s.ui.srv.Get(), cb);
    endPass();
}

static void copyToBackBuffer(Surface& s, ID3D11Texture2D* src, bool vsync) {
    ComPtr<ID3D11Texture2D> back;
    if (!s.swap || FAILED(s.swap->GetBuffer(0, IID_PPV_ARGS(&back)))) return;
    D3D11_BOX box{0, 0, 0, (UINT)s.w, (UINT)s.h, 1};
    ctx->CopySubresourceRegion(back.Get(), 0, 0, 0, 0, src, 0, &box);
    back = nullptr;
    s.swap->Present(vsync ? 1 : 0, 0);
}
void present(Surface& s, bool vsync) { copyToBackBuffer(s, s.out.tex.Get(), vsync); }
void presentScene(Surface& s, bool vsync) { copyToBackBuffer(s, scene.tex.Get(), vsync); }
bool deviceLost() { return dev && dev->GetDeviceRemovedReason() != S_OK; }

bool saveScene(const wchar_t* path) {
    D3D11_TEXTURE2D_DESC d;
    scene.tex->GetDesc(&d);
    d.MipLevels = 1; d.BindFlags = 0; d.MiscFlags = 0;
    d.Usage = D3D11_USAGE_STAGING;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> t;
    if (FAILED(dev->CreateTexture2D(&d, nullptr, &t))) return false;
    ctx->CopySubresourceRegion(t.Get(), 0, 0, 0, 0, scene.tex.Get(), 0, nullptr);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ctx->Map(t.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
    BITMAPFILEHEADER fh{0x4D42, 54 + d.Width * d.Height * 4, 0, 0, 54};
    BITMAPINFOHEADER ih{40, (LONG)d.Width, -(LONG)d.Height, 1, 32};
    DWORD n;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    bool ok = f != INVALID_HANDLE_VALUE;
    if (ok) {
        WriteFile(f, &fh, 14, &n, nullptr);
        WriteFile(f, &ih, 40, &n, nullptr);
        for (UINT y = 0; y < d.Height; y++) WriteFile(f, (BYTE*)m.pData + y * m.RowPitch, d.Width * 4, &n, nullptr);
        CloseHandle(f);
    }
    ctx->Unmap(t.Get(), 0);
    return ok;
}

ComPtr<ID2D1Bitmap1> bitmap(const std::vector<BYTE>& bgra, int w, int h) {
    ComPtr<ID2D1Bitmap1> b;
    D2D1_BITMAP_PROPERTIES1 p{};
    p.pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED};
    p.dpiX = p.dpiY = 96;
    dc->CreateBitmap(D2D1_SIZE_U{(UINT)w, (UINT)h}, bgra.data(), w * 4, &p, &b);
    return b;
}
}  // namespace gfx
