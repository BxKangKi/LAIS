// ==============================================================================
// LAIS (Local AI Studio) v3.7.0 - Single-Binary Windows 11 Mica + WebView2 Host
// (Zero listening HTTP server; 100% local in-process IPC + direct local file I/O)
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "win_desktop.hpp"
#include "local_bridge.hpp"
#include "webui.hpp"
#include "resource.h"
#include <condition_variable>
#include <queue>

#ifdef _WIN32

#include <dwmapi.h>
#include <objbase.h>
#include <shlwapi.h>

#ifdef LAIS_HAS_WEBVIEW2
#include <WebView2.h>
#endif

namespace lais {

namespace {

constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaCaptionColor         = 35;
constexpr DWORD kDwmwaTextColor            = 36;
constexpr DWORD kDwmwaSystemBackdropType   = 38;
constexpr DWORD kDwmSbtMainWindowMica      = 2;
constexpr UINT  kWmAppBridgeReply          = WM_APP + 101;

std::wstring utf8_to_wide(std::string_view utf8) {
    if (utf8.empty()) return {};
    int needed = ::MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring wide(static_cast<std::size_t>(needed), L'\0');
    ::MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), needed);
    return wide;
}

std::string wide_to_utf8(const wchar_t* wide) {
    if (!wide || !*wide) return {};
    int needed = ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<std::size_t>(needed - 1), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

void enable_per_monitor_dpi_v2() {
    HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    if (!user32) return;
    using SetDpiFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    auto fn = reinterpret_cast<SetDpiFn>(
        ::GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (fn) {
        fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }
}

void apply_windows11_mica_theme(HWND hwnd) {
    BOOL dark = TRUE;
    (void)::DwmSetWindowAttribute(hwnd, kDwmwaUseImmersiveDarkMode, &dark, sizeof(dark));
    COLORREF caption_bg = RGB(17, 24, 39);
    COLORREF caption_fg = RGB(243, 244, 246);
    (void)::DwmSetWindowAttribute(hwnd, kDwmwaCaptionColor, &caption_bg, sizeof(caption_bg));
    (void)::DwmSetWindowAttribute(hwnd, kDwmwaTextColor, &caption_fg, sizeof(caption_fg));
    DWORD backdrop = kDwmSbtMainWindowMica;
    (void)::DwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &backdrop, sizeof(backdrop));
    ::SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

struct DesktopWindowState {
    HWND hwnd = nullptr;
    Config cfg;
    LocalApiDispatcher* dispatcher = nullptr;
    std::wstring user_data_dir;
    std::wstring status_text;
    std::atomic<bool> closing{false};
    bool webview_attached = false;
    std::mutex ipc_mu;
    std::condition_variable ipc_cv;
    std::queue<std::string> ipc_queue;
    std::vector<std::thread> ipc_workers;

    void start_ipc_pool(std::size_t n_threads = 4) {
        ipc_workers.reserve(n_threads);
        for (std::size_t i = 0; i < n_threads; ++i) {
            ipc_workers.emplace_back([this]() {
                for (;;) {
                    std::string payload;
                    {
                        std::unique_lock<std::mutex> lk(ipc_mu);
                        ipc_cv.wait(lk, [this]() {
                            return closing.load(std::memory_order_acquire) || !ipc_queue.empty();
                        });
                        if (closing.load(std::memory_order_acquire) && ipc_queue.empty()) return;
                        payload = std::move(ipc_queue.front());
                        ipc_queue.pop();
                    }
                    if (!dispatcher || closing.load(std::memory_order_acquire)) continue;
                    std::string reply = dispatcher->dispatch_envelope_json(payload);
                    if (!closing.load(std::memory_order_acquire) && hwnd) {
                        auto* heap_reply = new std::string(std::move(reply));
                        if (!::PostMessageW(hwnd, kWmAppBridgeReply, 0, reinterpret_cast<LPARAM>(heap_reply))) {
                            delete heap_reply;
                        }
                    }
                }
            });
        }
    }

    void enqueue_ipc(std::string payload) {
        {
            std::lock_guard<std::mutex> lk(ipc_mu);
            if (closing.load(std::memory_order_acquire)) return;
            ipc_queue.push(std::move(payload));
        }
        ipc_cv.notify_one();
    }

    void stop_ipc_pool() {
        {
            std::lock_guard<std::mutex> lk(ipc_mu);
            closing.store(true, std::memory_order_release);
            while (!ipc_queue.empty()) ipc_queue.pop();
        }
        ipc_cv.notify_all();
        for (auto& t : ipc_workers) {
            if (t.joinable()) t.join();
        }
        ipc_workers.clear();
    }
#ifdef LAIS_HAS_WEBVIEW2
    ICoreWebView2Environment* env = nullptr;
    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;
#endif

    void resize_webview() {
#ifdef LAIS_HAS_WEBVIEW2
        if (controller && hwnd) {
            RECT rc{};
            ::GetClientRect(hwnd, &rc);
            controller->put_Bounds(rc);
        }
#endif
    }

    void post_json_to_ui(const std::string& json_str) {
#ifdef LAIS_HAS_WEBVIEW2
        if (webview && !closing.load(std::memory_order_acquire)) {
            std::wstring wjson = utf8_to_wide(json_str);
            webview->PostWebMessageAsJson(wjson.c_str());
        }
#else
        (void)json_str;
#endif
    }

    void release_webview() {
        closing.store(true, std::memory_order_release);
#ifdef LAIS_HAS_WEBVIEW2
        if (webview) {
            webview->Release();
            webview = nullptr;
        }
        if (controller) {
            controller->Close();
            controller->Release();
            controller = nullptr;
        }
        if (env) {
            env->Release();
            env = nullptr;
        }
#endif
    }
};

#ifdef LAIS_HAS_WEBVIEW2

class WebResourceRequestedHandler final : public ICoreWebView2WebResourceRequestedEventHandler {
public:
    explicit WebResourceRequestedHandler(DesktopWindowState* state) : state_(state) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(ICoreWebView2WebResourceRequestedEventHandler)) {
            *ppvObject = static_cast<ICoreWebView2WebResourceRequestedEventHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(ref_count_.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = static_cast<ULONG>(ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE Invoke(
        ICoreWebView2* /*sender*/,
        ICoreWebView2WebResourceRequestedEventArgs* args) override {
        if (!state_ || !state_->env || !args) return S_OK;

        ICoreWebView2WebResourceRequest* req = nullptr;
        if (FAILED(args->get_Request(&req)) || !req) return S_OK;

        LPWSTR uri_raw = nullptr;
        req->get_Uri(&uri_raw);
        req->Release();
        if (!uri_raw) return S_OK;

        std::string uri = wide_to_utf8(uri_raw);
        ::CoTaskMemFree(uri_raw);

        constexpr std::string_view kOrigin = "https://lais.local";
        if (uri.rfind(kOrigin, 0) != 0) return S_OK;

        std::string rel = uri.substr(kOrigin.size());
        std::string query;
        std::size_t qpos = rel.find('?');
        if (qpos != std::string::npos) {
            query = rel.substr(qpos + 1);
            rel = rel.substr(0, qpos);
        }

        if (rel.empty() || rel == "/" || rel == "/index.html") {
            const std::string& html = get_webui_html();
            IStream* stream = ::SHCreateMemStream(
                reinterpret_cast<const BYTE*>(html.data()),
                static_cast<UINT>(html.size()));
            if (stream) {
                ICoreWebView2WebResourceResponse* resp = nullptr;
                if (SUCCEEDED(state_->env->CreateWebResourceResponse(
                        stream, 200, L"OK", L"Content-Type: text/html; charset=utf-8", &resp)) && resp) {
                    args->put_Response(resp);
                    resp->Release();
                }
                stream->Release();
            }
            return S_OK;
        }

        if (rel.rfind("/media/", 0) == 0) {
            fs::path fpath = state_->dispatcher
                ? state_->dispatcher->resolve_media_path(rel.substr(7))
                : (fs::path(state_->cfg.media_out_dir) / fs::path(rel.substr(7)).filename());
            std::string fname = fpath.filename().string();
            std::error_code ec;
            if (!fname.empty() && fs::exists(fpath, ec) && fs::is_regular_file(fpath, ec)) {
                IStream* stream = nullptr;
                std::wstring wpath = fpath.wstring();
                if (SUCCEEDED(::SHCreateStreamOnFileEx(
                        wpath.c_str(), STGM_READ | STGM_SHARE_DENY_NONE,
                        FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream)) && stream) {
                    std::string headers = "Content-Type: " + LocalApiDispatcher::mime_for_filename(fname);
                    if (query.find("download=1") != std::string::npos) {
                        headers += "\r\nContent-Disposition: attachment; filename=\"" + fname + "\"";
                    }
                    std::wstring wheaders = utf8_to_wide(headers);
                    ICoreWebView2WebResourceResponse* resp = nullptr;
                    if (SUCCEEDED(state_->env->CreateWebResourceResponse(
                            stream, 200, L"OK", wheaders.c_str(), &resp)) && resp) {
                        args->put_Response(resp);
                        resp->Release();
                    }
                    stream->Release();
                }
            } else {
                ICoreWebView2WebResourceResponse* resp = nullptr;
                if (SUCCEEDED(state_->env->CreateWebResourceResponse(
                        nullptr, 404, L"Not Found", L"Content-Type: text/plain", &resp)) && resp) {
                    args->put_Response(resp);
                    resp->Release();
                }
            }
            return S_OK;
        }

        return S_OK;
    }

private:
    std::atomic<long> ref_count_{1};
    DesktopWindowState* state_;
};

class WebMessageReceivedHandler final : public ICoreWebView2WebMessageReceivedEventHandler {
public:
    explicit WebMessageReceivedHandler(DesktopWindowState* state) : state_(state) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(ICoreWebView2WebMessageReceivedEventHandler)) {
            *ppvObject = static_cast<ICoreWebView2WebMessageReceivedEventHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(ref_count_.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = static_cast<ULONG>(ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE Invoke(
        ICoreWebView2* /*sender*/,
        ICoreWebView2WebMessageReceivedEventArgs* args) override {
        if (!state_ || !state_->dispatcher || !args) return S_OK;

        LPWSTR msg_raw = nullptr;
        if (FAILED(args->TryGetWebMessageAsString(&msg_raw)) || !msg_raw) {
            return S_OK;
        }
        std::string payload = wide_to_utf8(msg_raw);
        ::CoTaskMemFree(msg_raw);

        state_->enqueue_ipc(std::move(payload));
        return S_OK;
    }

private:
    std::atomic<long> ref_count_{1};
    DesktopWindowState* state_;
};

class ControllerCompletedHandler final : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
    explicit ControllerCompletedHandler(DesktopWindowState* state) : state_(state) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == IID_IUnknown ||
            riid == __uuidof(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
            *ppvObject = static_cast<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(ref_count_.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = static_cast<ULONG>(ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* controller) override {
        if (SUCCEEDED(result) && controller && state_ && state_->hwnd) {
            state_->controller = controller;
            state_->controller->AddRef();
            if (SUCCEEDED(controller->get_CoreWebView2(&state_->webview)) && state_->webview) {
                ICoreWebView2Settings* settings = nullptr;
                if (SUCCEEDED(state_->webview->get_Settings(&settings)) && settings) {
                    settings->put_IsStatusBarEnabled(FALSE);
                    settings->put_AreDefaultContextMenusEnabled(TRUE);
                    settings->put_AreDevToolsEnabled(TRUE);
                    settings->put_IsWebMessageEnabled(TRUE);
                    settings->Release();
                }

                // Intercept https://lais.local/* directly in-process (zero HTTP server).
                state_->webview->AddWebResourceRequestedFilter(
                    L"https://lais.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

                EventRegistrationToken res_token{};
                auto* res_handler = new WebResourceRequestedHandler(state_);
                state_->webview->add_WebResourceRequested(res_handler, &res_token);
                res_handler->Release();

                EventRegistrationToken msg_token{};
                auto* msg_handler = new WebMessageReceivedHandler(state_);
                state_->webview->add_WebMessageReceived(msg_handler, &msg_token);
                msg_handler->Release();

                state_->webview_attached = true;
                state_->resize_webview();
                state_->webview->Navigate(L"https://lais.local/");
            }
        } else if (state_) {
            state_->status_text = L"Microsoft Edge WebView2 Runtime is required for the LAIS desktop window.\n"
                                  L"Install WebView2 Runtime or run 'LAIS.exe --cli' for terminal mode.";
            if (state_->hwnd) ::InvalidateRect(state_->hwnd, nullptr, TRUE);
        }
        return S_OK;
    }

private:
    std::atomic<long> ref_count_{1};
    DesktopWindowState* state_;
};

class EnvironmentCompletedHandler final : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
    explicit EnvironmentCompletedHandler(DesktopWindowState* state) : state_(state) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == IID_IUnknown ||
            riid == __uuidof(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
            *ppvObject = static_cast<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(ref_count_.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = static_cast<ULONG>(ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Environment* env) override {
        if (SUCCEEDED(result) && env && state_ && state_->hwnd) {
            state_->env = env;
            state_->env->AddRef();
            auto* ctrl_handler = new ControllerCompletedHandler(state_);
            env->CreateCoreWebView2Controller(state_->hwnd, ctrl_handler);
            ctrl_handler->Release();
        } else if (state_) {
            state_->status_text = L"Microsoft Edge WebView2 Runtime is required for the LAIS desktop window.\n"
                                  L"Install WebView2 Runtime or run 'LAIS.exe --cli' for terminal mode.";
            if (state_->hwnd) ::InvalidateRect(state_->hwnd, nullptr, TRUE);
        }
        return S_OK;
    }

private:
    std::atomic<long> ref_count_{1};
    DesktopWindowState* state_;
};

#endif // LAIS_HAS_WEBVIEW2

LRESULT CALLBACK desktop_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* state = reinterpret_cast<DesktopWindowState*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }
        case WM_SIZE:
            if (state) state->resize_webview();
            return 0;
        case kWmAppBridgeReply: {
            auto* reply = reinterpret_cast<std::string*>(lparam);
            if (reply) {
                if (state && !state->closing.load(std::memory_order_acquire)) {
                    state->post_json_to_ui(*reply);
                }
                delete reply;
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = ::BeginPaint(hwnd, &ps);
            RECT rc{};
            ::GetClientRect(hwnd, &rc);
            HBRUSH bg = ::CreateSolidBrush(RGB(18, 18, 22));
            ::FillRect(hdc, &rc, bg);
            ::DeleteObject(bg);

            if (state && !state->webview_attached) {
                ::SetBkMode(hdc, TRANSPARENT);
                ::SetTextColor(hdc, RGB(235, 238, 245));
                HFONT font = ::CreateFontW(
                    -18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
                HGDIOBJ old_font = ::SelectObject(hdc, font);
                std::wstring msg_text = L"LAIS — Local AI Studio\n\n" + state->status_text;
                ::DrawTextW(hdc, msg_text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                ::SelectObject(hdc, old_font);
                ::DeleteObject(font);
            }
            ::EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CLOSE:
            ::DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (state) state->release_webview();
            ::PostQuitMessage(0);
            return 0;
        default:
            return ::DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

} // namespace

int run_windows_desktop_app(const Config& cfg) {
    enable_per_monitor_dpi_v2();

    HRESULT com_hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool com_initialized = SUCCEEDED(com_hr);

    InferenceCoordinator coordinator(cfg);
    LocalApiDispatcher dispatcher(cfg, coordinator);

    DesktopWindowState state;
    state.cfg = cfg;
    state.dispatcher = &dispatcher;
    fs::path wv2_dir = fs::path(cfg.cache_dir) / "webview2";
    std::error_code ec;
    fs::create_directories(wv2_dir, ec);
    state.user_data_dir = utf8_to_wide(wv2_dir.string());
    state.status_text = L"Initializing local AI studio...";

    HINSTANCE hinst = ::GetModuleHandleW(nullptr);
    const wchar_t* kClassName = L"LAIS_Desktop_MainWindow";

    HICON h_icon_big = static_cast<HICON>(::LoadImageW(
        hinst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    HICON h_icon_sm = static_cast<HICON>(::LoadImageW(
        hinst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = desktop_wnd_proc;
    wc.hInstance = hinst;
    wc.hIcon = h_icon_big;
    wc.hIconSm = h_icon_sm;
    wc.hCursor = ::LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClassName;
    ::RegisterClassExW(&wc);

    const int width = 1380;
    const int height = 880;
    const int screen_w = ::GetSystemMetrics(SM_CXSCREEN);
    const int screen_h = ::GetSystemMetrics(SM_CYSCREEN);
    const int pos_x = std::max(40, (screen_w - width) / 2);
    const int pos_y = std::max(30, (screen_h - height) / 2);

    HWND hwnd = ::CreateWindowExW(
        0,
        kClassName,
        L"LAIS",
        WS_OVERLAPPEDWINDOW,
        pos_x, pos_y, width, height,
        nullptr, nullptr, hinst, &state);

    if (!hwnd) {
        if (com_initialized) ::CoUninitialize();
        return 1;
    }

    state.hwnd = hwnd;
    ::SetWindowTextW(hwnd, L"LAIS");
    if (h_icon_big) ::SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(h_icon_big));
    if (h_icon_sm)  ::SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(h_icon_sm));
    state.start_ipc_pool(4);
    apply_windows11_mica_theme(hwnd);
    ::ShowWindow(hwnd, SW_SHOW);
    ::UpdateWindow(hwnd);

#ifdef LAIS_HAS_WEBVIEW2
    auto* env_handler = new EnvironmentCompletedHandler(&state);
    HRESULT hr = ::CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        state.user_data_dir.empty() ? nullptr : state.user_data_dir.c_str(),
        nullptr,
        env_handler);
    env_handler->Release();
    if (FAILED(hr)) {
        state.status_text = L"Microsoft Edge WebView2 Runtime is required for the LAIS desktop window.\n"
                            L"Install WebView2 Runtime or run 'LAIS.exe --cli' for terminal mode.";
        ::InvalidateRect(hwnd, nullptr, TRUE);
    }
#else
    state.status_text = L"Built without WebView2 static SDK.\n"
                        L"Re-run build.bat with internet access to link WebView2, or run 'LAIS.exe --cli'.";
    ::InvalidateRect(hwnd, nullptr, TRUE);
#endif

    MSG msg{};
    while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }

    g_shutdown_requested.store(true, std::memory_order_relaxed);
    state.stop_ipc_pool();

    if (com_initialized) ::CoUninitialize();
    return 0;
}

} // namespace lais

#endif // _WIN32
