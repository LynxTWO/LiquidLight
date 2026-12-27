#pragma once

#include "MomentumCS.h"
#include "curlMomentum.h"
#include "DivergenceCS.h"
#include "JacobiCS.h"
#include "ProjectCS.h"
#include "TransportCS.h"
#include "curlTransport.h"
#include "LightingCS.h"
#include "RayCS.h"

// Two independent volume states support a preset change. Each takes a step
// into the spare grids and rotates ownership. The lighting and ray results
// can be reused after the previous plume's draw has been queued.
struct Fluid {
    static constexpr UINT nx = 224, ny = 128, nz = 56;
    static constexpr UINT wx = 96, wy = 56, wz = 28;
    static_assert(wx % 8 == 0 && wy % 4 == 0 && wz % 4 == 0);
    static_assert(nx % 8 == 0 && ny % 4 == 0 && nz % 4 == 0);
    struct Grid {
        ComPtr<ID3D11ShaderResourceView> input;
        ComPtr<ID3D11UnorderedAccessView> output;
        void plane(ID3D11Device *dev, UINT scale) {
            D3D11_TEXTURE2D_DESC d = {nx * scale,
                                      ny * scale,
                                      1,
                                      1,
                                      DXGI_FORMAT_R16G16B16A16_FLOAT,
                                      {1, 0},
                                      D3D11_USAGE_DEFAULT,
                                      D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS,
                                      0,
                                      0};
            ComPtr<ID3D11Texture2D> tex;
            check(dev->CreateTexture2D(&d, nullptr, &tex));
            check(dev->CreateShaderResourceView(tex.Get(), nullptr, &input));
            check(dev->CreateUnorderedAccessView(tex.Get(), nullptr, &output));
        }
        void create(ID3D11Device *dev, UINT x = nx, UINT y = ny, UINT z = nz) {
            D3D11_TEXTURE3D_DESC d = {x,
                                      y,
                                      z,
                                      1,
                                      DXGI_FORMAT_R16G16B16A16_FLOAT,
                                      D3D11_USAGE_DEFAULT,
                                      D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS,
                                      0,
                                      0};
            ComPtr<ID3D11Texture3D> tex;
            check(dev->CreateTexture3D(&d, nullptr, &tex));
            check(dev->CreateShaderResourceView(tex.Get(), nullptr, &input));
            check(dev->CreateUnorderedAccessView(tex.Get(), nullptr, &output));
        }
    };
    struct Volume {
        Grid grid, wind, dye;
        int id = -1;
        double last = 0, start = 0;
        unsigned long long touched = 0;
    };
    Volume slots[2];
    Grid radiance[2], material[2];
    ComPtr<ID3D11ComputeShader> rays;
    Grid spare, spareDye, light, windScratch, pressure[2];
    unsigned long long serial = 0;
    ComPtr<ID3D11ComputeShader> transport, lighting, momentum, divergence, jacobi, project;
    ComPtr<ID3D11ComputeShader> curlTransport, curlMomentum;
    ComPtr<ID3D11Buffer> step;
    struct Params {
        V advance;
        V windStep;
        V spacing;
    };
    void init(ID3D11Device *dev, ID3D11DeviceContext *ctx, ID3D11Buffer *constants,
              ID3D11SamplerState *sampler, ID3D11ShaderResourceView *cloud,
              ID3D11ShaderResourceView *flow) {
        check(dev->CreateComputeShader(codeRayCS, sizeof(codeRayCS), nullptr, &rays));
        for (int j = 0; j < 2; j++) {
            radiance[j].plane(dev, 2u << j);
            material[j].plane(dev, 2u << j);
        }
        check(dev->CreateComputeShader(codeCurlTransport, sizeof(codeCurlTransport), nullptr, &curlTransport));
        check(dev->CreateComputeShader(codeTransportCS, sizeof(codeTransportCS), nullptr, &transport));
        check(dev->CreateComputeShader(codeLightingCS, sizeof(codeLightingCS), nullptr, &lighting));
        check(dev->CreateComputeShader(codeCurlMomentum, sizeof(codeCurlMomentum), nullptr, &curlMomentum));
        check(dev->CreateComputeShader(codeMomentumCS, sizeof(codeMomentumCS), nullptr, &momentum));
        check(
            dev->CreateComputeShader(codeDivergenceCS, sizeof(codeDivergenceCS), nullptr, &divergence));
        check(dev->CreateComputeShader(codeJacobiCS, sizeof(codeJacobiCS), nullptr, &jacobi));
        check(dev->CreateComputeShader(codeProjectCS, sizeof(codeProjectCS), nullptr, &project));
        D3D11_BUFFER_DESC d = {};
        d.ByteWidth = sizeof(Params);
        d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        check(dev->CreateBuffer(&d, nullptr, &step));
        for (auto &v : slots) {
            v.grid.create(dev);
            v.dye.create(dev);
            v.wind.create(dev, wx, wy, wz);
        }
        windScratch.create(dev, wx, wy, wz);
        for (auto &p : pressure)
            p.create(dev, wx, wy, wz);
        spare.create(dev);
        spareDye.create(dev);
        light.create(dev);
        ID3D11Buffer *inputs[] = {constants, step.Get()};
        ctx->CSSetConstantBuffers(0, 2, inputs);
        ctx->CSSetSamplers(0, 1, &sampler);
        ctx->CSSetShaderResources(1, 1, &cloud);
        ctx->CSSetShaderResources(4, 1, &flow);
    }
    void march(ID3D11DeviceContext *ctx, int id, double seconds, float speed, bool deep) {
        // Keep both participants resident during a transition. Recycle the
        // least recently drawn slot when the next preset enters the view.
        int index = slots[0].touched <= slots[1].touched ? 0 : 1;
        for (int j = 0; j < 2; j++)
            if (slots[j].id == id)
                index = j;
        auto &v = slots[index];
        bool initialize = v.id != id || seconds < v.last;
        double elapsed = initialize ? 0. : min(.5, seconds - v.last);
        if (initialize)
            v.start = seconds;
        v.id = id;
        v.last = seconds;
        v.touched = ++serial;
        ID3D11ShaderResourceView *noSRV[2] = {};
        ID3D11UnorderedAccessView *noUAV = nullptr;
        ctx->PSSetShaderResources(17, 2, noSRV);
        Params params = {{0, float(seconds * speed), 0, deep ? 1.f : 0.f},
                         {1.f / wx, 1.f / wy, 1.f / wz, 0},
                         {1.f / nx, 1.f / ny, 1.f / nz, .02f * looks[id].reference / looks[id].rate}};
        auto integrate = id == 45 ? curlTransport.Get() : transport.Get();
        auto accelerate = id == 45 ? curlMomentum.Get() : momentum.Get();
        auto solveVelocity = [&]() {
            ctx->UpdateSubresource(step.Get(), 0, nullptr, &params, 0, 0);
            ctx->CSSetShaderResources(12, 1, v.grid.input.GetAddressOf());
            auto solve = [&](ID3D11ComputeShader *shader, Grid *source, Grid *pres, Grid &dest) {
                ID3D11ShaderResourceView *inputs[] = {source ? source->input.Get() : nullptr,
                                                      pres ? pres->input.Get() : nullptr};
                ctx->CSSetShaderResources(14, 2, inputs);
                ctx->CSSetUnorderedAccessViews(0, 1, dest.output.GetAddressOf(), nullptr);
                ctx->CSSetShader(shader, nullptr, 0);
                ctx->Dispatch(wx / 8, wy / 4, wz / 4);
                ctx->CSSetUnorderedAccessViews(0, 1, &noUAV, nullptr);
            };
            solve(accelerate, &v.wind, nullptr, windScratch);
            solve(divergence.Get(), &windScratch, nullptr, pressure[0]);
            int rounds = deep ? 12 : 6;
            for (int i = 0; i < rounds; i++)
                solve(jacobi.Get(), nullptr, &pressure[i & 1], pressure[(i + 1) & 1]);
            solve(project.Get(), &windScratch, &pressure[0], v.wind);
            ctx->CSSetShaderResources(14, 1, v.wind.input.GetAddressOf());
            ctx->CSSetShaderResources(15, 1, noSRV);
        };
        auto dispatch = [&](ID3D11ComputeShader *shader, Grid &dest) {
            ctx->UpdateSubresource(step.Get(), 0, nullptr, &params, 0, 0);
            ctx->CSSetShaderResources(12, 1, v.grid.input.GetAddressOf());
            ctx->CSSetShaderResources(16, 1, v.dye.input.GetAddressOf());
            ID3D11UnorderedAccessView *out[] = {
                dest.output.Get(), shader == integrate ? spareDye.output.Get() : nullptr};
            ctx->CSSetUnorderedAccessViews(0, 2, out, nullptr);
            ctx->CSSetShader(shader, nullptr, 0);
            ctx->Dispatch(nx / 8, ny / 4, nz / 4);
            ID3D11UnorderedAccessView *clear[2] = {};
            ctx->CSSetUnorderedAccessViews(0, 2, clear, nullptr);
            ctx->CSSetShaderResources(16, 1, noSRV);
            ctx->CSSetShaderResources(12, 1, noSRV);
        };
        // Bound travel per step for the sparse frame requests made by the
        // exporter. Multiple monitors sampling the same time never advance it twice.
        int count = initialize ? 1 : int(ceil(elapsed * speed / .032));
        for (int j = 0; j < count; j++) {
            float dt = float(elapsed * speed / count);
            params.advance = {dt, float(seconds * speed) - (count - j - .5f) * dt,
                              initialize ? 1.f : 0.f, deep ? 1.f : 0.f};
            params.windStep.w =
                float(((seconds - v.start) * speed - (count - j - .5f) * dt) / looks[id].rate);
            solveVelocity();
            dispatch(integrate, spare);
            swap(v.grid, spare);
            swap(v.dye, spareDye);
        }
        dispatch(lighting.Get(), light);
        ID3D11ShaderResourceView *read[] = {v.grid.input.Get(), light.input.Get()};
        // Trace at multiples of the voxel pitch. The full-resolution pixel
        // pass reconstructs the details carried within each column of dye.
        const UINT scale = deep ? 4 : 2;
        ID3D11UnorderedAccessView *sums[] = {radiance[deep].output.Get(), material[deep].output.Get()};
        ctx->CSSetShaderResources(12, 2, read);
        ctx->CSSetUnorderedAccessViews(2, 2, sums, nullptr);
        ctx->CSSetShader(rays.Get(), nullptr, 0);
        ctx->Dispatch(scale * nx / 8, scale * ny / 8, 1);
        ID3D11UnorderedAccessView *clear[2] = {};
        ctx->CSSetUnorderedAccessViews(2, 2, clear, nullptr);
        ctx->CSSetShaderResources(12, 2, noSRV);
        ID3D11ShaderResourceView *result[] = {radiance[deep].input.Get(), material[deep].input.Get()};
        ctx->PSSetShaderResources(17, 2, result);
    }
};
