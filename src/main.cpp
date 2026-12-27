#include "engine.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <fcntl.h>
#include <io.h>
#include <shellapi.h>
#pragma comment(                                                                                        \
    linker,                                                                                             \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
FILE *openFile(const wchar_t *path) {
    FILE *f = nullptr;
    if (_wfopen_s(&f, path, L"wb"))
        throw runtime_error("Could not open output file.");
    return f;
}
void test(GPU &g, int argc, wchar_t **argv) {
    bool frames = !wcscmp(argv[1], L"/frames");
    if (argc < (frames ? 8 : 5))
        throw runtime_error("Missing diagnostic arguments");
    int w = _wtoi(argv[2]), h = _wtoi(argv[3]);
    if (w < 1 || h < 1 || w > 16384 || h > 16384)
        throw runtime_error("Diagnostic size outside Direct3D limits");
    Target target(g, nullptr, w, h);
    Config cfg;
    if ((argc > 10 && !wcscmp(argv[10], L"deep")) ||
        (!wcscmp(argv[1], L"/bench") && argc > 5 && !wcscmp(argv[5], L"deep")))
        cfg.cap = 2;
    if (frames) {
        int first = _wtoi(argv[4]), last = _wtoi(argv[5]);
        int n = _wtoi(argv[6]);
        const double start = argc >= 9 ? _wtof(argv[8]) : 8.;
        const double rate = argc >= 10 ? _wtof(argv[9]) : 6.;
        const bool lastOnly = argc > 11 && !wcscmp(argv[11], L"last");
        if (first < 0 || last < first || last >= countLooks || n < 1 ||
            !isfinite(start) || !isfinite(rate) || rate <= 0)
            throw runtime_error("Invalid diagnostic frame range");
        FILE *f = nullptr;
        if (!wcscmp(argv[7], L"-")) {
            int fd = _open_osfhandle((intptr_t)GetStdHandle(STD_OUTPUT_HANDLE), _O_BINARY | _O_WRONLY);
            if (fd < 0)
                throw runtime_error("Output stream missing");
            f = _fdopen(fd, "wb");
            if (!f)
                throw runtime_error("Output unavailable");
            setvbuf(f, nullptr, _IOFBF, 1 << 20);
        } else
            f = openFile(argv[7]);
        for (int i = first; i <= last; i++)
            for (int j = 0; j < n; j++) {
                target.draw(i, start + j / rate, cfg);
                // Preserve every solver step when exporting a still. Read
                // back only the requested result, even at 8K.
                if (!lastOnly || j + 1 == n)
                    target.save(f);
                if (ferror(f)) {
                    fclose(f);
                    throw runtime_error("Frame write failed");
                }
            }
        if (fclose(f))
            throw runtime_error("Frame output incomplete");
        return;
    }
    FILE *f = openFile(argv[4]);
    auto di = g.display(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY));
    fprintf(f, "color_space,%d,bits,%u,peak,%.1f\n", di.ColorSpace, di.BitsPerColor, di.MaxLuminance);
    fprintf(f, "width,height,family,look,gpu_ms\n");
    for (int i = 0; i < countLooks; i++) {
        int k = looks[i].family;
        for (int j = 0; j < 4; j++)
            target.draw(i, 8. - (4-j)*(cfg.cap == 2 ? 1./60 : .005), cfg);
        ComPtr<ID3D11Query> clock, start, end;
        D3D11_QUERY_DESC d = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        check(g.dev->CreateQuery(&d, &clock));
        d.Query = D3D11_QUERY_TIMESTAMP;
        check(g.dev->CreateQuery(&d, &start));
        check(g.dev->CreateQuery(&d, &end));
        g.ctx->Begin(clock.Get());
        g.ctx->End(start.Get());
        const int n = w >= 7000 ? 6 : 32;
        for (int j = 0; j < n; j++)
            target.draw(i, 8. + j * (cfg.cap == 2 ? 1./60 : .005), cfg);
        g.ctx->End(end.Get());
        g.ctx->End(clock.Get());
        g.ctx->Flush();
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};
        UINT64 a = 0, b = 0;
        auto read = [&](ID3D11Query *q, void *p, UINT sz) {
            HRESULT hr;
            while ((hr = g.ctx->GetData(q, p, sz, 0)) == S_FALSE)
                Sleep(1);
            check(hr);
        };
        read(clock.Get(), &freq, sizeof(freq));
        read(start.Get(), &a, sizeof(a));
        read(end.Get(), &b, sizeof(b));
        fprintf(f, "%d,%d,%d,%d,%.4f\n", w, h, k, i + 1,
                freq.Disjoint ? -1. : double(b - a) * 1000 / freq.Frequency / n);
        fflush(f);
    }
    fclose(f);
}
int run(GPU &, int, wchar_t **);
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return 2;
    unique_ptr<LPWSTR, decltype(&LocalFree)> args(argv, LocalFree);
    bool batch = argc > 1 && (!wcscmp(argv[1], L"/frames") || !wcscmp(argv[1], L"/bench"));
    try {
        GPU gpu;
        if (batch) {
            test(gpu, argc, argv);
            return 0;
        }
        return run(gpu, argc, argv);
    } catch (const exception &err) {
        if (batch) {
            OutputDebugStringA(err.what());
            return 2;
        }
        MessageBoxA(nullptr, err.what(), "Liquid Light", MB_ICONERROR);
        return 1;
    }
}
#include "app.h"
