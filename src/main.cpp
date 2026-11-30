// ==============================================================================
// LAIS (Local AI Studio) v3.7.0 - Single-Binary Local Desktop & CLI Entrypoint
// (Zero listening HTTP server; identical local UX on Windows and Ubuntu)
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "common.hpp"
#include "line_editor.hpp"
#include "win_desktop.hpp"
#include "linux_desktop.hpp"

namespace lais {

#ifdef _WIN32
static void attach_windows_console_if_needed(bool alloc_if_missing) {
    bool has_console = (::GetConsoleWindow() != nullptr);
    if (!has_console) {
        if (::AttachConsole(ATTACH_PARENT_PROCESS)) {
            has_console = true;
        } else if (alloc_if_missing && ::AllocConsole()) {
            has_console = true;
        }
    }
    if (!has_console) return;

    FILE* fp = nullptr;
    HANDLE h_out = ::GetStdHandle(STD_OUTPUT_HANDLE);
    if (!h_out || h_out == INVALID_HANDLE_VALUE) {
        (void)::freopen_s(&fp, "CONOUT$", "w", stdout);
    }
    HANDLE h_err = ::GetStdHandle(STD_ERROR_HANDLE);
    if (!h_err || h_err == INVALID_HANDLE_VALUE) {
        (void)::freopen_s(&fp, "CONOUT$", "w", stderr);
    }
    HANDLE h_in = ::GetStdHandle(STD_INPUT_HANDLE);
    if (!h_in || h_in == INVALID_HANDLE_VALUE) {
        (void)::freopen_s(&fp, "CONIN$", "r", stdin);
    }
    std::ios::sync_with_stdio(true);

    ::SetConsoleOutputCP(CP_UTF8);
    ::SetConsoleCP(CP_UTF8);
    h_out = ::GetStdHandle(STD_OUTPUT_HANDLE);
    if (h_out != INVALID_HANDLE_VALUE && h_out != nullptr) {
        DWORD mode = 0;
        if (::GetConsoleMode(h_out, &mode)) {
            ::SetConsoleMode(h_out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
    }
}
#endif

static int run_interactive_shell(Config& cfg, const char* argv0) {
    g_in_interactive_repl.store(true, std::memory_order_relaxed);
    std::cout << "\033[1;36m==============================================================================\033[0m\n"
              << "\033[1;36m LAIS (Local AI Studio) v" << LAIS_VERSION << " - Local C++20 Multimodal AI Studio\033[0m\n"
              << "\033[1;36m==============================================================================\033[0m\n"
              << "  Unified Directory : " << cfg.lais_dir << " (models, engines, configs, data, chats)\n"
              << "  Quick Commands    : setup | status | models | install <model> | uninstall <model>\n"
              << "                      purge | clear | help | exit\n"
              << "------------------------------------------------------------------------------\n";

    std::vector<std::string> mem_history = cfg.load_command_history_lines();
    std::string line;
    while (read_interactive_line(line, mem_history)) {
        std::string trimmed = trim_copy(line);
        if (trimmed.empty()) continue;

        cfg.append_command_history(trimmed);
        mem_history.push_back(trimmed);

        auto tokens = split_command_tokens(trimmed);
        bool should_exit = false;
        execute_command(cfg, tokens, argv0, should_exit);
        if (should_exit) break;
    }
    g_in_interactive_repl.store(false, std::memory_order_relaxed);
    return 0;
}

} // namespace lais

int main(int argc, char** argv) {
    using namespace lais;

    const bool wants_cli_repl = (argc == 2 && (to_lower_ascii(argv[1]) == "--cli" || to_lower_ascii(argv[1]) == "cli"));

#ifdef _WIN32
    struct WsaGuard {
        bool active = false;
        WsaGuard() { WSADATA wsa{}; active = (::WSAStartup(MAKEWORD(2, 2), &wsa) == 0); }
        ~WsaGuard() { if (active) ::WSACleanup(); }
    } wsa_guard;

    if (argc > 1) {
        attach_windows_console_if_needed(wants_cli_repl);
    }

    ::SetConsoleCtrlHandler([](DWORD ctrl_type) -> BOOL {
        if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT ||
            ctrl_type == CTRL_CLOSE_EVENT || ctrl_type == CTRL_SHUTDOWN_EVENT) {
            handle_termination_signal(SIGINT);
            return TRUE;
        }
        return FALSE;
    }, TRUE);
#else
    std::signal(SIGPIPE, SIG_IGN);
    if (::geteuid() == 0) {
        log_err("Please run LAIS as your normal user (without sudo); sudo will be requested only when needed.");
        return 1;
    }
#endif
    std::signal(SIGINT,  handle_termination_signal);
    std::signal(SIGTERM, handle_termination_signal);

    Config cfg = Config::from_env(argv[0]);

#ifdef _WIN32
    {
        const char* old_path = std::getenv("PATH");
        std::string new_path = cfg.bin_dir + ";" + (old_path ? old_path : "");
        set_env_var("PATH", new_path.c_str());
    }
#else
    {
        const char* old_path = std::getenv("PATH");
        std::string new_path = cfg.bin_dir + ":/usr/local/cuda/bin:/usr/lib/wsl/lib:" + (old_path ? old_path : "/usr/bin:/bin");
        set_env_var("PATH", new_path.c_str());

        const char* old_ld = std::getenv("LD_LIBRARY_PATH");
        std::string new_ld = cfg.bin_dir + ":/usr/lib/wsl/lib:/usr/local/cuda/lib64" +
                             (old_ld && *old_ld ? (std::string(":") + old_ld) : "");
        set_env_var("LD_LIBRARY_PATH", new_ld.c_str());
    }
#endif
    if (argc < 2 || to_lower_ascii(argv[1]) != "reset") {
        sync_existing_global_binaries(cfg, argv[0]);
        extract_embedded_engines(cfg, argv[0]);
    }

    if (argc == 1) {
#ifdef _WIN32
        return run_windows_desktop_app(cfg);
#else
        if (can_launch_linux_desktop()) {
            return run_linux_desktop_app(cfg);
        }
        return run_interactive_shell(cfg, argv[0]);
#endif
    }

    if (wants_cli_repl) {
        return run_interactive_shell(cfg, argv[0]);
    }

    std::vector<std::string> tokens;
    std::ostringstream joined;
    for (int i = 1; i < argc; ++i) {
        tokens.emplace_back(argv[i]);
        if (i > 1) joined << " ";
        joined << argv[i];
    }
    cfg.append_command_history(joined.str());
    bool should_exit = false;
    return execute_command(cfg, tokens, argv[0], should_exit) ? 0 : 1;
}
