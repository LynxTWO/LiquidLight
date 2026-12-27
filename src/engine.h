#pragma once
#define NOMINMAX
#include <windows.h>

#include "DropPS.h"
#include "DropVS.h"
#include "PS.h"
#include "guidedPS.h"
#include "guidedDeep.h"
#include "deep.h"
#include "ink-index.h"
#include "ink-contrast.h"
#include "paint-index.h"
#include "surface-index.h"
#include "cap-index.h"
#include "cap-motion.h"
#include "FlakeVS.h"
#include "FlakePS.h"
#include <cmath>
#include "VS.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
using namespace std;
struct Look {
    const wchar_t *name;
    const wchar_t *time;
    int family;
    float zoom, angle, detail, rate, duration;
    int colors[6];
    float reference = 0;
    float response[4] = {1, 1, 1, 1};
};
constexpr Look looks[] = {
#include "presets.h"
};
constexpr int countLooks = int(size(looks));
const wchar_t *families[] = {L"Paint bloom",  L"Oil rings", L"Radial burst", L"Petri dish",
                             L"Mineral dust", L"Marbling",  L"Strata",       L"Combed paint",
                             L"Feather",      L"Oil drops", L"Vapor",        L"Filaments",
                             L"Embers",       L"Immersion", L"Two dyes",     L"Ink jet"};
struct Config {
    int look = 0, mode = 1, seconds = 0, white = 160, hdr = 1, cap = 0;
    struct Adjust {
        int speed = 100, zoom = 100, detail = 100, saturation = 100, angle = 0;
    };
    Adjust edit[countLooks];
};
struct V {
    float x, y, z, w;
};
struct Constants {
    V view, lens, mode, highlights, medium, current, material, tiles, tilesCenter, slip, advection;
    V waveInfo, waves[8], wake, filtering;
};
// The broad currents in Lagoon coral progress much more slowly than the
// turbulence within the pigment. Use source seconds and a bounded excursion.
V sheetClock(int id, float t) {
    if (id == 2) {
        // The bloom opens quickly and then slows as the pigment spreads.
        // Its measured current already includes the small camera drift.
        const float sec = t / looks[id].rate;
        const float time = .72f * sec / sqrtf(1 + sec * sec / 256);
        const float start = copysignf(1.32f * (1 - expf(-abs(sec))), sec);
        const float wash = 1.12f * sec / sqrtf(1 + .007f * sec * sec);
        const float late = clamp((sec - 5.5f) / 9.f, 0.f, 1.f);
        return {time + start, .108f * wash, late * late * (3 - 2 * late), sec};
    }
    if (id == 49) {
        const float sec=t/looks[id].rate;
        // Integrate the current, so every pass sees the same position
        // through acceleration, a change of refresh rate or a long frame.
        const float x=.363f*sec+copysignf(3.91f*(1-expf(-.10f*abs(sec))),sec)
                    +.096f*sinf(.659f*sec)+.061f*(cosf(.659f*sec)-1)
                    +.016f*(1-cosf(1.064f*sec));
        const float y=.0383f*sec+copysignf(.128f*(1-expf(-.694f*abs(sec))),sec)
                    -.118f*sinf(.226f*sec)+.061f*(cosf(.226f*sec)-1)
                    -.013f*sinf(.726f*sec)+.028f*(cosf(.726f*sec)-1);
        return {remainderf(x,16.f/9.f),sec,remainderf(-.87f*y,1.f),remainderf(-.21f*sec,16.f/9.f)};
    }
    if (id == 36) {
        // Displacement of suspended red paint, including the faster current
        // under the cream. Blend back into the circulation after the shot.
        float sec=t/looks[id].rate;
        float slow = sec < 3.25f ? max(-1.6f,sec) : 3.25f+.65f*(1-expf((3.25f-sec)/.65f));
        const float a=max(0.f,sec-2.95f);
        float quick=a-.154f*(1-expf(-6.5f*a));
        if(quick>2.14f)quick=2.14f+.56f*(1-expf((2.14f-quick)/.56f));
        float u=clamp((sec-5.5f)/8.7f,0.f,1.f);
        float w=u*u*(3-2*u);
        slow+=(1.83f+1.31f*sinf(.396f*sec)-slow)*w;
        quick*=1-w;
        return {slow/5,quick/4,slow,quick};
    }
    if (id == 38) {
        const float u = sinf(t * .171f / looks[id].rate);
        return {(199.f+22*u)/432, (266.f-162*u)/432, (132.f+14*u)/432, (151.f+13*u)/432};
    }
    if (id != 34)
        return {};
    const float sec = t / looks[id].rate;
    const float travel = 11 * sinf(sec * .082f) + (.098f / .051f) * sinf(sec * .051f);
    const float trail = sec / sqrtf(1.f + sec * sec * .1225f);
    return {travel, sec, trail, looks[id].rate};
}
// The same bounded transform carries color, bead centers, capillary waves
// and pearl positions. Evaluate it once, including for tile visibility.
V paintCamera(int id, float t) {
    if(id==49 || id==2)return {};
    const auto &v = currents[paintIndex[id]];
    const float seconds = t / looks[id].rate;
    if (id == 34) {
        // The upward pan accelerates after the first two seconds and
        // gradually rotates. No abrupt return to the starting composition.
        const float u = sinf(seconds * .082f) / .082f;
        const float phase = u * u / (u * u + 8);
        return {u * (-.0016f + .00235f * phase), u * (-.0078f - .01075f * phase),
                u * (-.0013f - .01365f * phase), u * (.0024f + .0105f * phase)};
    }
    if (id == 40) {
        const float u = sinf(seconds * .20f) / .20f;
        return {.00052f * u, -.029f * u, .0048f * u, -.0114f * u};
    }
    if (id == 36) {
        const float u = sinf(seconds * .31f) / .31f;
        return {-.00096f * u, .0023f * u, .009f * u, .0062f * u};
    }
    if (looks[id].family == 9) {
        // Median translation and rotation of intact cap rims in 720-line
        // image coordinates. Follow the longer pan across the whole shot.
        V initial{};
        switch (id+1) {
        case 22: initial = {-41.1f,-1.8f,7.7f,8.4f}; break;
        case 31: initial = {-1.65f,-16.5f,7.1f,-.95f}; break;
        case 32: initial = {-15.5f,-24.9f,-1.6f,-1.55f}; break;
        case 33: initial = {.14f,-35.9f,-3.42f,-3.25f}; break;
        case 34: initial = {-2.5f,-14.2f,2.35f,.72f}; break;
        case 36: initial = {-12.8f,-13.8f,-8.9f,-3.3f}; break;
        case 38: initial = {6.61f,-28.9f,.3f,6.28f}; break;
        case 39: initial = {6.7f,-22.31f,-9.7f,-6.8f}; break;
        case 40: initial = {-4.55f,-30.6f,-18.2f,-3.7f}; break;
        case 42: initial = {8.71f,16.73f,-1.f,2.f}; break;
        case 43: initial = {2.39f,-21.31f,4.1f,1.04f}; break;
        }
        const float period = capTravel[paintIndex[id]][0];
        const float u = period * sinf(seconds / period) / 720;
        return {initial.x*u,initial.y*u,initial.z*u,initial.w*u};
    }
    const float curl = .64f * (1 - cosf(t * .31f)) / .31f;
    return {v[0] * sinf(t * .285f) / .285f - v[1] * curl, v[1] * sinf(t * .236f) / .236f + v[0] * curl,
            v[2] * sinf(t * .21f) / .21f, v[3] * sinf(t * .294f) / .294f};
}
void check(HRESULT hr) {
    if (FAILED(hr)) {
        char msg[80];
        sprintf_s(msg, "Direct3D error 0x%08lx", hr);
        throw runtime_error(msg);
    }
}
double now() {
    return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();
}

#include "materials.h"
#include "fluid.h"
#include "flake_edges.h"
#include "composition.h"
#include "contact.h"
struct GPU {
    FlakeEdges edge;
    CapContacts contacts;
    static constexpr UINT maxDrops = []() {
        UINT count = 0;
        for (auto &range : dropRange)
            count = max(count, range[1]);
        return count;
    }();
    Fluid fluid;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIFactory2> factory;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<ID3D11VertexShader> vs, vsD;
    ComPtr<ID3D11PixelShader> ps, psD, deep, guidedPS, guidedDeep;
    ComPtr<ID3D11Buffer> constants, drops;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11ShaderResourceView> noise, volume;
    MaterialBank materials;
    ComPtr<ID3D11ShaderResourceView> flowMap, grainMap;
    void buildMaps() {
        static_assert(size(sliceForLook) == countLooks);
        static_assert(size(paintIndex) == countLooks);
        // Keep the compact motion fields resident. Transport has separate
        // initial and sustained coefficient slices for each volume.
        for (int map = 0; map < 2; ++map) {
            UINT count = map ? paintLayers : 2 * layers;
            UINT w = map ? 384 : 256, h = w * 9 / 16;
            auto mod = GetModuleHandleW(nullptr);
            auto res = FindResourceW(mod, MAKEINTRESOURCEW(map ? 106 : 103), RT_RCDATA);
            if (!res || SizeofResource(mod, res) != 4 * w * h * count)
                throw runtime_error("Invalid transport field");
            auto ptr = static_cast<const BYTE *>(LockResource(LoadResource(mod, res)));
            if (!ptr)
                throw runtime_error("Transport field unavailable");
            if (map)
                contacts.initialize(ptr);
            D3D11_TEXTURE2D_DESC desc = {w, h, 1, count, DXGI_FORMAT_R8G8B8A8_UNORM,
                {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
            vector<D3D11_SUBRESOURCE_DATA> sub(count);
            for (UINT j = 0; j < count; ++j)
                sub[j] = {ptr + j * 4 * w * h, 4 * w, 0};
            ComPtr<ID3D11Texture2D> tex;
            check(dev->CreateTexture2D(&desc, sub.data(), &tex));
            auto &view = map ? grainMap : flowMap;
            check(dev->CreateShaderResourceView(tex.Get(), nullptr, &view));
            ctx->PSSetShaderResources(map ? 7 : 4, 1, view.GetAddressOf());
        }
    }
    // Build a periodic 3D density field and its spatial derivatives for volume lighting.
    void buildVolume() {
        constexpr int n = 96;
        vector<float> field(n * n * n, 0);
        mt19937 rng(21427);
        uniform_real_distribution<float> uniform(-1, 1);
        float weight = .56f;
        for (int size : {6, 12, 24, 48}) {
            vector<float> lattice(size * size * size);
            for (auto &v : lattice)
                v = uniform(rng);
            int stride = n / size;
            float t[96];
            for (int i = 0; i < n; i++) {
                float s = float(i % stride) / stride;
                t[i] = s * s * (3 - 2 * s);
            }
            for (int z = 0; z < n; z++)
                for (int y = 0; y < n; y++) {
                    int z0 = z / stride, z1 = (z0 + 1) % size, y0 = y / stride, y1 = (y0 + 1) % size;
                    auto col = [&](int x) {
                        auto line = [&](int zz) {
                            return lattice[(zz * size + y0) * size + x] * (1 - t[y]) +
                                   lattice[(zz * size + y1) * size + x] * t[y];
                        };
                        return line(z0) * (1 - t[z]) + line(z1) * t[z];
                    };
                    for (int a = 0; a < size; a++) {
                        float q = col(a), r = col((a + 1) % size);
                        for (int i = 0; i < stride; i++) {
                            int x = a * stride + i;
                            field[(z * n + y) * n + x] += weight * (q + (r - q) * t[x]);
                        }
                    }
                }
            weight *= .52f;
        }
        vector<UINT> vol(n * n * n);
        auto enc = [](float v) { return UINT(clamp(v * 127.f + 128.f, 0.f, 255.f)); };
        for (int z = 0; z < n; z++)
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    auto val = [&](int i, int j, int k) {
                        return field[(((z + k + n) % n) * n + (y + j + n) % n) * n + (x + i + n) % n];
                    };
                    UINT dx = enc(4 * (val(-1, 0, 0) - val(1, 0, 0))),
                         dy = enc(4 * (val(0, -1, 0) - val(0, 1, 0))),
                         dz = enc(4 * (val(0, 0, -1) - val(0, 0, 1)));
                    vol[(z * n + y) * n + x] =
                        dx | (dy << 8) | (dz << 16) | (enc(val(0, 0, 0) * 1.26f) << 24);
                }
        D3D11_TEXTURE3D_DESC d = {
            n, n, n, 1, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE,
            0, 0};
        D3D11_SUBRESOURCE_DATA sub = {vol.data(), 4 * n, 4 * n * n};
        ComPtr<ID3D11Texture3D> tex;
        check(dev->CreateTexture3D(&d, &sub, &tex));
        check(dev->CreateShaderResourceView(tex.Get(), nullptr, &volume));
        ctx->PSSetShaderResources(1, 1, volume.GetAddressOf());
    }
    ComPtr<ID3D11SamplerState> samp;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11VertexShader> flakeVS;
    ComPtr<ID3D11PixelShader> flakePS;
    ComPtr<ID3D11ShaderResourceView> flakeList, beadList;
    ComPtr<ID3D11BlendState> reflect;
    void buildFlakes() {
        static_assert(size(surfaceRanges) == paintLayers);
        check(dev->CreateVertexShader(codeFlakeVS, sizeof(codeFlakeVS), nullptr, &flakeVS));
        check(dev->CreatePixelShader(codeFlakePS, sizeof(codeFlakePS), nullptr, &flakePS));
        auto mod = GetModuleHandle(nullptr);
        auto res = FindResourceW(mod, MAKEINTRESOURCE(107), RT_RCDATA);
        D3D11_BUFFER_DESC d = {};
        d.StructureByteStride = 16;
        d.ByteWidth = surfaceCount * d.StructureByteStride;
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        if (!res || SizeofResource(mod, res) != d.ByteWidth)
            throw runtime_error("Invalid surface particle field");
        D3D11_SUBRESOURCE_DATA seeds = {LockResource(LoadResource(mod, res)), 0, 0};
        if (!seeds.pSysMem)
            throw runtime_error("Missing surface particle field");
        ComPtr<ID3D11Buffer> buffer;
        check(dev->CreateBuffer(&d, &seeds, &buffer));
        D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
        desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.Buffer.NumElements = surfaceCount;
        check(dev->CreateShaderResourceView(buffer.Get(), &desc, &flakeList));
        desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        desc.Buffer.NumElements = maxDrops * 4;
        check(dev->CreateShaderResourceView(drops.Get(), &desc, &beadList));
        edge.build(dev.Get(), ctx.Get(), seeds.pSysMem);
        ctx->VSSetShaderResources(9, 1, flakeList.GetAddressOf());
        ctx->VSSetShaderResources(10, 1, beadList.GetAddressOf());
        D3D11_BLEND_DESC bd = {};
        bd.RenderTarget[0] = {TRUE,
                              D3D11_BLEND_ONE,
                              D3D11_BLEND_INV_SRC_ALPHA,
                              D3D11_BLEND_OP_ADD,
                              D3D11_BLEND_ZERO,
                              D3D11_BLEND_ONE,
                              D3D11_BLEND_OP_ADD,
                              D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                  D3D11_COLOR_WRITE_ENABLE_BLUE};
        check(dev->CreateBlendState(&bd, &reflect));
    }
    GPU() {
        D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
        check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &level, 1,
                                D3D11_SDK_VERSION, &dev, nullptr, &ctx));
        ComPtr<IDXGIDevice> dx;
        check(dev.As(&dx));
        check(dx->GetAdapter(&adapter));
        check(adapter->GetParent(IID_PPV_ARGS(&factory)));
        check(dev->CreateVertexShader(codeVS, sizeof(codeVS), nullptr, &vs));
        check(dev->CreateVertexShader(codeDropVS, sizeof(codeDropVS), nullptr, &vsD));
        check(dev->CreatePixelShader(codePS, sizeof(codePS), nullptr, &ps));
        check(dev->CreatePixelShader(codeDeep, sizeof(codeDeep), nullptr, &deep));
        check(dev->CreatePixelShader(codeGuidedPS, sizeof(codeGuidedPS), nullptr, &guidedPS));
        check(dev->CreatePixelShader(codeGuidedDeep, sizeof(codeGuidedDeep), nullptr, &guidedDeep));
        check(dev->CreatePixelShader(codeDropPS, sizeof(codeDropPS), nullptr, &psD));
        const D3D11_INPUT_ELEMENT_DESC el[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"COLOR", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
        check(dev->CreateInputLayout(el, UINT(size(el)), codeDropVS, sizeof(codeDropVS), &layout));
        D3D11_BUFFER_DESC b = {};
        b.ByteWidth = sizeof(Constants);
        b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        check(dev->CreateBuffer(&b, nullptr, &constants));
        // One discard per oil layer keeps the instance and flake views in sync.
        // Discard renames the backing store across draws during a dissolve.
        static_assert(size(spheres) == size(capLayers));
        b.ByteWidth = maxDrops * sizeof(spheres[0]);
        b.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_SHADER_RESOURCE;
        b.Usage = D3D11_USAGE_DYNAMIC;
        b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        check(dev->CreateBuffer(&b, nullptr, &drops));
        mt19937 rnd(241979);
        vector<UINT> data(512 * 512);
        for (auto &n : data)
            n = rnd();
        D3D11_TEXTURE2D_DESC td = {512,
                                   512,
                                   1,
                                   1,
                                   DXGI_FORMAT_R8G8B8A8_UNORM,
                                   {1, 0},
                                   D3D11_USAGE_IMMUTABLE,
                                   D3D11_BIND_SHADER_RESOURCE,
                                   0,
                                   0};
        D3D11_SUBRESOURCE_DATA sub = {data.data(), 512 * 4, 0};
        ComPtr<ID3D11Texture2D> tex;
        check(dev->CreateTexture2D(&td, &sub, &tex));
        check(dev->CreateShaderResourceView(tex.Get(), nullptr, &noise));
        D3D11_SAMPLER_DESC sd = {};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        sd.MaxLOD = FLT_MAX;
        sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
        check(dev->CreateSamplerState(&sd, &samp));
        D3D11_BLEND_DESC bd = {};
        bd.RenderTarget[0] = {TRUE,
                              D3D11_BLEND_SRC_ALPHA,
                              D3D11_BLEND_INV_SRC_ALPHA,
                              D3D11_BLEND_OP_ADD,
                              D3D11_BLEND_ONE,
                              D3D11_BLEND_ZERO,
                              D3D11_BLEND_OP_ADD,
                              15};
        check(dev->CreateBlendState(&bd, &blend));
        D3D11_RASTERIZER_DESC rd = {};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        check(dev->CreateRasterizerState(&rd, &raster));
        buildVolume();
        buildMaps();
        buildFlakes();
        fluid.init(dev.Get(), ctx.Get(), constants.Get(), samp.Get(), volume.Get(), flowMap.Get());
        ctx->VSSetShaderResources(7, 1, grainMap.GetAddressOf());
        ctx->VSSetSamplers(0, 1, samp.GetAddressOf());
        ctx->RSSetState(raster.Get());
        ctx->VSSetConstantBuffers(0, 1, constants.GetAddressOf());
        ctx->PSSetConstantBuffers(0, 1, constants.GetAddressOf());
        ctx->PSSetShaderResources(0, 1, noise.GetAddressOf());
        ctx->PSSetSamplers(0, 1, samp.GetAddressOf());
    }
    DXGI_OUTPUT_DESC1 display(HMONITOR mon) {
        for (UINT i = 0;; i++) {
            ComPtr<IDXGIOutput> out;
            if (FAILED(adapter->EnumOutputs(i, &out)))
                break;
            ComPtr<IDXGIOutput6> out6;
            DXGI_OUTPUT_DESC1 desc{};
            if (SUCCEEDED(out.As(&out6)) && SUCCEEDED(out6->GetDesc1(&desc)) && desc.Monitor == mon)
                return desc;
        }
        return {};
    }
    // Project the viewport back into the paint plane. A short margin includes
    // particles whose centers can drift in from just outside the image.
    UINT surfaceTiles(Constants &c, UINT &maximum) {
        const bool channel = c.medium.y == 35;
        auto v = channel ? V{} : c.current;
        if (c.medium.y == 32) {v.x*=.057f; v.y*=.354f;}
        const float dx = v.x + c.waveInfo.z, dy = v.y + c.waveInfo.w, z = v.z;
        const float scale = expf(-v.w);
        const float cx = (-cosf(z) * dx - sinf(z) * dy) * scale;
        const float cy = (sinf(z) * dx - cosf(z) * dy) * scale;
        const float a = abs(cosf(c.lens.y + z)), b = abs(sinf(c.lens.y + z));
        const float width = c.view.x, height = c.view.y;
        const float frame = c.lens.x * (1 + .26f * clamp(width / height - 1.77778f, 0.f, 2.8f));
        const float unit = .5f * scale / (min(width, height) * frame);
        const float margin = c.lens.w == 12 ? .268f : c.lens.w == 9 ? .352f : .226f;
        // The channel has a long vertical run. Its forward shear is bounded
        // by 0.54 in X and 0.87 in Y, before local slip and tile variation.
        const float mx = channel ? .712f : margin, my = channel ? 1.042f : margin;
        const float rx = unit * (a * width + b * height) + mx;
        const float ry = unit * (b * width + a * height) + my;
        const float x = floorf(.5f + .5625f * (cx - rx)), y = floorf(.5f + cy - ry);
        const float nx = 1 + floorf(.5f + .5625f * (cx + rx)) - x;
        const float ny = 1 + floorf(.5f + cy + ry) - y;
        // Bound the entire camera path, independent of time. A tile entering
        // the viewport must not reduce the number of seeds in all other tiles.
        const float radius = hypotf(width, height);
        const auto &rate = currents[int(c.medium.z)];
        int look = int(c.medium.y);
        const float angleBound = look == 35   ? 0
                                 : look == 41 ? .024f
                                 : look == 37 ? .030f
                                 : c.lens.w==9 ? .154f : abs(rate[2]) / .21f;
        const float zoomBound = look == 35   ? 0
                                : look == 41 ? .057f
                                : look == 37 ? .021f
                                : c.lens.w==9 ? .165f : abs(rate[3]) / .294f;
        const float delta = radius * angleBound;
        const float unitMax = expf(zoomBound) / (min(width, height) * frame);
        const float co = abs(cosf(c.lens.y)), si = abs(sinf(c.lens.y));
        const float fullW = unitMax * min(radius, co * width + si * height + delta) + 2 * mx;
        const float fullH = unitMax * min(radius, si * width + co * height + delta) + 2 * my;
        maximum = UINT(1 + ceilf(.5625f * fullW)) * UINT(1 + ceilf(fullH));
        c.tilesCenter = {cx, cy, rx, ry};
        c.tiles.x = x;
        c.tiles.y = y;
        c.tiles.z = nx;
        return UINT(nx * ny);
    }
    void drawFlakes(Constants &c, UINT first, UINT count, int layer) {
        if (!count)
            return;
        UINT maximum = 1;
        UINT copies = layer == 0 ? surfaceTiles(c, maximum) : 1;
        // Bound geometry load at extreme scale and aspect ratios.
        count = min(count, max(1u, 920000u / maximum));
        c.material.y = float(first);
        c.material.z = float(count);
        c.material.w = float(layer);
        if (!layer && c.lens.w == 9) {
            c.slip = contacts.drift[int(c.medium.z)];
            if (c.medium.y == 35) {
                const auto &a = currents[int(c.medium.z)];
                c.slip = {a[0], a[1], a[2], a[3]};
            }
        }
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->VSSetShader(flakeVS.Get(), nullptr, 0);
        ctx->PSSetShader(flakePS.Get(), nullptr, 0);
        ctx->OMSetBlendState(reflect.Get(), nullptr, ~0u);
        auto submit = [&](const Constants &tile, UINT instances) {
            ctx->UpdateSubresource(constants.Get(), 0, nullptr, &tile, 0, 0);
            ctx->DrawInstanced(4, instances, 0, 0);
        };
        // A sparse, zoomed-out pattern can draw a prefix of each tile.
        // Such a prefix must always use the original order and count.
        // The fast horizontal stream wraps. Any seed can visit an edge tile.
        if (copies > 1 && copies <= 12 && c.lens.w != 12 && count >= FlakeEdges::threshold &&
            count == surfaceRanges[int(c.medium.z)][1] && edge.indices)
            edge.submit(c, copies, submit);
        else
            submit(c, count * copies);
    }
    void positionDrops(Constants &c, bool posed=false) {
        int sheet = int(c.medium.z);
        const auto &range = dropRange[sheet];
        if (!posed)
            contacts.pose(c);
        contacts.resolve(sheet);
        D3D11_MAPPED_SUBRESOURCE dst{};
        check(ctx->Map(drops.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &dst));
        memcpy(dst.pData, contacts.records.data() + range[0], range[1] * sizeof(spheres[0]));
        ctx->Unmap(drops.Get(), 0);
        // The main paint pass has finished. The flake pass now needs the
        // first global bead index to look up its parent in this layer.
        c.medium.x = float(range[0]);
    }
    void render(ID3D11RenderTargetView *target, int width, int height, int id, double seconds,
                const Config &cfg, bool hdr = false, float weight = 1, float peakNits = 1000.f) {
        const auto &l = looks[id];
        const auto &adj = cfg.edit[id];
        float w = float(width), h = float(height);
        D3D11_VIEWPORT vp = {0, 0, w, h, 0, 1};
        ctx->RSSetViewports(1, &vp);
        ctx->OMSetRenderTargets(1, &target, nullptr);
        Constants c{};
        c.view = {w, h, float((seconds - (sliceForLook[id] < 0 ? 1.8 : 0.)) * l.rate * adj.speed * .01),
                  float(id) * 3.413f + 4.17f};
        c.lens = {l.zoom * adj.zoom * .01f, l.angle + adj.angle * .017453293f,
                  l.detail * adj.detail * .01f, float(l.family)};
        c.mode = {hdr ? cfg.white / 80.f : 0.f, weight, adj.saturation * .01f, 0};
        // scRGB 1.0 represents 80 nits. A small margin covers rounding
        // while blending into the half-float output.
        float peak = .997f * peakNits / 80.f;
        c.highlights = {peak, 1.f / peak, .78f * peak, .22f * peak};
        const int sheet = paintIndex[id];
        c.medium = {float(sliceForLook[id]), float(id + 1), float(sheet),
                    float(seconds * adj.speed * .01)};
        if (sheet >= 0) {
            auto a = currents[sheet];
            c.current = paintCamera(id, c.view.z);
            c.advection = sheetClock(id, c.view.z);
            c.waveInfo.y = capSlices[id] ? float(capSlices[id] - 1) : 0.f;
            c.material.x = a[4];
        }
        if (sliceForLook[id] >= 0) {
            c.current = {l.rate, l.reference, float(layers), 0};
            // Use the simulation age even on a fade-in, a preview or a
            // newly selected preset that starts at a nonzero clock time.
            if (id == 45)
                for (const auto &slot : fluid.slots)
                    if (slot.id == id && seconds >= slot.last)
                        c.current.w = float((seconds - slot.start) * adj.speed * .01);
            const auto &r = l.response;
            c.material = {r[0], r[1], r[2], r[3]};
        }
        composeWide(c);
        materials.bind(dev.Get(), ctx.Get(), id);
        // Choose the footprint in material coordinates. Keep near-native
        // detail on ultrawide and 4K panels, filter distant strands in previews.
        const bool ink = sliceForLook[id] >= 0;
        float zoom = c.lens.x;
        if (!ink)
            zoom *= (1.f + .26f * clamp(w / h - 1.77778f, 0.f, 2.8f)) * expf(c.current.w);
        float lod = log2f(2160.f / (min(w, h) * max(.01f, zoom))) - .43f;
        c.filtering = {max(0.f, lod), max(0.f, lod - (ink ? 1.907f : 1.f)), 0.f, 0.f};
        if (ink) {
            const auto &contrast = opticalContrast[sliceForLook[id]];
            c.filtering.z = contrast[0];
            c.filtering.w = contrast[1];
        }
        // A draining cap displaces the liquid before either pass is drawn.
        if (l.family == 9)
            contacts.pose(c);
        ctx->UpdateSubresource(constants.Get(), 0, nullptr, &c, 0, 0);
        if (sliceForLook[id] >= 0)
            fluid.march(ctx.Get(), id, seconds, l.rate * adj.speed * .01f, cfg.cap == 2);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(), nullptr, 0);
        const bool guided = id == 2 || id == 45 || id == 49;
        auto standard = guided ? guidedPS.Get() : ps.Get();
        auto quality = guided ? guidedDeep.Get() : deep.Get();
        ctx->PSSetShader(cfg.cap == 2 ? quality : standard, nullptr, 0);
        ctx->OMSetBlendState(weight < 1 ? blend.Get() : nullptr, nullptr, ~0u);
        ctx->Draw(3, 0);
        if (sheet < 0 || sliceForLook[id] >= 0)
            return;
        auto &seeds = surfaceRanges[sheet];
        c.tiles.w = cfg.cap == 2 ? 1.f : 0.f;
        auto drawDrops = [&](int pass) {
            c.mode.w = float(pass);
            ctx->UpdateSubresource(constants.Get(), 0, nullptr, &c, 0, 0);
            const auto &range = dropRange[sheet];
            UINT stride = sizeof(spheres[0]), offset = 0;
            ctx->IASetInputLayout(layout.Get());
            ctx->IASetVertexBuffers(0, 1, drops.GetAddressOf(), &stride, &offset);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            ctx->VSSetShader(vsD.Get(), nullptr, 0);
            ctx->PSSetShader(psD.Get(), nullptr, 0);
            ctx->OMSetBlendState(blend.Get(), nullptr, ~0u);
            ctx->DrawInstanced(4, range[1], 0, 0);
        };
        if (l.family == 9) {
            positionDrops(c, true);
            drawDrops(0);
        }
        drawFlakes(c, seeds[0], seeds[1], 0);
        if (l.family == 9) {
            // The same flake moves from the cap to the surface under other beads.
            drawFlakes(c, seeds[0] + seeds[1], seeds[2], 1);
            drawDrops(1);
            drawDrops(2);
            drawFlakes(c, seeds[0] + seeds[1], seeds[2], 2);
        }
    }
};
struct Target {
    GPU &gpu;
    HWND wnd;
    int w = 0, h = 0;
    bool hdr = false;
    float peakNits = 1000.f;
    ComPtr<IDXGISwapChain1> chain;
    ComPtr<ID3D11Texture2D> surface, readback;
    ComPtr<ID3D11RenderTargetView> rt;
    Target(GPU &g, HWND win, int width, int height, bool useHDR = false)
        : gpu(g), wnd(win), w(width), h(height) {
        if (win) {
            auto desc = g.display(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST));
            if (isfinite(desc.MaxLuminance) && desc.MaxLuminance > 0)
                peakNits = clamp(desc.MaxLuminance, 80.f, 10000.f);
            hdr = useHDR && desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
            DXGI_SWAP_CHAIN_DESC1 d = {};
            d.Width = w;
            d.Height = h;
            d.BufferCount = 2;
            d.SampleDesc.Count = 1;
            d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            d.Format = hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_B8G8R8A8_UNORM;
            check(g.factory->CreateSwapChainForHwnd(g.dev.Get(), win, &d, nullptr, nullptr, &chain));
            g.factory->MakeWindowAssociation(win, DXGI_MWA_NO_ALT_ENTER);
            if (hdr) {
                ComPtr<IDXGISwapChain3> c;
                check(chain.As(&c));
                check(c->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709));
            }
            check(chain->GetBuffer(0, IID_PPV_ARGS(&surface)));
        } else {
            D3D11_TEXTURE2D_DESC td = {UINT(w),
                                       UINT(h),
                                       1,
                                       1,
                                       DXGI_FORMAT_B8G8R8A8_UNORM,
                                       {1, 0},
                                       D3D11_USAGE_DEFAULT,
                                       D3D11_BIND_RENDER_TARGET,
                                       0,
                                       0};
            check(g.dev->CreateTexture2D(&td, nullptr, &surface));
        }
        check(g.dev->CreateRenderTargetView(surface.Get(), nullptr, &rt));
    }
    void draw(int id, double t, const Config &cfg, float weight = 1) {
        gpu.render(rt.Get(), w, h, id, t, cfg, hdr, weight, peakNits);
    }
    void save(FILE *file) {
        if (!readback) {
            D3D11_TEXTURE2D_DESC td;
            surface->GetDesc(&td);
            td.BindFlags = 0;
            td.Usage = D3D11_USAGE_STAGING;
            td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            check(gpu.dev->CreateTexture2D(&td, nullptr, &readback));
        }
        gpu.ctx->CopyResource(readback.Get(), surface.Get());
        D3D11_MAPPED_SUBRESOURCE map;
        check(gpu.ctx->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &map));
        for (int y = 0; y < h; y++)
            fwrite((char *)map.pData + size_t(y) * map.RowPitch, 4, w, file);
        gpu.ctx->Unmap(readback.Get(), 0);
    }
};
