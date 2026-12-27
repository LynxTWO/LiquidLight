// Render consecutive source-order changes on a 16-bit float scRGB target,
// using the full-screen shader path. These GPU timings exclude presentation.
#include "../src/engine.h"
#include <cstring>
#include <cstdlib>

int main(int argc, char **argv) {
    // transition_test output.csv [standard|deep [width height]]
    if (argc != 2 && argc != 3 && argc != 5)
        return 1;
    if (argc >= 3 && strcmp(argv[2], "deep") && strcmp(argv[2], "standard"))
        return 1;
    const int width = argc == 5 ? atoi(argv[3]) : 3440;
    const int height = argc == 5 ? atoi(argv[4]) : 1440;
    if (width < 1 || width > 16384 || height < 1 || height > 16384)
        return 1;
    try {
        GPU g;
        Config cfg;
        if (argc > 2 && !strcmp(argv[2], "deep"))
            cfg.cap = 2;
        const double step = cfg.cap == 2 ? 1. / 60 : 1. / 200;
        D3D11_TEXTURE2D_DESC desc = {UINT(width),
                                     UINT(height),
                                     1,
                                     1,
                                     DXGI_FORMAT_R16G16B16A16_FLOAT,
                                     {1, 0},
                                     D3D11_USAGE_DEFAULT,
                                     D3D11_BIND_RENDER_TARGET,
                                     0,
                                     0};
        ComPtr<ID3D11Texture2D> surface;
        ComPtr<ID3D11RenderTargetView> rt;
        check(g.dev->CreateTexture2D(&desc, nullptr, &surface));
        check(g.dev->CreateRenderTargetView(surface.Get(), nullptr, &rt));
        FILE *file = nullptr;
        if (fopen_s(&file, argv[1], "w"))
            return 2;
        fprintf(file, "from,to,frames,start_seconds,render_ms\n");
        ComPtr<ID3D11Query> timer, start, end;
        D3D11_QUERY_DESC query = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        check(g.dev->CreateQuery(&query, &timer));
        query.Query = D3D11_QUERY_TIMESTAMP;
        check(g.dev->CreateQuery(&query, &start));
        check(g.dev->CreateQuery(&query, &end));
        const int n = 48;
        // Also exercise the pairs in the live fixture, two expensive
        // shuffled pairs and several moments during spreading and resupply.
        constexpr double begins[] = {7.22, 7.66, 8.06, 8.85, 9.13, 9.6, 12.36, 13.44, 14.5, 23.7, 4.75, 5.26, 6.21, 7.2, 2.68, 4.6, 6.11, 7.7, 8.29, 9.33, 9.9, 8.61, 10.4, 4.83, 7.22, 9.3, 10.4, 3.93, 8.09, 3.94};
        const int stress[][2] = {{40, 35}, {35, 41}, {41, 44}, {44, 45}, {45, 46}, {46, 83},
                                 {83, 55}, {55, 70}, {79, 15}, {41, 39},
                                 {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {35, 0}, {37, 0}, {37, 0}, {37, 0}, {37, 0}, {41, 0}, {41, 0}, {41, 0}, {41, 0}, {41, 0}, {41, 0}, {33, 0}, {32, 0}, {32, 0}, {39, 0}, {39, 0}, {39, 0}, {39, 0}, {38, 0}, {38, 0}, {34, 0}};
        static_assert(size(stress) == 10 + size(begins));
        for (int j = 0; j < countLooks + int(size(stress)); j++) {
            int a = j < countLooks ? j : stress[j - countLooks][0] - 1;
            int b = j < countLooks ? (j + 1) % countLooks : stress[j - countLooks][1] - 1;
            const double startTime = b < 0 ? begins[j - countLooks - 10] : .62;
            auto draw = [&](int frame) {
                double t = startTime + frame * step;
                if (b < 0) {
                    g.render(rt.Get(), width, height, a, t, cfg, true);
                    return;
                }
                float u = float(t / 1.8);
                g.render(rt.Get(), width, height, a, looks[a].duration + t, cfg, true);
                g.render(rt.Get(), width, height, b, t, cfg, true, u * u * (3 - 2 * u));
            };
            for (int frame = -6; frame < 0; frame++)
                draw(frame);
            g.ctx->Begin(timer.Get());
            g.ctx->End(start.Get());
            for (int frame = 0; frame < n; frame++)
                draw(frame);
            g.ctx->End(end.Get());
            g.ctx->End(timer.Get());
            g.ctx->Flush();
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT ticks{};
            UINT64 x = 0, y = 0;
            auto read = [&](ID3D11Query *q, void *p, UINT size) {
                HRESULT hr;
                while ((hr = g.ctx->GetData(q, p, size, 0)) == S_FALSE)
                    Sleep(1);
                check(hr);
            };
            read(timer.Get(), &ticks, sizeof(ticks));
            read(start.Get(), &x, sizeof(x));
            read(end.Get(), &y, sizeof(y));
            if (ticks.Disjoint)
                return 3;
            fprintf(file, "%d,%d,%d,%.3f,%.5f\n", a + 1, b + 1, n, startTime,
                    double(y - x) * 1000 / ticks.Frequency / n);
            fflush(file);
        }
        fclose(file);
    } catch (...) {
        return 4;
    }
    return 0;
}
