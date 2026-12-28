// ==============================================================================
// LAIS (Local AI Studio) v3.7.3 - Common Utilities, JSON, Config & ChatStore
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "common.hpp"
#include "default_configs.hpp"
#ifndef _WIN32
#include <cerrno>
#include <spawn.h>
extern char** environ;
#endif

namespace lais {

std::atomic<bool> g_shutdown_requested{false};
std::atomic<bool> g_in_interactive_repl{false};

static thread_local std::shared_ptr<GenerationState> generation_state;

bool GenerationState::request_cancel() {
    std::lock_guard<std::mutex> lock(commit_mu);
    if (finished.load()) return false;
    cancelled.store(true);
    return true;
}

void GenerationState::finish() {
    std::lock_guard<std::mutex> lock(commit_mu);
    finished.store(true);
}

std::shared_ptr<GenerationState> current_generation() { return generation_state; }
bool generation_cancelled() { return generation_state && generation_state->cancelled.load(); }
void generation_checkpoint() {
    if (generation_cancelled()) throw GenerationCancelled{};
}
GenerationScope::GenerationScope(std::shared_ptr<GenerationState> state)
    : previous_(std::move(generation_state)) { generation_state = std::move(state); }
GenerationScope::~GenerationScope() { generation_state = std::move(previous_); }

void close_socket(socket_t s) {
#ifdef _WIN32
    if (s != INVALID_SOCKET) ::closesocket(s);
#else
    if (s >= 0) ::close(s);
#endif
}

void set_env_var(const char* name, const char* value) {
#ifdef _WIN32
    ::_putenv_s(name, value);
#else
    ::setenv(name, value, 1);
#endif
}

pid_t get_current_pid() {
#ifdef _WIN32
    return static_cast<pid_t>(::GetCurrentProcessId());
#else
    return ::getpid();
#endif
}

#ifdef _WIN32
static int run_hidden_windows_cmd(const std::string& cmd, std::string* output, bool quiet) {
    HANDLE read_pipe = nullptr;
    HANDLE write_pipe = nullptr;
    HANDLE nul_handle = INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    if (output) {
        if (!::CreatePipe(&read_pipe, &write_pipe, &sa, 0)) return -1;
        ::SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);
        nul_handle = ::CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdInput  = (nul_handle != INVALID_HANDLE_VALUE) ? nul_handle : nullptr;
        si.hStdOutput = write_pipe;
        si.hStdError  = quiet ? ((nul_handle != INVALID_HANDLE_VALUE) ? nul_handle : write_pipe) : write_pipe;
    } else if (quiet || ::GetConsoleWindow() == nullptr) {
        nul_handle = ::CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (nul_handle != INVALID_HANDLE_VALUE) {
            si.dwFlags |= STARTF_USESTDHANDLES;
            si.hStdInput  = nul_handle;
            si.hStdOutput = nul_handle;
            si.hStdError  = nul_handle;
        }
    }

    const char* shell = std::getenv("COMSPEC");
    std::string line = shell_quote(shell && *shell ? shell : "C:\\Windows\\System32\\cmd.exe") +
                       " /D /S /C \"" + cmd + "\"";
    PROCESS_INFORMATION pi{};
    BOOL ok = ::CreateProcessA(
        nullptr, line.data(), nullptr, nullptr,
        (si.dwFlags & STARTF_USESTDHANDLES) ? TRUE : FALSE,
        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);

    if (write_pipe) ::CloseHandle(write_pipe);
    if (nul_handle != INVALID_HANDLE_VALUE) ::CloseHandle(nul_handle);
    if (!ok) {
        if (read_pipe) ::CloseHandle(read_pipe);
        return -1;
    }

    if (output && read_pipe) {
        char buf[4096];
        DWORD n = 0;
        while (::ReadFile(read_pipe, buf, sizeof(buf), &n, nullptr) && n > 0) {
            output->append(buf, n);
        }
        ::CloseHandle(read_pipe);
    }

    ::WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    int rc = ::GetExitCodeProcess(pi.hProcess, &exit_code) ? static_cast<int>(exit_code) : -1;
    ::CloseHandle(pi.hThread);
    ::CloseHandle(pi.hProcess);
    return rc;
}
#endif

const char* null_stderr_redirect() {
#ifdef _WIN32
    return " 2>NUL";
#else
    return " 2>/dev/null";
#endif
}

const char* null_all_redirect() {
#ifdef _WIN32
    return " >NUL 2>&1";
#else
    return " >/dev/null 2>&1";
#endif
}

const char* exe_suffix() {
#ifdef _WIN32
    return ".exe";
#else
    return "";
#endif
}

fs::path get_self_exe_path(const char* argv0) {
    std::error_code ec;
#ifdef _WIN32
    char buf[4096] = {0};
    DWORD len = ::GetModuleFileNameA(nullptr, buf, static_cast<DWORD>(sizeof(buf)));
    if (len > 0 && len < sizeof(buf)) {
        return fs::path(buf);
    }
#else
    if (fs::exists("/proc/self/exe", ec)) {
        fs::path p = fs::read_symlink("/proc/self/exe", ec);
        if (!ec && !p.empty()) return p;
    }
#endif
    if (argv0 && *argv0) {
        fs::path p = fs::absolute(fs::path(argv0), ec);
        if (!ec && fs::exists(p, ec)) return p;
    }
    return {};
}

void handle_termination_signal(int sig) {
    if (sig == SIGINT && g_in_interactive_repl.load(std::memory_order_relaxed)) {
        return;
    }
    g_shutdown_requested.store(true, std::memory_order_relaxed);
}

void log_info(std::string_view msg) {
    std::cout << "\033[1;34m[LAIS INFO]\033[0m " << msg << std::endl;
}
void log_ok(std::string_view msg) {
    std::cout << "\033[1;32m[LAIS  OK ]\033[0m " << msg << std::endl;
}
void log_warn(std::string_view msg) {
    std::cout << "\033[1;33m[LAIS WARN]\033[0m " << msg << std::endl;
}
void log_err(std::string_view msg) {
    std::cerr << "\033[1;31m[LAIS ERR ]\033[0m " << msg << std::endl;
}

std::string trim_copy(std::string_view sv) {
    std::size_t first = 0;
    while (first < sv.size() && std::isspace(static_cast<unsigned char>(sv[first]))) ++first;
    std::size_t last = sv.size();
    while (last > first && std::isspace(static_cast<unsigned char>(sv[last - 1]))) --last;
    return std::string(sv.substr(first, last - first));
}

std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string shell_quote(std::string_view arg) {
#ifdef _WIN32
    std::string out = "\"";
    for (char c : arg) {
        if (c == '"') out += "\\\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
#else
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
#endif
}

std::vector<std::string> split_command_tokens(std::string_view line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool in_single = false;
    bool in_double = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '\'' && !in_double) {
            in_single = !in_single;
        } else if (c == '"' && !in_single) {
            in_double = !in_double;
        } else if (std::isspace(static_cast<unsigned char>(c)) && !in_single && !in_double) {
            if (!cur.empty()) {
                tokens.push_back(std::move(cur));
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) tokens.push_back(std::move(cur));
    return tokens;
}

std::string current_timestamp_iso() {
    std::time_t now = std::time(nullptr);
    std::tm tm_val{};
#ifdef _WIN32
    ::localtime_s(&tm_val, &now);
#else
    ::localtime_r(&now, &tm_val);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_val);
    return std::string(buf);
}

bool contains_non_ascii(std::string_view sv) {
    for (unsigned char c : sv) {
        if (c >= 0x80) return true;
    }
    return false;
}

bool contains_explicit_nsfw_intent(std::string_view sv) {
    std::string low = to_lower_ascii(sv);
    static const std::vector<std::string_view> kKeywords = {
        "nsfw", "nude", "nudity", "naked", "topless", "erotic", "porn", "sex",
        "sexual", "nipple", "breasts", "boobs", "pussy", "penis", "hentai",
        "lewd", "undressed", "strip", "lingerie", "fetish", "bdsm",
        "나체", "누드", "알몸", "전라", "반라", "가슴 노출", "성인", "야한",
        "야동", "섹스", "성교", "에로", "19금", "음란", "벗은", "노출"
    };
    for (std::string_view kw : kKeywords) {
        if (low.find(kw) != std::string::npos) return true;
    }
    return false;
}

int64_t generate_random_seed() {
    static std::mutex s_mu;
    std::lock_guard<std::mutex> lk(s_mu);
    static std::mt19937_64 s_rng(
        static_cast<uint64_t>(std::random_device{}()) ^
        (static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count()) << 1));
    std::uniform_int_distribution<int64_t> dist(100000, 2147483646);
    return dist(s_rng);
}

std::string base64_encode_bytes(std::string_view input) {
    static constexpr char kTbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((input.size() + 2) / 3) * 4);
    std::size_t i = 0;
    while (i + 3 <= input.size()) {
        uint32_t v = (static_cast<uint32_t>(static_cast<unsigned char>(input[i])) << 16) |
                     (static_cast<uint32_t>(static_cast<unsigned char>(input[i + 1])) << 8) |
                     static_cast<uint32_t>(static_cast<unsigned char>(input[i + 2]));
        out.push_back(kTbl[(v >> 18) & 0x3F]);
        out.push_back(kTbl[(v >> 12) & 0x3F]);
        out.push_back(kTbl[(v >> 6) & 0x3F]);
        out.push_back(kTbl[v & 0x3F]);
        i += 3;
    }
    if (i < input.size()) {
        uint32_t v = static_cast<uint32_t>(static_cast<unsigned char>(input[i])) << 16;
        if (i + 1 < input.size()) {
            v |= static_cast<uint32_t>(static_cast<unsigned char>(input[i + 1])) << 8;
        }
        out.push_back(kTbl[(v >> 18) & 0x3F]);
        out.push_back(kTbl[(v >> 12) & 0x3F]);
        out.push_back(i + 1 < input.size() ? kTbl[(v >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

std::string base64_decode_bytes(std::string_view input) {
    // Strip optional data URI prefix (e.g. "data:application/zip;base64,...")
    std::size_t comma = input.find(',');
    if (comma != std::string_view::npos && comma < 128 && input.substr(0, 5) == "data:") {
        input = input.substr(comma + 1);
    }
    static const int8_t kTable[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::string out;
    out.reserve((input.size() * 3) / 4);
    int val = 0, valb = -8;
    for (unsigned char c : input) {
        if (c == '=') break;
        int8_t d = kTable[c];
        if (d < 0) continue;
        val = (val << 6) + d;
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<char>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

// Use a private process group/job so Stop also ends descendants (curl, CUDA
// generators and converters). A temporary file avoids a full stdout pipe blocking
// cancellation. CLI commands outside a generation retain their original behavior.
static int run_generation_command(const std::string& cmd, std::string* output) {
    generation_checkpoint();
    auto close_file = [](FILE* file) { std::fclose(file); };
    std::unique_ptr<FILE, decltype(close_file)> capture(output ? std::tmpfile() : nullptr, close_file);
    if (output && !capture) return -1;
    int result = -1;
    bool cancelled = false;
#ifdef _WIN32
    HANDLE job = ::CreateJobObjectA(nullptr, nullptr);
    if (!job) return -1;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!::SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        ::CloseHandle(job);
        return -1;
    }
    HANDLE out_handle = nullptr;
    if (capture) {
        HANDLE original = reinterpret_cast<HANDLE>(::_get_osfhandle(::_fileno(capture.get())));
        if (!::DuplicateHandle(::GetCurrentProcess(), original, ::GetCurrentProcess(),
                               &out_handle, 0, TRUE, DUPLICATE_SAME_ACCESS)) {
            ::CloseHandle(job);
            return -1;
        }
    }
    HANDLE nul_handle = INVALID_HANDLE_VALUE;
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    if (out_handle) {
        SECURITY_ATTRIBUTES nul_sa{};
        nul_sa.nLength = sizeof(nul_sa);
        nul_sa.bInheritHandle = TRUE;
        nul_handle = ::CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, &nul_sa,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        HANDLE h_in  = ::GetStdHandle(STD_INPUT_HANDLE);
        HANDLE h_err = ::GetStdHandle(STD_ERROR_HANDLE);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput  = (h_in  && h_in  != INVALID_HANDLE_VALUE) ? h_in  : nul_handle;
        si.hStdOutput = out_handle;
        si.hStdError  = (h_err && h_err != INVALID_HANDLE_VALUE) ? h_err : out_handle;
    }
    const char* shell = std::getenv("COMSPEC");
    std::string line = shell_quote(shell && *shell ? shell : "C:\\Windows\\System32\\cmd.exe") +
                       " /D /S /C \"" + cmd + "\"";
    PROCESS_INFORMATION pi{};
    BOOL ok = ::CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE,
                               CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (out_handle) ::CloseHandle(out_handle);
    if (nul_handle != INVALID_HANDLE_VALUE) ::CloseHandle(nul_handle);
    if (!ok) { ::CloseHandle(job); return -1; }
    if (!::AssignProcessToJobObject(job, pi.hProcess) || ::ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
        ::TerminateProcess(pi.hProcess, 1);
        ::WaitForSingleObject(pi.hProcess, INFINITE);
    } else {
        while (::WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) {
            if (generation_cancelled()) {
                cancelled = true;
                ::TerminateJobObject(job, 1);
                ::WaitForSingleObject(pi.hProcess, INFINITE);
                break;
            }
        }
        DWORD exit_code = 1;
        if (::GetExitCodeProcess(pi.hProcess, &exit_code)) result = static_cast<int>(exit_code);
    }
    ::CloseHandle(pi.hThread);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(job);
#else
    posix_spawnattr_t attr;
    posix_spawn_file_actions_t actions;
    ::posix_spawnattr_init(&attr);
    ::posix_spawn_file_actions_init(&actions);
    ::posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    ::posix_spawnattr_setpgroup(&attr, 0);
    if (capture) ::posix_spawn_file_actions_adddup2(&actions, ::fileno(capture.get()), STDOUT_FILENO);
    char* args[] = {const_cast<char*>("sh"), const_cast<char*>("-c"), const_cast<char*>(cmd.c_str()), nullptr};
    pid_t child = -1;
    const int spawn_rc = ::posix_spawn(&child, "/bin/sh", &actions, &attr, args, environ);
    ::posix_spawn_file_actions_destroy(&actions);
    ::posix_spawnattr_destroy(&attr);
    if (spawn_rc != 0) return -1;
    int status = 0;
    for (;;) {
        pid_t done = ::waitpid(child, &status, WNOHANG);
        if (done == child) {
            result = WIFEXITED(status) ? WEXITSTATUS(status) : status;
            break;
        }
        if (done < 0 && errno != EINTR) break;
        if (generation_cancelled()) {
            cancelled = true;
            ::kill(-child, SIGKILL);
            while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {}
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
#endif
    if (cancelled) throw GenerationCancelled{};
    generation_checkpoint();
    if (capture) {
        std::rewind(capture.get());
        char buffer[4096];
        for (std::size_t n; (n = std::fread(buffer, 1, sizeof(buffer), capture.get())) != 0;)
            output->append(buffer, n);
    }
    return result;
}

std::string capture_cmd(const std::string& cmd) {
    if (current_generation()) {
        std::string output;
        run_generation_command(cmd, &output);
        return trim_copy(output);
    }
#ifdef _WIN32
    std::string result;
    run_hidden_windows_cmd(cmd, &result, false);
    return trim_copy(result);
#else
    FILE* pipe = ::popen(cmd.c_str(), "r");
    if (!pipe) return {};
    std::string result;
    char buf[4096];
    while (std::fgets(buf, sizeof(buf), pipe) != nullptr) {
        result.append(buf);
    }
    ::pclose(pipe);
    return trim_copy(result);
#endif
}

int run_cmd(const std::string& cmd, bool quiet) {
    std::string full = quiet ? (cmd + null_stderr_redirect()) : cmd;
    if (current_generation()) return run_generation_command(full, nullptr);
#ifdef _WIN32
    return run_hidden_windows_cmd(full, nullptr, quiet);
#else
    int rc = std::system(full.c_str());
    if (rc == -1) return -1;
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : rc;
#endif
}

bool command_exists(std::string_view tool) {
#ifdef _WIN32
    std::string t(tool);
    if (t.empty()) return false;
    char found[MAX_PATH] = {0};
    if (::SearchPathA(nullptr, t.c_str(), ".exe", MAX_PATH, found, nullptr) > 0) return true;
    if (::SearchPathA(nullptr, t.c_str(), ".cmd", MAX_PATH, found, nullptr) > 0) return true;
    if (::SearchPathA(nullptr, t.c_str(), ".bat", MAX_PATH, found, nullptr) > 0) return true;
    return ::SearchPathA(nullptr, t.c_str(), nullptr, MAX_PATH, found, nullptr) > 0;
#else
    std::string cmd = "command -v " + shell_quote(tool) + null_all_redirect();
    return std::system(cmd.c_str()) == 0;
#endif
}

bool can_run_sudo() {
#ifdef _WIN32
    return false;
#else
    if (::geteuid() == 0) return true;
    if (!command_exists("sudo")) return false;
    if (std::system("sudo -n true >/dev/null 2>&1") == 0) return true;
    return ::isatty(STDIN_FILENO) == 1;
#endif
}

bool write_file_atomic(const fs::path& path, std::string_view content, int mode) {
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
    }
    fs::path tmp = path.string() + ".tmp." + std::to_string(get_current_pid());
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs) return false;
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        ofs.flush();
        if (!ofs) return false;
    }
#ifndef _WIN32
    ::chmod(tmp.c_str(), static_cast<mode_t>(mode));
#else
    (void)mode;
#endif
    fs::rename(tmp, path, ec);
    if (ec) {
        fs::copy_file(tmp, path, fs::copy_options::overwrite_existing, ec);
        fs::remove(tmp, ec);
    }
    return !ec;
}

std::string read_file_bytes(const fs::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return {};
    const auto end_pos = ifs.tellg();
    if (end_pos <= 0) return {};
    std::string out(static_cast<std::size_t>(end_pos), '\0');
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(out.data(), static_cast<std::streamsize>(out.size()))) {
        out.resize(static_cast<std::size_t>(ifs.gcount()));
    }
    return out;
}

uint64_t directory_size_bytes(const fs::path& root) {
    std::error_code ec;
    if (!fs::exists(root, ec)) return 0;
    uint64_t total = 0;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) continue;
        if (it->is_regular_file(ec)) {
            total += it->file_size(ec);
        }
    }
    return total;
}

// ------------------------------------------------------------------------------
// JSON Parser & Serializer Implementation
// ------------------------------------------------------------------------------
namespace json {

std::string Value::as_string(std::string_view fallback) const {
    if (auto* s = std::get_if<std::string>(&v)) return *s;
    if (auto* d = std::get_if<double>(&v)) {
        long iv = static_cast<long>(*d);
        if (std::abs(*d - static_cast<double>(iv)) < 1e-9) return std::to_string(iv);
        return std::to_string(*d);
    }
    if (auto* b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    return std::string(fallback);
}

long Value::as_int(long fallback) const {
    if (auto* d = std::get_if<double>(&v)) return static_cast<long>(*d);
    if (auto* s = std::get_if<std::string>(&v)) {
        try { return std::stol(*s); } catch (...) {}
    }
    return fallback;
}

double Value::as_double(double fallback) const {
    if (auto* d = std::get_if<double>(&v)) return *d;
    if (auto* s = std::get_if<std::string>(&v)) {
        try { return std::stod(*s); } catch (...) {}
    }
    return fallback;
}

bool Value::as_bool(bool fallback) const {
    if (auto* b = std::get_if<bool>(&v)) return *b;
    if (auto* d = std::get_if<double>(&v)) return *d != 0.0;
    if (auto* s = std::get_if<std::string>(&v)) {
        std::string low = to_lower_ascii(*s);
        if (low == "true" || low == "1" || low == "yes" || low == "on") return true;
        if (low == "false" || low == "0" || low == "no" || low == "off") return false;
    }
    return fallback;
}

const Value* Value::get(std::string_view key) const {
    if (auto* o = std::get_if<Object>(&v)) {
        auto it = o->find(std::string(key));
        if (it != o->end()) return &it->second;
    }
    return nullptr;
}

std::string Value::get_string(std::string_view key, std::string_view fallback) const {
    const Value* val = get(key);
    return val ? val->as_string(fallback) : std::string(fallback);
}

long Value::get_int(std::string_view key, long fallback) const {
    const Value* val = get(key);
    return val ? val->as_int(fallback) : fallback;
}

bool Value::get_bool(std::string_view key, bool fallback) const {
    const Value* val = get(key);
    return val ? val->as_bool(fallback) : fallback;
}

class Parser {
public:
    explicit Parser(std::string_view src) : src_(src), pos_(0) {}

    Value parse_root() {
        skip_ws();
        if (pos_ >= src_.size()) return Value{};
        return parse_value();
    }

private:
    std::string_view src_;
    std::size_t pos_;

    void skip_ws() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) ++pos_;
    }

    Value parse_value() {
        skip_ws();
        if (pos_ >= src_.size()) return Value{};
        char c = src_[pos_];
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return Value{parse_string()};
        if (c == 't' || c == 'f') return parse_bool();
        if (c == 'n') return parse_null();
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        return Value{};
    }

    Value parse_object() {
        Object obj;
        ++pos_;
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            return Value{std::move(obj)};
        }
        while (pos_ < src_.size()) {
            skip_ws();
            if (pos_ >= src_.size() || src_[pos_] != '"') break;
            std::string key = parse_string();
            skip_ws();
            if (pos_ < src_.size() && src_[pos_] == ':') ++pos_;
            Value val = parse_value();
            obj.emplace(std::move(key), std::move(val));
            skip_ws();
            if (pos_ < src_.size() && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < src_.size() && src_[pos_] == '}') {
                ++pos_;
                break;
            }
            break;
        }
        return Value{std::move(obj)};
    }

    Value parse_array() {
        Array arr;
        ++pos_;
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            return Value{std::move(arr)};
        }
        while (pos_ < src_.size()) {
            arr.push_back(parse_value());
            skip_ws();
            if (pos_ < src_.size() && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < src_.size() && src_[pos_] == ']') {
                ++pos_;
                break;
            }
            break;
        }
        return Value{std::move(arr)};
    }

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    uint32_t parse_hex4() {
        uint32_t val = 0;
        for (int i = 0; i < 4 && pos_ < src_.size(); ++i, ++pos_) {
            char h = src_[pos_];
            val <<= 4;
            if (h >= '0' && h <= '9') val |= static_cast<uint32_t>(h - '0');
            else if (h >= 'a' && h <= 'f') val |= static_cast<uint32_t>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') val |= static_cast<uint32_t>(h - 'A' + 10);
        }
        return val;
    }

    std::string parse_string() {
        std::string out;
        if (pos_ < src_.size() && src_[pos_] == '"') ++pos_;
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') break;
            if (c == '\\' && pos_ < src_.size()) {
                char esc = src_[pos_++];
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = parse_hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF &&
                            pos_ + 1 < src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                            pos_ += 2;
                            uint32_t low = parse_hex4();
                            if (low >= 0xDC00 && low <= 0xDFFF) {
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    Value parse_bool() {
        if (src_.substr(pos_, 4) == "true") {
            pos_ += 4;
            return Value{true};
        }
        if (src_.substr(pos_, 5) == "false") {
            pos_ += 5;
            return Value{false};
        }
        ++pos_;
        return Value{false};
    }

    Value parse_null() {
        if (src_.substr(pos_, 4) == "null") pos_ += 4;
        else ++pos_;
        return Value{};
    }

    Value parse_number() {
        std::size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        while (pos_ < src_.size() &&
               (std::isdigit(static_cast<unsigned char>(src_[pos_])) ||
                src_[pos_] == '.' || src_[pos_] == 'e' || src_[pos_] == 'E' ||
                src_[pos_] == '+' || src_[pos_] == '-')) {
            ++pos_;
        }
        std::string token(src_.substr(start, pos_ - start));
        try { return Value{std::stod(token)}; } catch (...) { return Value{0.0}; }
    }
};

Value parse(std::string_view input) {
    return Parser(input).parse_root();
}

std::string escape(std::string_view sv) {
    std::string out;
    out.reserve(sv.size() + 16);
    for (unsigned char c : sv) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

} // namespace json

// ------------------------------------------------------------------------------
// Config Implementation
// ------------------------------------------------------------------------------
void Config::init_paths() {
    auto join_native = [](const std::string& base, const char* child) {
        return (fs::path(base) / child).lexically_normal().make_preferred().string();
    };
    app_dir         = fs::path(app_dir.empty() ? "." : app_dir).lexically_normal().make_preferred().string();
    lais_dir        = fs::path(lais_dir).lexically_normal().make_preferred().string();
    cache_dir       = join_native(lais_dir, "cache");
    bin_dir         = join_native(app_dir, "bin");
    lang_dir        = join_native(app_dir, "lang");
    engines_dir     = join_native(cache_dir, "engines");
    data_dir        = join_native(cache_dir, "data");
    configs_dir     = join_native(lais_dir, "configs");
    chats_dir       = join_native(lais_dir, "chats");
    models_dir      = join_native(lais_dir, "models");
    media_out_dir   = join_native(lais_dir, "outputs");
    logs_dir        = join_native(lais_dir, "logs");
    python_dir      = join_native(lais_dir, "python");
    ffmpeg_dir      = join_native(lais_dir, "ffmpeg");
    venvs_dir       = join_native(lais_dir, "venvs");
    workspaces_dir  = join_native(lais_dir, "workspaces");
    memory_dir      = join_native(lais_dir, "memory");
    vram_chunks_dir = join_native(cache_dir, "vram_chunks");
    config_file     = join_native(configs_dir, "settings.json");
    sources_file    = join_native(configs_dir, "sources.json");
    models_file     = join_native(configs_dir, "models.json");
    sessions_file   = join_native(data_dir, "sessions.json");
    history_file    = join_native(cache_dir, "history.log");
}

void Config::apply_custom_paths() {
    auto norm = [](const std::string& raw, const std::string& fallback_base, const char* child) {
        fs::path p = raw.empty() ? (fs::path(fallback_base) / child) : fs::path(raw);
        return p.lexically_normal().make_preferred().string();
    };
    lais_dir        = fs::path(lais_dir).lexically_normal().make_preferred().string();
    cache_dir       = norm(custom_cache_dir, lais_dir, "cache");
    models_dir      = norm(custom_models_dir, lais_dir, "models");
    chats_dir       = norm(custom_chats_dir, lais_dir, "chats");
    media_out_dir   = norm(custom_media_out_dir, lais_dir, "outputs");
    venvs_dir       = norm(custom_venvs_dir, lais_dir, "venvs");
    workspaces_dir  = norm(custom_workspaces_dir, lais_dir, "workspaces");
    memory_dir      = norm(custom_memory_dir, lais_dir, "memory");
    vram_chunks_dir = (fs::path(cache_dir) / "vram_chunks").lexically_normal().make_preferred().string();
    history_file    = (fs::path(cache_dir) / "history.log").lexically_normal().make_preferred().string();
}

void Config::ensure_directories() const {
    std::error_code ec;
    fs::create_directories(lais_dir, ec);
    fs::create_directories(cache_dir, ec);
    fs::create_directories(configs_dir, ec);
    fs::create_directories(chats_dir, ec);
    fs::create_directories(models_dir, ec);
    fs::create_directories(models_dir + "/llm", ec);
    fs::create_directories(models_dir + "/diffusion", ec);
    fs::create_directories(models_dir + "/text_encoders", ec);
    fs::create_directories(models_dir + "/vae", ec);
    fs::create_directories(models_dir + "/music", ec);
    fs::create_directories(models_dir + "/lora", ec);
    fs::create_directories(cache_dir + "/tmp", ec);
    fs::create_directories(cache_dir + "/hf", ec);
    fs::create_directories(cache_dir + "/pip", ec);
    fs::create_directories(vram_chunks_dir, ec);
    fs::create_directories(media_out_dir, ec);
    fs::create_directories(logs_dir, ec);
    fs::create_directories(python_dir, ec);
    fs::create_directories(ffmpeg_dir, ec);
    fs::create_directories(venvs_dir, ec);
    fs::create_directories(workspaces_dir, ec);
    fs::create_directories(memory_dir, ec);

    set_env_var("XDG_CACHE_HOME", cache_dir.c_str());
    set_env_var("HF_HOME", (cache_dir + "/hf").c_str());
    set_env_var("PIP_CACHE_DIR", (cache_dir + "/pip").c_str());
    set_env_var("TMPDIR", (cache_dir + "/tmp").c_str());
    if (!hf_token.empty()) {
        set_env_var("HF_TOKEN", hf_token.c_str());
    }
}

// Upgrade an older catalog once, preserving both the old file and same-version edits.
static void sync_dual_media_models_catalog(const fs::path& seed_path, const fs::path& dst_path) {
    std::error_code ec;
    if (!fs::exists(seed_path, ec) || !fs::exists(dst_path, ec)) return;
    if (fs::equivalent(seed_path, dst_path, ec)) return;

    const std::string seed_raw = read_file_bytes(seed_path);
    const std::string dst_raw = read_file_bytes(dst_path);
    json::Value seed = json::parse(seed_raw);
    json::Value dst = json::parse(dst_raw);
    const long seed_version = seed.get_int("catalog_version", 0);
    const long dst_version = dst.get_int("catalog_version", 0);
    const json::Value* seed_roles = seed.get("roles");
    const json::Value* dst_roles = dst.get("roles");
    const bool missing_dual_safety_roles =
        seed_version == dst_version &&
        seed_roles && seed_roles->is_object() && !seed_roles->get_string("llm_std_high").empty() &&
        (!dst_roles || !dst_roles->is_object() || dst_roles->get_string("llm_std_high").empty());
    const bool has_stale_draft_urls =
        seed_version == dst_version &&
        seed_raw.find("587cfbf3dc3eb82a594366b0fc9a7d6d4ec1c5b3") == std::string::npos &&
        (dst_raw.find("587cfbf3dc3eb82a594366b0fc9a7d6d4ec1c5b3") != std::string::npos ||
         dst_raw.find("LeeAeron/") != std::string::npos ||
         dst_raw.find("99bca3445fd447946004ca07f66a7742e2ed4099") != std::string::npos);
    if (seed.is_object() && (seed_version > dst_version || missing_dual_safety_roles || has_stale_draft_urls)) {
        fs::path backup = dst_path.string() + ".pre-" + std::to_string(seed_version) + ".bak";
        if (!fs::exists(backup, ec)) {
            fs::copy_file(dst_path, backup, fs::copy_options::none, ec);
            if (ec) return;
        }
        fs::copy_file(seed_path, dst_path, fs::copy_options::overwrite_existing, ec);
    }
}

void Config::sync_seed_configs(const char* argv0) const {
    ensure_directories();
    std::error_code ec;
    std::vector<fs::path> search_roots;
    fs::path self_exe = get_self_exe_path(argv0);
    if (!self_exe.empty()) {
        search_roots.push_back(self_exe.parent_path());
        search_roots.push_back(self_exe.parent_path().parent_path());
    }
    search_roots.push_back(fs::current_path(ec));
    search_roots.push_back(fs::path(bin_dir));

    auto embedded_seed_for = [](std::string_view fname) -> const std::string* {
        if (fname == "settings.json") return &default_settings_json_seed();
        if (fname == "sources.json")  return &default_sources_json_seed();
        if (fname == "models.json")   return &default_models_json_seed();
        return nullptr;
    };

    for (const char* fname : {"settings.json", "sources.json", "models.json"}) {
        fs::path dst = fs::path(configs_dir) / fname;
        if (fs::exists(dst, ec) && fs::file_size(dst, ec) > 10) {
            if (std::string_view(fname) == "models.json") {
                bool synced = false;
                for (const auto& root : search_roots) {
                    fs::path src = root / "configs" / fname;
                    if (fs::exists(src, ec) && fs::file_size(src, ec) > 10 && !fs::equivalent(src, dst, ec)) {
                        sync_dual_media_models_catalog(src, dst);
                        synced = true;
                        break;
                    }
                }
                if (!synced) {
                    fs::path tmp_seed = fs::path(cache_dir) / "tmp" / "embedded_models_seed.json";
                    write_file_atomic(tmp_seed, default_models_json_seed(), 0644);
                    sync_dual_media_models_catalog(tmp_seed, dst);
                    fs::remove(tmp_seed, ec);
                }
            }
            continue;
        }
        bool copied = false;
        for (const auto& root : search_roots) {
            fs::path src = root / "configs" / fname;
            if (fs::exists(src, ec) && fs::file_size(src, ec) > 10 && !fs::equivalent(src, dst, ec)) {
                fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
                copied = !ec;
                if (copied) break;
            }
        }
        if (!copied) {
            if (const std::string* seed = embedded_seed_for(fname)) {
                write_file_atomic(dst, *seed, 0644);
            }
        }
    }
}

bool Config::load_settings_json() {
    std::error_code ec;
    fs::path target = fs::exists(config_file, ec) ? fs::path(config_file) : (fs::path("configs") / "settings.json");
    if (!fs::exists(target, ec)) return false;
    std::string content = read_file_bytes(target);
    if (content.empty()) return false;
    json::Value j = json::parse(content);
    if (!j.is_object()) return false;

    llama_port             = static_cast<int>(j.get_int("llama_port", llama_port));
    default_tier           = j.get_string("default_tier", default_tier);
    default_uncensored     = j.get_bool("default_uncensored", default_uncensored);
    idle_timeout_sec       = std::max(10L, j.get_int("idle_timeout_sec", idle_timeout_sec));
    vram_reserve_mb        = std::max(512L, j.get_int("vram_reserve_mb", vram_reserve_mb));
    vram_high_llm_min_mb   = j.get_int("vram_high_llm_min_mb", vram_high_llm_min_mb);
    dram_high_llm_min_mb   = j.get_int("dram_high_llm_min_mb", dram_high_llm_min_mb);
    vram_high_flux_min_mb  = j.get_int("vram_high_flux_min_mb", vram_high_flux_min_mb);
    dram_high_flux_min_mb  = j.get_int("dram_high_flux_min_mb", dram_high_flux_min_mb);
    vram_high_vid_min_mb   = j.get_int("vram_high_vid_min_mb", vram_high_vid_min_mb);
    dram_high_vid_min_mb   = j.get_int("dram_high_vid_min_mb", dram_high_vid_min_mb);
    vram_high_mus_min_mb   = j.get_int("vram_high_mus_min_mb", vram_high_mus_min_mb);
    dram_high_mus_min_mb   = j.get_int("dram_high_mus_min_mb", dram_high_mus_min_mb);
    vram_chunk_offload     = j.get_bool("vram_chunk_offload", vram_chunk_offload);
    experimental_parallel_exec = j.get_bool("experimental_parallel_exec", experimental_parallel_exec);
    if (const json::Value* ma = j.get("model_assignments"); ma && ma->is_object()) {
        model_assignments.clear();
        for (const auto& [mk, mv] : std::get<json::Object>(ma->v)) {
            std::string val = trim_copy(mv.as_string());
            if (!val.empty() && val != "auto") model_assignments[mk] = val;
        }
    }
    cuda_home              = j.get_string("cuda_home", cuda_home);
    rag_search_url         = j.get_string("rag_search_url", rag_search_url);
    http_user_agent        = j.get_string("http_user_agent", http_user_agent);
    python_executable      = trim_copy(j.get_string("python_executable", python_executable));
    ffmpeg_executable      = trim_copy(j.get_string("ffmpeg_executable", ffmpeg_executable));
    custom_models_dir      = trim_copy(j.get_string("custom_models_dir", custom_models_dir));
    custom_chats_dir       = trim_copy(j.get_string("custom_chats_dir", custom_chats_dir));
    custom_media_out_dir   = trim_copy(j.get_string("custom_media_out_dir", custom_media_out_dir));
    custom_cache_dir       = trim_copy(j.get_string("custom_cache_dir", custom_cache_dir));
    custom_venvs_dir       = trim_copy(j.get_string("custom_venvs_dir", custom_venvs_dir));
    custom_workspaces_dir  = trim_copy(j.get_string("custom_workspaces_dir", custom_workspaces_dir));
    custom_memory_dir      = trim_copy(j.get_string("custom_memory_dir", custom_memory_dir));
    hf_token               = trim_copy(j.get_string("hf_token", hf_token));
    apply_custom_paths();
    ensure_directories();
    return true;
}

bool Config::load_sources_json() {
    std::error_code ec;
    fs::path target = fs::exists(sources_file, ec) ? fs::path(sources_file) : (fs::path("configs") / "sources.json");
    if (!fs::exists(target, ec)) return false;
    std::string content = read_file_bytes(target);
    if (content.empty()) return false;
    json::Value j = json::parse(content);
    if (!j.is_object()) return false;

    llama_cpp_repo             = j.get_string("llama_cpp_repo", llama_cpp_repo);
    llama_cpp_min_build        = j.get_int("llama_cpp_min_build", llama_cpp_min_build);
    stable_diffusion_cpp_repo  = j.get_string("stable_diffusion_cpp_repo", stable_diffusion_cpp_repo);
    stable_diffusion_cpp_tag   = j.get_string("stable_diffusion_cpp_tag", stable_diffusion_cpp_tag);
    acestep_cpp_repo           = j.get_string("acestep_cpp_repo", acestep_cpp_repo);
    cuda_keyring_deb_url       = j.get_string("cuda_keyring_deb_url", cuda_keyring_deb_url);
    cuda_apt_package           = j.get_string("cuda_apt_package", cuda_apt_package);
    miniforge_linux_x86_64_url = j.get_string("miniforge_linux_x86_64_url", miniforge_linux_x86_64_url);
    python_portable_win_url    = j.get_string("python_portable_win_url", python_portable_win_url);
    python_portable_linux_url  = j.get_string("python_portable_linux_url", python_portable_linux_url);
    ffmpeg_portable_win_url    = j.get_string("ffmpeg_portable_win_url", ffmpeg_portable_win_url);
    ffmpeg_portable_linux_url  = j.get_string("ffmpeg_portable_linux_url", ffmpeg_portable_linux_url);
    return true;
}

bool Config::load_models_json() {
    std::error_code ec;
    fs::path target = fs::exists(models_file, ec) ? fs::path(models_file) : (fs::path("configs") / "models.json");
    if (!fs::exists(target, ec)) return false;
    std::string content = read_file_bytes(target);
    if (content.empty()) return false;
    json::Value j = json::parse(content);
    if (!j.is_object()) return false;

    if (const json::Value* profiles = j.get("generation_profiles")) {
        generation_profiles = *profiles;
    } else {
        generation_profiles = {};
    }
    if (const json::Value* engines = j.get("engine_requirements"); engines &&
        (stable_diffusion_cpp_tag.empty() || stable_diffusion_cpp_tag == "master-1017-be48649")) {
        stable_diffusion_cpp_tag = engines->get_string("stable_diffusion_cpp_tag", stable_diffusion_cpp_tag);
    }
    if (const json::Value* r_obj = j.get("roles"); r_obj && r_obj->is_object()) {
        roles.clear();
        for (const auto& [k, v] : std::get<json::Object>(r_obj->v)) {
            roles[k] = v.as_string();
        }
    }
    if (const json::Value* m_arr = j.get("models"); m_arr && m_arr->is_array()) {
        models.clear();
        for (const auto& item : std::get<json::Array>(m_arr->v)) {
            if (!item.is_object()) continue;
            ModelAsset a;
            a.key         = item.get_string("key", "");
            a.category    = item.get_string("category", "");
            a.safety = item.get_string("safety", "standard");
            if (a.safety != "standard" && a.safety != "uncensored" && a.safety != "universal") {
                log_err("Invalid model mode; expected standard or uncensored."); models.clear(); return false;
            }
            if (const auto* tiers = item.get("tiers"); tiers && tiers->is_array()) {
                for (const auto& tier : std::get<json::Array>(tiers->v)) {
                    if (tier.as_string() == "eco" || tier.as_string() == "high") a.tiers.push_back(tier.as_string());
                }
            } else {
                const auto tier = item.get_string("tier", "");
                if (tier == "eco" || tier == "high") a.tiers.push_back(tier);
            }
            if (a.tiers.empty()) { log_err("Model requires explicit eco/high tier membership."); models.clear(); return false; }
            if (const auto* deps = item.get("requires"); deps && deps->is_array()) {
                for (const auto& dependency : std::get<json::Array>(deps->v)) a.dependencies.push_back(dependency.as_string());
            }
            a.filename    = item.get_string("filename", "");
            a.subdir      = item.get_string("subdir", "");
            a.url         = item.get_string("url", "");
            if (const json::Value* gb = item.get("approx_gb"); gb && gb->is_number()) {
                a.approx_gb = std::get<double>(gb->v);
            }
            a.description = item.get_string("description", "");
            a.requires_auth = item.get_bool("requires_auth", false);
            if (!a.key.empty() && !a.filename.empty()) {
                models.push_back(std::move(a));
            }
        }
    }
    return !models.empty();
}

const json::Value& Config::generation_profile(std::string_view key) const {
    static const json::Value empty;
    const json::Value* profile = generation_profiles.get(key);
    return profile ? *profile : empty;
}

static std::int64_t file_mtime_ticks(const fs::path& p) {
    std::error_code ec;
    if (!fs::exists(p, ec)) return 0;
    auto ft = fs::last_write_time(p, ec);
    if (ec) return 0;
    return static_cast<std::int64_t>(ft.time_since_epoch().count());
}

bool Config::load_config_file() {
    bool ok_s = load_settings_json();
    load_sources_json();
    load_models_json();
    settings_mtime_ = file_mtime_ticks(config_file);
    models_mtime_   = file_mtime_ticks(models_file);
    return ok_s;
}

bool Config::reload_if_changed() {
    const auto sm = file_mtime_ticks(config_file);
    const auto mm = file_mtime_ticks(models_file);
    bool reloaded = false;
    if (sm != settings_mtime_) {
        load_settings_json();
        settings_mtime_ = sm;
        reloaded = true;
    }
    if (mm != models_mtime_ || models.empty()) {
        load_models_json();
        models_mtime_ = mm;
        reloaded = true;
    }
    return reloaded;
}

bool Config::save_config_file() const {
    ensure_directories();
    std::ostringstream o;
    o << "{\n"
      << "  \"llama_port\": " << llama_port << ",\n"
      << "  \"default_tier\": \"" << json::escape(default_tier) << "\",\n"
      << "  \"default_uncensored\": " << (default_uncensored ? "true" : "false") << ",\n"
      << "  \"idle_timeout_sec\": " << idle_timeout_sec << ",\n"
      << "  \"vram_reserve_mb\": " << vram_reserve_mb << ",\n"
      << "  \"vram_high_llm_min_mb\": " << vram_high_llm_min_mb << ",\n"
      << "  \"dram_high_llm_min_mb\": " << dram_high_llm_min_mb << ",\n"
      << "  \"vram_high_flux_min_mb\": " << vram_high_flux_min_mb << ",\n"
      << "  \"dram_high_flux_min_mb\": " << dram_high_flux_min_mb << ",\n"
      << "  \"vram_high_vid_min_mb\": " << vram_high_vid_min_mb << ",\n"
      << "  \"dram_high_vid_min_mb\": " << dram_high_vid_min_mb << ",\n"
      << "  \"vram_high_mus_min_mb\": " << vram_high_mus_min_mb << ",\n"
      << "  \"dram_high_mus_min_mb\": " << dram_high_mus_min_mb << ",\n"
      << "  \"vram_chunk_offload\": " << (vram_chunk_offload ? "true" : "false") << ",\n"
      << "  \"experimental_parallel_exec\": " << (experimental_parallel_exec ? "true" : "false") << ",\n"
      << "  \"cuda_home\": \"" << json::escape(cuda_home) << "\",\n"
      << "  \"rag_search_url\": \"" << json::escape(rag_search_url) << "\",\n"
      << "  \"http_user_agent\": \"" << json::escape(http_user_agent) << "\",\n"
      << "  \"python_executable\": \"" << json::escape(python_executable) << "\",\n"
      << "  \"ffmpeg_executable\": \"" << json::escape(ffmpeg_executable) << "\",\n"
      << "  \"custom_models_dir\": \"" << json::escape(custom_models_dir) << "\",\n"
      << "  \"custom_chats_dir\": \"" << json::escape(custom_chats_dir) << "\",\n"
      << "  \"custom_media_out_dir\": \"" << json::escape(custom_media_out_dir) << "\",\n"
      << "  \"custom_cache_dir\": \"" << json::escape(custom_cache_dir) << "\",\n"
      << "  \"custom_venvs_dir\": \"" << json::escape(custom_venvs_dir) << "\",\n"
      << "  \"custom_workspaces_dir\": \"" << json::escape(custom_workspaces_dir) << "\",\n"
      << "  \"custom_memory_dir\": \"" << json::escape(custom_memory_dir) << "\",\n"
      << "  \"hf_token\": \"" << json::escape(hf_token) << "\",\n"
      << "  \"model_assignments\": {";
    bool first_ma = true;
    for (const auto& [mk, mv] : model_assignments) {
        if (mv.empty() || mv == "auto") continue;
        if (!first_ma) o << ", ";
        first_ma = false;
        o << "\"" << json::escape(mk) << "\": \"" << json::escape(mv) << "\"";
    }
    o << "}\n}\n";
    return write_file_atomic(config_file, o.str(), 0644);
}

std::string Config::role_filename(std::string_view role_key) const {
    const auto it = roles.find(std::string(role_key));
    return it == roles.end() ? "" : it->second;
}

void Config::append_command_history(std::string_view cmd_line) const {
    std::string trimmed = trim_copy(cmd_line);
    if (trimmed.empty()) return;
    std::error_code ec;
    fs::create_directories(lais_dir, ec);
    std::ofstream ofs(history_file, std::ios::app);
    if (ofs) {
        ofs << "[" << current_timestamp_iso() << "] " << trimmed << "\n";
    }
}

std::vector<std::string> Config::load_command_history_lines() const {
    std::vector<std::string> list;
    std::ifstream ifs(history_file);
    if (!ifs) return list;
    std::string line;
    while (std::getline(ifs, line)) {
        std::string t = trim_copy(line);
        if (t.empty()) continue;
        if (t.size() > 22 && t.front() == '[' && t[20] == ']' && t[21] == ' ') {
            t = trim_copy(t.substr(22));
        }
        if (!t.empty()) list.push_back(t);
    }
    return list;
}

Config Config::from_env(const char* argv0) {
    Config c;
#ifdef _WIN32
    const char* up = std::getenv("USERPROFILE");
    if (up && *up) {
        c.home_dir = up;
    } else {
        const char* hd = std::getenv("HOMEDRIVE");
        const char* hp = std::getenv("HOMEPATH");
        if (hd && *hd && hp && *hp) {
            c.home_dir = std::string(hd) + std::string(hp);
        } else if (const char* h = std::getenv("HOME"); h && *h) {
            c.home_dir = h;
        } else {
            c.home_dir = "C:\\Temp";
        }
    }
#else
    const char* h = std::getenv("HOME");
    c.home_dir = (h && *h) ? h : "/tmp";
#endif
    if (const char* ch = std::getenv("CUDA_HOME")) {
        if (*ch) c.cuda_home = ch;
    }

    // Application root (where LAIS(.exe), bin/, and lang/ live)
    {
        fs::path self_exe = get_self_exe_path(argv0);
        std::error_code ec;
        if (!self_exe.empty() && self_exe.has_parent_path()) {
            c.app_dir = self_exe.parent_path().lexically_normal().make_preferred().string();
        } else {
            fs::path cwd = fs::current_path(ec);
            c.app_dir = (!ec ? cwd : fs::path(".")).lexically_normal().make_preferred().string();
        }
    }

    // User data root: defaults to <OS User Home>/LAIS (overridable via LAIS_HOME / LAIS_DIR)
    if (const char* root = std::getenv("LAIS_HOME")) {
        if (*root) c.lais_dir = root;
    } else if (const char* root_dir = std::getenv("LAIS_DIR")) {
        if (*root_dir) c.lais_dir = root_dir;
    } else {
        c.lais_dir = (fs::path(c.home_dir) / "LAIS").lexically_normal().make_preferred().string();
    }
    c.init_paths();
    c.ensure_directories();
    c.sync_seed_configs(argv0);
    c.load_config_file();
    return c;
}

std::vector<ModelAsset> match_models_by_selector(const Config& cfg, std::string_view selector) {
    std::string q = to_lower_ascii(trim_copy(selector));
    if (q.empty() || q == "all" || q == "*") return cfg.models;
    for (const auto& m : cfg.models) if (to_lower_ascii(m.key) == q) return {m};
    for (char& c : q) if (c == ':' || c == ',' || c == '/') c = ' ';
    std::istringstream tokens(q);
    std::vector<std::string> filters;
    for (std::string token; tokens >> token;) filters.push_back(token);
    std::vector<ModelAsset> result;
    for (const auto& m : cfg.models) {
        bool match = true;
        for (auto filter : filters) {
            if (filter == "safe" || filter == "censored") filter = "standard";
            if (filter == "abliterated" || filter == "nsfw") filter = "uncensored";
            if (filter == "all" || filter == "*") continue;
            if (filter == "common" || filter == "shared") filter = "universal";
            if (filter == "standard" || filter == "uncensored" || filter == "universal") match = match && m.safety == filter;
            else if (filter == "eco" || filter == "high") match = match &&
                std::find(m.tiers.begin(), m.tiers.end(), filter) != m.tiers.end();
            else if (filter == "coder") match = match && m.category == "llm";
            else if (filter == "llm") match = match && (m.category == "llm" || m.category == "vision");
            else if (filter == "vision") match = match && (m.category == "vision" ||
                m.key == "llm_standard_eco" || m.key == "llm_uncensored_eco");
            else if (filter == "image" || filter == "video" || filter == "music") match = match && m.category == filter;
            else match = match && (to_lower_ascii(m.key).find(filter) != std::string::npos ||
                                    to_lower_ascii(m.filename).find(filter) != std::string::npos);
        }
        if (match) result.push_back(m);
    }
    return result;
}

// ------------------------------------------------------------------------------
// ChatStore Implementation (With Thinking & Branching)
// ------------------------------------------------------------------------------
std::string ChatStore::sanitize_id(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            out.push_back(c);
        }
    }
    return out;
}

std::string ChatStore::generate_chat_id() {
    static std::atomic<uint64_t> s_seq{1};
    return "chat_" + std::to_string(std::time(nullptr)) + "_" +
           std::to_string(s_seq.fetch_add(1, std::memory_order_relaxed));
}

std::string ChatStore::derive_title(std::string_view prompt) {
    std::string t = trim_copy(prompt);
    for (char& c : t) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    if (t.empty()) return "New Conversation";
    if (t.size() > 48) {
        std::size_t cut = 48;
        while (cut > 0 && (static_cast<unsigned char>(t[cut]) & 0xC0) == 0x80) --cut;
        t = t.substr(0, cut) + "...";
    }
    return t;
}

std::string ChatStore::create_session_json(const Config& cfg, std::string_view title_hint) {
    std::error_code ec;
    fs::create_directories(cfg.chats_dir, ec);
    const std::string id = generate_chat_id();
    const std::string now_str = current_timestamp_iso();
    const std::string title = derive_title(title_hint);
    const fs::path p = fs::path(cfg.chats_dir) / (id + ".json");

    std::ostringstream file_out;
    file_out << "{\n"
             << "  \"ok\": true,\n"
             << "  \"id\": \"" << json::escape(id) << "\",\n"
             << "  \"parent_chat_id\": \"\",\n"
             << "  \"title\": \"" << json::escape(title) << "\",\n"
             << "  \"created_at\": \"" << json::escape(now_str) << "\",\n"
             << "  \"updated_at\": \"" << json::escape(now_str) << "\",\n"
             << "  \"messages\": []\n"
             << "}\n";
    if (!write_file_atomic(p, file_out.str(), 0644)) {
        return "{\"ok\":false,\"error\":\"Failed to create chat session file\"}";
    }
    std::ostringstream resp;
    resp << "{"
         << "\"ok\":true,"
         << "\"id\":\"" << json::escape(id) << "\","
         << "\"title\":\"" << json::escape(title) << "\","
         << "\"created_at\":\"" << json::escape(now_str) << "\","
         << "\"updated_at\":\"" << json::escape(now_str) << "\","
         << "\"message_count\":0"
         << "}";
    return resp.str();
}

std::string ChatStore::list_sessions_json(const Config& cfg) {
    std::error_code ec;
    fs::create_directories(cfg.chats_dir, ec);
    struct Meta {
        std::string id;
        std::string title;
        std::string parent_id;
        std::string created_at;
        std::string updated_at;
        std::size_t count = 0;
    };
    std::vector<Meta> items;
    for (auto it = fs::directory_iterator(cfg.chats_dir, ec); it != fs::directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_regular_file(ec) || it->path().extension() != ".json") continue;
        std::string raw = read_file_bytes(it->path());
        if (raw.empty()) continue;
        json::Value j = json::parse(raw);
        if (!j.is_object()) continue;
        Meta m;
        m.id         = j.get_string("id", it->path().stem().string());
        m.title      = j.get_string("title", "Conversation");
        m.parent_id  = j.get_string("parent_chat_id", "");
        m.created_at = j.get_string("created_at", "");
        m.updated_at = j.get_string("updated_at", m.created_at);
        if (const json::Value* msgs = j.get("messages"); msgs && msgs->is_array()) {
            m.count = std::get<json::Array>(msgs->v).size();
        }
        items.push_back(std::move(m));
    }
    std::sort(items.begin(), items.end(), [](const Meta& a, const Meta& b) {
        if (a.updated_at != b.updated_at) return a.updated_at > b.updated_at;
        return a.id > b.id;
    });

    std::ostringstream o;
    o << "{\"ok\":true,\"chats\":[";
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) o << ",";
        o << "{"
          << "\"id\":\"" << json::escape(items[i].id) << "\","
          << "\"title\":\"" << json::escape(items[i].title) << "\","
          << "\"parent_chat_id\":\"" << json::escape(items[i].parent_id) << "\","
          << "\"created_at\":\"" << json::escape(items[i].created_at) << "\","
          << "\"updated_at\":\"" << json::escape(items[i].updated_at) << "\","
          << "\"message_count\":" << items[i].count
          << "}";
    }
    o << "]}";
    return o.str();
}

std::string ChatStore::load_session_json(const Config& cfg, std::string_view raw_id) {
    std::string id = sanitize_id(raw_id);
    if (id.empty()) return "{\"ok\":false,\"error\":\"Invalid chat ID\"}";
    fs::path p = fs::path(cfg.chats_dir) / (id + ".json");
    std::error_code ec;
    if (!fs::exists(p, ec)) return "{\"ok\":false,\"error\":\"Chat session not found\"}";
    std::string content = read_file_bytes(p);
    if (content.empty()) return "{\"ok\":false,\"error\":\"Empty chat file\"}";
    return content;
}

std::vector<ChatTurn> ChatStore::load_recent_turns(const Config& cfg, std::string_view raw_id, std::size_t max_turns) {
    std::vector<ChatTurn> turns;
    std::string id = sanitize_id(raw_id);
    if (id.empty()) return turns;
    fs::path p = fs::path(cfg.chats_dir) / (id + ".json");
    std::error_code ec;
    if (!fs::exists(p, ec)) return turns;
    json::Value j = json::parse(read_file_bytes(p));
    if (!j.is_object()) return turns;
    if (const json::Value* arr = j.get("messages"); arr && arr->is_array()) {
        const auto& vec = std::get<json::Array>(arr->v);
        std::size_t start = (vec.size() > max_turns) ? (vec.size() - max_turns) : 0;
        for (std::size_t i = start; i < vec.size(); ++i) {
            if (!vec[i].is_object()) continue;
            std::string role = vec[i].get_string("role", "user");
            std::string content = vec[i].get_string("content", "");
            if (!content.empty()) {
                turns.push_back(ChatTurn{role, content});
            }
        }
    }
    return turns;
}

bool ChatStore::delete_session(const Config& cfg, std::string_view raw_id) {
    std::string id = sanitize_id(raw_id);
    if (id.empty()) return false;
    fs::path p = fs::path(cfg.chats_dir) / (id + ".json");
    std::error_code ec;
    return fs::remove(p, ec);
}

std::string ChatStore::rename_session_json(const Config& cfg, std::string_view raw_id, std::string_view new_title) {
    std::string id = sanitize_id(raw_id);
    if (id.empty()) return "{\"ok\":false,\"error\":\"Invalid chat ID\"}";
    std::string clean_title = trim_copy(new_title);
    for (char& c : clean_title) {
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    }
    if (clean_title.empty()) return "{\"ok\":false,\"error\":\"Title cannot be empty\"}";
    if (clean_title.size() > 120) {
        std::size_t cut = 120;
        while (cut > 0 && (static_cast<unsigned char>(clean_title[cut]) & 0xC0) == 0x80) --cut;
        clean_title.resize(cut);
    }
    fs::path p = fs::path(cfg.chats_dir) / (id + ".json");
    std::error_code ec;
    if (!fs::exists(p, ec)) return "{\"ok\":false,\"error\":\"Chat session not found\"}";
    json::Value j = json::parse(read_file_bytes(p));
    if (!j.is_object()) return "{\"ok\":false,\"error\":\"Corrupted chat session\"}";

    std::string parent_id  = j.get_string("parent_chat_id", "");
    std::string created_at = j.get_string("created_at", current_timestamp_iso());
    std::string updated_at = current_timestamp_iso();

    std::ostringstream file_out;
    file_out << "{\n"
             << "  \"ok\": true,\n"
             << "  \"id\": \"" << json::escape(id) << "\",\n"
             << "  \"parent_chat_id\": \"" << json::escape(parent_id) << "\",\n"
             << "  \"title\": \"" << json::escape(clean_title) << "\",\n"
             << "  \"created_at\": \"" << json::escape(created_at) << "\",\n"
             << "  \"updated_at\": \"" << json::escape(updated_at) << "\",\n"
             << "  \"messages\": [\n";
    if (const json::Value* msgs = j.get("messages"); msgs && msgs->is_array()) {
        const auto& arr = std::get<json::Array>(msgs->v);
        for (std::size_t i = 0; i < arr.size(); ++i) {
            if (!arr[i].is_object()) continue;
            if (i > 0) file_out << ",\n";
            const auto& m = arr[i];
            file_out << "    {"
                     << "\"role\":\"" << json::escape(m.get_string("role", "user")) << "\","
                     << "\"content\":\"" << json::escape(m.get_string("content", "")) << "\","
                     << "\"thinking\":\"" << json::escape(m.get_string("thinking", "")) << "\","
                     << "\"attached_name\":\"" << json::escape(m.get_string("attached_name", "")) << "\","
                     << "\"media_url\":\"" << json::escape(m.get_string("media_url", "")) << "\","
                     << "\"download_url\":\"" << json::escape(m.get_string("download_url", "")) << "\","
                     << "\"kind\":\"" << json::escape(m.get_string("kind", "text")) << "\","
                     << "\"tier\":\"" << json::escape(m.get_string("tier", "")) << "\","
                     << "\"model\":\"" << json::escape(m.get_string("model", "")) << "\","
                     << "\"reason\":\"" << json::escape(m.get_string("reason", "")) << "\","
                     << "\"timestamp\":\"" << json::escape(m.get_string("timestamp", "")) << "\""
                     << "}";
        }
    }
    file_out << "\n  ]\n}\n";
    if (!write_file_atomic(p, file_out.str(), 0644)) {
        return "{\"ok\":false,\"error\":\"Failed to save renamed chat\"}";
    }
    return "{\"ok\":true,\"id\":\"" + json::escape(id) + "\",\"title\":\"" + json::escape(clean_title) + "\"}";
}

static std::string serialize_msg_object(const json::Value& m) {
    std::string raw_content = m.get_string("content", "");
    std::string raw_thinking = m.get_string("thinking", "");
    if (raw_thinking.empty() && raw_content.find("<think>") != std::string::npos) {
        std::string extracted_think, cleaned_reply;
        split_thinking_and_reply(raw_content, extracted_think, cleaned_reply);
        raw_thinking = extracted_think;
        raw_content  = cleaned_reply;
    }
    std::ostringstream mj;
    mj << "{"
       << "\"role\":\"" << json::escape(m.get_string("role", "user")) << "\","
       << "\"content\":\"" << json::escape(raw_content) << "\","
       << "\"thinking\":\"" << json::escape(raw_thinking) << "\","
       << "\"attached_name\":\"" << json::escape(m.get_string("attached_name", "")) << "\","
       << "\"selected_tier\":\"" << json::escape(m.get_string("selected_tier", "")) << "\","
       << "\"selected_model\":\"" << json::escape(m.get_string("selected_model", "")) << "\","
       << "\"routing_reason\":\"" << json::escape(m.get_string("routing_reason", "")) << "\","
       << "\"media_url\":\"" << json::escape(m.get_string("media_url", "")) << "\","
       << "\"download_url\":\"" << json::escape(m.get_string("download_url", "")) << "\","
       << "\"kind\":\"" << json::escape(m.get_string("kind", "")) << "\","
       << "\"timestamp\":\"" << json::escape(m.get_string("timestamp", "")) << "\""
       << "}";
    return mj.str();
}

std::string ChatStore::branch_session_json(
    const Config& cfg,
    std::string_view source_chat_id,
    int message_index,
    std::string_view custom_title) {

    std::error_code ec;
    fs::create_directories(cfg.chats_dir, ec);
    std::string src_id = sanitize_id(source_chat_id);
    if (src_id.empty()) {
        return "{\"ok\":false,\"error\":\"Source chat session is not saved yet.\"}";
    }
    fs::path src_path = fs::path(cfg.chats_dir) / (src_id + ".json");
    if (!fs::exists(src_path, ec)) {
        return "{\"ok\":false,\"error\":\"Source chat session file not found.\"}";
    }

    json::Value existing = json::parse(read_file_bytes(src_path));
    if (!existing.is_object()) {
        return "{\"ok\":false,\"error\":\"Invalid source chat JSON.\"}";
    }

    std::string new_id = generate_chat_id();
    std::string now_str = current_timestamp_iso();
    std::string base_title = existing.get_string("title", "Conversation");
    std::string new_title = custom_title.empty() ? (base_title + " (Branch)") : std::string(custom_title);

    std::vector<std::string> raw_msgs;
    if (const json::Value* arr = existing.get("messages"); arr && arr->is_array()) {
        const auto& vec = std::get<json::Array>(arr->v);
        int limit = (message_index < 0 || message_index >= static_cast<int>(vec.size()))
            ? (static_cast<int>(vec.size()) - 1)
            : message_index;
        for (int i = 0; i <= limit && i < static_cast<int>(vec.size()); ++i) {
            if (!vec[i].is_object()) continue;
            raw_msgs.push_back(serialize_msg_object(vec[i]));
        }
    }

    std::ostringstream out;
    out << "{\n"
        << "  \"ok\": true,\n"
        << "  \"id\": \"" << json::escape(new_id) << "\",\n"
        << "  \"parent_chat_id\": \"" << json::escape(src_id) << "\",\n"
        << "  \"title\": \"" << json::escape(new_title) << "\",\n"
        << "  \"created_at\": \"" << json::escape(now_str) << "\",\n"
        << "  \"updated_at\": \"" << json::escape(now_str) << "\",\n"
        << "  \"messages\": [\n";
    for (std::size_t i = 0; i < raw_msgs.size(); ++i) {
        out << "    " << raw_msgs[i] << (i + 1 < raw_msgs.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";

    fs::path dst_path = fs::path(cfg.chats_dir) / (new_id + ".json");
    write_file_atomic(dst_path, out.str(), 0644);
    return out.str();
}

std::string ChatStore::append_exchange(
    const Config& cfg,
    std::string_view raw_chat_id,
    std::string_view user_prompt,
    std::string_view attached_name,
    std::string_view assistant_reply,
    std::string_view assistant_thinking,
    std::string_view selected_tier,
    std::string_view selected_model,
    std::string_view routing_reason,
    std::string_view media_url,
    std::string_view download_url,
    std::string_view kind) {

    // Serialize the final history commit against Stop. Once saved, a late Stop
    // reports completion and the UI keeps the successful response.
    const auto generation = current_generation();
    std::unique_lock<std::mutex> commit_lock;
    if (generation) commit_lock = std::unique_lock<std::mutex>(generation->commit_mu);
    generation_checkpoint();
    std::error_code ec;
    fs::create_directories(cfg.chats_dir, ec);
    std::string id = sanitize_id(raw_chat_id);
    if (id.empty()) id = generate_chat_id();

    fs::path p = fs::path(cfg.chats_dir) / (id + ".json");
    std::string now_str = current_timestamp_iso();
    std::string title = derive_title(user_prompt);
    std::string parent_id;
    std::string created_at = now_str;
    std::vector<std::string> raw_msgs;

    if (fs::exists(p, ec)) {
        json::Value existing = json::parse(read_file_bytes(p));
        if (existing.is_object()) {
            std::string old_title = existing.get_string("title", "");
            if (!old_title.empty() && old_title != "New Conversation") title = old_title;
            parent_id  = existing.get_string("parent_chat_id", "");
            created_at = existing.get_string("created_at", now_str);
            if (const json::Value* arr = existing.get("messages"); arr && arr->is_array()) {
                const auto& existing_arr = std::get<json::Array>(arr->v);
                raw_msgs.reserve(existing_arr.size() + 2);
                for (const auto& m : existing_arr) {
                    if (!m.is_object()) continue;
                    raw_msgs.push_back(serialize_msg_object(m));
                }
            }
        }
    }

    {
        std::ostringstream u;
        u << "{"
          << "\"role\":\"user\","
          << "\"content\":\"" << json::escape(user_prompt) << "\","
          << "\"thinking\":\"\","
          << "\"attached_name\":\"" << json::escape(attached_name) << "\","
          << "\"selected_tier\":\"\","
          << "\"selected_model\":\"\","
          << "\"routing_reason\":\"\","
          << "\"media_url\":\"\","
          << "\"download_url\":\"\","
          << "\"kind\":\"" << json::escape(kind) << "\","
          << "\"timestamp\":\"" << json::escape(now_str) << "\""
          << "}";
        raw_msgs.push_back(u.str());
    }
    {
        std::ostringstream a;
        a << "{"
          << "\"role\":\"assistant\","
          << "\"content\":\"" << json::escape(assistant_reply) << "\","
          << "\"thinking\":\"" << json::escape(assistant_thinking) << "\","
          << "\"attached_name\":\"\","
          << "\"selected_tier\":\"" << json::escape(selected_tier) << "\","
          << "\"selected_model\":\"" << json::escape(selected_model) << "\","
          << "\"routing_reason\":\"" << json::escape(routing_reason) << "\","
          << "\"media_url\":\"" << json::escape(media_url) << "\","
          << "\"download_url\":\"" << json::escape(download_url) << "\","
          << "\"kind\":\"" << json::escape(kind) << "\","
          << "\"timestamp\":\"" << json::escape(now_str) << "\""
          << "}";
        raw_msgs.push_back(a.str());
    }

    std::ostringstream out;
    out << "{\n"
        << "  \"ok\": true,\n"
        << "  \"id\": \"" << json::escape(id) << "\",\n"
        << "  \"parent_chat_id\": \"" << json::escape(parent_id) << "\",\n"
        << "  \"title\": \"" << json::escape(title) << "\",\n"
        << "  \"created_at\": \"" << json::escape(created_at) << "\",\n"
        << "  \"updated_at\": \"" << json::escape(now_str) << "\",\n"
        << "  \"messages\": [\n";
    for (std::size_t i = 0; i < raw_msgs.size(); ++i) {
        out << "    " << raw_msgs[i] << (i + 1 < raw_msgs.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
    write_file_atomic(p, out.str(), 0644);
    if (generation) generation->finished.store(true);
    return id;
}


// ==============================================================================
// Persistent User Memory & Fine-Tuning Dataset Store (LAIS/memory)
// ==============================================================================
namespace {

std::mutex& memory_store_mutex() {
    static std::mutex mu;
    return mu;
}

fs::path profile_memory_path(const Config& cfg) {
    return fs::path(cfg.memory_dir) / "profile_memory.json";
}

fs::path finetune_dataset_path(const Config& cfg) {
    return fs::path(cfg.memory_dir) / "finetune_dataset.jsonl";
}

fs::path adapter_weights_meta_path(const Config& cfg) {
    return fs::path(cfg.memory_dir) / "adapter_weights_meta.json";
}

struct MemoryEntry {
    std::string id;
    std::string created_at;
    std::string updated_at;
    std::string category;
    std::string source = "chat";
    std::string topic;
    double weight = 1.0;
    std::string text;
};

std::string utf8_truncate_safe(std::string_view s, std::size_t max_bytes) {
    if (s.size() <= max_bytes) return std::string(s);
    std::size_t cut = max_bytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
    return std::string(s.substr(0, cut));
}

std::string normalize_memory_topic(std::string_view raw) {
    std::string s = trim_copy(raw);
    std::string out;
    out.reserve(std::min<std::size_t>(s.size(), 96));
    bool last_space = true;
    for (unsigned char c : s) {
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        if (c == ' ') {
            if (!last_space && out.size() < 80) out.push_back(' ');
            last_space = true;
        } else if (c >= 'A' && c <= 'Z') {
            if (out.size() < 80) out.push_back(static_cast<char>(c - 'A' + 'a'));
            last_space = false;
        } else {
            if (out.size() < 80) out.push_back(static_cast<char>(c));
            last_space = false;
        }
    }
    return trim_copy(utf8_truncate_safe(out, 80));
}

bool topics_overlap(const std::string& a, const std::string& b) {
    if (a.empty() || b.empty()) return false;
    if (a == b) return true;
    if (a.size() >= 6 && b.find(a) != std::string::npos) return true;
    if (b.size() >= 6 && a.find(b) != std::string::npos) return true;
    std::istringstream sa(a);
    std::vector<std::string> toks;
    std::string tok;
    while (sa >> tok) {
        if (tok.size() >= 3) toks.push_back(tok);
    }
    if (toks.empty()) return false;
    int matches = 0;
    for (const auto& t : toks) {
        if (b.find(t) != std::string::npos) ++matches;
    }
    return matches >= 2 || (toks.size() == 1 && matches == 1);
}

std::vector<MemoryEntry> load_memory_entries_locked(const Config& cfg) {
    std::vector<MemoryEntry> out;
    fs::path p = profile_memory_path(cfg);
    std::error_code ec;
    if (!fs::exists(p, ec)) return out;
    json::Value j = json::parse(read_file_bytes(p));
    if (!j.is_object()) return out;
    if (const json::Value* arr = j.get("memories"); arr && arr->is_array()) {
        const auto& vec = std::get<json::Array>(arr->v);
        out.reserve(vec.size());
        for (const auto& item : vec) {
            if (!item.is_object()) continue;
            std::string txt = trim_copy(item.get_string("text", ""));
            if (txt.empty()) continue;
            MemoryEntry e;
            e.id         = item.get_string("id", "");
            e.created_at = item.get_string("created_at", "");
            e.updated_at = item.get_string("updated_at", e.created_at);
            e.category   = item.get_string("category", "fact");
            e.source     = item.get_string("source", e.category == "web_knowledge" ? "web_search" : "chat");
            e.topic      = item.get_string("topic", "");
            if (const json::Value* wv = item.get("weight")) {
                e.weight = std::clamp(wv->as_double(1.0), 0.1, 5.0);
            } else {
                e.weight = (e.category == "web_knowledge") ? 1.8 : (e.category == "user" ? 1.2 : 1.0);
            }
            e.text = std::move(txt);
            out.push_back(std::move(e));
        }
    }
    return out;
}

bool save_memory_entries_locked(const Config& cfg, const std::vector<MemoryEntry>& entries) {
    std::error_code ec;
    fs::create_directories(cfg.memory_dir, ec);
    std::ostringstream o;
    o << std::fixed << std::setprecision(2);
    o << "{\n"
      << "  \"version\": 2,\n"
      << "  \"base_weights_untouched\": true,\n"
      << "  \"updated_at\": \"" << json::escape(current_timestamp_iso()) << "\",\n"
      << "  \"memories\": [\n";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        o << "    {\"id\":\"" << json::escape(e.id) << "\","
          << "\"created_at\":\"" << json::escape(e.created_at) << "\","
          << "\"updated_at\":\"" << json::escape(e.updated_at.empty() ? e.created_at : e.updated_at) << "\","
          << "\"category\":\"" << json::escape(e.category) << "\","
          << "\"source\":\"" << json::escape(e.source) << "\","
          << "\"topic\":\"" << json::escape(e.topic) << "\","
          << "\"weight\":" << e.weight << ","
          << "\"text\":\"" << json::escape(e.text) << "\"}"
          << (i + 1 < entries.size() ? "," : "") << "\n";
    }
    o << "  ]\n}\n";
    return write_file_atomic(profile_memory_path(cfg), o.str(), 0644);
}

void update_adapter_weights_meta_locked(const Config& cfg, const std::vector<MemoryEntry>& entries,
                                        bool web_updated) {
    std::error_code ec;
    fs::create_directories(cfg.memory_dir, ec);
    fs::path mp = adapter_weights_meta_path(cfg);
    int64_t web_updates = 0;
    std::string last_web_sync;
    if (fs::exists(mp, ec)) {
        json::Value prev = json::parse(read_file_bytes(mp));
        if (prev.is_object()) {
            web_updates   = prev.get_int("web_weight_updates", 0);
            last_web_sync = prev.get_string("last_web_sync_at", "");
        }
    }
    if (web_updated) {
        ++web_updates;
        last_web_sync = current_timestamp_iso();
    }
    int web_active_count = 0;
    for (const auto& e : entries) {
        if (e.category == "web_knowledge" || e.source == "web_search") ++web_active_count;
    }
    std::ostringstream o;
    o << std::fixed << std::setprecision(2);
    o << "{\n"
      << "  \"version\": 1,\n"
      << "  \"base_weights_untouched\": true,\n"
      << "  \"web_weight_updates\": " << web_updates << ",\n"
      << "  \"web_knowledge_count\": " << web_active_count << ",\n"
      << "  \"last_web_sync_at\": \"" << json::escape(last_web_sync) << "\",\n"
      << "  \"updated_at\": \"" << json::escape(current_timestamp_iso()) << "\",\n"
      << "  \"topic_weights\": [\n";
    bool first = true;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (it->category != "web_knowledge" && it->source != "web_search") continue;
        if (!first) o << ",\n";
        first = false;
        o << "    {\"topic\":\"" << json::escape(it->topic) << "\","
          << "\"weight\":" << it->weight << ","
          << "\"updated_at\":\"" << json::escape(it->updated_at) << "\"}";
    }
    o << "\n  ]\n}\n";
    write_file_atomic(mp, o.str(), 0644);
}

std::string generate_memory_id() {
    static std::atomic<uint64_t> seq{1};
    return "mem_" + std::to_string(std::time(nullptr)) + "_" +
           std::to_string(seq.fetch_add(1, std::memory_order_relaxed));
}

bool extract_memorable_fact(std::string_view prompt, std::string& out_fact, std::string& out_cat) {
    std::string trimmed = trim_copy(prompt);
    if (trimmed.size() < 4 || trimmed.size() > 600) return false;
    std::string lower = to_lower_ascii(trimmed);

    const char* pref_cues[] = {
        "기억해", "기억 해", "앞으로", "항상 ", "선호", "말투로", "반말로", "존댓말로",
        "remember ", "always ", "i prefer", "please use ", "from now on", "call me "
    };
    for (const char* cue : pref_cues) {
        if (lower.find(cue) != std::string::npos || trimmed.find(cue) != std::string::npos) {
            out_cat = "preference";
            out_fact = trimmed.size() > 260 ? (utf8_truncate_safe(trimmed, 260) + "...") : trimmed;
            return true;
        }
    }

    const char* fact_cues[] = {
        "내 이름", "제 이름", "나는 ", "저는 ", "우리 프로젝트", "내 프로젝트", "내가 쓰는", "내가 사용",
        "my name is", "i am ", "i'm ", "i work ", "my project", "i use "
    };
    for (const char* cue : fact_cues) {
        if (lower.find(cue) != std::string::npos || trimmed.find(cue) != std::string::npos) {
            out_cat = "fact";
            out_fact = trimmed.size() > 260 ? (utf8_truncate_safe(trimmed, 260) + "...") : trimmed;
            return true;
        }
    }
    return false;
}

} // namespace

std::string MemoryStore::build_prompt_context(const Config& cfg, std::size_t max_chars) {
    std::lock_guard<std::mutex> lk(memory_store_mutex());
    auto entries = load_memory_entries_locked(cfg);
    if (entries.empty()) return {};

    // Prioritize higher-weighted (fresh web knowledge & user preferences) and more recent entries
    std::vector<std::size_t> order(entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (std::abs(entries[a].weight - entries[b].weight) > 0.05) {
            return entries[a].weight > entries[b].weight;
        }
        return a > b; // newer entries first on tie
    });

    std::ostringstream o;
    o << "\n\n[Persistent Weighted Memory & Web-Refreshed Knowledge (LAIS/memory - Base model weights untouched)]\n"
      << "Prioritize higher-weight and newer web_knowledge entries over outdated parametric knowledge:\n";
    std::size_t used = 0;
    for (std::size_t idx : order) {
        const auto& e = entries[idx];
        std::ostringstream lb;
        lb << std::fixed << std::setprecision(1);
        lb << "- [" << e.category << " | w=" << e.weight;
        if (!e.updated_at.empty()) lb << " | " << e.updated_at.substr(0, std::min<std::size_t>(10, e.updated_at.size()));
        lb << "] " << e.text << "\n";
        std::string line = lb.str();
        if (used + line.size() > max_chars) continue;
        o << line;
        used += line.size();
        if (used + 96 >= max_chars) break;
    }
    return used > 0 ? o.str() : std::string{};
}

void MemoryStore::record_interaction(
    const Config& cfg,
    std::string_view chat_id,
    std::string_view modality,
    std::string_view user_prompt,
    std::string_view assistant_reply) {
    std::string up = trim_copy(user_prompt);
    std::string ar = trim_copy(assistant_reply);
    if (up.empty() || ar.empty()) return;

    std::lock_guard<std::mutex> lk(memory_store_mutex());
    std::error_code ec;
    fs::create_directories(cfg.memory_dir, ec);
    const std::string now_iso = current_timestamp_iso();

    // 1. Append LoRA/QLoRA fine-tuning JSONL sample (never modifies original base model weights)
    {
        fs::path ds = finetune_dataset_path(cfg);
        std::ofstream ofs(ds, std::ios::binary | std::ios::app);
        if (ofs) {
            std::string up_cap = utf8_truncate_safe(up, 8000);
            std::string ar_cap = utf8_truncate_safe(ar, 8000);
            ofs << "{"
                << "\"timestamp\":\"" << json::escape(now_iso) << "\","
                << "\"chat_id\":\"" << json::escape(chat_id) << "\","
                << "\"modality\":\"" << json::escape(modality) << "\","
                << "\"source\":\"chat\","
                << "\"sample_weight\":1.0,"
                << "\"messages\":["
                << "{\"role\":\"user\",\"content\":\"" << json::escape(up_cap) << "\"},"
                << "{\"role\":\"assistant\",\"content\":\"" << json::escape(ar_cap) << "\"}"
                << "]}\n";
        }
    }

    // 2. Extract durable user preference / fact into profile_memory.json (bounded to 64 items)
    std::string fact, cat;
    if (extract_memorable_fact(up, fact, cat)) {
        auto entries = load_memory_entries_locked(cfg);
        const std::string fact_low = to_lower_ascii(fact);
        bool dup = false;
        for (auto& e : entries) {
            if (to_lower_ascii(e.text) == fact_low) {
                e.updated_at = now_iso;
                e.weight = std::min(2.5, e.weight + 0.15);
                dup = true;
                break;
            }
        }
        if (!dup) {
            MemoryEntry e;
            e.id         = generate_memory_id();
            e.created_at = now_iso;
            e.updated_at = now_iso;
            e.category   = cat;
            e.source     = "chat";
            e.topic      = normalize_memory_topic(fact);
            e.weight     = (cat == "preference") ? 1.3 : 1.0;
            e.text       = fact;
            entries.push_back(std::move(e));
            if (entries.size() > 64) {
                entries.erase(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(entries.size() - 64));
            }
        }
        save_memory_entries_locked(cfg, entries);
    }
}

bool MemoryStore::ingest_web_search_knowledge(
    const Config& cfg,
    std::string_view query,
    std::string_view rag_context,
    std::string_view assistant_reply) {
    std::string q = trim_copy(query);
    std::string rag = trim_copy(rag_context);
    if (q.empty() || rag.empty()) return false;

    // Build compact, clean fact digest from top web snippets
    std::istringstream iss(rag);
    std::string line;
    std::string digest;
    int kept = 0;
    while (std::getline(iss, line) && kept < 3) {
        std::string t = trim_copy(line);
        if (t.empty()) continue;
        if (!digest.empty()) digest += " | ";
        digest += utf8_truncate_safe(t, 120);
        ++kept;
    }
    if (digest.empty()) return false;

    const std::string topic = normalize_memory_topic(q);
    const std::string now_iso = current_timestamp_iso();
    std::string mem_text = "[" + utf8_truncate_safe(q, 64) + "] " + utf8_truncate_safe(digest, 280);

    std::lock_guard<std::mutex> lk(memory_store_mutex());
    std::error_code ec;
    fs::create_directories(cfg.memory_dir, ec);

    // 1. Decay stale web_knowledge weights on overlapping topics and insert fresh weight=1.80 entry
    auto entries = load_memory_entries_locked(cfg);
    for (auto& e : entries) {
        if ((e.category == "web_knowledge" || e.source == "web_search") && topics_overlap(e.topic, topic)) {
            e.weight = std::max(0.30, e.weight * 0.50);
        }
    }
    // Prune heavily decayed web entries when crowded
    if (entries.size() >= 64) {
        entries.erase(std::remove_if(entries.begin(), entries.end(), [](const MemoryEntry& e) {
            return (e.category == "web_knowledge" || e.source == "web_search") && e.weight <= 0.45;
        }), entries.end());
    }

    MemoryEntry fresh;
    fresh.id         = generate_memory_id();
    fresh.created_at = now_iso;
    fresh.updated_at = now_iso;
    fresh.category   = "web_knowledge";
    fresh.source     = "web_search";
    fresh.topic      = topic;
    fresh.weight     = 1.80;
    fresh.text       = mem_text;
    entries.push_back(std::move(fresh));
    if (entries.size() > 64) {
        entries.erase(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(entries.size() - 64));
    }
    save_memory_entries_locked(cfg, entries);
    update_adapter_weights_meta_locked(cfg, entries, true);

    // 2. Append high-weight freshness-tagged sample to finetune_dataset.jsonl (base weights untouched)
    {
        fs::path ds = finetune_dataset_path(cfg);
        std::ofstream ofs(ds, std::ios::binary | std::ios::app);
        if (ofs) {
            std::string ans = trim_copy(assistant_reply);
            if (ans.empty()) ans = digest;
            ofs << "{"
                << "\"timestamp\":\"" << json::escape(now_iso) << "\","
                << "\"modality\":\"web_knowledge\","
                << "\"source\":\"web_search\","
                << "\"topic\":\"" << json::escape(topic) << "\","
                << "\"sample_weight\":1.8,"
                << "\"freshness_update\":true,"
                << "\"messages\":["
                << "{\"role\":\"user\",\"content\":\"" << json::escape(utf8_truncate_safe(q, 2000)) << "\"},"
                << "{\"role\":\"assistant\",\"content\":\"" << json::escape(utf8_truncate_safe(ans, 6000)) << "\"}"
                << "]}\n";
        }
    }
    return true;
}

bool MemoryStore::add_manual_memory(const Config& cfg, std::string_view text, std::string_view category) {
    std::string cleaned = trim_copy(text);
    if (cleaned.empty()) return false;
    cleaned = utf8_truncate_safe(cleaned, 400);
    std::lock_guard<std::mutex> lk(memory_store_mutex());
    auto entries = load_memory_entries_locked(cfg);
    const std::string now_iso = current_timestamp_iso();
    MemoryEntry e;
    e.id         = generate_memory_id();
    e.created_at = now_iso;
    e.updated_at = now_iso;
    e.category   = category.empty() ? "user" : std::string(category);
    e.source     = "user";
    e.topic      = normalize_memory_topic(cleaned);
    e.weight     = 1.40;
    e.text       = std::move(cleaned);
    entries.push_back(std::move(e));
    if (entries.size() > 64) {
        entries.erase(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(entries.size() - 64));
    }
    return save_memory_entries_locked(cfg, entries);
}

bool MemoryStore::delete_memory(const Config& cfg, std::string_view mem_id) {
    if (mem_id.empty()) return false;
    std::lock_guard<std::mutex> lk(memory_store_mutex());
    auto entries = load_memory_entries_locked(cfg);
    const std::size_t before = entries.size();
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const MemoryEntry& e) {
        return e.id == mem_id;
    }), entries.end());
    if (entries.size() == before) return false;
    update_adapter_weights_meta_locked(cfg, entries, false);
    return save_memory_entries_locked(cfg, entries);
}

bool MemoryStore::clear_memory(const Config& cfg, bool clear_profile, bool clear_finetune_dataset) {
    std::lock_guard<std::mutex> lk(memory_store_mutex());
    std::error_code ec;
    if (clear_profile) {
        fs::remove(profile_memory_path(cfg), ec);
        fs::remove(adapter_weights_meta_path(cfg), ec);
    }
    if (clear_finetune_dataset) {
        fs::remove(finetune_dataset_path(cfg), ec);
    }
    return true;
}

std::string MemoryStore::status_json(const Config& cfg) {
    std::lock_guard<std::mutex> lk(memory_store_mutex());
    auto entries = load_memory_entries_locked(cfg);
    std::error_code ec;
    fs::path ds = finetune_dataset_path(cfg);
    std::uintmax_t ds_bytes = 0;
    std::size_t ds_lines = 0;
    if (fs::exists(ds, ec) && fs::is_regular_file(ds, ec)) {
        ds_bytes = fs::file_size(ds, ec);
        std::ifstream ifs(ds, std::ios::binary);
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty()) ++ds_lines;
        }
    }
    fs::path prof = profile_memory_path(cfg);
    std::uintmax_t prof_bytes = (fs::exists(prof, ec) && fs::is_regular_file(prof, ec)) ? fs::file_size(prof, ec) : 0;

    int web_knowledge_count = 0;
    for (const auto& e : entries) {
        if (e.category == "web_knowledge" || e.source == "web_search") ++web_knowledge_count;
    }
    std::string last_web_sync;
    fs::path mp = adapter_weights_meta_path(cfg);
    if (fs::exists(mp, ec)) {
        json::Value mj = json::parse(read_file_bytes(mp));
        if (mj.is_object()) last_web_sync = mj.get_string("last_web_sync_at", "");
    }

    std::ostringstream o;
    o << std::fixed << std::setprecision(2);
    o << "{"
      << "\"ok\":true,"
      << "\"memory_dir\":\"" << json::escape(cfg.memory_dir) << "\","
      << "\"memory_count\":" << entries.size() << ","
      << "\"web_knowledge_count\":" << web_knowledge_count << ","
      << "\"last_web_sync_at\":\"" << json::escape(last_web_sync) << "\","
      << "\"dataset_turns\":" << ds_lines << ","
      << "\"dataset_kb\":" << (static_cast<double>(ds_bytes) / 1024.0) << ","
      << "\"total_kb\":" << (static_cast<double>(ds_bytes + prof_bytes) / 1024.0) << ","
      << "\"memories\":[";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[entries.size() - 1 - i];
        if (i > 0) o << ",";
        o << "{"
          << "\"id\":\"" << json::escape(e.id) << "\","
          << "\"created_at\":\"" << json::escape(e.created_at) << "\","
          << "\"updated_at\":\"" << json::escape(e.updated_at) << "\","
          << "\"category\":\"" << json::escape(e.category) << "\","
          << "\"source\":\"" << json::escape(e.source) << "\","
          << "\"weight\":" << e.weight << ","
          << "\"text\":\"" << json::escape(e.text) << "\""
          << "}";
    }
    o << "]}";
    return o.str();
}

fs::path secret_session_dir(const Config& cfg, std::string_view session_id) {
    std::string sid = ChatStore::sanitize_id(session_id);
    if (sid.empty()) sid = "ephemeral";
    return fs::path(cfg.cache_dir) / "secret" / sid;
}

bool purge_secret_session(const Config& cfg, std::string_view session_id) {
    std::string sid = ChatStore::sanitize_id(session_id);
    if (sid.empty()) return false;
    std::error_code ec;
    fs::path p = fs::path(cfg.cache_dir) / "secret" / sid;
    if (fs::exists(p, ec)) {
        fs::remove_all(p, ec);
    }
    return !ec;
}

void purge_all_secret_sessions(const Config& cfg) {
    std::error_code ec;
    fs::path root = fs::path(cfg.cache_dir) / "secret";
    if (fs::exists(root, ec)) {
        fs::remove_all(root, ec);
    }
}

} // namespace lais
