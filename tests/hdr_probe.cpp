// Validate linear floating-point output after the complete bead and flake passes.
#include "../src/engine.h"
#include <DirectXPackedVector.h>
using namespace DirectX::PackedVector;
int main(int argc, char **argv) {
    if (argc < 2)
        return 1;
    try {
        GPU g;
        Config cfg;
        if (argc > 2)
            cfg.cap = 2;
        constexpr UINT w = 3440, h = 1440;
        D3D11_TEXTURE2D_DESC desc = {w,
                                     h,
                                     1,
                                     1,
                                     DXGI_FORMAT_R16G16B16A16_FLOAT,
                                     {1, 0},
                                     D3D11_USAGE_DEFAULT,
                                     D3D11_BIND_RENDER_TARGET,
                                     0,
                                     0};
        ComPtr<ID3D11Texture2D> surface, cpu;
        ComPtr<ID3D11RenderTargetView> rt;
        check(g.dev->CreateTexture2D(&desc, nullptr, &surface));
        check(g.dev->CreateRenderTargetView(surface.Get(), nullptr, &rt));
        desc.BindFlags = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        check(g.dev->CreateTexture2D(&desc, nullptr, &cpu));
        FILE *log = nullptr;
        if (fopen_s(&log, argv[1], "w"))
            return 2;
        fprintf(log, "id,seconds,pixels,invalid,aboveWhite,above1000,channelAbove1000,Y99,Y9999,Ymax,"
                     "channelMax\n");
        vector<float> table(65536, 0.);
        for (int i = 0; i < 0x7c00; i++)
            table[i] = 80 * XMConvertHalfToFloat(HALF(i));
        int failures = 0;
        constexpr double burst[][2] = {{35, 3.52}, {35, 3.75},  {35, 3.95},  {41, 4.16},  {41, 4.52},
                                       {37, 4.27}, {43, 4.24},  {35, 4.89},  {35, 7.81},  {35, 8.22},
                                       {35, 9.49}, {35, 12.41}, {35, 12.76}, {35, 13.72}, {35, 14.48},
                                       {37, 5.3},  {41, 5.7},   {33, 5.1},   {32, 6.4},
                                       {35, 7.33}, {35, 7.77}, {35, 8.17}, {35, 8.96}, {35, 9.24}, {35, 9.71}, {35, 12.47}, {35, 13.55}, {35, 14.61}, {35, 23.81}, {37, 4.86}, {37, 5.37}, {37, 6.32}, {37, 7.31}, {41, 2.79}, {41, 4.71}, {41, 6.22}, {41, 7.81}, {41, 8.40}, {41, 9.44}, {33, 10.01}, {32, 8.72}, {32, 10.51}, {39, 4.94}, {39, 7.33}, {39, 9.41}, {39, 10.51}, {38, 4.04}, {38, 8.20}, {34, 4.05}};
        for (int id = 0; id < countLooks + int(size(burst)); id++) {
            int index = id < countLooks ? id : int(burst[id - countLooks][0]) - 1;
            double time = id < countLooks ? 1.8 : burst[id - countLooks][1];
            g.render(rt.Get(), w, h, index, time, cfg, true);
            auto &ctx = g.ctx;
            ctx->CopyResource(cpu.Get(), surface.Get());
            D3D11_MAPPED_SUBRESOURCE map{};
            check(ctx->Map(cpu.Get(), 0, D3D11_MAP_READ, 0, &map));
            float peak = 0, maximum = 0;
            int bad = 0, over = 0, extreme = 0, channel = 0;
            array<unsigned, 4097> hist{};
            for (UINT y = 0; y < h; y++) {
                const auto *p = (const USHORT *)((const char *)map.pData + size_t(y) * map.RowPitch);
                for (UINT x = 0; x < w; x++, p += 4) {
                    auto invalid = [](USHORT v) { return v >= 0x7c00 && v != 0x8000; };
                    if (invalid(p[0]) || invalid(p[1]) || invalid(p[2]))
                        ++bad;
                    const float r = table[p[0]], gr = table[p[1]], b = table[p[2]];
                    float lum = .2126f * r + .7152f * gr + .0722f * b;
                    float high = max(r, max(gr, b));
                    peak = max(lum, peak);
                    maximum = max(high, maximum);
                    over += lum > float(cfg.white);
                    extreme += lum > 1000.f;
                    channel += high > 1000.f;
                    hist[min(4096u, unsigned(lum))]++;
                }
            }
            ctx->Unmap(cpu.Get(), 0);
            auto quantile = [&](double q) {
                unsigned n = 0;
                for (unsigned j = 0; j < hist.size(); j++) {
                    n += hist[j];
                    if (n >= q * w * h)
                        return j;
                }
                return 4096u;
            };
            fprintf(log, "%d,%.3f,%u,%d,%d,%d,%d,%u,%u,%.3f,%.3f\n", index + 1, time, w * h, bad, over,
                    extreme, channel, quantile(.99), quantile(.9999), peak, maximum);
            failures += bad > 0;
            fflush(log);
        }
        fclose(log);
        return failures ? 3 : 0;
    } catch (...) {
        return 4;
    }
}
