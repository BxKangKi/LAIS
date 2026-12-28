// ==============================================================================
// LAIS (Local AI Studio) v3.7.0 - Single-Binary Ubuntu GTK3 + WebKitGTK Host
// (Zero listening HTTP server; 100% local in-process IPC + direct local file I/O)
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "linux_desktop.hpp"
#include "local_bridge.hpp"
#include "webui.hpp"
#include <condition_variable>
#include <queue>

#ifndef _WIN32

#ifdef LAIS_HAS_WEBKITGTK
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#include <JavaScriptCore/JavaScript.h>
#endif

namespace lais {

bool can_launch_linux_desktop() {
#ifdef LAIS_HAS_WEBKITGTK
    const char* display = std::getenv("DISPLAY");
    const char* wayland = std::getenv("WAYLAND_DISPLAY");
    return (display && *display) || (wayland && *wayland);
#else
    return false;
#endif
}

#ifdef LAIS_HAS_WEBKITGTK

namespace {

struct LinuxDesktopState {
    Config cfg;
    LocalApiDispatcher* dispatcher = nullptr;
    WebKitWebView* webview = nullptr;
    std::atomic<bool> closing{false};
    std::mutex ipc_mu;
    std::condition_variable ipc_cv;
    std::queue<std::string> ipc_queue;
    std::vector<std::thread> ipc_workers;

    void start_ipc_pool(std::size_t n_threads = 4);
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
};

struct IdleReplyPayload {
    LinuxDesktopState* state;
    std::string reply_json;
};

gboolean deliver_reply_on_main_thread(gpointer user_data) {
    auto* data = static_cast<IdleReplyPayload*>(user_data);
    if (data && data->state && data->state->webview && !data->state->closing.load(std::memory_order_acquire)) {
        std::string js = "window.__laisOnBridgeResponse(" + data->reply_json + ");";
#if WEBKIT_CHECK_VERSION(2, 40, 0)
        webkit_web_view_evaluate_javascript(
            data->state->webview, js.c_str(), static_cast<gssize>(js.size()),
            nullptr, nullptr, nullptr, nullptr, nullptr);
#else
        webkit_web_view_run_javascript(data->state->webview, js.c_str(), nullptr, nullptr, nullptr);
#endif
    }
    delete data;
    return G_SOURCE_REMOVE;
}

void LinuxDesktopState::start_ipc_pool(std::size_t n_threads) {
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
                if (!closing.load(std::memory_order_acquire)) {
                    auto* idle = new IdleReplyPayload{this, std::move(reply)};
                    g_idle_add(deliver_reply_on_main_thread, idle);
                }
            }
        });
    }
}

void on_lais_uri_scheme(WebKitURISchemeRequest* request, gpointer user_data) {
    auto* state = static_cast<LinuxDesktopState*>(user_data);
    const char* raw_uri = webkit_uri_scheme_request_get_uri(request);
    std::string uri = raw_uri ? raw_uri : "";

    constexpr std::string_view kOrigin = "lais://local";
    std::string rel = (uri.rfind(kOrigin, 0) == 0) ? uri.substr(kOrigin.size()) : "/";
    std::size_t qpos = rel.find('?');
    if (qpos != std::string::npos) rel = rel.substr(0, qpos);

    if (rel.empty() || rel == "/" || rel == "/index.html") {
        const std::string& html = get_webui_html();
        const gsize len = static_cast<gsize>(html.size());
        GInputStream* stream = g_memory_input_stream_new_from_data(html.data(), static_cast<gssize>(len), nullptr);
        webkit_uri_scheme_request_finish(request, stream, static_cast<gint64>(len), "text/html; charset=utf-8");
        g_object_unref(stream);
        return;
    }

    if (rel.rfind("/media/", 0) == 0 && state) {
        fs::path fpath = state->dispatcher
            ? state->dispatcher->resolve_media_path(rel.substr(7))
            : (fs::path(state->cfg.media_out_dir) / fs::path(rel.substr(7)).filename());
        std::string fname = fpath.filename().string();
        std::error_code ec;
        if (!fname.empty() && fs::exists(fpath, ec) && fs::is_regular_file(fpath, ec)) {
            GFile* file = g_file_new_for_path(fpath.c_str());
            GError* err = nullptr;
            GFileInputStream* fstream = g_file_read(file, nullptr, &err);
            g_object_unref(file);
            if (fstream) {
                std::string mime = LocalApiDispatcher::mime_for_filename(fname);
                const auto fsize = static_cast<gint64>(fs::file_size(fpath, ec));
                webkit_uri_scheme_request_finish(request, G_INPUT_STREAM(fstream), ec ? -1 : fsize, mime.c_str());
                g_object_unref(fstream);
                return;
            }
            if (err) g_error_free(err);
        }
    }

    GError* not_found = g_error_new_literal(g_quark_from_static_string("lais"), 404, "Not found");
    webkit_uri_scheme_request_finish_error(request, not_found);
    g_error_free(not_found);
}

void on_script_message_received(
    WebKitUserContentManager* /*manager*/,
    WebKitJavascriptResult* js_result,
    gpointer user_data) {
    auto* state = static_cast<LinuxDesktopState*>(user_data);
    if (!state || !state->dispatcher || !js_result) return;

    JSCValue* val = webkit_javascript_result_get_js_value(js_result);
    if (!val || !jsc_value_is_string(val)) return;

    char* cstr = jsc_value_to_string(val);
    if (!cstr) return;
    std::string payload(cstr);
    g_free(cstr);

    state->enqueue_ipc(std::move(payload));
}

void on_window_destroy(GtkWidget* /*widget*/, gpointer user_data) {
    auto* state = static_cast<LinuxDesktopState*>(user_data);
    if (state) {
        state->closing.store(true, std::memory_order_release);
    }
    gtk_main_quit();
}

} // namespace

int run_linux_desktop_app(const Config& cfg) {
    int fake_argc = 0;
    char** fake_argv = nullptr;
    if (!gtk_init_check(&fake_argc, &fake_argv)) {
        return 1;
    }

    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", TRUE, nullptr);

    InferenceCoordinator coordinator(cfg);
    LocalApiDispatcher dispatcher(cfg, coordinator);

    LinuxDesktopState state;
    state.cfg = cfg;
    state.dispatcher = &dispatcher;
    state.start_ipc_pool(4);

    WebKitWebContext* ctx = webkit_web_context_get_default();
    webkit_web_context_register_uri_scheme(ctx, "lais", on_lais_uri_scheme, &state, nullptr);

    WebKitUserContentManager* ucm = webkit_user_content_manager_new();
    webkit_user_content_manager_register_script_message_handler(ucm, "lais");
    g_signal_connect(ucm, "script-message-received::lais", G_CALLBACK(on_script_message_received), &state);

    WebKitWebView* webview = WEBKIT_WEB_VIEW(webkit_web_view_new_with_user_content_manager(ucm));
    g_object_unref(ucm);
    state.webview = webview;

    WebKitSettings* settings = webkit_web_view_get_settings(webview);
    webkit_settings_set_enable_developer_extras(settings, TRUE);
    webkit_settings_set_enable_javascript(settings, TRUE);

    GtkWidget* window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "LAIS — Local AI Studio");
    gtk_window_set_default_size(GTK_WINDOW(window), 1380, 880);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(on_window_destroy), &state);

    gtk_container_add(GTK_CONTAINER(window), GTK_WIDGET(webview));
    webkit_web_view_load_uri(webview, "lais://local/");
    gtk_widget_show_all(window);

    gtk_main();

    g_shutdown_requested.store(true, std::memory_order_relaxed);
    state.stop_ipc_pool();
    return 0;
}

#else

int run_linux_desktop_app(const Config& /*cfg*/) {
    return 1;
}

#endif // LAIS_HAS_WEBKITGTK

} // namespace lais

#endif // !_WIN32
