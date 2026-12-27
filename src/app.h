#pragma once
constexpr wchar_t regPath[] = L"Software\\LiquidLight";
constexpr int spans[] = {0, 15, 30, 60, 120, 300};
constexpr int caps[] = {0, 120, 60, 30};
Config cfg;
void load() {
    Config c;
    DWORD len = sizeof(c);
    if (RegGetValueW(HKEY_CURRENT_USER, regPath, L"Settings1", RRF_RT_REG_BINARY, nullptr, &c, &len) !=
            ERROR_SUCCESS ||
        len != sizeof(c))
        return;
    if (c.look < 0 || c.look >= countLooks || unsigned(c.mode) > 2 ||
        unsigned(c.seconds) >= size(spans) || unsigned(c.cap) >= size(caps) || unsigned(c.hdr) > 1 ||
        c.white < 80 || c.white > 320)
        return;
    for (auto &a : c.edit)
        if (a.speed < 10 || a.speed > 250 || a.zoom < 40 || a.zoom > 200 || a.detail < 15 ||
            a.detail > 180 || a.saturation < 0 || a.saturation > 150 || a.angle < -180 || a.angle > 180)
            return;
    cfg = c;
}
constexpr wchar_t cls[] = L"LiquidLightWindow";
HINSTANCE instance = GetModuleHandle(nullptr);
HWND mainWin, canvas, presetList, modeBox, durationBox, capBox, hdrBox, subtitle;
HWND sliders[6], values[6], detailLabel;
HFONT baseFont, heading, smallFont;
HBRUSH background = CreateSolidBrush(RGB(16, 21, 31));
HBRUSH panel = CreateSolidBrush(RGB(26, 33, 47));
bool done = false, settings = false, preview = false, probe = false;
POINT mouseStart;
double started = 0;
float dpi = 1;
int px(int x) { return int(x * dpi + .5f); }
int *field(int i) {
    auto &a = cfg.edit[cfg.look];
    int *f[] = {&a.speed, &a.zoom, &a.detail, &a.saturation, &a.angle, &cfg.white};
    return f[i];
}
void update() {
    auto &look = looks[cfg.look];
    wstring sub = wstring(families[look.family]) + L"     /     " + look.time + L"   in the source";
    SetWindowText(subtitle, sub.c_str());
    SetWindowText(detailLabel, look.family == 9 ? L"Drop density" : L"Turbulence");
    for (int i = 0; i < 6; i++) {
        SendMessage(sliders[i], TBM_SETPOS, TRUE, *field(i));
        SetWindowText(values[i], (to_wstring(*field(i)) + (i == 5   ? L" nits"
                                                           : i == 4 ? L"\u00b0"
                                                                    : L"%"))
                                     .c_str());
    }
    EnableWindow(durationBox, cfg.mode != 0);
    EnableWindow(sliders[5], cfg.hdr != 0);
}
LRESULT CALLBACK winProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_DESTROY:
        if (hwnd == mainWin)
            done = true;
        break;
    case WM_CLOSE:
        done = true;
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        bool box = msg == WM_CTLCOLORLISTBOX;
        SetTextColor(dc, (HWND)lp == subtitle ? RGB(105, 227, 211) : RGB(230, 236, 251));
        SetBkColor(dc, box ? RGB(26, 33, 47) : RGB(16, 21, 31));
        return (LRESULT)(box ? panel : background);
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        FillRect(dc, &ps.rcPaint, background);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_HSCROLL:
        if (settings) {
            for (int i = 0; i < 6; i++)
                if ((HWND)lp == sliders[i]) {
                    *field(i) = int(SendMessage(sliders[i], TBM_GETPOS, 0, 0));
                    update();
                }
            return 0;
        }
        break;
    case WM_COMMAND:
        if (settings) {
            switch (LOWORD(wp)) {
            case 10:
                if (HIWORD(wp) == LBN_SELCHANGE) {
                    cfg.look = max(0, int(SendMessage(presetList, LB_GETCURSEL, 0, 0)));
                    started = now();
                    update();
                }
                break;
            case 11:
                cfg.mode = int(SendMessage(modeBox, CB_GETCURSEL, 0, 0));
                update();
                break;
            case 12:
                cfg.seconds = int(SendMessage(durationBox, CB_GETCURSEL, 0, 0));
                break;
            case 13:
                cfg.cap = int(SendMessage(capBox, CB_GETCURSEL, 0, 0));
                break;
            case 14:
                cfg.hdr = int(SendMessage(hdrBox, CB_GETCURSEL, 0, 0));
                update();
                break;
            case 15:
                cfg.edit[cfg.look] = {};
                update();
                break;
            case IDOK:
                if (RegSetKeyValueW(HKEY_CURRENT_USER, regPath, L"Settings1", REG_BINARY, &cfg,
                                    sizeof(cfg)) != ERROR_SUCCESS) {
                    MessageBox(hwnd, L"Could not save your preferences.", L"Liquid Light", MB_ICONERROR);
                    break;
                }
                done = true;
                break;
            case IDCANCEL:
                done = true;
                break;
            }
            return 0;
        }
        break;
    case WM_DISPLAYCHANGE:
        if (!settings)
            done = true;
        break;
    case WM_SETCURSOR:
        if (!settings && !preview && !probe) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        if (!settings && !preview && !probe) {
            POINT pt;
            GetCursorPos(&pt);
            if (abs(pt.x - mouseStart.x) > 5 || abs(pt.y - mouseStart.y) > 5)
                done = true;
        }
        break;
    case WM_ACTIVATEAPP:
        if (!wp && !settings && !preview && !probe)
            done = true;
        break;
    case WM_LBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MOUSEWHEEL:
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (!settings && !preview) {
            done = true;
            return 0;
        }
        break;
    case WM_SYSCOMMAND:
        if (!settings && (wp & 0xfff0) == SC_SCREENSAVE)
            return 0;
        break;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
HWND control(const wchar_t *type, const wchar_t *text, int id, int x, int y, int w, int h,
             DWORD style = 0, HFONT font = nullptr) {
    HWND ctl = CreateWindowEx(0, type, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h),
                              mainWin, (HMENU)(INT_PTR)id, instance, nullptr);
    SendMessage(ctl, WM_SETFONT, WPARAM(font ? font : baseFont), 1);
    return ctl;
}
HWND label(const wchar_t *s, int x, int y, int w, HFONT font = nullptr) {
    return control(L"STATIC", s, 0, x, y, w, 24, SS_LEFT, font);
}
HWND combo(int id, int x, int y, int w, initializer_list<const wchar_t *> entries, int index) {
    HWND ctl = control(L"COMBOBOX", L"", id, x, y, w, 230, CBS_DROPDOWNLIST | WS_TABSTOP);
    for (auto item : entries)
        SendMessage(ctl, CB_ADDSTRING, 0, LPARAM(item));
    SendMessage(ctl, CB_SETCURSEL, index, 0);
    return ctl;
}
void createConfig() {
    RECT area;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
    dpi = min({GetDpiForSystem() / 96.f, (area.right - area.left - 32) / 926.f,
               (area.bottom - area.top - 72) / 662.f});
    auto font = [](int n, int weight) {
        return CreateFont(-px(n), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                          CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    baseFont = font(15, 400);
    heading = font(20, 600);
    smallFont = font(13, 500);
    DWORD style = WS_OVERLAPPED | WS_SYSMENU | WS_CAPTION | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, px(926), px(662)};
    AdjustWindowRect(&r, style, FALSE);
    int width = r.right - r.left, height = r.bottom - r.top;
    mainWin = CreateWindow(cls, L"Liquid Light   /   Screen saver settings", style,
                           (area.right + area.left - width) / 2, (area.bottom + area.top - height) / 2,
                           width, height, nullptr, nullptr, instance, nullptr);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(mainWin, 20, &dark, sizeof(dark));
    label(L"Liquid Light", 22, 16, 212, heading);
    label(L"90 PRESETS    /    SOURCE ORDER", 22, 49, 248, smallFont);
    presetList = control(L"LISTBOX", L"", 10, 22, 76, 236, 562,
                   WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP);
    for (auto &l : looks)
        SendMessage(presetList, LB_ADDSTRING, 0, (LPARAM)l.name);
    SendMessage(presetList, LB_SETCURSEL, cfg.look, 0);
    canvas = control(L"STATIC", L"", 100, 282, 21, 622, 260, SS_BLACKRECT);
    subtitle = label(L"", 282, 294, 415);
    control(L"BUTTON", L"Reset this preset", 15, 747, 290, 157, 28, WS_TABSTOP);
    const wchar_t *names[] = {L"Speed",      L"Scale",    L"Turbulence",
                              L"Saturation", L"Rotation", L"HDR white"};
    int lo[] = {10, 40, 15, 0, -180, 80}, hi[] = {250, 200, 180, 150, 180, 320};
    for (int i = 0; i < 6; i++) {
        int x = 282 + i % 2 * 320, y = 341 + i / 2 * 46;
        HWND a = label(names[i], x, y, 98);
        if (i == 2)
            detailLabel = a;
        sliders[i] = control(TRACKBAR_CLASS, L"", 30 + i, x + 95, y - 2, 133, 28,
                             WS_TABSTOP | TBS_NOTICKS | TBS_TRANSPARENTBKGND);
        SendMessage(sliders[i], TBM_SETRANGEMIN, FALSE, lo[i]);
        SendMessage(sliders[i], TBM_SETRANGEMAX, TRUE, hi[i]);
        values[i] = control(L"STATIC", L"", 0, x + 228, y, 73, 22, SS_RIGHT);
    }
    label(L"PLAYBACK", 282, 486, 138, smallFont);
    label(L"INTERVAL", 457, 486, 140, smallFont);
    label(L"FRAME LIMIT", 611, 486, 136, smallFont);
    label(L"OUTPUT", 768, 486, 135, smallFont);
    modeBox = combo(11, 282, 509, 161, {L"Selected only", L"Source order", L"Shuffle"}, cfg.mode);
    durationBox =
        combo(12, 457, 509, 140,
              {L"Source timing", L"15 seconds", L"30 seconds", L"1 minute", L"2 minutes", L"5 minutes"},
              cfg.seconds);
    capBox =
        combo(13, 611, 509, 143, {L"Display refresh", L"120 fps", L"60 fps Deep", L"30 fps"}, cfg.cap);
    hdrBox = combo(14, 768, 509, 136, {L"SDR", L"Auto HDR"}, cfg.hdr);
    label(L"SDR preview. Choose 60 fps Deep for finer paint textures and deeper ink shadows.", 282, 556, 624,
          smallFont);
    control(L"BUTTON", L"Cancel", IDCANCEL, 643, 602, 118, 36, WS_TABSTOP);
    control(L"BUTTON", L"Save settings", IDOK, 773, 602, 131, 36, BS_DEFPUSHBUTTON | WS_TABSTOP);
    update();
    ShowWindow(mainWin, SW_SHOW);
    SetFocus(presetList);
}
BOOL CALLBACK enumerate(HMONITOR, HDC, LPRECT rect, LPARAM ptr) {
    reinterpret_cast<vector<RECT> *>(ptr)->push_back(*rect);
    return TRUE;
}
int run(GPU &g, int argc, wchar_t **argv) {
    load();
    INITCOMMONCONTROLSEX ic = {sizeof(ic), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&ic);
    WNDCLASS wc{};
    wc.lpfnWndProc = winProc;
    wc.hInstance = instance;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = background;
    RegisterClass(&wc);
    wstring arg = argc > 1 ? argv[1] : L"/c";
    if (arg.size() < 2)
        return 0;
    wchar_t mode = wchar_t(towlower(arg[1]));
    probe = arg == L"/livecheck" && argc > 2;
    BOOL active=FALSE;
    if(probe && SystemParametersInfo(SPI_GETSCREENSAVERRUNNING,0,&active,0) && active)
        return 3;
    preview = mode == L'p';
    settings = mode == L'c';
    if (!probe && !preview && !settings && mode != L's')
        return 0;
    if (probe)
        cfg = Config{};
    if (probe && argc > 3 && !wcscmp(argv[3], L"deep"))
        cfg.cap = 2;
    // An optional guide number measures one preset without the transition
    // workload. Keep the original rotating test as the default.
    int pinned = -1;
    if (probe && argc > 4) {
        wchar_t *end = nullptr;
        long value = wcstol(argv[4], &end, 10);
        if (!end || *end || value < 1 || value > countLooks || argc != 5)
            return 2;
        pinned = int(value) - 1;
    }
    GetCursorPos(&mouseStart);
    HWND parent = nullptr;
    vector<unique_ptr<Target>> windows;
    if (settings) {
        createConfig();
        RECT area;
        GetClientRect(canvas, &area);
        windows.emplace_back(make_unique<Target>(g, canvas, area.right, area.bottom));
    } else {
        vector<RECT> rects;
        if (preview) {
            auto raw = arg.size() > 3 ? arg.c_str() + 3 : argc > 2 ? argv[2] : L"";
            parent = (HWND)_wcstoui64(raw, nullptr, 0);
            if (!IsWindow(parent))
                return 0;
            RECT rc{};
            GetClientRect(parent, &rc);
            if (!rc.right || !rc.bottom)
                return 0;
            rects.push_back(rc);
        } else
            EnumDisplayMonitors(nullptr, nullptr, enumerate, (LPARAM)&rects);
        for (auto &r : rects) {
            int w = r.right - r.left, h = r.bottom - r.top;
            HWND win = CreateWindowEx(
                preview ? 0 : WS_EX_TOPMOST | WS_EX_TOOLWINDOW | (probe ? WS_EX_NOACTIVATE : 0), cls,
                L"Liquid Light", preview ? WS_CHILD : WS_POPUP, r.left, r.top, w, h, parent, nullptr,
                instance, nullptr);
            if (!win)
                throw runtime_error("Cannot create a rendering window.");
            if (!mainWin)
                mainWin = win;
            windows.emplace_back(make_unique<Target>(g, win, w, h, cfg.hdr != 0));
            ShowWindow(win, probe ? SW_SHOWNOACTIVATE : SW_SHOW);
        }
    }
    if (windows.empty())
        return 0;
    mt19937 rng(GetTickCount());
    auto next = [&](int id) {
        return (id + (cfg.mode == 2 ? 1 + int(rng() % (countLooks - 1)) : 1)) % countLooks;
    };
    int id = cfg.look, nxt = next(id);
    double time0 = now();
    started = time0;
    double due = time0, previous = 0;
    struct Reading {
        double dt;
        int id, other;
        float mix;
        UINT submitted, shown, refresh;
    };
    vector<Reading> sample;
    // A millisecond timeout is rounded to the system tick on some Windows builds.
    // A private waitable timer keeps frame caps independent of system-wide timer settings.
    HANDLE pacing = nullptr;
    if (settings || preview || cfg.cap)
        pacing = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_MODIFY_STATE | SYNCHRONIZE);
    constexpr int scenes[] = {39, 34, 40, 43, 44, 45, 82, 54, 69};
    int cycle = 0;
    bool aborted=false, completed=false;
    while (!done) {
        if (probe && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
            aborted=true;
            break;
        }
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                done = true;
                break;
            }
            if (settings && msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                done = true;
                break;
            }
            if (settings && IsDialogMessage(mainWin, &msg))
                continue;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (done || (preview && !IsWindow(parent)))
            break;
        double cur = now();
        if (settings && IsIconic(mainWin)) {
            Sleep(100);
            continue;
        }
        if (cur < due) {
            LARGE_INTEGER delay;
            delay.QuadPart = -max(1LL, static_cast<long long>((due - cur) * 10000000));
            if (pacing && SetWaitableTimer(pacing, &delay, 0, nullptr, nullptr, FALSE))
                MsgWaitForMultipleObjects(1, &pacing, FALSE, 100, QS_ALLINPUT);
            else
                MsgWaitForMultipleObjects(0, nullptr, FALSE, max(1u, UINT((due - cur) * 1000)),
                                          QS_ALLINPUT);
            continue;
        }
        int limit = preview || settings ? 30 : caps[cfg.cap];
        if (limit)
            due = max(due + 1. / limit, cur);
        double seconds = cur - started;
        double interval = cfg.seconds ? spans[cfg.seconds] : looks[id].duration;
        if (settings)
            id = cfg.look;
        if (pinned >= 0) {
            id = nxt = pinned;
            if (seconds >= 12.6) {
                completed = true;
                break;
            }
        } else if (probe) {
            cycle = int((cur - time0) / 3.5);
            if (cycle >= int(size(scenes)) - 1) {
                completed = true;
                break;
            }
            id = scenes[cycle];
            nxt = scenes[cycle + 1];
            seconds = cur - time0 - cycle * 3.5;
            interval = 3.5;
        }
        if (!settings && !probe && cfg.mode && seconds >= interval) {
            id = nxt;
            nxt = next(id);
            started += interval;
            seconds = cur - started;
        }
        double blendTime = 1.8;
        float fade = !settings && !probe && cfg.mode
                         ? float(clamp((seconds - interval + blendTime) / blendTime, 0., 1.))
                         : 0;
        if (probe && pinned < 0)
            fade = float(clamp((seconds - interval + blendTime) / blendTime, 0., 1.));
        if (!settings && pinned < 0 && (probe || cfg.mode) && seconds > .20 && fade == 0)
            g.materials.prepare(g.dev, nxt);
        for (auto &window : windows) {
            window->draw(id, seconds + blendTime, cfg);
            if (fade > 0)
                window->draw(nxt, seconds - interval + blendTime, cfg, fade * fade * (3 - 2 * fade));
        }
        for (size_t j = windows.size(); j > 0; j--) {
            HRESULT hr = windows[j - 1]->chain->Present(j == 1 ? 1 : 0, 0);
            if (hr == DXGI_STATUS_OCCLUDED) {
                if (probe) {
                    aborted=true;
                    done=true;
                    break;
                }
                Sleep(40);
            }
            check(hr);
        }
        if (probe) {
            double at = now();
            if (previous > time0 + .6) {
                DXGI_FRAME_STATISTICS stats{};
                UINT count = 0;
                windows[0]->chain->GetLastPresentCount(&count);
                if (FAILED(windows[0]->chain->GetFrameStatistics(&stats))) stats = {};
                sample.push_back({(at - previous) * 1000, id + 1, nxt + 1, fade,
                                  count, stats.PresentCount, stats.PresentRefreshCount});
            }
            previous = at;
        }
    }
    completed = completed && !aborted;
    if (probe && completed) {
        FILE *log = openFile(argv[2]);
        auto &win = *windows[0];
        fprintf(log, "width,height,hdr,interval_ms,from,to,fadePhase,submitted,displayed,refresh\n");
        for (auto v : sample)
            fprintf(log, "%d,%d,%d,%.5f,%d,%d,%.6f,%u,%u,%u\n", win.w, win.h, int(win.hdr), v.dt, v.id, v.other,
                    v.mix, v.submitted, v.shown, v.refresh);
        fclose(log);
    }
    if (pacing)
        CloseHandle(pacing);
    g.ctx->ClearState();
    for (auto &win : windows)
        if (IsWindow(win->wnd))
            DestroyWindow(win->wnd);
    if (settings)
        DestroyWindow(mainWin);
    return probe && !completed ? 3 : 0;
}
