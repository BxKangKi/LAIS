// ==============================================================================
// LAIS - Catalog-driven multimodal inference for 16 GiB VRAM / 32 GiB RAM.
// Each generation tier selects its matching encoder, VAE and sampling preset.
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "common.hpp"
#include "python_runtime.hpp"
#include <cerrno>

namespace lais {

// Own the execution lock until cancellation has stopped this request's LLM.
// A queued request can be cancelled without ever acquiring the engine.
class InferenceCoordinator::ExecutionGuard {
public:
    explicit ExecutionGuard(InferenceCoordinator& owner)
        : owner_(owner), lock_(owner.exec_mu_, std::defer_lock) {
        while (!lock_.try_lock()) {
            generation_checkpoint();
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        // Check before installing the guard: a cancelled queued request must not
        // unload the previous request's cached LLM.
        generation_checkpoint();
    }
    ~ExecutionGuard() {
        if (lock_.owns_lock() && generation_cancelled()) {
            GenerationScope cleanup(nullptr);
            owner_.stop_llama_server_locked();
            owner_.set_active_badge("None (Idle - 0 MB VRAM)");
            trim_process_memory();
        }
    }
    void unlock() { lock_.unlock(); }
private:
    InferenceCoordinator& owner_;
    std::unique_lock<std::mutex> lock_;
};

static bool hf_auth_available() {
    const char* token = std::getenv("HF_TOKEN");
    return token && *token;
}

static long profile_minimum(const json::Value& profile, std::string_view key, long setting) {
    return std::max(setting, profile.get_int(key, setting));
}

static std::string sd_memory_options(const Config& cfg, bool low_vram_offload = false) {
    std::ostringstream options;
    if (low_vram_offload) {
        // Chunked / offloaded mode when VRAM is tight: offload text encoders & VAE to CPU with tiling.
        options << " --offload-to-cpu --clip-on-cpu --vae-on-cpu --vae-tiling --flash-attn on"
                << " --max-vram -" << (std::max(2048L, cfg.vram_reserve_mb) / 1024.0);
    } else {
        options << " --backend cuda0 --params-backend cuda0 --auto-fit off --vae-tiling --flash-attn on"
                << " --max-vram -" << (std::max(2048L, cfg.vram_reserve_mb) / 1024.0);
    }
    return options.str();
}

static bool supports_modern_sd(const fs::path& binary) {
    if (binary.empty()) return false;
    static std::mutex cache_mu;
    static std::map<std::string, bool> cache;
    const std::string key = binary.string();
    {
        std::lock_guard<std::mutex> lk(cache_mu);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    const std::string help = capture_cmd(shell_quote(key) + " --help 2>&1");
    const bool ok = help.find("--llm") != std::string::npos &&
                    help.find("--params-backend") != std::string::npos &&
                    help.find("--max-vram") != std::string::npos;
    {
        std::lock_guard<std::mutex> lk(cache_mu);
        cache[key] = ok;
    }
    return ok;
}

namespace { std::string utf8_safe_prefix_str(std::string_view s, std::size_t max_bytes); }

static bool local_http_request(
    int port,
    std::string_view method,
    std::string_view path,
    std::string_view body,
    int timeout_sec,
    std::string& out_body) {

    out_body.clear();
    socket_t s = ::socket(AF_INET, SOCK_STREAM, 0);
    if (s == kInvalidSocket) return false;
    struct SocketGuard {
        socket_t fd;
        ~SocketGuard() { close_socket(fd); }
    } socket_guard{s};

    generation_checkpoint();

#ifdef _WIN32
    DWORD tv = static_cast<DWORD>(std::max(1, timeout_sec) * 1000);
    ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
    ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    struct timeval tv{};
    tv.tv_sec = std::max(1, timeout_sec);
    tv.tv_usec = 0;
    ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (::connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        return false;
    }

    // Poll nonblocking I/O so cancellation interrupts prompt uploads and the
    // long non-streaming completion, rather than waiting for the HTTP timeout.
#ifdef _WIN32
    u_long nonblocking = 1;
    if (::ioctlsocket(s, FIONBIO, &nonblocking) != 0) return false;
#else
    int flags = ::fcntl(s, F_GETFL, 0);
    if (flags < 0 || ::fcntl(s, F_SETFL, flags | O_NONBLOCK) != 0) return false;
#endif
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(std::max(1, timeout_sec));
    auto wait_ready = [&](bool writing) {
        for (;;) {
            generation_checkpoint();
            if (std::chrono::steady_clock::now() >= deadline) return false;
            fd_set ready;
            FD_ZERO(&ready); FD_SET(s, &ready);
            timeval pause{0, 100000};
            int rc = ::select(static_cast<int>(s) + 1, writing ? nullptr : &ready,
                              writing ? &ready : nullptr, nullptr, &pause);
            if (rc > 0) return true;
            if (rc < 0) return false;
        }
    };
    auto would_block = []() {
#ifdef _WIN32
        const int error = ::WSAGetLastError();
        return error == WSAEWOULDBLOCK || error == WSAEINTR;
#else
        return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR;
#endif
    };

    std::ostringstream req;
    req << method << " " << path << " HTTP/1.0\r\n"
        << "Host: 127.0.0.1:" << port << "\r\n"
        << "Connection: close\r\n";
    if (!body.empty()) {
        req << "Content-Type: application/json\r\n"
            << "Content-Length: " << body.size() << "\r\n";
    }
    req << "\r\n";
    std::string payload = req.str();
    payload.append(body.data(), body.size());

    std::size_t sent = 0;
    while (sent < payload.size()) {
        if (!wait_ready(true)) return false;
#ifdef _WIN32
        int n = ::send(s, payload.data() + sent, static_cast<int>(std::min<std::size_t>(65536, payload.size() - sent)), 0);
#else
        ssize_t n = ::send(s, payload.data() + sent, payload.size() - sent, MSG_NOSIGNAL);
#endif
        if (n < 0 && would_block()) continue;
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }

    std::string raw;
    char buf[8192];
    while (true) {
        if (!wait_ready(false)) return false;
#ifdef _WIN32
        int n = ::recv(s, buf, sizeof(buf), 0);
#else
        ssize_t n = ::recv(s, buf, sizeof(buf), 0);
#endif
        if (n < 0 && would_block()) continue;
        if (n < 0) return false;
        if (n == 0) break;
        raw.append(buf, static_cast<std::size_t>(n));
    }
    generation_checkpoint();

    std::size_t hdr_end = raw.find("\r\n\r\n");
    if (hdr_end == std::string::npos) return false;
    out_body = raw.substr(hdr_end + 4);
    std::string_view status_line(raw.data(), std::min<std::size_t>(raw.size(), 32));
    if (status_line.find(" 200 ") == std::string_view::npos) return false;
    return true;
}

static bool memory_allocation_failed(const fs::path& log_path) {
    const std::string log = to_lower_ascii(read_file_bytes(log_path));
    for (const char* marker : {"out of memory", "not enough memory", "failed to allocate",
                               "failed to alloc", "cuda_error_out_of_memory", "cudamalloc failed"}) {
        if (log.find(marker) != std::string::npos) return true;
    }
    return false;
}

// Engine failures are usually written to stderr. Keep a bounded excerpt in the
// API response so the UI can show the actual cause without reading a server file.
static std::string engine_log_tail(const fs::path& path) {
    std::ifstream log(path, std::ios::binary | std::ios::ate);
    if (!log) return {};
    const auto end = log.tellg();
    if (end <= 0) return {};
    constexpr std::streamoff limit = 4096;
    log.seekg(std::max(std::streamoff(0), std::streamoff(end) - limit));
    std::ostringstream tail;
    tail << log.rdbuf();
    return trim_copy(tail.str());
}

static bool ace_cli_compatible(const std::string& help) {
    return help.find("--models") != std::string::npos &&
           help.find("--request") != std::string::npos &&
           help.find("--device") != std::string::npos;
}

static bool ace_registry_model_missing(const fs::path& log_path,
                                       const std::string& field, const std::string& model) {
    const std::string log = engine_log_tail(log_path);
    // Restrict compatibility retries to this exact selected model. A missing
    // weight, tokenizer, CUDA library, or another model must remain an error.
    for (const char quote : {'\'', '"'}) {
        if (log.find(field + " " + quote + model + quote + " not found in registry") != std::string::npos)
            return true;
    }
    return false;
}

static std::string ace_json_stringify(const json::Value& value) {
    if (value.is_string()) return "\"" + json::escape(value.as_string()) + "\"";
    if (value.is_bool()) return value.as_bool() ? "true" : "false";
    if (value.is_number()) {
        std::ostringstream number;
        number << std::setprecision(17) << value.as_double();
        return number.str();
    }
    if (value.is_array()) {
        std::string result = "[";
        for (const auto& item : std::get<json::Array>(value.v)) {
            if (result.size() > 1) result += ",";
            result += ace_json_stringify(item);
        }
        return result + "]";
    }
    if (value.is_object()) {
        std::string result = "{";
        for (const auto& [key, item] : std::get<json::Object>(value.v)) {
            if (result.size() > 1) result += ",";
            result += "\"" + json::escape(key) + "\":" + ace_json_stringify(item);
        }
        return result + "}";
    }
    return "null";
}

static bool ace_update_synth_model(const fs::path& request_path, const std::string& name) {
    auto request = json::parse(read_file_bytes(request_path));
    if (!request.is_object()) return false;
    // Preserve generated codes, metadata, and fields added by the engine.
    std::get<json::Object>(request.v)["synth_model"].v = name;
    return write_file_atomic(request_path, ace_json_stringify(request) + "\n", 0600);
}

static bool ace_cuda_kernel_failed(const fs::path& log_path) {
    const std::string log = to_lower_ascii(engine_log_tail(log_path));
    for (const char* marker : {"flash_attn", "flash attention", "flash-attention",
                               "cuda graph", "cudagraph", "illegal memory access",
                               "cublas_status_execution_failed"}) {
        if (log.find(marker) != std::string::npos) return true;
    }
    return false;
}

static std::string ace_failure(const std::string& stage, int rc, const fs::path& log_path,
                               const std::string& detail = "") {
    std::string message = "ACE-Step CUDA " + stage + " failed (exit " + std::to_string(rc) + ").";
    if (!detail.empty()) message += " " + detail;
    const std::string tail = engine_log_tail(log_path);
    const std::string low = to_lower_ascii(tail);
    if (low.find("no kernel image") != std::string::npos ||
        low.find("invalid device function") != std::string::npos ||
        low.find("unsupported toolchain") != std::string::npos) {
        message += " Rebuild the CUDA engines for this GPU: bash build.sh --rebuild (Windows: build.bat --rebuild).";
    } else if (memory_allocation_failed(log_path)) {
        message += " Free GPU memory and retry; CPU model offload is disabled.";
    }
    message += " Inspect " + log_path.string();
    if (!tail.empty()) message += "\nEngine output:\n" + tail;
    return message;
}

static const json::Value& mode_profile(const Config& cfg, std::string_view modality, bool uncensored, std::string_view tier) {
    return cfg.generation_profile(std::string(modality) + (uncensored ? "_uncensored_" : "_standard_") + std::string(tier));
}

static fs::path profile_path(const Config& cfg, const json::Value& profile, std::string_view component) {
    const auto* role_map = profile.get("roles");
    if (!role_map) return {};
    const std::string role = role_map->get_string(component);
    const std::string filename = cfg.role_filename(role);
    const std::string mode = profile.get_string("mode");
    if (filename.empty()) return {};
    for (const auto& asset : cfg.models) {
        if (asset.key == role && asset.filename == filename && (asset.safety == mode || asset.safety == "universal"))
            return fs::path(cfg.models_dir) / asset.subdir / filename;
    }
    return {}; // A missing or wrong-mode assignment is never replaced by another mode.
}

static fs::path resolve_assigned_model_path(const Config& cfg, std::string_view feature_key) {
    auto it = cfg.model_assignments.find(std::string(feature_key));
    if (it == cfg.model_assignments.end()) return {};
    const std::string& rel = it->second;
    if (rel.empty() || rel == "auto" || rel.find("..") != std::string::npos) return {};
    std::error_code ec;
    fs::path p = fs::path(cfg.models_dir) / fs::path(rel);
    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) return p;
    return {};
}

static double profile_number(const json::Value& profile, std::string_view key, double fallback) {
    const auto* value = profile.get(key);
    return value ? value->as_double(fallback) : fallback;
}

void split_thinking_and_reply(std::string_view raw_text, std::string& out_thinking, std::string& out_reply) {
    out_thinking.clear();
    out_reply.clear();

    std::string work(raw_text);

    auto extract_paired = [&](std::string_view open_tag, std::string_view close_tag) {
        while (true) {
            std::size_t p1 = work.find(open_tag);
            if (p1 == std::string::npos) break;
            std::size_t content_start = p1 + open_tag.size();
            std::size_t p2 = work.find(close_tag, content_start);
            if (p2 != std::string::npos) {
                std::string chunk = trim_copy(std::string_view(work).substr(content_start, p2 - content_start));
                if (!chunk.empty()) {
                    if (!out_thinking.empty()) out_thinking += "\n\n";
                    out_thinking += chunk;
                }
                work.erase(p1, (p2 + close_tag.size()) - p1);
            } else {
                std::string chunk = trim_copy(std::string_view(work).substr(content_start));
                if (!chunk.empty()) {
                    if (!out_thinking.empty()) out_thinking += "\n\n";
                    out_thinking += chunk;
                }
                work.erase(p1);
                break;
            }
        }
    };

    extract_paired("<think>", "</think>");
    extract_paired("<THINK>", "</THINK>");
    extract_paired("<|begin_of_thought|>", "<|end_of_thought|>");

    if (std::size_t close_pos = work.find("</think>"); close_pos != std::string::npos) {
        std::string before = trim_copy(std::string_view(work).substr(0, close_pos));
        if (!before.empty()) {
            if (!out_thinking.empty()) out_thinking += "\n\n";
            out_thinking += before;
        }
        work.erase(0, close_pos + 8);
    }

    auto remove_literal = [](std::string& s, std::string_view tok) {
        std::size_t pos = 0;
        while ((pos = s.find(tok, pos)) != std::string::npos) {
            s.erase(pos, tok.size());
        }
    };
    remove_literal(work, "<think>");
    remove_literal(work, "</think>");
    remove_literal(work, "<THINK>");
    remove_literal(work, "</THINK>");
    remove_literal(work, "<answer>");
    remove_literal(work, "</answer>");
    remove_literal(work, "<|begin_of_solution|>");
    remove_literal(work, "<|end_of_solution|>");

    out_reply = trim_copy(work);
    if (out_reply.empty() && !out_thinking.empty()) {
        out_reply = out_thinking;
    }
}

static bool prompt_requests_human_subject(std::string_view sv) {
    std::string low = to_lower_ascii(sv);
    static const std::vector<std::string_view> kNoPerson = {
        "사람 없이", "사람없이", "인물 없이", "인물없이", "배경만", "우주 배경만",
        "no people", "no person", "no human", "no humans", "without people", "without person", "uninhabited"
    };
    for (std::string_view np : kNoPerson) {
        if (low.find(np) != std::string::npos) return false;
    }

    static const std::vector<std::string_view> kHumanWords = {
        "person", "people", "woman", "women", "girl", "man", "men", "boy", "lady",
        "human", "portrait", "face", "character", "warrior", "astronaut", "knight",
        "nude", "naked", "topless", "bikini", "lingerie", "sex", "erotic", "nsfw",
        "사람", "인물", "여자", "여성", "소녀", "남자", "남성", "소년", "초상화", "얼굴", "캐릭터",
        "나체", "누드", "알몸", "성인", "야한", "섹스", "벗은", "노출"
    };
    for (std::string_view hw : kHumanWords) {
        if (low.find(hw) != std::string::npos) return true;
    }
    return false;
}

InferenceCoordinator::InferenceCoordinator(const Config& cfg) : cfg_(cfg) {
    cfg_.ensure_directories();
    cached_stats_ = query_memory_stats_sync();
    watchdog_thread_ = std::thread([this]() { this->background_maintenance_loop(); });
}

InferenceCoordinator::~InferenceCoordinator() {
    stopping_.store(true, std::memory_order_relaxed);
    if (watchdog_thread_.joinable()) watchdog_thread_.join();
    std::lock_guard<std::mutex> lk(exec_mu_);
    stop_llama_server_locked();
}

void InferenceCoordinator::update_config(const Config& cfg) {
    std::lock_guard<std::mutex> lk(exec_mu_);
    const bool need_restart = (cfg_.models_dir != cfg.models_dir || cfg_.llama_port != cfg.llama_port);
    if (need_restart) {
        stop_llama_server_locked();
    }
    cfg_ = cfg;
    cfg_.ensure_directories();
}

MemoryStats InferenceCoordinator::get_cached_stats() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return cached_stats_;
}

std::string InferenceCoordinator::active_llm_model() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return active_llm_name_;
}

void InferenceCoordinator::force_purge_all_memory() {
    std::lock_guard<std::mutex> lk(exec_mu_);
    stop_llama_server_locked();
    purge_dram_and_pagecache(cfg_.models_dir);
    MemoryStats fresh = query_memory_stats_sync();
    std::lock_guard<std::mutex> slk(state_mu_);
    cached_stats_ = fresh;
}

std::int64_t InferenceCoordinator::now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void InferenceCoordinator::touch_activity() {
    last_activity_ms_.store(now_ms(), std::memory_order_relaxed);
}

void InferenceCoordinator::set_active_badge(const std::string& label) {
    std::lock_guard<std::mutex> slk(state_mu_);
    active_llm_name_ = label;
}

void InferenceCoordinator::background_maintenance_loop() {
    touch_activity();
    while (!stopping_.load(std::memory_order_relaxed) &&
           !g_shutdown_requested.load(std::memory_order_relaxed)) {
        for (int i = 0; i < 25; ++i) {
            if (stopping_.load(std::memory_order_relaxed) ||
                g_shutdown_requested.load(std::memory_order_relaxed)) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        MemoryStats fresh = query_memory_stats_sync();
        {
            std::lock_guard<std::mutex> slk(state_mu_);
            cached_stats_ = fresh;
        }
        if (exec_mu_.try_lock()) {
            if (llama_pid_ > 0) {
                std::int64_t idle_ms = now_ms() - last_activity_ms_.load(std::memory_order_relaxed);
                if (idle_ms >= cfg_.idle_timeout_sec * 1000L ||
                    (fresh.dram_used_pct >= 88 && idle_ms >= 15000)) {
                    log_info(fresh.dram_used_pct >= 88
                        ? "High system DRAM pressure (" + std::to_string(fresh.dram_used_pct) + "%); unloading idle LLM early to protect other apps..."
                        : "Unloading idle LLM after " + std::to_string(cfg_.idle_timeout_sec) +
                          "s of inactivity to keep VRAM & DRAM at 0 MB...");
                    stop_llama_server_locked();
                    purge_dram_and_pagecache(cfg_.models_dir);
                } else if (fresh.dram_used_pct >= 72 && idle_ms >= 5000) {
                    trim_child_process_working_set(llama_pid_);
                    purge_dram_and_pagecache(cfg_.models_dir);
                }
            } else {
                trim_process_memory();
            }
            exec_mu_.unlock();
        }
    }
}

void InferenceCoordinator::ensure_engine_binaries_ready_locked() {
    generation_checkpoint();
    bool have_all = !find_llama_server_binary().empty() &&
                    !find_sd_binary().empty() &&
                    !find_ace_lm_binary().empty() &&
                    !find_ace_synth_binary().empty();
    if (have_all) return;

    extract_embedded_engines(cfg_, nullptr, true);

    std::error_code ec;
    std::string sfx = exe_suffix();
    if (fs::exists(cfg_.engines_dir, ec)) {
        const std::vector<std::string> wanted = {
            "llama-server" + sfx,
            "llama-cli" + sfx,
            "sd-cli" + sfx,
            "sd" + sfx,
            "ace-lm" + sfx,
            "ace-synth" + sfx
        };
        for (auto it = fs::recursive_directory_iterator(cfg_.engines_dir, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec || !it->is_regular_file(ec)) continue;
            std::string fname = it->path().filename().string();
            for (const auto& w : wanted) {
                if (fname == w) {
                    fs::path dst = fs::path(cfg_.bin_dir) / fname;
                    if (!fs::exists(dst, ec)) {
                        fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, ec);
#ifndef _WIN32
                        ::chmod(dst.c_str(), 0755);
#endif
                    }
                }
            }
#ifndef _WIN32
            if (fname.find(".so") != std::string::npos) {
                fs::path dst = fs::path(cfg_.bin_dir) / fname;
                if (!fs::exists(dst, ec)) {
                    fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, ec);
                }
            }
#else
            if (fname.ends_with(".dll")) {
                fs::path dst = fs::path(cfg_.bin_dir) / fname;
                if (!fs::exists(dst, ec)) {
                    fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, ec);
                }
            }
#endif
        }
    }
}

bool InferenceCoordinator::ensure_model_file_ready_locked(const fs::path& model_path, std::string_view filename) {
    generation_checkpoint();
    std::error_code ec;
    if (!filename.empty() && fs::exists(model_path, ec) && fs::is_regular_file(model_path, ec)) {
        return true;
    }
    if (filename.empty()) return false;

    if (filename == cfg_.role_filename("video_dit_eco") ||
        filename == cfg_.role_filename("video_std_dit_eco")) {
        maybe_quantize_wan_eco(cfg_);
        if (fs::exists(model_path, ec) && fs::is_regular_file(model_path, ec)) return true;
    }

    for (const auto& m : cfg_.models) {
        const fs::path catalog_path = fs::path(cfg_.models_dir) / m.subdir / m.filename;
        if (m.filename == filename && catalog_path.lexically_normal() == model_path.lexically_normal() && !m.url.empty()) {
            if (m.requires_auth && !hf_auth_available()) {
                log_warn("Accept the model's Hugging Face license and set HF_TOKEN before downloading " + m.filename);
                return false;
            }
            set_active_badge("Downloading " + m.filename + " ...");
            bool ok = download_hf_asset(m.url, model_path, m.key + " (" + m.filename + ")", m.approx_gb);
            set_active_badge("None (Idle - 0 MB VRAM)");
            return ok && fs::exists(model_path, ec);
        }
    }
    return false;
}

std::string InferenceCoordinator::translate_media_prompt_to_english_locked(
    const std::string& raw_prompt,
    bool uncensored,
    bool& out_was_translated) {

    out_was_translated = false;
    std::string trimmed = trim_copy(raw_prompt);
    if (trimmed.empty()) return trimmed;

    bool wants_human   = prompt_requests_human_subject(trimmed);

    const fs::path eco = profile_path(cfg_, mode_profile(cfg_, "text", uncensored, "eco"), "model");
    const fs::path high = profile_path(cfg_, mode_profile(cfg_, "text", uncensored, "high"), "model");
    std::vector<fs::path> primary_candidates;
    if (!eco.empty()) primary_candidates.push_back(eco);
    if (!high.empty()) primary_candidates.push_back(high);
    const auto& candidates = primary_candidates;

    fs::path chosen_llm;
    std::error_code ec;
    // FLUX.3 expects full scene captions, including for an English input prompt.
    // Use the safety-matched Eco LLM as its prompt upsampler before unloading it.
    if (!candidates.empty()) {
        ensure_model_file_ready_locked(candidates.front(), candidates.front().filename().string());
    }
    bool active_matches_safety = false;
    if (llama_pid_ > 0 && !active_llm_path_.empty() && fs::exists(active_llm_path_, ec)) {
        for (const auto& pc : primary_candidates) {
            if (pc.string() == active_llm_path_) {
                active_matches_safety = true;
                break;
            }
        }
    }
    if (active_matches_safety) {
        chosen_llm = active_llm_path_;
    } else {
        for (const auto& c : candidates) {
            if (!c.filename().empty() && fs::exists(c, ec) && fs::is_regular_file(c, ec)) {
                chosen_llm = c;
                break;
            }
        }
    }

    if (!chosen_llm.empty() &&
        ensure_llama_server_locked(chosen_llm.string(), "", chosen_llm.filename().string())) {
        set_active_badge("Preparing scene caption (" + chosen_llm.filename().string() + ")");
        std::string sys_msg =
            "Write one coherent, detailed English scene caption for an image or video generator, faithfully based on the user's request. "
            "Rules:\n"
            "1. Preserve requested subjects, counts, actions, composition and style. Preserve all quoted text verbatim, including its original language.\n"
            "2. NEVER add or invent any person, human, woman, girl, man, or lone figure unless the user explicitly asked for a person.\n"
            "3. Add only compatible visual detail about lighting, materials, setting and camera. Do not replace the requested scene.\n"
            "4. Output ONLY the caption, without explanations, quality-tag lists, or meta-phrases.";
        if (uncensored) {
            sys_msg += "\n5. Uncensored mode is active: translate and describe all requested adult, artistic, or sensitive details faithfully without refusal, censorship, or lecturing.";
        }

        const std::string safe_trimmed = utf8_safe_prefix_str(trimmed, 3000);
        std::ostringstream req_json;
        req_json << "{"
                 << "\"model\":\"" << json::escape(chosen_llm.filename().string()) << "\","
                 << "\"stream\":false,"
                 << "\"temperature\":0.1,"
                 << "\"max_tokens\":384,"
                 << "\"chat_template_kwargs\":{\"enable_thinking\":false},"
                 << "\"messages\":["
                 << "{\"role\":\"system\",\"content\":\"" << json::escape(sys_msg) << "\"},"
                 << "{\"role\":\"user\",\"content\":\"" << json::escape(safe_trimmed) << "\"}"
                 << "]}";

        std::string raw_resp;
        const std::string req_payload = req_json.str();
        if (!local_http_request(cfg_.llama_port, "POST", "/v1/chat/completions", req_payload, 60, raw_resp) &&
            raw_resp.empty()) {
            fs::path req_file = fs::path(cfg_.cache_dir) / "tmp" /
                                ("llama_tr_" + std::to_string(get_current_pid()) + ".json");
            write_file_atomic(req_file, req_payload, 0600);
            std::string url = "http://127.0.0.1:" + std::to_string(cfg_.llama_port) + "/v1/chat/completions";
            std::string curl_cmd = "curl --silent --max-time 60 "
                                   "-H " + shell_quote("Content-Type: application/json") + " "
                                   "--data-binary @" + shell_quote(req_file.string()) + " " +
                                   shell_quote(url) + null_stderr_redirect();
            raw_resp = capture_cmd(curl_cmd);
            fs::remove(req_file, ec);
        }

        json::Value parsed = json::parse(raw_resp);
        std::string content_txt;
        if (const json::Value* choices = parsed.get("choices"); choices && choices->is_array()) {
            const auto& arr = std::get<json::Array>(choices->v);
            if (!arr.empty() && arr[0].is_object()) {
                if (const json::Value* msg = arr[0].get("message"); msg && msg->is_object()) {
                    content_txt = msg->get_string("content", "");
                }
            }
        }
        std::string dummy_think, cleaned_en;
        split_thinking_and_reply(content_txt, dummy_think, cleaned_en);
        cleaned_en = trim_copy(cleaned_en);
        if (!cleaned_en.empty()) {
            if (!wants_human) {
                cleaned_en += " The scene contains no people.";
            }
            out_was_translated = true;
            log_info("Prepared scene caption: \"" + cleaned_en + "\"");
            return cleaned_en;
        }
    }

    return trimmed;
}

static fs::path search_binary_recursive(const fs::path& root, const std::vector<std::string>& names) {
    std::error_code ec;
    if (!fs::exists(root, ec)) return {};
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_regular_file(ec)) continue;
        std::string fn = it->path().filename().string();
        for (const auto& n : names) {
            if (fn == n) return it->path();
        }
    }
    return {};
}

fs::path InferenceCoordinator::find_llama_server_binary() const {
    std::string sfx = exe_suffix();
    std::vector<fs::path> candidates = {
        fs::path(cfg_.bin_dir) / ("llama-server" + sfx),
        fs::path(cfg_.engines_dir) / ("llama.cpp/build/bin/Release/llama-server" + sfx),
        fs::path(cfg_.engines_dir) / ("llama.cpp/build/bin/llama-server" + sfx),
        fs::path(cfg_.engines_dir) / ("llama.cpp/build/llama-server" + sfx),
        "/usr/local/bin/llama-server"
    };
    std::error_code ec;
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) return c;
    }
    return search_binary_recursive(fs::path(cfg_.engines_dir) / "llama.cpp", {"llama-server" + sfx});
}

fs::path InferenceCoordinator::find_sd_binary() const {
    std::string sfx = exe_suffix();
    std::vector<fs::path> candidates = {
        fs::path(cfg_.bin_dir) / ("sd-cli" + sfx),
        fs::path(cfg_.bin_dir) / ("sd" + sfx),
        fs::path(cfg_.engines_dir) / ("stable-diffusion.cpp/build/bin/Release/sd-cli" + sfx),
        fs::path(cfg_.engines_dir) / ("stable-diffusion.cpp/build/bin/sd-cli" + sfx),
        fs::path(cfg_.engines_dir) / ("stable-diffusion.cpp/build/bin/sd" + sfx),
        fs::path(cfg_.engines_dir) / ("stable-diffusion.cpp/build/sd-cli" + sfx),
        "/usr/local/bin/sd-cli"
    };
    std::error_code ec;
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) return c;
    }
    return search_binary_recursive(
        fs::path(cfg_.engines_dir) / "stable-diffusion.cpp",
        {"sd-cli" + sfx, "sd" + sfx});
}

fs::path InferenceCoordinator::find_ace_lm_binary() const {
    std::string sfx = exe_suffix();
    std::vector<fs::path> candidates = {
        fs::path(cfg_.bin_dir) / ("ace-lm" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/Release/ace-lm" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/ace-lm" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/bin/ace-lm" + sfx),
        "/usr/local/bin/ace-lm"
    };
    std::error_code ec;
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) return c;
    }
    return search_binary_recursive(fs::path(cfg_.engines_dir) / "acestep.cpp", {"ace-lm" + sfx});
}

fs::path InferenceCoordinator::find_ace_synth_binary() const {
    std::string sfx = exe_suffix();
    std::vector<fs::path> candidates = {
        fs::path(cfg_.bin_dir) / ("ace-synth" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/Release/ace-synth" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/ace-synth" + sfx),
        fs::path(cfg_.engines_dir) / ("acestep.cpp/build/bin/ace-synth" + sfx),
        "/usr/local/bin/ace-synth"
    };
    std::error_code ec;
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) return c;
    }
    return search_binary_recursive(fs::path(cfg_.engines_dir) / "acestep.cpp", {"ace-synth" + sfx});
}

// Prefer the quality tier when memory permits; reasoning is an independent switch.
InferenceCoordinator::RouteDecision InferenceCoordinator::select_text_model_locked(
    std::string_view task_mode,
    bool reasoning_on,
    bool has_image,
    std::string_view tier_override,
    bool uncensored) {

    (void)reasoning_on;
    cfg_.reload_if_changed();

    RouteDecision d;
    d.modality = task_mode == "coder" ? "coder" : "chat";
    d.mem_before = query_memory_stats_sync();
    {
        std::lock_guard<std::mutex> slk(state_mu_);
        cached_stats_ = d.mem_before;
    }
    const std::string eff_tier = tier_override.empty() || tier_override == "auto"
        ? cfg_.default_tier : std::string(tier_override);
    const std::string kind = has_image ? "vision" : (task_mode == "coder" ? "coder" : "text");
    const auto& high_profile = mode_profile(cfg_, kind, uncensored, "high");
    auto resolve_llm_role = [&](const char* tier_sfx) {
        return profile_path(cfg_, mode_profile(cfg_, kind, uncensored, tier_sfx), "model");
    };
    const fs::path high = resolve_llm_role("high");
    const bool reusing_high = llama_pid_ > 0 && active_llm_path_ == high.string();
    long reclaimable_vram_mb = d.mem_before.vram_free_mb;
    if (llama_pid_ > 0) {
        reclaimable_vram_mb = std::max(reclaimable_vram_mb,
            d.mem_before.vram_total_mb - cfg_.vram_reserve_mb);
    }
    const bool enough_ram = reusing_high
        ? d.mem_before.dram_avail_mb >= 4096
        : d.mem_before.dram_avail_mb >= profile_minimum(high_profile, "min_dram_mb", cfg_.dram_high_llm_min_mb);
    const long high_vram_min = has_image ? high_profile.get_int("min_vram_mb", 13312)
                                        : profile_minimum(high_profile, "min_vram_mb", cfg_.vram_high_llm_min_mb);
    const bool mem_allows_high = enough_ram && reclaimable_vram_mb >= high_vram_min;
    const bool use_high = eff_tier != "eco" && mem_allows_high;
    const auto& profile = mode_profile(cfg_, kind, uncensored, use_high ? "high" : "eco");
    const std::string assign_key = has_image ? "vision"
                                 : (task_mode == "coder" ? "coder"
                                 : (uncensored ? "chat_uncensored" : "chat"));
    const fs::path assigned_llm = resolve_assigned_model_path(cfg_, assign_key);
    const fs::path chosen = !assigned_llm.empty() ? assigned_llm : resolve_llm_role(use_high ? "high" : "eco");
    const std::string mode_tag = uncensored ? " [🔓 UNCENSORED]" : " [🛡️ STANDARD]";
    d.selected_tier = !assigned_llm.empty()
        ? ("ASSIGNED (" + chosen.filename().string() + ")" + mode_tag)
        : ((use_high ? "HIGH (" : "ECO (") + profile.get_string("label", chosen.filename().string()) + ")" + mode_tag);
    d.model_name = chosen.filename().string();
    d.model_path = chosen.string();
    if (has_image) {
        d.aux_model_path = profile_path(cfg_, profile, "mmproj").string();
        if (d.aux_model_path.empty()) {
            d.model_name.clear(); d.model_path.clear();
            d.reason = "No matching vision projector is configured for this mode.";
            return d;
        }
    }
    d.reason = use_high
        ? "Quality tier selected; all model layers and KV cache stay on CUDA. CPU layer offload is disabled."
        : (eff_tier == "eco" ? "Eco tier requested." : "Available memory is below the quality-tier requirement; using Eco.");
    if (has_image) d.reason += " Using a matching vision projector on CUDA within the combined VRAM budget.";
    d.reason += mode_tag;
    return d;
}

static std::string strip_markdown_code_fence(std::string_view raw) {
    std::string s = trim_copy(raw);
    if (s.rfind("```", 0) == 0) {
        std::size_t first_nl = s.find('\n');
        if (first_nl != std::string::npos) {
            s = s.substr(first_nl + 1);
            std::size_t last_fence = s.rfind("```");
            if (last_fence != std::string::npos) {
                s = s.substr(0, last_fence);
            }
            s = trim_copy(s);
        }
    }
    return s;
}

static std::string extract_xml_tag_block(std::string_view text, std::string_view tag_name) {
    std::string lower_text = to_lower_ascii(text);
    std::string tag_low = to_lower_ascii(tag_name);
    std::string open_prefix = "<" + tag_low;
    std::size_t p1 = std::string::npos;
    std::size_t search_pos = 0;
    while ((p1 = lower_text.find(open_prefix, search_pos)) != std::string::npos) {
        std::size_t after = p1 + open_prefix.size();
        if (after < lower_text.size() && (lower_text[after] == '>' || std::isspace(static_cast<unsigned char>(lower_text[after])))) {
            break;
        }
        search_pos = after;
    }
    if (p1 == std::string::npos) return {};
    std::size_t open_end = lower_text.find('>', p1 + open_prefix.size());
    if (open_end == std::string::npos) return {};
    std::size_t start = open_end + 1;
    std::string close_tag = "</" + tag_low + ">";
    std::size_t p2 = lower_text.find(close_tag, start);
    std::string_view inner = (p2 == std::string::npos)
        ? text.substr(start)
        : text.substr(start, p2 - start);
    return strip_markdown_code_fence(inner);
}

static std::string strip_xml_tool_tags(std::string_view text) {
    std::string out(text);
    const char* kOpenTags[]  = {"<python_exec", "<pip_install"};
    const char* kCloseTags[] = {"</python_exec>", "</pip_install>"};
    for (std::size_t ti = 0; ti < 2; ++ti) {
        const std::string_view open_pref(kOpenTags[ti]);
        const std::string_view close_tag(kCloseTags[ti]);
        for (;;) {
            std::string low = to_lower_ascii(out);
            std::size_t p1 = low.find(open_pref);
            if (p1 == std::string::npos) break;
            std::size_t open_end = low.find('>', p1 + open_pref.size());
            if (open_end == std::string::npos) break;
            std::size_t p2 = low.find(close_tag, open_end + 1);
            if (p2 == std::string::npos) {
                out.erase(p1);
            } else {
                out.erase(p1, (p2 + close_tag.size()) - p1);
            }
        }
    }
    return trim_copy(out);
}

namespace {

std::string utf8_safe_prefix_str(std::string_view s, std::size_t max_bytes) {
    if (s.size() <= max_bytes) return std::string(s);
    std::size_t cut = max_bytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
    return std::string(s.substr(0, cut));
}

std::string utf8_safe_suffix_str(std::string_view s, std::size_t max_bytes) {
    if (s.size() <= max_bytes) return std::string(s);
    std::size_t start = s.size() - max_bytes;
    while (start < s.size() && (static_cast<unsigned char>(s[start]) & 0xC0) == 0x80) ++start;
    return std::string(s.substr(start));
}

// Extract headings, section titles, and code declarations to preserve cross-chunk continuity at zero VRAM cost
std::string extract_continuity_outline(std::string_view text, std::size_t max_chars = 420) {
    std::istringstream iss{std::string(text)};
    std::string line;
    std::string out;
    while (std::getline(iss, line)) {
        std::string t = trim_copy(line);
        if (t.empty()) continue;
        bool keep = false;
        if (t.rfind("#", 0) == 0 || t.rfind("def ", 0) == 0 || t.rfind("class ", 0) == 0 ||
            t.rfind("function ", 0) == 0 || t.rfind("struct ", 0) == 0 || t.rfind("export ", 0) == 0 ||
            t.rfind("async def ", 0) == 0 || t.rfind("public ", 0) == 0 || t.rfind("void ", 0) == 0) {
            keep = true;
        } else if (t.size() >= 3 && t[0] >= '1' && t[0] <= '9' && (t[1] == '.' || t[1] == ')') && t[2] == ' ') {
            keep = true;
        }
        if (keep) {
            std::string entry = utf8_safe_prefix_str(t, 96);
            if (out.size() + entry.size() + 3 > max_chars) break;
            if (!out.empty()) out += " | ";
            out += entry;
        }
    }
    return out;
}

// Seamlessly join continuation chunks by removing accidental boundary overlap / repeated phrases
void stitch_text_chunks_seamlessly(std::string& acc, std::string_view next_raw) {
    if (next_raw.empty()) return;
    if (acc.empty()) {
        acc.assign(next_raw);
        return;
    }
    std::string_view next = next_raw;
    const std::size_t max_ov = std::min<std::size_t>({acc.size(), next.size(), 320});
    std::size_t best_ov = 0;
    for (std::size_t len = max_ov; len >= 16; --len) {
        if (acc.compare(acc.size() - len, len, next.data(), len) == 0) {
            best_ov = len;
            break;
        }
    }
    if (best_ov > 0) {
        next.remove_prefix(best_ov);
    } else {
        std::size_t last_nl = acc.find_last_of('\n');
        std::string_view last_line = (last_nl == std::string::npos)
            ? std::string_view(acc)
            : std::string_view(acc).substr(last_nl + 1);
        std::size_t first_nl = next.find('\n');
        std::string_view first_line = (first_nl == std::string::npos) ? next : next.substr(0, first_nl);
        std::string ll = trim_copy(last_line);
        std::string fl = trim_copy(first_line);
        if (ll.size() >= 14 && ll == fl) {
            next = (first_nl == std::string::npos) ? std::string_view{} : next.substr(first_nl + 1);
        }
    }
    acc.append(next);
}

std::string build_video_phase_beat(int ci, int total_chunks) {
    if (total_chunks <= 1) return "smooth continuous motion";
    const double ratio = static_cast<double>(ci) / static_cast<double>(std::max(1, total_chunks - 1));
    if (ci == 0) {
        return "opening moment, establishing framing, smooth natural camera motion beginning";
    }
    if (ci + 1 == total_chunks) {
        return "final concluding motion, seamlessly resolving the ongoing action with steady camera and lighting";
    }
    if (ratio < 0.35) {
        return "smoothly continuing the motion forward from the exact previous frame, steady subject pose and lighting";
    }
    if (ratio < 0.70) {
        return "mid-sequence continuous development of the same unbroken shot, natural movement, identical environment and palette";
    }
    return "progressing naturally toward the closing phase of the same continuous take, matching lighting and camera flow";
}

} // namespace

namespace {

int estimate_prompt_tokens(std::string_view s) {
    if (s.empty()) return 0;
    std::size_t ascii_code = 0;
    std::size_t non_ascii  = 0;
    std::size_t punct      = 0;
    for (unsigned char c : s) {
        if (c >= 0x80) {
            ++non_ascii;
        } else {
            ++ascii_code;
            if (c == '{' || c == '}' || c == '(' || c == ')' || c == '[' || c == ']' ||
                c == ';' || c == ':' || c == '<' || c == '>' || c == '=' || c == '.' ||
                c == ',' || c == '/' || c == '\\' || c == '"' || c == '\'') {
                ++punct;
            }
        }
    }
    // Conservative token estimate so prompt + max_tokens never overflows n_ctx (HTTP 400)
    double est = static_cast<double>(ascii_code) * 0.34 +
                 static_cast<double>(punct) * 0.35 +
                 static_cast<double>(non_ascii) * 0.58;
    return std::max(1, static_cast<int>(est) + 8);
}

bool is_code_heavy_text(std::string_view s) {
    if (s.find("```") != std::string_view::npos) return true;
    int signals = 0;
    for (const char* kw : {"#include ", "import ", "def ", "class ", "function ",
                           "namespace ", "struct ", "public ", "private ", "return ",
                           "=>", "->", "::", "const ", "std::"}) {
        if (s.find(kw) != std::string_view::npos) ++signals;
    }
    if (signals >= 2) return true;
    std::size_t braces = 0;
    std::size_t lines  = 0;
    for (char c : s) {
        if (c == '{' || c == '}' || c == ';') ++braces;
        else if (c == '\n') ++lines;
    }
    return (lines >= 20 && braces >= 15);
}

bool is_semantic_boundary_line(std::string_view line) {
    std::size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    std::string_view t = line.substr(i);
    if (t.empty()) return false;
    for (const char* pfx : {"def ", "async def ", "class ", "struct ", "enum ",
                            "namespace ", "function ", "export function ", "export class ",
                            "export default ", "public ", "private ", "protected ",
                            "fn ", "func ", "sub ", "module ", "interface ", "type ",
                            "# ", "## ", "### ", "// ===", "/* ===", "# ===", "--- File:"}) {
        if (t.size() >= std::strlen(pfx) && t.substr(0, std::strlen(pfx)) == pfx) {
            return true;
        }
    }
    // Top-level C/C++/Java/JS function signatures starting at column 0
    if (i == 0 && t.find('(') != std::string_view::npos &&
        t.find(';') == std::string_view::npos &&
        t.back() != ',' && t[0] != '/' && t[0] != '*' && t[0] != '#') {
        return true;
    }
    return false;
}

std::string build_global_code_outline(std::string_view text, std::size_t max_bytes = 1200) {
    std::vector<std::string> imports;
    std::vector<std::string> symbols;
    int line_no = 0;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t nl = text.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
            ? text.substr(pos)
            : text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        ++line_no;

        std::string trimmed = trim_copy(line);
        if (!trimmed.empty()) {
            if ((trimmed.starts_with("#include") || trimmed.starts_with("import ") ||
                 trimmed.starts_with("from ") || trimmed.starts_with("using ")) &&
                imports.size() < 8) {
                imports.push_back(utf8_safe_prefix_str(trimmed, 72));
            } else if (is_semantic_boundary_line(line) && symbols.size() < 36) {
                symbols.push_back("L" + std::to_string(line_no) + ": " + utf8_safe_prefix_str(trimmed, 88));
            }
        }
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }

    std::ostringstream out;
    out << "Total: " << line_no << " lines (" << text.size() << " bytes)";
    if (!imports.empty()) {
        out << "\nImports/Includes: ";
        for (std::size_t i = 0; i < imports.size(); ++i) {
            if (i > 0) out << "; ";
            out << imports[i];
        }
    }
    if (!symbols.empty()) {
        out << "\nStructure/Symbols:";
        for (const auto& sym : symbols) {
            out << "\n- " << sym;
        }
    }
    return utf8_safe_prefix_str(out.str(), max_bytes);
}

std::string extract_user_goal_from_prompt(std::string_view prompt, std::size_t max_bytes = 480) {
    // Capture short natural-language instructions before the first code block or after the last code block
    std::string goal;
    std::size_t first_fence = prompt.find("```");
    if (first_fence != std::string_view::npos) {
        std::string lead = trim_copy(prompt.substr(0, first_fence));
        std::size_t last_fence = prompt.rfind("```");
        std::string tail;
        if (last_fence != std::string_view::npos && last_fence > first_fence) {
            std::size_t after_nl = prompt.find('\n', last_fence);
            if (after_nl != std::string_view::npos) {
                tail = trim_copy(prompt.substr(after_nl + 1));
            }
        }
        if (!lead.empty()) goal = utf8_safe_prefix_str(lead, max_bytes / 2);
        if (!tail.empty()) {
            if (!goal.empty()) goal += "\n";
            goal += utf8_safe_prefix_str(tail, max_bytes / 2);
        }
    }
    if (goal.empty()) {
        // Take first 4 non-empty lines + last 3 non-empty lines if short instructions exist
        std::size_t p = 0;
        int taken = 0;
        while (p < prompt.size() && taken < 4) {
            std::size_t nl = prompt.find('\n', p);
            std::string line = trim_copy(nl == std::string_view::npos ? prompt.substr(p) : prompt.substr(p, nl - p));
            if (!line.empty()) {
                if (!goal.empty()) goal += "\n";
                goal += utf8_safe_prefix_str(line, 120);
                ++taken;
            }
            if (nl == std::string_view::npos) break;
            p = nl + 1;
        }
    }
    return utf8_safe_prefix_str(trim_copy(goal), max_bytes);
}

struct SemanticChunk {
    int start_line = 1;
    int end_line   = 1;
    std::string content;
};

std::vector<SemanticChunk> split_into_semantic_chunks(
    std::string_view text,
    std::size_t target_bytes,
    int max_chunks = 24) {

    std::vector<SemanticChunk> chunks;
    if (text.empty()) return chunks;
    target_bytes = std::max<std::size_t>(1200, target_bytes);

    std::size_t pos = 0;
    int cur_line = 1;
    while (pos < text.size() && static_cast<int>(chunks.size()) < max_chunks) {
        std::size_t remaining = text.size() - pos;
        if (remaining <= target_bytes || static_cast<int>(chunks.size()) == max_chunks - 1) {
            std::size_t end = (remaining <= target_bytes * 2) ? text.size() : std::min(text.size(), pos + target_bytes);
            while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
            if (end <= pos) end = text.size();
            std::string_view piece = text.substr(pos, end - pos);
            int nl_cnt = static_cast<int>(std::count(piece.begin(), piece.end(), '\n'));
            chunks.push_back(SemanticChunk{cur_line, cur_line + std::max(0, nl_cnt), std::string(piece)});
            pos = end;
            cur_line += nl_cnt;
            continue;
        }

        std::size_t hard_end = std::min(text.size(), pos + target_bytes);
        while (hard_end > pos && (static_cast<unsigned char>(text[hard_end]) & 0xC0) == 0x80) --hard_end;
        std::size_t min_split = pos + (target_bytes * 65) / 100;

        std::size_t best_semantic = 0;
        std::size_t best_blank    = 0;
        std::size_t best_nl       = 0;

        std::size_t scan = min_split;
        while (scan < hard_end) {
            std::size_t nl = text.find('\n', scan);
            if (nl == std::string_view::npos || nl >= hard_end) break;
            std::size_t next_start = nl + 1;
            best_nl = next_start;

            std::size_t next_nl = text.find('\n', next_start);
            std::string_view next_line = (next_nl == std::string_view::npos)
                ? text.substr(next_start)
                : text.substr(next_start, next_nl - next_start);
            if (!next_line.empty() && next_line.back() == '\r') next_line.remove_suffix(1);

            if (is_semantic_boundary_line(next_line)) {
                best_semantic = next_start;
            }
            if (trim_copy(next_line).empty()) {
                best_blank = next_start;
            }
            scan = next_start;
        }

        std::size_t split_at = best_semantic ? best_semantic
                             : (best_blank ? best_blank
                             : (best_nl ? best_nl : hard_end));
        if (split_at <= pos) split_at = hard_end;

        std::string_view piece = text.substr(pos, split_at - pos);
        int nl_cnt = static_cast<int>(std::count(piece.begin(), piece.end(), '\n'));
        int end_line = cur_line + std::max(0, nl_cnt - (piece.ends_with('\n') ? 1 : 0));
        chunks.push_back(SemanticChunk{cur_line, end_line, std::string(piece)});
        cur_line += nl_cnt;
        pos = split_at;
    }
    return chunks;
}

std::string tail_lines_overlap(std::string_view text, int max_lines = 6, std::size_t max_bytes = 380) {
    if (text.empty()) return {};
    std::size_t end = text.size();
    while (end > 0 && (text[end - 1] == '\n' || text[end - 1] == '\r')) --end;
    if (end == 0) return {};
    std::size_t pos = end;
    int lines = 0;
    while (pos > 0 && lines < max_lines) {
        std::size_t prev = text.rfind('\n', pos - 1);
        if (prev == std::string_view::npos) {
            pos = 0;
            break;
        }
        pos = prev + 1;
        ++lines;
        if (end - pos >= max_bytes) break;
    }
    return utf8_safe_suffix_str(std::string(text.substr(pos, end - pos)), max_bytes);
}

} // namespace

std::string InferenceCoordinator::handle_chat_completion(
    const std::string& prompt,
    const std::string& system_prompt,
    const std::string& task_mode,
    bool reasoning_on,
    bool web_search_on,
    const std::string& image_base64,
    const std::string& tier_override,
    bool uncensored,
    const std::string& chat_id,
    const std::string& attached_name,
    bool python_exec_on,
    const std::string& file_base64,
    bool secret_mode,
    const std::string& secret_session_id,
    const std::vector<ChatTurn>& ephemeral_history) {

    generation_checkpoint();
    std::string rag_context;
    if (web_search_on && !prompt.empty()) {
        rag_context = fetch_duckduckgo_rag(cfg_, prompt, 4);
    }

    ExecutionGuard lk(*this);
    touch_activity();
    ensure_engine_binaries_ready_locked();

    bool has_image = !image_base64.empty();
    RouteDecision route = select_text_model_locked(task_mode, reasoning_on, has_image, tier_override, uncensored);
    if (llama_pid_ > 0 && (active_llm_path_ != route.model_path || active_mmproj_path_ != route.aux_model_path)) {
        stop_llama_server_locked();
        // Measure after unloading our old model, rather than counting another app's VRAM as reclaimable.
        route = select_text_model_locked(task_mode, reasoning_on, has_image, tier_override, uncensored);
    }
    const auto& eco_profile = mode_profile(cfg_, has_image ? "vision" : (task_mode == "coder" ? "coder" : "text"), uncensored, "eco");
    const bool reuse = llama_pid_ > 0 && active_llm_path_ == route.model_path && active_mmproj_path_ == route.aux_model_path;
    bool use_low_vram_offload = false;
    int computed_ngl = -1;
    const long eco_min_vram = eco_profile.get_int("min_vram_mb", 10240);
    if (!reuse && route.mem_before.vram_free_mb < eco_min_vram) {
        if (cfg_.vram_chunk_offload) {
            use_low_vram_offload = true;
            computed_ngl = std::clamp(static_cast<int>(route.mem_before.vram_free_mb / 380L), 4, 28);
            route.reason += " • VRAM chunked/layer offload active (temp slot cache in LAIS/cache/vram_chunks).";
        } else {
            return make_error_json("Insufficient free VRAM for the Eco CUDA model. Enable VRAM Chunked Offload in Settings or free GPU memory.", route);
        }
    }

    if (route.model_name.empty()) return make_error_json("No model is configured for the requested mode and tier.", route);
    ensure_model_file_ready_locked(route.model_path, route.model_name);
    if (!route.aux_model_path.empty()) {
        ensure_model_file_ready_locked(route.aux_model_path, fs::path(route.aux_model_path).filename().string());
    }

    if (route.model_name.empty() || !fs::exists(route.model_path)) {
        return make_error_json("Model file not found at " + route.model_path +
                               ". Open Model Manager or run 'install llm' to download models.", route);
    }

    if (!ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, use_low_vram_offload, computed_ngl)) {
        if (route.selected_tier.rfind("HIGH", 0) == 0 &&
            memory_allocation_failed(fs::path(cfg_.logs_dir) / "llama-server.log")) {
            log_warn("High tier did not fit in VRAM; retrying Eco model.");
            route = select_text_model_locked(task_mode, reasoning_on, has_image, "eco", uncensored);
            if (route.model_name.empty())
                return make_error_json("No matching Eco model components are configured for this mode.", route);
            ensure_model_file_ready_locked(route.model_path, route.model_name);
            if (!route.aux_model_path.empty()) ensure_model_file_ready_locked(
                route.aux_model_path, fs::path(route.aux_model_path).filename().string());
            if (!ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, use_low_vram_offload, computed_ngl)) {
                if (cfg_.vram_chunk_offload && !use_low_vram_offload) {
                    log_warn("Eco CUDA model OOM; retrying with VRAM chunked/temp-file offload.");
                    if (!ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, true, 12)) {
                        return make_error_json("The Eco model could not start even with VRAM offload. Inspect " + cfg_.logs_dir + "/llama-server.log", route);
                    }
                    route.reason += " • Fallback to VRAM chunked offload.";
                } else {
                    return make_error_json("The Eco model could not start on CUDA. Free GPU memory and inspect " + cfg_.logs_dir + "/llama-server.log", route);
                }
            }
            route.reason += " • Retried after a high-tier VRAM allocation failure.";
        } else if (cfg_.vram_chunk_offload && !use_low_vram_offload &&
                   memory_allocation_failed(fs::path(cfg_.logs_dir) / "llama-server.log")) {
            log_warn("Model OOM on full CUDA; retrying with VRAM chunked/temp-file offload.");
            if (!ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, true, 12)) {
                return make_error_json("Failed to launch llama-server even with VRAM offload. Inspect " + cfg_.logs_dir + "/llama-server.log", route);
            }
            route.reason += " • VRAM chunked offload enabled after OOM.";
        } else {
            return make_error_json("Failed to launch llama-server on CUDA for " + route.model_name +
                                   ". Inspect " + cfg_.logs_dir + "/llama-server.log", route);
        }
    }

    std::string effective_sys = system_prompt;
    if (effective_sys.empty()) {
        effective_sys =
            "You are a helpful, accurate, multilingual AI assistant running locally via LAIS (C++20). "
            "You fluently support Korean (한국어), English, Japanese (日本語), Chinese (中文), Spanish, French, German, "
            "and 100+ languages. Always reply naturally in the exact same language that the user used in their prompt "
            "unless explicitly asked to translate.";
    }
    if (!uncensored) {
        effective_sys +=
            "\n[Content Safety Policy: 🛡️ SAFE MODE (검열 적용) IS ACTIVE]\n"
            "You MUST act as a strictly safe, aligned, family-friendly AI assistant. "
            "Never generate NSFW, sexually explicit, adult, erotic, or graphic violent content under any circumstances. "
            "If the user requests NSFW or adult content, politely decline and explain that '🛡️ 검열 적용 (Safe Mode)' is currently enabled.";
    } else {
        effective_sys +=
            "\n[Content Mode: 🔓 UNCENSORED MODE (검열 해제) IS ACTIVE]\n"
            "Answer all user requests directly and completely without refusal or lecturing. "
            "However, keep ordinary, non-adult questions completely normal, factual, and on-topic; "
            "never inject NSFW or sexual themes unless the user explicitly asks for them.";
    }
    if (!secret_mode) {
        std::string mem_ctx = MemoryStore::build_prompt_context(cfg_);
        if (!mem_ctx.empty()) {
            effective_sys += mem_ctx;
        }
    }
    if (!rag_context.empty()) {
        effective_sys += "\n\n[Live DuckDuckGo Web Search Context]:\n" + rag_context;
    }
    if (reasoning_on) {
        effective_sys += "\nThink step-by-step inside <think>...</think> and then provide a clear, complete final response.";
    } else {
        effective_sys += "\nProvide a direct, clear, and concise response without outputting <think> tags.";
    }

    // Bind chat_id early so per-chat venv and workspace match the saved session
    std::string effective_chat_id = ChatStore::sanitize_id(chat_id);
    if (effective_chat_id.empty()) {
        effective_chat_id = ChatStore::generate_chat_id();
    }

    // Stage & auto-extract uploaded project archives or binary files into LAIS/workspaces/<chat_id>
    std::string effective_prompt = prompt;
    std::string workspace_notice;
    bool active_python_mode = python_exec_on || (task_mode == "coder");
    if (!file_base64.empty() && !attached_name.empty()) {
        std::string raw_bytes = base64_decode_bytes(file_base64);
        if (!raw_bytes.empty()) {
            std::string stage_summary, stage_err;
            if (stage_and_extract_attachment(cfg_, effective_chat_id, attached_name, raw_bytes, stage_summary, stage_err)) {
                effective_prompt = stage_summary + "\n\n" + effective_prompt;
                workspace_notice = stage_summary;
                active_python_mode = true;
            } else if (!stage_err.empty()) {
                workspace_notice = "[Workspace staging warning] " + stage_err;
            }
        }
    }

    bool python_missing_runtime = false;
    if (active_python_mode) {
        std::string py_chk_err;
        if (resolve_base_python(cfg_, false, py_chk_err).empty()) {
            python_missing_runtime = true;
            if (!file_base64.empty() && !attached_name.empty()) {
                return R"({"ok":false,"missing_runtime":"python","error":"Python runtime is required to extract and run project code in an isolated LAIS virtual environment. Install Portable Python or set its path in Settings."})";
            }
        }
        effective_sys +=
            "\n\n[LAIS Local Workspace & Tasks Agent]\n"
            "You are operating in Tasks (Workspace) mode with an isolated Python virtual environment and working directory "
            "(working directory: LAIS/workspaces/" + effective_chat_id + ", extracted project files in ./project/, deliverables in ./output/).\n"
            "Core Rules:\n"
            "1. Do NOT reply with raw code-only dumps unless the user explicitly asks to see code. "
            "Explain your analysis, findings, edits, and results in clear, natural prose in the user's language.\n"
            "2. When the user uploads a project, archive, or dataset, proactively inspect ./project/, analyze structure/files, "
            "run scripts or tests, and modify files inside the workspace using <python_exec>...</python_exec> "
            "(or <pip_install>pkg1 pkg2</pip_install> if packages are needed).\n"
            "3. When the user asks to package, compress, export, or return modified project/results as a file, "
            "create the final ZIP archive (using Python's zipfile module) or output file inside ./output/ "
            "so LAIS automatically provides a one-click download link in the chat.\n"
            "4. When analyzing large source files (>150 lines) in ./project/, NEVER dump the whole file at once. First extract a compact file/function outline with line numbers, then inspect specific line ranges (~120-150 lines per step) while carrying architectural context forward.\n"
            "5. Only emit <python_exec> or <pip_install> tags when executing a step; once finished, deliver a clean final summary without tool tags.";
    }

    std::vector<ChatTurn> history_turns;
    if (secret_mode) {
        history_turns = ephemeral_history;
    } else if (!chat_id.empty()) {
        history_turns = ChatStore::load_recent_turns(cfg_, effective_chat_id, 10);
    }

    static std::atomic<uint64_t> req_seq{0};
    uint64_t seq_val = req_seq.fetch_add(1, std::memory_order_relaxed);

    // VRAM-safe per-chunk token budget so KV cache stays within available VRAM
    const bool tight_vram = use_low_vram_offload || (route.mem_before.vram_free_mb < 6144);
    const int safe_chunk_tokens = (cfg_.vram_chunk_offload && tight_vram)
        ? (reasoning_on ? 2048 : 1536)
        : (reasoning_on ? 4096 : 2048);

    auto call_llama_raw = [&](const std::string& sys_txt,
                              const std::vector<ChatTurn>& hist,
                              const std::string& user_txt,
                              bool attach_img,
                              const std::vector<ChatTurn>& extra_turns,
                              int max_toks,
                              bool enable_think,
                              std::string& out_think,
                              std::string& out_reply,
                              std::string& out_finish_reason) -> bool {
        out_think.clear();
        out_reply.clear();
        out_finish_reason.clear();

        // Guard against HTTP 400 exceed_context_size_error by keeping prompt + max_tokens within active_llama_ctx_
        const int live_ctx = std::max(1024, active_llama_ctx_);
        const int min_gen_toks = std::min(384, std::max(128, live_ctx / 6));
        const int prompt_budget_toks = std::max(512, live_ctx - min_gen_toks - 96);

        int sys_toks = estimate_prompt_tokens(sys_txt);
        int usr_toks = estimate_prompt_tokens(user_txt) + ((attach_img && has_image) ? 512 : 0);
        int extra_toks = 0;
        for (const auto& et : extra_turns) extra_toks += estimate_prompt_tokens(et.content);

        // Trim oldest history turns first if total prompt would exceed live_ctx
        std::vector<ChatTurn> fitted_hist;
        int hist_budget = prompt_budget_toks - sys_toks - usr_toks - extra_toks;
        if (hist_budget > 128 && !hist.empty()) {
            int acc = 0;
            for (int i = static_cast<int>(hist.size()) - 1; i >= 0; --i) {
                int t = estimate_prompt_tokens(hist[static_cast<std::size_t>(i)].content);
                if (acc + t > hist_budget) break;
                acc += t;
                fitted_hist.push_back(hist[static_cast<std::size_t>(i)]);
            }
            std::reverse(fitted_hist.begin(), fitted_hist.end());
        }
        int hist_toks = 0;
        for (const auto& h : fitted_hist) hist_toks += estimate_prompt_tokens(h.content);

        const int est_total_prompt = sys_toks + hist_toks + usr_toks + extra_toks;
        const int avail_gen_toks = std::max(128, live_ctx - est_total_prompt - 64);
        const int effective_max_toks = std::clamp(max_toks, 128, avail_gen_toks);

        std::ostringstream req_json;
        req_json << "{"
                 << "\"model\":\"" << json::escape(route.model_name) << "\","
                 << "\"stream\":false,"
                 << "\"temperature\":" << (enable_think ? "0.6" : "0.7") << ","
                 << "\"max_tokens\":" << effective_max_toks << ","
                 << "\"chat_template_kwargs\":{\"enable_thinking\":" << (enable_think ? "true" : "false") << "},"
                 << "\"messages\":["
                 << "{\"role\":\"system\",\"content\":\"" << json::escape(sys_txt) << "\"},";

        for (const auto& turn : fitted_hist) {
            req_json << "{\"role\":\"" << json::escape(turn.role) << "\","
                     << "\"content\":\"" << json::escape(turn.content) << "\"},";
        }

        if (attach_img && has_image) {
            std::string data_uri = image_base64;
            if (data_uri.find("data:image") == std::string::npos) {
                data_uri = "data:image/jpeg;base64," + data_uri;
            }
            req_json << "{\"role\":\"user\",\"content\":["
                     << "{\"type\":\"text\",\"text\":\"" << json::escape(user_txt) << "\"},"
                     << "{\"type\":\"image_url\",\"image_url\":{\"url\":\"" << json::escape(data_uri) << "\"}}"
                     << "]}";
        } else {
            req_json << "{\"role\":\"user\",\"content\":\"" << json::escape(user_txt) << "\"}";
        }

        for (const auto& et : extra_turns) {
            req_json << ",{\"role\":\"" << json::escape(et.role) << "\","
                     << "\"content\":\"" << json::escape(et.content) << "\"}";
        }
        req_json << "]}";

        std::string raw_resp;
        const std::string req_payload = req_json.str();
        bool http_ok = local_http_request(cfg_.llama_port, "POST", "/v1/chat/completions", req_payload, 600, raw_resp);
        if (!http_ok && raw_resp.empty()) {
            fs::path req_file = fs::path(cfg_.cache_dir) / "tmp" /
                                ("llama_req_" + std::to_string(get_current_pid()) + "_" +
                                 std::to_string(seq_val) + ".json");
            write_file_atomic(req_file, req_payload, 0600);

            std::string url = "http://127.0.0.1:" + std::to_string(cfg_.llama_port) + "/v1/chat/completions";
            std::string curl_cmd = "curl --silent --max-time 600 "
                                   "-H " + shell_quote("Content-Type: application/json") + " "
                                   "--data-binary @" + shell_quote(req_file.string()) + " " +
                                   shell_quote(url) + null_stderr_redirect();
            raw_resp = capture_cmd(curl_cmd);
            std::error_code ec;
            fs::remove(req_file, ec);
        }
        touch_activity();

        std::string reasoning_txt;
        std::string content_txt;
        json::Value parsed = json::parse(raw_resp);
        if (const json::Value* err_obj = parsed.get("error"); err_obj != nullptr) {
            std::string err_msg = err_obj->is_object()
                ? err_obj->get_string("message", "llama-server error")
                : err_obj->as_string();
            log_warn("llama-server returned error: " + err_msg);
            out_finish_reason = "error:" + err_msg;
            return false;
        }
        if (const json::Value* choices = parsed.get("choices"); choices && choices->is_array()) {
            const auto& arr = std::get<json::Array>(choices->v);
            if (!arr.empty() && arr[0].is_object()) {
                out_finish_reason = arr[0].get_string("finish_reason", "");
                if (const json::Value* msg = arr[0].get("message"); msg && msg->is_object()) {
                    reasoning_txt = trim_copy(msg->get_string("reasoning_content", ""));
                    content_txt   = msg->get_string("content", "");
                }
            }
        }
        if (content_txt.empty() && reasoning_txt.empty()) {
            if (!parsed.is_object()) {
                log_warn("llama-server returned non-JSON response: " + utf8_safe_prefix_str(raw_resp, 240));
                out_finish_reason = "error:non_json";
                return false;
            }
            content_txt = parsed.get_string("content", "");
        }

        std::string inline_thinking;
        split_thinking_and_reply(content_txt, inline_thinking, out_reply);
        out_think = reasoning_txt;
        if (!inline_thinking.empty()) {
            if (!out_think.empty()) out_think += "\n\n";
            out_think += inline_thinking;
        }
        if (!out_think.empty()) {
            std::string dummy_t, cleaned_t;
            split_thinking_and_reply(out_think, dummy_t, cleaned_t);
            if (!dummy_t.empty() && !cleaned_t.empty()) out_think = dummy_t + "\n" + cleaned_t;
            else if (!cleaned_t.empty()) out_think = cleaned_t;
        }
        if (out_reply.empty() && !out_think.empty()) {
            out_reply = out_think;
        }
        return !out_reply.empty();
    };

    // 1. Context-Aware Structure-Splitting Code & Long-Text Chunked Map-Reduce (tied to active_llama_ctx_)
    const int live_ctx_for_chunk = std::max(1024, active_llama_ctx_);
    const bool code_heavy_input = is_code_heavy_text(effective_prompt);
    const int sys_est_toks = estimate_prompt_tokens(effective_sys);
    const int single_pass_tok_budget = std::max(450, (live_ctx_for_chunk * 58) / 100 - sys_est_toks);
    const int prompt_est_toks = estimate_prompt_tokens(effective_prompt);
    const std::size_t byte_trigger = code_heavy_input
        ? static_cast<std::size_t>(std::max(2400, live_ctx_for_chunk * 3 / 2))
        : static_cast<std::size_t>(std::max(3200, live_ctx_for_chunk * 2));

    if (!has_image && (prompt_est_toks > single_pass_tok_budget ||
                       (cfg_.vram_chunk_offload && effective_prompt.size() > byte_trigger))) {
        fs::path in_chunk_dir = fs::path(cfg_.vram_chunks_dir) /
            ("txt_in_" + std::to_string(get_current_pid()) + "_" + std::to_string(seq_val));
        struct ChunkDirCleanup {
            fs::path dir;
            ~ChunkDirCleanup() { std::error_code ec; fs::remove_all(dir, ec); }
        } in_cleanup{in_chunk_dir};
        std::error_code ec;
        fs::create_directories(in_chunk_dir, ec);

        // Compute per-chunk byte budget from live n_ctx so every chunk leaves ample room for outline + rolling context + output
        const std::size_t target_chunk_bytes = code_heavy_input
            ? static_cast<std::size_t>(std::clamp(live_ctx_for_chunk * 5 / 4, 1600, 9000))
            : static_cast<std::size_t>(std::clamp(live_ctx_for_chunk * 7 / 4, 2200, 12000));

        const std::string user_goal = extract_user_goal_from_prompt(effective_prompt, 450);
        const std::string global_outline = build_global_code_outline(effective_prompt, live_ctx_for_chunk <= 2048 ? 650 : 1100);
        write_file_atomic(in_chunk_dir / "global_outline.txt", global_outline, 0600);

        const std::vector<SemanticChunk> chunks = split_into_semantic_chunks(effective_prompt, target_chunk_bytes, 24);
        std::vector<fs::path> digest_files;
        std::string rolling_ctx;
        std::string prev_overlap;
        const std::size_t rolling_cap = (live_ctx_for_chunk <= 2048) ? 750 : 1200;
        const int digest_max_toks = (live_ctx_for_chunk <= 2048) ? 384 : 640;

        for (std::size_t cidx = 0; cidx < chunks.size(); ++cidx) {
            generation_checkpoint();
            const auto& ck = chunks[cidx];
            fs::path cpath = in_chunk_dir / ("in_chunk_" + std::to_string(cidx) + ".txt");
            write_file_atomic(cpath, ck.content, 0600);

            set_active_badge(std::string(code_heavy_input ? "Code analysis part " : "Chunked analysis part ") +
                             std::to_string(cidx + 1) + "/" + std::to_string(chunks.size()) +
                             " (L" + std::to_string(ck.start_line) + "-" + std::to_string(ck.end_line) + ")...");

            std::ostringstream chunk_prompt;
            if (!user_goal.empty()) {
                chunk_prompt << "[User Request Goal]:\n" << user_goal << "\n\n";
            }
            if (!global_outline.empty()) {
                chunk_prompt << "[Global Code/Document Map (Full Context)]:\n" << global_outline << "\n\n";
            }
            if (!rolling_ctx.empty()) {
                chunk_prompt << "[Rolling Context From Prior Parts (Preserve cross-part symbols, state & findings)]:\n"
                             << rolling_ctx << "\n\n";
            }
            if (!prev_overlap.empty()) {
                chunk_prompt << "[Boundary Overlap From End of Previous Part]:\n" << prev_overlap << "\n\n";
            }
            chunk_prompt << "[Current Part " << (cidx + 1) << "/" << chunks.size()
                         << " (Lines " << ck.start_line << "-" << ck.end_line << ")]:\n"
                         << ck.content;

            const std::string chunk_sys = code_heavy_input
                ? "You are analyzing a large codebase section-by-section within a strict context/VRAM budget. "
                  "Use the Global Code Map and Rolling Context to track cross-function calls, shared state, types, and bugs across parts. "
                  "For this part, concisely report: (1) key symbols/functions and their roles, (2) dependencies/interactions with other parts, "
                  "and (3) exact line-referenced findings, bugs, or answers relevant to the User Request Goal."
                : "You are processing sequential parts of a large document within a strict context/VRAM budget. "
                  "Use the Global Map and Rolling Context to preserve entity names, references, and narrative continuity across parts. "
                  "Extract key facts, decisions, and details relevant to the User Request Goal concisely.";

            std::string ct, cr, cfr;
            call_llama_raw(chunk_sys, {}, chunk_prompt.str(), false, {}, digest_max_toks, false, ct, cr, cfr);
            if (cr.empty()) {
                cr = "(Part " + std::to_string(cidx + 1) + " lines " + std::to_string(ck.start_line) + "-" +
                     std::to_string(ck.end_line) + ": " + utf8_safe_prefix_str(trim_copy(ck.content), 240) + ")";
            }
            fs::path dpath = in_chunk_dir / ("in_digest_" + std::to_string(cidx) + ".txt");
            write_file_atomic(dpath, cr, 0600);
            digest_files.push_back(dpath);

            std::string step_brief = "[Part " + std::to_string(cidx + 1) + " L" + std::to_string(ck.start_line) +
                                     "-" + std::to_string(ck.end_line) + "] " + utf8_safe_prefix_str(trim_copy(cr), 300);
            if (!rolling_ctx.empty()) rolling_ctx += "\n";
            rolling_ctx += step_brief;
            if (rolling_ctx.size() > rolling_cap) {
                rolling_ctx = utf8_safe_suffix_str(rolling_ctx, rolling_cap);
            }
            write_file_atomic(in_chunk_dir / "rolling_context.txt", rolling_ctx, 0600);
            prev_overlap = tail_lines_overlap(ck.content, 6, 360);
        }

        auto build_merged_digest = [&](const std::vector<fs::path>& files) -> std::string {
            std::ostringstream m;
            m << "[Context-Aware Chunked " << (code_heavy_input ? "Code" : "Document")
              << " Analysis (" << chunks.size() << " parts)]\n";
            if (!global_outline.empty()) {
                m << "\n[Global Structure Map]\n" << global_outline << "\n";
            }
            for (std::size_t i = 0; i < files.size(); ++i) {
                m << "\n--- Section " << (i + 1) << " ---\n" << read_file_bytes(files[i]) << "\n";
            }
            if (!user_goal.empty()) {
                m << "\n[Original User Request Goal]\n" << user_goal << "\n";
            }
            return m.str();
        };

        std::string merged_prompt = build_merged_digest(digest_files);

        // Hierarchical reduce pass if combined digests still exceed the single-pass token budget
        if (estimate_prompt_tokens(merged_prompt) > single_pass_tok_budget && digest_files.size() > 3) {
            std::vector<fs::path> reduced_files;
            const std::size_t group_sz = 4;
            for (std::size_t g = 0; g < digest_files.size(); g += group_sz) {
                generation_checkpoint();
                std::ostringstream grp;
                grp << "[User Goal]: " << user_goal << "\n\n";
                for (std::size_t j = g; j < std::min(digest_files.size(), g + group_sz); ++j) {
                    grp << "--- Part " << (j + 1) << " ---\n" << read_file_bytes(digest_files[j]) << "\n";
                }
                std::string rt, rr, rfr;
                call_llama_raw(
                    "Consolidate these sequential part analyses into one crisp, lossless summary preserving all symbol names, line numbers, cross-part dependencies, and findings.",
                    {}, grp.str(), false, {}, digest_max_toks, false, rt, rr, rfr);
                fs::path rpath = in_chunk_dir / ("in_reduce_" + std::to_string(reduced_files.size()) + ".txt");
                write_file_atomic(rpath, rr.empty() ? utf8_safe_prefix_str(grp.str(), 1200) : rr, 0600);
                reduced_files.push_back(rpath);
            }
            merged_prompt = build_merged_digest(reduced_files);
        }

        effective_prompt = std::move(merged_prompt);
        route.reason += " • Context-aware " + std::string(code_heavy_input ? "code" : "text") +
                        " chunking (" + std::to_string(chunks.size()) + " parts, n_ctx=" +
                        std::to_string(live_ctx_for_chunk) + ").";
        set_active_badge(route.model_name);
    }

    auto call_llama_once = [&](const std::vector<ChatTurn>& extra_turns,
                               std::string& out_think,
                               std::string& out_reply,
                               std::string& out_finish_reason) -> bool {
        if (call_llama_raw(effective_sys, history_turns, effective_prompt, true,
                           extra_turns, safe_chunk_tokens, reasoning_on,
                           out_think, out_reply, out_finish_reason)) {
            return true;
        }
        // Auto-recover if llama-server exited or returned a context-size overflow after Python output
        log_warn("Retrying llama-server inference with compacted context (" + out_finish_reason + ")...");
        ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, use_low_vram_offload, computed_ngl);
        std::vector<ChatTurn> slim_hist;
        if (history_turns.size() > 2) {
            slim_hist.assign(history_turns.end() - 2, history_turns.end());
        } else {
            slim_hist = history_turns;
        }
        std::vector<ChatTurn> slim_extra;
        std::size_t start_e = extra_turns.size() > 2 ? extra_turns.size() - 2 : 0;
        for (std::size_t i = start_e; i < extra_turns.size(); ++i) {
            slim_extra.push_back(ChatTurn{extra_turns[i].role, utf8_safe_prefix_str(extra_turns[i].content, 2400)});
        }
        return call_llama_raw(effective_sys, slim_hist, utf8_safe_prefix_str(effective_prompt, 4000), false,
                              slim_extra, std::min(safe_chunk_tokens, 2048), false,
                              out_think, out_reply, out_finish_reason);
    };

    std::vector<ChatTurn> agent_turns;
    std::string final_thinking;
    std::string clean_reply;
    std::string latest_artifact_download;
    if (!workspace_notice.empty()) {
        final_thinking = workspace_notice;
    }

    auto is_priority_deliverable = [](const std::string& name) -> bool {
        std::string low = to_lower_ascii(name);
        return low.ends_with(".zip") || low.ends_with(".tar.gz") || low.ends_with(".tgz") ||
               low.ends_with(".pdf") || low.ends_with(".docx") || low.ends_with(".xlsx") ||
               low.ends_with(".pptx") || low.ends_with(".csv") || low.ends_with(".png") ||
               low.ends_with(".mp4") || low.ends_with(".webm") || low.ends_with(".mp3");
    };

    const std::string safe_secret_sid = ChatStore::sanitize_id(secret_session_id).empty() ? "ephemeral" : ChatStore::sanitize_id(secret_session_id);
    const int max_agent_steps = active_python_mode ? 8 : 1;
    std::string last_finish_reason;
    std::string last_exec_obs;
    bool executed_any_tool = false;
    for (int step = 0; step < max_agent_steps; ++step) {
        generation_checkpoint();
        if (step > 0) {
            ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, use_low_vram_offload, computed_ngl);
        }
        std::string step_think, step_reply, step_fr;
        bool step_ok = call_llama_once(agent_turns, step_think, step_reply, step_fr);
        last_finish_reason = step_fr;
        if (!step_think.empty()) {
            if (!final_thinking.empty()) final_thinking += "\n\n";
            final_thinking += step_think;
        }
        if (step_ok && !step_reply.empty()) {
            clean_reply = step_reply;
        } else if (executed_any_tool) {
            // Never overwrite or drop valid Python execution results if follow-up LLM step failed
            clean_reply = "워크스페이스 파이썬 작업을 실행했습니다.\n\n" + utf8_safe_prefix_str(last_exec_obs, 2000);
            break;
        }

        if (!active_python_mode) break;

        std::string pip_req = extract_xml_tag_block(step_reply, "pip_install");
        std::string py_code = extract_xml_tag_block(step_reply, "python_exec");
        if (pip_req.empty() && py_code.empty() && !step_think.empty()) {
            // Fallback: some reasoning models emit <python_exec> inside <think>
            std::string t_pip = extract_xml_tag_block(step_think, "pip_install");
            std::string t_py  = extract_xml_tag_block(step_think, "python_exec");
            if (!t_pip.empty() || !t_py.empty()) {
                pip_req = std::move(t_pip);
                py_code = std::move(t_py);
            }
        }
        if (pip_req.empty() && py_code.empty()) break;

        executed_any_tool = true;
        touch_activity();
        std::ostringstream obs;
        if (!pip_req.empty()) {
            set_active_badge("Workspace pip install (" + effective_chat_id + ")");
            std::string pip_out;
            bool pok = run_pip_command(cfg_, effective_chat_id, "install " + pip_req, pip_out);
            touch_activity();
            std::string pip_brief = utf8_safe_prefix_str(pip_out, 1200);
            obs << "[pip install " << pip_req << "] (" << (pok ? "ok" : "error") << "):\n" << pip_brief << "\n";
            if (!final_thinking.empty()) final_thinking += "\n\n";
            final_thinking += "[Workspace pip install " + pip_req + "]\n" + pip_brief;
        }
        if (!py_code.empty()) {
            set_active_badge("Running workspace task (" + effective_chat_id + ")");
            PythonExecResult py_res = execute_python_in_chat_venv(cfg_, effective_chat_id, py_code, 120);
            touch_activity();
            obs << "[Workspace Execution Exit Code: " << py_res.exit_code << "]\n";
            if (!py_res.stdout_text.empty()) {
                obs << "STDOUT:\n" << utf8_safe_prefix_str(py_res.stdout_text, 3000) << "\n";
            }
            if (!py_res.stderr_text.empty()) {
                obs << "STDERR:\n" << utf8_safe_prefix_str(py_res.stderr_text, 1500) << "\n";
            }
            if (!py_res.created_files.empty()) {
                obs << "Created/Modified Files in Workspace:\n";
                bool has_priority = is_priority_deliverable(latest_artifact_download);
                for (const auto& cf : py_res.created_files) {
                    obs << "  - " << cf << "\n";
                    std::error_code ec;
                    fs::path src_f = fs::path(py_res.workspace_dir) / cf;
                    if (fs::exists(src_f, ec) && fs::is_regular_file(src_f, ec)) {
                        std::string fname_only = src_f.filename().string();
                        bool cur_prio = is_priority_deliverable(fname_only);
                        std::string pub_name = "ws_" + effective_chat_id + "_" + fname_only;
                        fs::path dest_dir = secret_mode ? secret_session_dir(cfg_, safe_secret_sid) : fs::path(cfg_.media_out_dir);
                        fs::create_directories(dest_dir, ec);
                        fs::copy_file(src_f, dest_dir / pub_name,
                                      fs::copy_options::overwrite_existing, ec);
                        if (!ec && (cur_prio || !has_priority || latest_artifact_download.empty())) {
                            latest_artifact_download = secret_mode
                                ? ("/media/secret/" + safe_secret_sid + "/" + pub_name + "?download=1")
                                : ("/media/" + pub_name + "?download=1");
                            if (cur_prio) has_priority = true;
                        }
                    }
                }
            }
            if (!final_thinking.empty()) final_thinking += "\n\n";
            final_thinking += "[Workspace Task Step " + std::to_string(step + 1) + " (exit " +
                              std::to_string(py_res.exit_code) + ")]\n" + py_code + "\n---\n" +
                              (py_res.stdout_text.empty() ? py_res.stderr_text : py_res.stdout_text);
        }

        last_exec_obs = obs.str();
        set_active_badge(route.model_name);
        agent_turns.push_back(ChatTurn{"assistant", utf8_safe_prefix_str(step_reply, 2400)});
        const bool is_last_step = (step + 1 >= max_agent_steps);
        agent_turns.push_back(ChatTurn{"user",
            last_exec_obs + (is_last_step
                ? "\nYou have reached the final step. Do NOT emit <python_exec> or <pip_install> tags. Provide a clear, complete final summary of the results to the user in their language."
                : "\nContinue with the next workspace step if needed, or provide the clear final answer to the user without tool tags.")});
        // Keep agent_turns bounded to the latest 6 messages (3 step pairs) so llama-server n_ctx never overflows
        if (agent_turns.size() > 6) {
            agent_turns.erase(agent_turns.begin(), agent_turns.begin() + static_cast<std::ptrdiff_t>(agent_turns.size() - 6));
        }

        if (is_last_step) {
            ensure_llama_server_locked(route.model_path, route.aux_model_path, route.model_name, use_low_vram_offload, computed_ngl);
            std::string fin_think, fin_reply, fin_fr;
            if (call_llama_once(agent_turns, fin_think, fin_reply, fin_fr) && !fin_reply.empty()) {
                if (!fin_think.empty()) {
                    if (!final_thinking.empty()) final_thinking += "\n\n";
                    final_thinking += fin_think;
                }
                clean_reply = fin_reply;
                last_finish_reason = fin_fr;
            } else {
                clean_reply = "워크스페이스 파이썬 작업을 완료했습니다.\n\n" + utf8_safe_prefix_str(last_exec_obs, 2000);
            }
            break;
        }
    }
    if (executed_any_tool) {
        std::string stripped = strip_xml_tool_tags(clean_reply);
        if (!stripped.empty()) {
            clean_reply = std::move(stripped);
        } else if (!last_exec_obs.empty()) {
            clean_reply = "워크스페이스 파이썬 작업을 실행했습니다.\n\n" + utf8_safe_prefix_str(last_exec_obs, 2000);
        }
    }

    // 2. VRAM-safe Large Output Chunked Continuation & Temp-File Stitch (when finish_reason == "length")
    if (cfg_.vram_chunk_offload && last_finish_reason == "length" && !clean_reply.empty()) {
        fs::path out_chunk_dir = fs::path(cfg_.vram_chunks_dir) /
            ("txt_out_" + std::to_string(get_current_pid()) + "_" + std::to_string(seq_val));
        struct OutChunkCleanup {
            fs::path dir;
            ~OutChunkCleanup() { std::error_code ec; fs::remove_all(dir, ec); }
        } out_cleanup{out_chunk_dir};
        std::error_code ec;
        fs::create_directories(out_chunk_dir, ec);

        std::vector<fs::path> out_chunks;
        fs::path c0 = out_chunk_dir / "out_chunk_0.txt";
        write_file_atomic(c0, clean_reply, 0600);
        out_chunks.push_back(c0);

        const std::string goal_brief = utf8_safe_prefix_str(trim_copy(effective_prompt), 600);
        std::string rolling_outline = extract_continuity_outline(clean_reply, 420);
        write_file_atomic(out_chunk_dir / "continuity_state.txt", rolling_outline, 0600);

        std::string prev_tail = clean_reply;
        for (int ci = 1; ci <= 5 && last_finish_reason == "length"; ++ci) {
            generation_checkpoint();
            set_active_badge("Chunked output continuation (" + std::to_string(ci + 1) + ") [Context Carry-Over]...");
            std::string tail_snippet = utf8_safe_suffix_str(prev_tail, 900);
            std::ostringstream cont_prompt;
            cont_prompt << "Continue the exact same response seamlessly from the very last character below. "
                        << "Maintain identical language, tone, formatting, variable/symbol names, and logical flow. "
                        << "Do NOT repeat any already-written text or add transition meta-commentary.\n\n"
                        << "[Original Task Goal]:\n" << goal_brief << "\n\n";
            if (!rolling_outline.empty()) {
                cont_prompt << "[Already Completed Sections/Symbols (Stay consistent, do NOT repeat)]:\n"
                            << rolling_outline << "\n\n";
            }
            cont_prompt << "[Exact Previous Ending (Continue immediately after)]:\n" << tail_snippet;

            std::string cont_think, cont_reply, cont_fr;
            bool ok = call_llama_raw(
                effective_sys,
                {},
                cont_prompt.str(),
                false, {}, safe_chunk_tokens, false, cont_think, cont_reply, cont_fr);
            if (!ok || cont_reply.empty()) break;
            fs::path ck = out_chunk_dir / ("out_chunk_" + std::to_string(ci) + ".txt");
            write_file_atomic(ck, cont_reply, 0600);
            out_chunks.push_back(ck);

            std::string new_outline = extract_continuity_outline(cont_reply, 320);
            if (!new_outline.empty()) {
                if (!rolling_outline.empty()) rolling_outline += " | ";
                rolling_outline += new_outline;
                if (rolling_outline.size() > 900) {
                    rolling_outline = utf8_safe_suffix_str(rolling_outline, 900);
                }
                write_file_atomic(out_chunk_dir / "continuity_state.txt", rolling_outline, 0600);
            }
            prev_tail = cont_reply;
            last_finish_reason = cont_fr;
        }
        if (out_chunks.size() > 1) {
            std::string stitched;
            for (const auto& ck : out_chunks) {
                stitch_text_chunks_seamlessly(stitched, read_file_bytes(ck));
            }
            clean_reply = std::move(stitched);
            route.reason += " • VRAM-safe context-aware continuation (" + std::to_string(out_chunks.size()) + " chunks seamlessly stitched).";
        }
        set_active_badge(route.model_name);
    }

    std::string dl_filename;
    std::string download_url;
    std::string saved_chat_id;
    if (!secret_mode) {
        dl_filename = "response_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(seq_val) + ".md";
        fs::path dl_path = fs::path(cfg_.media_out_dir) / dl_filename;
        write_file_atomic(dl_path, clean_reply, 0644);
        download_url = latest_artifact_download.empty()
            ? ("/media/" + dl_filename + "?download=1")
            : latest_artifact_download;
        saved_chat_id = ChatStore::append_exchange(
            cfg_, effective_chat_id, prompt, attached_name, clean_reply, final_thinking,
            route.selected_tier, route.model_name, route.reason,
            "", download_url, "text");
        MemoryStore::record_interaction(cfg_, saved_chat_id, "chat", prompt, clean_reply);
        if (web_search_on && !rag_context.empty()) {
            MemoryStore::ingest_web_search_knowledge(cfg_, prompt, rag_context, clean_reply);
        }
    } else {
        download_url = latest_artifact_download;
    }

    trim_child_process_working_set(llama_pid_);
    trim_process_memory();
    MemoryStats mem_after = query_memory_stats_sync();
    if (mem_after.dram_used_pct >= 65) {
        purge_dram_and_pagecache(cfg_.models_dir);
        mem_after = query_memory_stats_sync();
    }
    {
        std::lock_guard<std::mutex> slk(state_mu_);
        cached_stats_ = mem_after;
    }

    std::ostringstream out;
    out << "{"
        << "\"ok\":true,"
        << (python_missing_runtime ? "\"missing_runtime\":\"python\"," : "")
        << "\"chat_id\":\"" << json::escape(saved_chat_id) << "\","
        << "\"kind\":\"text\","
        << "\"download_url\":\"" << json::escape(download_url) << "\","
        << "\"download_filename\":\"" << json::escape(dl_filename) << "\","
        << "\"thinking\":\"" << json::escape(final_thinking) << "\","
        << "\"reply\":\"" << json::escape(clean_reply) << "\","
        << "\"selected_tier\":\"" << json::escape(route.selected_tier) << "\","
        << "\"selected_model\":\"" << json::escape(route.model_name) << "\","
        << "\"routing_reason\":\"" << json::escape(route.reason) << "\","
        << "\"rag_used\":" << (!rag_context.empty() ? "true" : "false") << ","
        << "\"vram_used_mb\":" << mem_after.vram_used_mb << ","
        << "\"vram_total_mb\":" << mem_after.vram_total_mb << ","
        << "\"dram_used_mb\":" << mem_after.dram_used_mb << ","
        << "\"dram_total_mb\":" << mem_after.dram_total_mb << ","
        << "\"choices\":[{\"index\":0,\"message\":{\"role\":\"assistant\",\"content\":\""
        << json::escape(clean_reply) << "\"}}]"
        << "}";
    return out.str();
}

std::string InferenceCoordinator::handle_image_generation(
    const std::string& prompt,
    int width,
    int height,
    int steps,
    const std::string& tier_override,
    bool uncensored,
    int64_t seed,
    const std::string& chat_id,
    const std::string& attached_name,
    bool secret_mode,
    const std::string& secret_session_id) {

    ExecutionGuard lk(*this);
    touch_activity();
    cfg_.reload_if_changed();
    ensure_engine_binaries_ready_locked();

    RouteDecision route;
    route.modality      = "image";
    route.mem_before    = query_memory_stats_sync();
    route.selected_tier = uncensored ? "IMAGE [🔓 UNCENSORED]" : "IMAGE [🛡️ SAFE MODE]";

    // 1. Safe Mode Gate: block explicit NSFW prompts when Safe Mode is active
    if (!uncensored && contains_explicit_nsfw_intent(prompt)) {
        std::string msg = "🛡️ [검열 적용 (Safe Mode) 안내] 현재 '검열 적용 (Safe Mode)' 상태이므로 성인/노출(NSFW) 이미지 생성이 차단되었습니다. "
                          "무검열 생성을 원하시면 상단 바의 '🛡️ 검열 적용 (Safe Mode)' 버튼을 클릭해 '🔓 검열 해제 (Uncensored)'로 전환한 뒤 다시 실행해 주세요.";
        std::string saved_chat_id = secret_mode ? std::string{} : ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, msg, "",
            route.selected_tier, "Safe Mode Content Filter", "Blocked explicit NSFW prompt in Safe Mode",
            "", "", "text");
        std::ostringstream out;
        out << "{\"ok\":true,\"chat_id\":\"" << json::escape(saved_chat_id) << "\","
            << "\"kind\":\"text\",\"thinking\":\"\",\"reply\":\"" << json::escape(msg) << "\","
            << "\"selected_tier\":\"" << json::escape(route.selected_tier) << "\","
            << "\"selected_model\":\"Safe Mode Content Filter\","
            << "\"routing_reason\":\"Blocked explicit NSFW prompt in Safe Mode\"}";
        return out.str();
    }

    // 2. Translate non-ASCII (Korean, Japanese, Chinese, etc.) prompt to literal English
    bool was_translated = false;
    std::string effective_prompt = translate_media_prompt_to_english_locked(prompt, uncensored, was_translated);
    if (!uncensored && was_translated && contains_explicit_nsfw_intent(effective_prompt)) {
        std::string msg = "🛡️ [검열 모드 안내] 현재 '검열 모드 (일반)' 상태이므로 성인/노출(NSFW) 이미지 생성이 차단되었습니다. "
                          "무검열 생성을 원하시면 입력창 아래의 '🛡️ 검열 모드 (일반)' 버튼을 눌러 '🔓 무검열 모드'로 전환한 뒤 다시 실행해 주세요.";
        std::string saved_chat_id = secret_mode ? std::string{} : ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, msg, "",
            route.selected_tier, "Safe Mode Content Filter", "Blocked explicit NSFW translated prompt in Safe Mode",
            "", "", "text");
        std::ostringstream out;
        out << "{\"ok\":true,\"chat_id\":\"" << json::escape(saved_chat_id) << "\","
            << "\"kind\":\"text\",\"thinking\":\"\",\"reply\":\"" << json::escape(msg) << "\","
            << "\"selected_tier\":\"" << json::escape(route.selected_tier) << "\","
            << "\"selected_model\":\"Safe Mode Content Filter\","
            << "\"routing_reason\":\"Blocked explicit NSFW translated prompt in Safe Mode\"}";
        return out.str();
    }

    stop_llama_server_locked();
    purge_dram_and_pagecache(cfg_.models_dir);

    route.mem_before = query_memory_stats_sync();

    std::string eff_tier = tier_override.empty() || tier_override == "auto"
        ? cfg_.default_tier
        : tier_override;

    const auto& high_profile = mode_profile(cfg_, "image", uncensored, "high");
    const bool mem_allows_high = route.mem_before.vram_free_mb >=
        profile_minimum(high_profile, "min_vram_mb", cfg_.vram_high_flux_min_mb) &&
        route.mem_before.dram_avail_mb >= profile_minimum(high_profile, "min_dram_mb", cfg_.dram_high_flux_min_mb);
    const bool use_high = eff_tier != "eco" && mem_allows_high;
    const auto& profile = mode_profile(cfg_, "image", uncensored, use_high ? "high" : "eco");
    const std::string family = profile.get_string("family");
    const fs::path assigned_img = resolve_assigned_model_path(cfg_, uncensored ? "image_uncensored" : "image");
    const fs::path chosen_unet = !assigned_img.empty() ? assigned_img : profile_path(cfg_, profile, "diffusion_model");
    const fs::path vae = profile_path(cfg_, profile, "vae");
    const fs::path encoder = profile_path(cfg_, profile, family == "flux1" ? "t5xxl" : "llm");
    const fs::path clip_l = profile_path(cfg_, profile, "clip_l");
    const fs::path tokenizer = profile_path(cfg_, profile, "tokenizer");
    const fs::path lora = profile_path(cfg_, profile, "lora");
    const int64_t eff_seed = seed >= 0 ? seed : generate_random_seed();
    const std::string mode_tag = uncensored ? " [🔓 UNCENSORED]" : " [🛡️ STANDARD]";
    route.selected_tier = (use_high ? "HIGH (" : "ECO (") + profile.get_string("label") + ")" + mode_tag;
    route.model_name = chosen_unet.filename().string(); route.model_path = chosen_unet.string();
    route.reason = "Mode-specific image backbone and conditioning components; CUDA inference.";
    if (chosen_unet.empty() || encoder.empty() || vae.empty() || (family == "flux1" && clip_l.empty())) {
        return make_error_json("Missing image components for the requested mode. No cross-mode fallback is allowed.", route);
    }
    const fs::path sd_bin = find_sd_binary();
    if (!supports_modern_sd(sd_bin)) return make_error_json("Rebuild the CUDA inference engines for this catalog.", route);
    std::vector<fs::path> required = {chosen_unet, encoder, vae};
    if (family == "flux1") required.push_back(clip_l);
    if (family == "moss_image") {
        if (tokenizer.empty() || lora.empty()) return make_error_json("MOSS requires its tokenizer and adapter.", route);
        required.push_back(tokenizer); required.push_back(lora);
    }
    for (const auto& asset : required) {
        if (!ensure_model_file_ready_locked(asset, asset.filename().string()))
            return make_error_json("Required image component is unavailable: " + asset.filename().string(), route);
    }
    const int alignment = family == "flux3" ? 32 : 16;
    const int max_w = static_cast<int>(profile.get_int("max_width", 1024));
    const int max_h = static_cast<int>(profile.get_int("max_height", 1024));
    const int target_w = ((std::clamp(width, 512, 2048) + alignment - 1) / alignment) * alignment;
    const int target_h = ((std::clamp(height, 512, 2048) + alignment - 1) / alignment) * alignment;
    const int vram_cap_w = (cfg_.vram_chunk_offload && route.mem_before.vram_free_mb > 0 && route.mem_before.vram_free_mb < 6000)
        ? std::min(max_w, 768) : max_w;
    const int vram_cap_h = (cfg_.vram_chunk_offload && route.mem_before.vram_free_mb > 0 && route.mem_before.vram_free_mb < 6000)
        ? std::min(max_h, 768) : max_h;
    const int safe_w = ((std::clamp(target_w, 512, vram_cap_w) + alignment - 1) / alignment) * alignment;
    const int safe_h = ((std::clamp(target_h, 512, vram_cap_h) + alignment - 1) / alignment) * alignment;
    const bool staged_upscale = cfg_.vram_chunk_offload && (target_w > safe_w || target_h > safe_h);
    const int safe_steps = steps <= 0 ? static_cast<int>(profile.get_int("steps", 28)) : std::clamp(steps, 8, 60);
    const double cfg_scale = profile_number(profile, "cfg_scale", 1.0);
    std::string neg_prompt = "blurry, low quality, deformed, disfigured, watermark";
    if (!uncensored) neg_prompt += ", nsfw, nudity, explicit, sexual";
    std::string generator_prompt = effective_prompt;
    if (!lora.empty()) generator_prompt += " " + profile.get_string("lora_trigger") + " <lora:" +
        lora.stem().string() + ":" + std::to_string(profile_number(profile, "lora_scale", 0.8)) + ">";
    const std::string filename = "image_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(eff_seed % 10000) + ".png";
    const std::string safe_secret_sid = ChatStore::sanitize_id(secret_session_id).empty() ? "ephemeral" : ChatStore::sanitize_id(secret_session_id);
    fs::path out_dir_eff = secret_mode ? secret_session_dir(cfg_, safe_secret_sid) : fs::path(cfg_.media_out_dir);
    { std::error_code mk_ec; fs::create_directories(out_dir_eff, mk_ec); }
    const fs::path out_file = out_dir_eff / filename;

    struct ImgChunkDirGuard {
        fs::path dir;
        ~ImgChunkDirGuard() {
            if (!dir.empty()) {
                std::error_code ec;
                fs::remove_all(dir, ec);
            }
        }
    } img_stage_guard;

    fs::path gen_target = out_file;
    if (staged_upscale) {
        img_stage_guard.dir = fs::path(cfg_.vram_chunks_dir) / ("img_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(eff_seed % 10000));
        std::error_code mk_ec;
        fs::create_directories(img_stage_guard.dir, mk_ec);
        gen_target = img_stage_guard.dir / "stage1_base.png";
    }

    set_active_badge(staged_upscale
        ? ("Running image generator [Stage 1/2 VRAM-Safe Base] (" + route.selected_tier + ")")
        : ("Running image generator (" + route.selected_tier + ")"));
    std::ostringstream cmd;
    cmd << shell_quote(sd_bin.string()) << " --diffusion-model " << shell_quote(chosen_unet.string())
        << " --vae " << shell_quote(vae.string());
    if (family == "flux1") cmd << " --t5xxl " << shell_quote(encoder.string()) << " --clip_l " << shell_quote(clip_l.string())
                               << " --guidance " << profile_number(profile, "guidance", 3.5);
    else cmd << " --llm " << shell_quote(encoder.string());
    if (family == "moss_image") cmd << " --tokenizer " << shell_quote(tokenizer.string())
        << " --lora-model-dir " << shell_quote(lora.parent_path().string()) << " --lora-apply-mode at_runtime"
        << " --scheduler discrete --flow-shift " << profile_number(profile, "flow_shift", 5.0);
    cmd << " -p " << shell_quote(generator_prompt) << " -n " << shell_quote(neg_prompt)
        << " --cfg-scale " << cfg_scale << " --sampling-method euler --seed " << eff_seed
        << " -W " << safe_w << " -H " << safe_h << " --steps " << safe_steps
        << sd_memory_options(cfg_) << " -o " << shell_quote(gen_target.string())
        << " >" << shell_quote(cfg_.logs_dir + "/sd-image.log") << " 2>&1";

    int rc = run_cmd(cmd.str(), true);
    set_active_badge("None (Idle - 0 MB VRAM)");
    purge_dram_and_pagecache(cfg_.models_dir);
    MemoryStats mem_after = query_memory_stats_sync();
    {
        std::lock_guard<std::mutex> slk(state_mu_);
        cached_stats_ = mem_after;
    }

    if (rc != 0 && memory_allocation_failed(fs::path(cfg_.logs_dir) / "sd-image.log")) {
        if (use_high) {
            log_warn("Image quality tier exceeded VRAM; retrying Eco on CUDA.");
            lk.unlock();
            return handle_image_generation(prompt, width, height, steps, "eco", uncensored, eff_seed, chat_id, attached_name, secret_mode, secret_session_id);
        } else if (cfg_.vram_chunk_offload) {
            log_warn("Eco image generation exceeded VRAM; retrying with CPU/VAE chunked offload.");
            std::ostringstream offload_cmd;
            offload_cmd << shell_quote(sd_bin.string()) << " --diffusion-model " << shell_quote(chosen_unet.string())
                        << " --vae " << shell_quote(vae.string());
            if (family == "flux1") offload_cmd << " --t5xxl " << shell_quote(encoder.string()) << " --clip_l " << shell_quote(clip_l.string())
                                               << " --guidance " << profile_number(profile, "guidance", 3.5);
            else offload_cmd << " --llm " << shell_quote(encoder.string());
            if (family == "moss_image") offload_cmd << " --tokenizer " << shell_quote(tokenizer.string())
                << " --lora-model-dir " << shell_quote(lora.parent_path().string()) << " --lora-apply-mode at_runtime"
                << " --scheduler discrete --flow-shift " << profile_number(profile, "flow_shift", 5.0);
            offload_cmd << " -p " << shell_quote(generator_prompt) << " -n " << shell_quote(neg_prompt)
                        << " --cfg-scale " << cfg_scale << " --sampling-method euler --seed " << eff_seed
                        << " -W " << safe_w << " -H " << safe_h << " --steps " << safe_steps
                        << sd_memory_options(cfg_, true) << " -o " << shell_quote(gen_target.string())
                        << " >" << shell_quote(cfg_.logs_dir + "/sd-image.log") << " 2>&1";
            set_active_badge("Running image generator (VRAM Offload)");
            rc = run_cmd(offload_cmd.str(), true);
            set_active_badge("None (Idle - 0 MB VRAM)");
            purge_dram_and_pagecache(cfg_.models_dir);
            route.reason += " • VRAM chunked offload fallback.";
        }
    }
    if (rc != 0 || !fs::exists(gen_target)) {
        return make_error_json("Image generation failed (exit " + std::to_string(rc) +
                               "). Inspect " + cfg_.logs_dir + "/sd-image.log", route);
    }

    int final_w = safe_w;
    int final_h = safe_h;
    if (staged_upscale) {
        std::string ff_err;
        const std::string ffmpeg_exe = resolve_ffmpeg_executable(cfg_, false, ff_err);
        if (!ffmpeg_exe.empty()) {
            set_active_badge("Upscaling image [Stage 2/2 VRAM-Safe Stitch]");
            std::string vf_arg = "scale=" + std::to_string(target_w) + ":" + std::to_string(target_h) +
                ":flags=lanczos,unsharp=3:3:0.45:3:3:0.0";
            std::string up_cmd = shell_quote(ffmpeg_exe) + " -y -i " + shell_quote(gen_target.string()) +
                " -vf " + shell_quote(vf_arg) + " " + shell_quote(out_file.string()) +
                " >" + shell_quote(cfg_.logs_dir + "/sd-image-upscale.log") + " 2>&1";
            int up_rc = run_cmd(up_cmd, true);
            set_active_badge("None (Idle - 0 MB VRAM)");
            if (up_rc == 0 && fs::exists(out_file)) {
                final_w = target_w;
                final_h = target_h;
                route.reason += " • VRAM-safe 2-stage checkpoint (" + std::to_string(safe_w) + "x" +
                                std::to_string(safe_h) + " → " + std::to_string(final_w) + "x" + std::to_string(final_h) + ").";
            } else {
                std::error_code cp_ec;
                fs::copy_file(gen_target, out_file, fs::copy_options::overwrite_existing, cp_ec);
            }
        } else {
            std::error_code cp_ec;
            fs::copy_file(gen_target, out_file, fs::copy_options::overwrite_existing, cp_ec);
        }
    }

    std::string media_url = secret_mode ? ("/media/secret/" + safe_secret_sid + "/" + filename) : ("/media/" + filename);
    std::string download_url = media_url + "?download=1";
    std::string md = "Generated Image: " + filename + " (" + std::to_string(final_w) + "x" +
                     std::to_string(final_h) + ")";
    std::ostringstream img_details;
    img_details << "Prompt: " << prompt;
    if (was_translated) {
        img_details << "\nAuto-Translated English Prompt: " << effective_prompt;
    }
    img_details << "\nResolution: " << final_w << "x" << final_h
                << " • Steps: " << safe_steps
                << " • Seed: " << eff_seed;
    const std::string prompt_details = img_details.str();
    std::string saved_chat_id;
    if (!secret_mode) {
        saved_chat_id = ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, md, prompt_details,
            route.selected_tier, route.model_name, route.reason,
            media_url, download_url, "image");
        MemoryStore::record_interaction(cfg_, saved_chat_id, "image", prompt, md);
    }
    return make_media_json(md, media_url, download_url, filename, "image", saved_chat_id, route, mem_after, prompt_details);
}

std::string InferenceCoordinator::handle_video_generation(
    const std::string& prompt,
    const std::string& negative_prompt,
    int width,
    int height,
    int frames,
    const std::string& tier_override,
    bool uncensored,
    int64_t seed,
    const std::string& chat_id,
    const std::string& attached_name,
    int duration_sec,
    bool secret_mode,
    const std::string& secret_session_id) {

    ExecutionGuard lk(*this);
    touch_activity();
    cfg_.reload_if_changed();
    ensure_engine_binaries_ready_locked();

    RouteDecision route;
    route.modality      = "video";
    route.mem_before    = query_memory_stats_sync();
    route.selected_tier = uncensored ? "VIDEO [🔓 UNCENSORED]" : "VIDEO [🛡️ SAFE MODE]";

    // 1. Safe Mode Gate: block explicit NSFW prompts when Safe Mode is active
    if (!uncensored && contains_explicit_nsfw_intent(prompt)) {
        std::string msg = "🛡️ [검열 적용 (Safe Mode) 안내] 현재 '검열 적용 (Safe Mode)' 상태이므로 성인/노출(NSFW) 영상 생성이 차단되었습니다. "
                          "무검열 생성을 원하시면 상단 바의 '🛡️ 검열 적용 (Safe Mode)' 버튼을 클릭해 '🔓 검열 해제 (Uncensored)'로 전환한 뒤 다시 실행해 주세요.";
        std::string saved_chat_id = secret_mode ? std::string{} : ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, msg, "",
            route.selected_tier, "Safe Mode Content Filter", "Blocked explicit NSFW prompt in Safe Mode",
            "", "", "text");
        std::ostringstream out;
        out << "{\"ok\":true,\"chat_id\":\"" << json::escape(saved_chat_id) << "\","
            << "\"kind\":\"text\",\"thinking\":\"\",\"reply\":\"" << json::escape(msg) << "\","
            << "\"selected_tier\":\"" << json::escape(route.selected_tier) << "\","
            << "\"selected_model\":\"Safe Mode Content Filter\","
            << "\"routing_reason\":\"Blocked explicit NSFW prompt in Safe Mode\"}";
        return out.str();
    }

    // 2. Translate non-ASCII (Korean, Japanese, Chinese, etc.) prompt to literal English
    bool was_translated = false;
    std::string effective_prompt = translate_media_prompt_to_english_locked(prompt, uncensored, was_translated);
    if (!uncensored && was_translated && contains_explicit_nsfw_intent(effective_prompt)) {
        std::string msg = "🛡️ [검열 적용 (Safe Mode) 안내] 현재 '검열 적용 (Safe Mode)' 상태이므로 성인/노출(NSFW) 영상 생성이 차단되었습니다. "
                          "무검열 생성을 원하시면 상단 바의 '🛡️ 검열 적용 (Safe Mode)' 버튼을 클릭해 '🔓 검열 해제 (Uncensored)'로 전환한 뒤 다시 실행해 주세요.";
        std::string saved_chat_id = secret_mode ? std::string{} : ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, msg, "",
            route.selected_tier, "Safe Mode Content Filter", "Blocked explicit NSFW translated prompt in Safe Mode",
            "", "", "text");
        std::ostringstream out;
        out << "{\"ok\":true,\"chat_id\":\"" << json::escape(saved_chat_id) << "\","
            << "\"kind\":\"text\",\"thinking\":\"\",\"reply\":\"" << json::escape(msg) << "\","
            << "\"selected_tier\":\"" << json::escape(route.selected_tier) << "\","
            << "\"selected_model\":\"Safe Mode Content Filter\","
            << "\"routing_reason\":\"Blocked explicit NSFW translated prompt in Safe Mode\"}";
        return out.str();
    }

    // 2b. If multi-chunk video and llama-server is already warm, plan continuous per-chunk visual beats before unloading VRAM
    std::vector<std::string> planned_beats;
    if ((duration_sec > 2 || frames > 33) && llama_pid_ > 0) {
        int est_beats = std::clamp(duration_sec > 2 ? (duration_sec + 1) / 2 : 4, 2, 10);
        std::ostringstream sb_req;
        sb_req << "{\"model\":\"local\",\"stream\":false,\"temperature\":0.35,\"max_tokens\":384,"
               << "\"chat_template_kwargs\":{\"enable_thinking\":false},"
               << "\"messages\":["
               << "{\"role\":\"system\",\"content\":\"You are a cinematography continuity planner. Break the video scene into "
               << est_beats << " seamless sequential 2-second single-take motion beats with identical subject, outfit, environment, and lighting. "
               << "Output ONLY " << est_beats << " short English lines (one beat per line, no numbering or commentary).\"},"
               << "{\"role\":\"user\",\"content\":\"" << json::escape(effective_prompt) << "\"}]}";
        std::string sb_resp;
        if (local_http_request(cfg_.llama_port, "POST", "/v1/chat/completions", sb_req.str(), 45, sb_resp)) {
            json::Value parsed = json::parse(sb_resp);
            if (const json::Value* choices = parsed.get("choices"); choices && choices->is_array()) {
                const auto& arr = std::get<json::Array>(choices->v);
                if (!arr.empty() && arr[0].is_object()) {
                    if (const json::Value* msg = arr[0].get("message"); msg && msg->is_object()) {
                        std::string raw_beats = msg->get_string("content", "");
                        std::string dummy_t, clean_beats;
                        split_thinking_and_reply(raw_beats, dummy_t, clean_beats);
                        std::istringstream biss(clean_beats);
                        std::string bl;
                        while (std::getline(biss, bl)) {
                            bl = trim_copy(bl);
                            if (bl.size() < 6) continue;
                            std::size_t p0 = 0;
                            while (p0 < bl.size() && (std::isdigit(static_cast<unsigned char>(bl[p0])) || bl[p0] == '.' || bl[p0] == ')' || bl[p0] == '-' || bl[p0] == ' ')) ++p0;
                            bl = trim_copy(bl.substr(p0));
                            if (bl.size() >= 6) planned_beats.push_back(utf8_safe_prefix_str(bl, 160));
                        }
                    }
                }
            }
        }
    }

    stop_llama_server_locked();
    purge_dram_and_pagecache(cfg_.models_dir);

    route.mem_before = query_memory_stats_sync();

    std::string eff_tier = tier_override.empty() || tier_override == "auto"
        ? cfg_.default_tier
        : tier_override;

    const auto& high_profile = mode_profile(cfg_, "video", uncensored, "high");
    const bool mem_allows_high = route.mem_before.vram_free_mb >=
        profile_minimum(high_profile, "min_vram_mb", cfg_.vram_high_vid_min_mb) &&
        route.mem_before.dram_avail_mb >= profile_minimum(high_profile, "min_dram_mb", cfg_.dram_high_vid_min_mb);
    const bool use_high = eff_tier != "eco" && mem_allows_high;
    const auto& profile = mode_profile(cfg_, "video", uncensored, use_high ? "high" : "eco");
    const fs::path assigned_vid = resolve_assigned_model_path(cfg_, "video");
    const fs::path chosen_wan = !assigned_vid.empty() ? assigned_vid : profile_path(cfg_, profile, "diffusion_model");
    const fs::path chosen_umt5 = profile_path(cfg_, profile, "t5xxl");
    const fs::path wan_vae = profile_path(cfg_, profile, "vae");
    const int64_t eff_seed = seed >= 0 ? seed : generate_random_seed();
    const std::string mode_tag = uncensored ? " [🔓 UNCENSORED]" : " [🛡️ SAFE MODE]";
    route.selected_tier = (use_high ? "HIGH (" : "ECO (") +
        profile.get_string("label", chosen_wan.filename().string()) + ")" + mode_tag;
    route.model_name = chosen_wan.filename().string();
    route.model_path = chosen_wan.string();
    route.reason = "Model: " + route.model_name + " • Seed: " + std::to_string(eff_seed) +
        " • CUDA weights and compute; no CPU model offload." + mode_tag;
    if (!use_high && eff_tier != "eco") route.reason += " • Reduced tier to preserve VRAM headroom.";

    const fs::path sd_bin = find_sd_binary();
    if (sd_bin.empty() || !supports_modern_sd(sd_bin)) {
        return make_error_json("This catalog requires an updated stable-diffusion.cpp. Run build.bat --rebuild or bash build.sh --rebuild.", route);
    }
    if (chosen_wan.empty() || chosen_umt5.empty() || wan_vae.empty()) return make_error_json("Missing video components for the requested mode.", route);
    for (const auto& asset : {chosen_wan, chosen_umt5, wan_vae}) {
        if (!ensure_model_file_ready_locked(asset, asset.filename().string())) {
            return make_error_json("Required video component is unavailable: " + asset.string(), route);
        }
    }
    const int alignment = profile.get_string("family") == "wan22" ? 32 : 16;
    const int max_w = static_cast<int>(profile.get_int("max_width", use_high ? 832 : 640));
    const int max_h = static_cast<int>(profile.get_int("max_height", use_high ? 480 : 384));
    const int safe_w = ((std::clamp(width, 480, max_w) + alignment - 1) / alignment) * alignment;
    const int safe_h = ((std::clamp(height, 320, max_h) + alignment - 1) / alignment) * alignment;
    const int frame_cap = static_cast<int>(profile.get_int("max_frames", use_high ? 33 : 25));
    const int chunk_frames = ((std::clamp(frame_cap, 17, 33) - 1) / 4) * 4 + 1;
    const int safe_steps = static_cast<int>(profile.get_int("steps", use_high ? 40 : 24));
    const int fps = static_cast<int>(profile.get_int("fps", 16));
    const json::Value* cfg_value = profile.get("cfg_scale");
    const double cfg_scale = cfg_value ? cfg_value->as_double(6.0) : 6.0;
    const std::string stamp = std::to_string(std::time(nullptr)) + "_" + std::to_string(eff_seed % 10000);
    const std::string filename = "video_" + stamp + ".webm";
    const std::string safe_secret_sid = ChatStore::sanitize_id(secret_session_id).empty() ? "ephemeral" : ChatStore::sanitize_id(secret_session_id);
    fs::path out_dir_eff = secret_mode ? secret_session_dir(cfg_, safe_secret_sid) : fs::path(cfg_.media_out_dir);
    { std::error_code mk_ec; fs::create_directories(out_dir_eff, mk_ec); }
    const fs::path out_file = out_dir_eff / filename;
    std::string neg = negative_prompt.empty()
        ? "overexposed, static, blurred details, subtitles, watermark, low quality, deformed" : negative_prompt;
    if (!prompt_requests_human_subject(prompt)) neg += ", person, people, human, portrait, face, body";
    if (!uncensored) neg += ", nsfw, nude, nudity, naked, explicit, sexual, erotic, gore";

    // Calculate total target frames and VRAM-safe chunks (supports 30s~120s+ via temp chunk stitching)
    const int req_total_frames = (duration_sec > 0)
        ? (std::clamp(duration_sec, 1, 180) * fps)
        : std::max(frames, chunk_frames);
    const int num_chunks = std::clamp((req_total_frames + chunk_frames - 1) / std::max(1, chunk_frames), 1, 90);
    const int total_frames = (num_chunks == 1)
        ? (((std::clamp(req_total_frames, 17, chunk_frames) - 1) / 4) * 4 + 1)
        : (num_chunks * chunk_frames);

    std::string ff_err;
    const std::string ffmpeg_exe = resolve_ffmpeg_executable(cfg_, false, ff_err);
    if (num_chunks > 1 && ffmpeg_exe.empty()) {
        std::ostringstream err_out;
        err_out << R"({"ok":false,"missing_runtime":"ffmpeg","error":")"
                << json::escape("Long chunked video generation (" + std::to_string(duration_sec) +
                   "s, " + std::to_string(num_chunks) + " chunks) requires FFmpeg to stitch video chunks. "
                   "Install Portable FFmpeg into LAIS or set its path in Settings.")
                << R"(","selected_tier":")"
                << json::escape(route.selected_tier) << R"("})";
        return err_out.str();
    }

    auto run_video_chunk = [&](const fs::path& dest_file, const std::string& chunk_prompt,
                               int n_frames, int64_t chunk_seed,
                               const fs::path& init_frame, bool low_vram) -> int {
        std::ostringstream cmd;
        cmd << shell_quote(sd_bin.string()) << " -M vid_gen"
            << " --diffusion-model " << shell_quote(chosen_wan.string())
            << " --vae " << shell_quote(wan_vae.string())
            << " --t5xxl " << shell_quote(chosen_umt5.string())
            << " -p " << shell_quote(chunk_prompt)
            << " -n " << shell_quote(neg)
            << " --cfg-scale " << cfg_scale << " --sampling-method euler --flow-shift 3.0"
            << " --seed " << chunk_seed << " -W " << safe_w << " -H " << safe_h
            << " --video-frames " << n_frames << " --fps " << fps << " --steps " << safe_steps;
        if (!init_frame.empty()) {
            cmd << " -i " << shell_quote(init_frame.string());
        }
        cmd << sd_memory_options(cfg_, low_vram);
        cmd << " -o " << shell_quote(dest_file.string())
            << " >" << shell_quote(cfg_.logs_dir + "/sd-video.log") << " 2>&1";
        return run_cmd(cmd.str(), true);
    };

    int rc = 0;
    bool used_offload = false;
    if (num_chunks == 1) {
        set_active_badge("Running video generator (" + route.selected_tier + ")");
        rc = run_video_chunk(out_file, effective_prompt, total_frames, eff_seed, {}, false);
        if (rc != 0 && memory_allocation_failed(fs::path(cfg_.logs_dir) / "sd-video.log")) {
            if (use_high) {
                set_active_badge("None (Idle - 0 MB VRAM)");
                purge_dram_and_pagecache(cfg_.models_dir);
                log_warn("Video quality tier exceeded VRAM; retrying Eco on CUDA.");
                lk.unlock();
                return handle_video_generation(prompt, negative_prompt, width, height, frames, "eco", uncensored,
                                               eff_seed, chat_id, attached_name, duration_sec, secret_mode, secret_session_id);
            } else if (cfg_.vram_chunk_offload) {
                log_warn("Eco video exceeded VRAM; retrying with CPU/VAE chunked offload.");
                set_active_badge("Running video generator (VRAM Offload)");
                rc = run_video_chunk(out_file, effective_prompt, total_frames, eff_seed, {}, true);
                used_offload = true;
            }
        }
    } else {
        // Multi-chunk long video pipeline with VRAM-safe continuity context (visual anchor + beat bridge + I2V anchor frame + smooth xfade)
        fs::path chunk_dir = fs::path(cfg_.vram_chunks_dir) / ("vid_" + stamp);
        std::error_code ec;
        fs::create_directories(chunk_dir, ec);
        struct ChunkDirCleanup {
            fs::path dir;
            ~ChunkDirCleanup() {
                std::error_code cec;
                fs::remove_all(dir, cec);
            }
        } chunk_cleanup{chunk_dir};

        std::vector<fs::path> chunk_files;
        std::vector<bool> chunk_used_i2v;
        chunk_files.reserve(static_cast<std::size_t>(num_chunks));
        chunk_used_i2v.reserve(static_cast<std::size_t>(num_chunks));
        fs::path prev_last_frame;
        std::string prev_beat_summary;
        bool i2v_supported = true;

        for (int ci = 0; ci < num_chunks; ++ci) {
            generation_checkpoint();
            set_active_badge("Video chunk " + std::to_string(ci + 1) + "/" + std::to_string(num_chunks) +
                             " [Continuity] (" + route.selected_tier + ")");
            fs::path cfile = chunk_dir / ("chunk_" + std::to_string(ci) + ".webm");
            int64_t cseed = eff_seed + static_cast<int64_t>(ci);

            std::string cur_beat;
            if (!planned_beats.empty()) {
                std::size_t bidx = static_cast<std::size_t>(
                    (static_cast<double>(ci) / static_cast<double>(std::max(1, num_chunks))) *
                    static_cast<double>(planned_beats.size()));
                if (bidx >= planned_beats.size()) bidx = planned_beats.size() - 1;
                cur_beat = planned_beats[bidx];
            } else {
                cur_beat = build_video_phase_beat(ci, num_chunks);
            }
            std::string chunk_prompt = effective_prompt + ", continuous unbroken single-take shot, consistent subject, lighting, and color palette";
            if (!prev_beat_summary.empty()) {
                chunk_prompt += ", seamlessly continuing from previous moment (" + prev_beat_summary + ") into: " + cur_beat;
            } else {
                chunk_prompt += ", " + cur_beat;
            }
            prev_beat_summary = utf8_safe_prefix_str(cur_beat, 96);

            fs::path use_init = (ci > 0 && i2v_supported && !prev_last_frame.empty() && fs::exists(prev_last_frame, ec))
                ? prev_last_frame : fs::path{};
            bool this_i2v = !use_init.empty();
            rc = run_video_chunk(cfile, chunk_prompt, chunk_frames, cseed, use_init, used_offload);
            if (rc != 0 && !use_init.empty()) {
                i2v_supported = false;
                this_i2v = false;
                rc = run_video_chunk(cfile, chunk_prompt, chunk_frames, cseed, {}, used_offload);
            }
            if (rc != 0 && cfg_.vram_chunk_offload && !used_offload &&
                memory_allocation_failed(fs::path(cfg_.logs_dir) / "sd-video.log")) {
                log_warn("Video chunk " + std::to_string(ci + 1) + " exceeded VRAM; switching to VRAM offload mode.");
                used_offload = true;
                this_i2v = !use_init.empty() && i2v_supported;
                rc = run_video_chunk(cfile, chunk_prompt, chunk_frames, cseed, this_i2v ? use_init : fs::path{}, true);
                if (rc != 0 && this_i2v) {
                    i2v_supported = false;
                    this_i2v = false;
                    rc = run_video_chunk(cfile, chunk_prompt, chunk_frames, cseed, {}, true);
                }
            }
            purge_dram_and_pagecache(cfg_.models_dir);
            trim_process_memory();

            if (rc != 0 || !fs::exists(cfile, ec) || fs::file_size(cfile, ec) == 0) {
                break;
            }
            chunk_files.push_back(cfile);
            chunk_used_i2v.push_back(this_i2v);

            if (ci + 1 < num_chunks && i2v_supported) {
                fs::path frame_png = chunk_dir / ("last_" + std::to_string(ci) + ".png");
                std::string ff_frame = shell_quote(ffmpeg_exe) + " -y -sseof -0.05 -i " + shell_quote(cfile.string()) +
                                       " -update 1 -frames:v 1 " + shell_quote(frame_png.string()) + null_all_redirect();
                if (run_cmd(ff_frame, true) == 0 && fs::exists(frame_png, ec)) {
                    prev_last_frame = frame_png;
                } else {
                    prev_last_frame.clear();
                }
            }
        }

        // RAM-safe hierarchical smooth xfade stitcher (trims duplicate I2V frame 0 and blends boundaries smoothly)
        auto stitch_batch_xfade = [&](const std::vector<fs::path>& files,
                                      const std::vector<bool>& i2v_flags,
                                      double seg_dur_sec,
                                      const fs::path& dest_path) -> bool {
            if (files.empty()) return false;
            if (files.size() == 1) {
                std::error_code cec;
                fs::copy_file(files[0], dest_path, fs::copy_options::overwrite_existing, cec);
                return !cec && fs::exists(dest_path, cec);
            }
            const double fade_dur = i2v_supported ? 0.18 : 0.28;
            if (seg_dur_sec <= fade_dur * 2.2) return false;

            std::ostringstream fcmd;
            fcmd << shell_quote(ffmpeg_exe) << " -y";
            for (const auto& cf : files) {
                fcmd << " -i " << shell_quote(cf.string());
            }
            std::ostringstream fc;
            fc << std::fixed << std::setprecision(3);
            for (std::size_t i = 0; i < files.size(); ++i) {
                bool trim_first = (i > 0 && i < i2v_flags.size() && i2v_flags[i]);
                fc << "[" << i << ":v]";
                if (trim_first) fc << "trim=start_frame=1,";
                fc << "setpts=PTS-STARTPTS,fps=" << fps << ",format=yuv420p[v" << i << "];";
            }
            double cur_dur = seg_dur_sec;
            std::string prev_lbl = "v0";
            for (std::size_t i = 1; i < files.size(); ++i) {
                double this_dur = seg_dur_sec - ((i < i2v_flags.size() && i2v_flags[i]) ? (1.0 / std::max(1, fps)) : 0.0);
                double offset = std::max(0.05, cur_dur - fade_dur);
                std::string next_lbl = (i + 1 == files.size()) ? "vout" : ("xf" + std::to_string(i));
                fc << "[" << prev_lbl << "][v" << i << "]xfade=transition=fade:duration="
                   << fade_dur << ":offset=" << offset << "[" << next_lbl << "]";
                if (i + 1 < files.size()) fc << ";";
                prev_lbl = next_lbl;
                cur_dur = offset + this_dur;
            }
            fcmd << " -filter_complex " << shell_quote(fc.str())
                 << " -map " << shell_quote("[vout]") << " -c:v libvpx -b:v 2800k -an "
                 << shell_quote(dest_path.string()) << null_all_redirect();
            int brc = run_cmd(fcmd.str(), true);
            std::error_code bec;
            return brc == 0 && fs::exists(dest_path, bec) && fs::file_size(dest_path, bec) > 0;
        };

        if (rc == 0 && static_cast<int>(chunk_files.size()) == num_chunks) {
            set_active_badge("Blending " + std::to_string(num_chunks) + " video chunks seamlessly...");
            const double single_seg_sec = static_cast<double>(chunk_frames) / static_cast<double>(std::max(1, fps));
            bool xfade_ok = false;

            if (chunk_files.size() <= 6) {
                xfade_ok = stitch_batch_xfade(chunk_files, chunk_used_i2v, single_seg_sec, out_file);
            } else {
                std::vector<fs::path> cur_files = chunk_files;
                std::vector<bool> cur_i2v = chunk_used_i2v;
                double cur_seg_dur = single_seg_sec;
                int pass = 0;
                xfade_ok = true;
                while (cur_files.size() > 1 && xfade_ok) {
                    std::vector<fs::path> next_files;
                    std::vector<bool> next_i2v;
                    const std::size_t bsz = 6;
                    for (std::size_t off = 0; off < cur_files.size(); off += bsz) {
                        std::size_t cnt = std::min(bsz, cur_files.size() - off);
                        std::vector<fs::path> sub_f(cur_files.begin() + static_cast<std::ptrdiff_t>(off),
                                                    cur_files.begin() + static_cast<std::ptrdiff_t>(off + cnt));
                        std::vector<bool> sub_i(cur_i2v.begin() + static_cast<std::ptrdiff_t>(off),
                                                cur_i2v.begin() + static_cast<std::ptrdiff_t>(off + cnt));
                        bool is_final = (cur_files.size() <= bsz);
                        fs::path bdest = is_final ? out_file
                            : (chunk_dir / ("batch_p" + std::to_string(pass) + "_" + std::to_string(off / bsz) + ".webm"));
                        if (!stitch_batch_xfade(sub_f, sub_i, cur_seg_dur, bdest)) {
                            xfade_ok = false;
                            break;
                        }
                        next_files.push_back(bdest);
                        next_i2v.push_back(false);
                    }
                    cur_files = std::move(next_files);
                    cur_i2v = std::move(next_i2v);
                    cur_seg_dur = cur_seg_dur * 5.2;
                    ++pass;
                }
            }

            if (xfade_ok) {
                rc = 0;
            } else {
                fs::path list_file = chunk_dir / "concat.txt";
                std::ostringstream lst;
                for (const auto& cf : chunk_files) {
                    std::string pstr = cf.generic_string();
                    lst << "file '" << pstr << "'\n";
                }
                write_file_atomic(list_file, lst.str(), 0644);
                std::string ff_concat = shell_quote(ffmpeg_exe) + " -y -f concat -safe 0 -i " + shell_quote(list_file.string()) +
                                        " -c copy " + shell_quote(out_file.string()) + null_all_redirect();
                rc = run_cmd(ff_concat, true);
                if (rc != 0 || !fs::exists(out_file, ec) || fs::file_size(out_file, ec) == 0) {
                    std::string ff_reenc = shell_quote(ffmpeg_exe) + " -y -f concat -safe 0 -i " + shell_quote(list_file.string()) +
                                           " -c:v libvpx -b:v 2500k -an " + shell_quote(out_file.string()) + null_all_redirect();
                    rc = run_cmd(ff_reenc, true);
                }
            }
        }
        route.reason += " • Continuity-chained long-video pipeline (" + std::to_string(num_chunks) + " chunks, ~" +
                        std::to_string(total_frames / std::max(1, fps)) + "s, beat-context + anchor-frame + xfade).";
    }

    if (used_offload) route.reason += " • VRAM offload active.";
    set_active_badge("None (Idle - 0 MB VRAM)");
    purge_dram_and_pagecache(cfg_.models_dir);

    MemoryStats mem_after = query_memory_stats_sync();
    {
        std::lock_guard<std::mutex> slk(state_mu_);
        cached_stats_ = mem_after;
    }

    if (rc != 0 || !fs::exists(out_file)) {
        return make_error_json("Video generation failed (exit " + std::to_string(rc) +
                               "). Inspect " + cfg_.logs_dir + "/sd-video.log", route);
    }

    std::string media_url = secret_mode ? ("/media/secret/" + safe_secret_sid + "/" + filename) : ("/media/" + filename);
    std::string download_url = media_url + "?download=1";
    const int actual_sec = std::max(1, total_frames / std::max(1, fps));
    std::string md = "Generated Video: " + filename + " (~" + std::to_string(actual_sec) + "s, " +
                     std::to_string(safe_w) + "x" + std::to_string(safe_h) + ")";
    std::ostringstream vid_details;
    vid_details << "Prompt: " << prompt;
    if (was_translated) {
        vid_details << "\nAuto-Translated English Prompt: " << effective_prompt;
    }
    if (!negative_prompt.empty()) {
        vid_details << "\nNegative Prompt: " << negative_prompt;
    }
    vid_details << "\nResolution: " << safe_w << "x" << safe_h
                << " • Duration: ~" << actual_sec << "s (" << total_frames << " frames, "
                << num_chunks << " chunk" << (num_chunks > 1 ? "s" : "") << ")"
                << " • Seed: " << eff_seed;
    const std::string prompt_details = vid_details.str();
    std::string saved_chat_id;
    if (!secret_mode) {
        saved_chat_id = ChatStore::append_exchange(
            cfg_, chat_id, prompt, attached_name, md, prompt_details,
            route.selected_tier, route.model_name, route.reason,
            media_url, download_url, "video");
        MemoryStore::record_interaction(cfg_, saved_chat_id, "video", prompt, md);
    }
    return make_media_json(md, media_url, download_url, filename, "video", saved_chat_id, route, mem_after, prompt_details);
}

std::string InferenceCoordinator::handle_music_generation(
    const std::string& tags,
    const std::string& lyrics,
    int seconds,
    const std::string& tier_override,
    bool uncensored,
    const std::string& chat_id,
    const std::string& attached_name,
    bool secret_mode,
    const std::string& secret_session_id) {

    ExecutionGuard lk(*this);
    touch_activity();
    cfg_.reload_if_changed();
    ensure_engine_binaries_ready_locked();

    stop_llama_server_locked();
    purge_dram_and_pagecache(cfg_.models_dir);

    RouteDecision route;
    route.modality   = "music";
    route.mem_before = query_memory_stats_sync();

    std::vector<fs::path> temporary_files;
    fs::path pending_output;
    bool keep_output = false;
    struct MusicCleanup {
        std::function<void()> run;
        ~MusicCleanup() { if (run) run(); }
    } cleanup{[&] {
        for (const auto& file : temporary_files) {
            std::error_code ec;
            fs::remove(file, ec);
        }
        if (!keep_output && !pending_output.empty()) {
            std::error_code ec;
            fs::remove(pending_output, ec);
        }
        set_active_badge("None (Idle - 0 MB VRAM)");
        trim_process_memory();
    }};

    std::string eff_tier = tier_override.empty() || tier_override == "auto"
        ? cfg_.default_tier
        : tier_override;

    const auto& high_profile = mode_profile(cfg_, "music", uncensored, "high");
    const bool mem_allows_high = route.mem_before.vram_free_mb >=
        profile_minimum(high_profile, "min_vram_mb", cfg_.vram_high_mus_min_mb) &&
        route.mem_before.dram_avail_mb >= profile_minimum(high_profile, "min_dram_mb", cfg_.dram_high_mus_min_mb);
    const bool use_high = eff_tier != "eco" && mem_allows_high;
    const auto& profile = mode_profile(cfg_, "music", uncensored, use_high ? "high" : "eco");
    const fs::path chosen_lm = profile_path(cfg_, profile, "lm");
    const fs::path assigned_mus = resolve_assigned_model_path(cfg_, "music");
    const fs::path chosen_dit = !assigned_mus.empty() ? assigned_mus : profile_path(cfg_, profile, "diffusion_model");
    const fs::path text_enc = profile_path(cfg_, profile, "llm");
    const fs::path ace_vae = profile_path(cfg_, profile, "vae");
    const fs::path mus_dir = chosen_lm.parent_path();
    if (chosen_lm.empty() || chosen_dit.empty() || text_enc.empty() || ace_vae.empty())
        return make_error_json("Missing music components for the requested mode.", route);
    if (!uncensored && (contains_explicit_nsfw_intent(tags) || contains_explicit_nsfw_intent(lyrics)))
        return make_error_json("The standard music mode's content filter blocked this request.", route);
    route.selected_tier = (use_high ? "HIGH (" : "ECO (") +
        profile.get_string("label", chosen_dit.filename().string()) + ")";
    route.model_name = chosen_lm.filename().string() + " + " + chosen_dit.filename().string();
    route.model_path = chosen_dit.string();
    route.reason = "Sequential CUDA modules: LM, text encoder, DiT and tiled VAE; no CPU model offload.";
    for (const auto& asset : {chosen_lm, chosen_dit, text_enc, ace_vae}) {
        if (!ensure_model_file_ready_locked(asset, asset.filename().string())) {
            return make_error_json("Required music component is unavailable: " + asset.string(), route);
        }
    }

    fs::path ace_lm_bin    = find_ace_lm_binary();
    fs::path ace_synth_bin = find_ace_synth_binary();
    if (ace_lm_bin.empty() || ace_synth_bin.empty()) {
        return make_error_json("acestep.cpp binaries (ace-lm / ace-synth) are not installed in " + cfg_.bin_dir +
                               ". Run 'bash build.sh' (or 'install engines' in LAIS CLI) to compile them.", route);
    }
    // Do not assume an existing executable implements the catalog's CLI. Older
    // ACE builds took --lm/--dit instead of the registry-based --models option.
    // Probe each time: an engine may have been replaced at the same path.
    const std::string lm_help = capture_cmd(shell_quote(ace_lm_bin.string()) + " --help 2>&1");
    const std::string synth_help = capture_cmd(shell_quote(ace_synth_bin.string()) + " --help 2>&1");
    if (!ace_cli_compatible(lm_help) || !ace_cli_compatible(synth_help)) {
        const bool bad_lm = !ace_cli_compatible(lm_help);
        return make_error_json("The installed ACE-Step " + std::string(bad_lm ? "ace-lm" : "ace-synth") +
            " does not support the required --models/--request/--device CLI. "
            "Run 'install engines' in LAIS, or bash build.sh --rebuild (Windows: build.bat --rebuild), "
            "then restart LAIS.\nEngine output:\n" + (bad_lm ? lm_help : synth_help).substr(0, 4096), route);
    }
    if (!fs::exists(chosen_dit) || !fs::exists(text_enc) || !fs::exists(ace_vae)) {
        return make_error_json("ACE-Step 1.5 GGUF model files are missing in " + mus_dir.string() +
                               ". Run 'setup' or 'install music' in the LAIS CLI.", route);
    }

    int safe_sec = std::clamp(seconds, 15, 120);
    int64_t eff_seed = generate_random_seed();
    std::string stamp = std::to_string(std::time(nullptr)) + "_" + std::to_string(eff_seed);
    const std::string safe_secret_sid = ChatStore::sanitize_id(secret_session_id).empty() ? "ephemeral" : ChatStore::sanitize_id(secret_session_id);
    fs::path out_dir_eff = secret_mode ? secret_session_dir(cfg_, safe_secret_sid) : fs::path(cfg_.media_out_dir);
    { std::error_code mk_ec; fs::create_directories(out_dir_eff, mk_ec); }
    fs::path req_base = out_dir_eff / ("ace_req_" + stamp);
    fs::path req_json = req_base.string() + ".json";
    fs::path req_mid  = req_base.string() + "0.json";
    std::string filename = "ace_music_" + stamp + ".mp3";
    fs::path out_mp3  = out_dir_eff / filename;
    pending_output = out_mp3;
    temporary_files = {req_json, req_mid,
        fs::path(req_base.string() + "00.mp3"), fs::path(req_base.string() + "0.mp3"),
        fs::path(req_base.string() + "00.wav"), fs::path(req_base.string() + "0.wav"),
        fs::path(req_base.string() + "00.vae"), fs::path(req_base.string() + "0.vae")};

    // Registry identifiers are full filenames in deployed ACE builds. Some
    // revisions require stems instead; retry that format only on an exact
    // registry lookup rejection, never select an arbitrary first model.
    std::string lm_model_name = chosen_lm.filename().string();
    const std::string dit_model_name = chosen_dit.filename().string();
    std::string lyr      = lyrics.empty() ? "[Instrumental]" : lyrics;

    auto write_request = [&](bool reduce_lm_memory) {
        std::ostringstream j;
        j << "{\n"
          << "  \"caption\": \"" << json::escape(tags) << "\",\n"
          << "  \"lyrics\": \"" << json::escape(lyr) << "\",\n"
          << "  \"duration\": " << safe_sec << ",\n"
          << "  \"seed\": " << eff_seed << ",\n"
          << "  \"lm_batch_size\": 1,\n"
          << "  \"synth_batch_size\": 1,\n"
          << "  \"lm_cfg_scale\": " << (reduce_lm_memory ? 1.0 : 2.0) << ",\n"
          << "  \"inference_steps\": " << profile.get_int("steps", 8) << ",\n"
          << "  \"guidance_scale\": 1.0,\n"
          << "  \"shift\": " << profile.get_int("shift", 3) << ",\n"
          << "  \"lm_model\": \"" << json::escape(lm_model_name) << "\",\n"
          << "  \"synth_model\": \"" << json::escape(dit_model_name) << "\",\n"
          << "  \"output_format\": \"mp3\"\n"
          << "}\n";
        return write_file_atomic(req_json, j.str(), 0600);
    };
    if (!write_request(false))
        return make_error_json("Could not write ACE-Step request: " + req_json.string(), route);

    set_active_badge("Running ACE-Step 1.5 LM (" + route.selected_tier + ")");
    const fs::path lm_log = fs::path(cfg_.logs_dir) / "ace-lm.log";
    const fs::path synth_log = fs::path(cfg_.logs_dir) / "ace-synth.log";
    auto run_lm = [&](bool compatibility_retry) {
        std::ostringstream cmd1;
        if (compatibility_retry) {
#ifdef _WIN32
            cmd1 << "set \"GGML_CUDA_DISABLE_GRAPHS=1\" && ";
#else
            cmd1 << "GGML_CUDA_DISABLE_GRAPHS=1 ";
#endif
        }
        cmd1 << shell_quote(ace_lm_bin.string())
         << " --device CUDA0"
         << " --models "  << shell_quote(mus_dir.string())
         << " --request " << shell_quote(req_json.string());
        if (compatibility_retry) {
            if (lm_help.find("--no-fa") != std::string::npos) cmd1 << " --no-fa";
            if (lm_help.find("--no-batch-cfg") != std::string::npos) cmd1 << " --no-batch-cfg";
        }
        cmd1 << " >" << shell_quote(lm_log.string()) << " 2>&1";
        // quiet=true adds another stderr redirect and would discard CUDA errors.
        return run_cmd(cmd1.str());
    };
    int lm_rc = run_lm(false);
    if (lm_rc != 0 && ace_registry_model_missing(lm_log, "lm_model", lm_model_name)) {
        std::error_code ec;
        fs::copy_file(lm_log, fs::path(cfg_.logs_dir) / "ace-lm-registry-attempt.log",
                      fs::copy_options::overwrite_existing, ec);
        fs::remove(req_mid, ec);
        lm_model_name = chosen_lm.stem().string();
        log_warn("ACE-Step LM registry rejected the filename; trying the same selected model without .gguf once.");
        if (!write_request(false))
            return make_error_json("Could not write ACE-Step model-name retry request: " + req_json.string(), route);
        lm_rc = run_lm(false);
        route.reason += " Retried registry lookup with the selected LM's stem.";
    }
    if (lm_rc != 0 && !ace_registry_model_missing(lm_log, "lm_model", lm_model_name) &&
        (memory_allocation_failed(lm_log) || ace_cuda_kernel_failed(lm_log))) {
        const bool reduce_lm_memory = memory_allocation_failed(lm_log);
        log_warn("ACE-Step LM failed; retrying once on CUDA with compatibility settings.");
        std::error_code ec;
        fs::copy_file(lm_log, fs::path(cfg_.logs_dir) / "ace-lm-first-attempt.log",
                      fs::copy_options::overwrite_existing, ec);
        fs::remove(req_mid, ec);
        purge_dram_and_pagecache(cfg_.models_dir);
        if (!write_request(reduce_lm_memory))
            return make_error_json("Could not write ACE-Step retry request: " + req_json.string(), route);
        lm_rc = run_lm(true);
        route.reason += " Retried LM on CUDA with graphs/flash attention disabled where supported.";
        if (reduce_lm_memory) route.reason += " LM CFG was reduced to 1 to lower KV-cache memory.";
    }
    if (lm_rc != 0) return make_error_json(ace_failure("LM", lm_rc, lm_log), route);
    const auto lm_result = json::parse(read_file_bytes(req_mid));
    if (!lm_result.is_object() || trim_copy(lm_result.get_string("audio_codes")).empty())
        return make_error_json(ace_failure("LM", lm_rc, lm_log,
            "The LM did not produce a valid request with audio_codes: " + req_mid.string()), route);
    purge_dram_and_pagecache(cfg_.models_dir);

    set_active_badge("Running ACE-Step 1.5 DiT Synth (" + route.selected_tier + ")");
    fs::path synth_in = req_mid;
    std::ostringstream cmd2;
    cmd2 << shell_quote(ace_synth_bin.string())
         << " --device CUDA0 --vae-chunk 512 --vae-overlap 64"
         << " --models "  << shell_quote(mus_dir.string())
         << " --request " << shell_quote(synth_in.string())
         << " >"          << shell_quote(synth_log.string()) << " 2>&1";
    int rc = run_cmd(cmd2.str());
    if (rc != 0 && ace_registry_model_missing(synth_log, "synth_model", dit_model_name)) {
        std::error_code ec;
        fs::copy_file(synth_log, fs::path(cfg_.logs_dir) / "ace-synth-registry-attempt.log",
                      fs::copy_options::overwrite_existing, ec);
        if (!ace_update_synth_model(req_mid, chosen_dit.stem().string()))
            return make_error_json("Could not update the ACE-Step synthesis model name in " + req_mid.string(), route);
        log_warn("ACE-Step synthesis registry rejected the filename; trying the same selected model without .gguf once.");
        rc = run_cmd(cmd2.str());
        route.reason += " Retried registry lookup with the selected DiT's stem.";
    }
    set_active_badge("None (Idle - 0 MB VRAM)");
    purge_dram_and_pagecache(cfg_.models_dir);

    // A failed process can leave partial audio. Handle its error before trying
    // to convert or publish that file, so conversion cannot hide a CUDA error.
    if (rc != 0) {
        if (use_high && memory_allocation_failed(synth_log)) {
            log_warn("Music quality tier exceeded VRAM; retrying Eco on CUDA.");
            cleanup.run();
            cleanup.run = {};
            lk.unlock();
            return handle_music_generation(tags, lyrics, seconds, "eco", uncensored, chat_id, attached_name, secret_mode, secret_session_id);
        }
        return make_error_json(ace_failure("music synthesis", rc, synth_log), route);
    }

    std::vector<fs::path> candidates = {
        fs::path(req_base.string() + "00.mp3"),
        fs::path(req_base.string() + "0.mp3"),
        fs::path(req_base.string() + "00.wav"),
        fs::path(req_base.string() + "0.wav"),
        out_mp3
    };
    for (const auto& cand : candidates) {
        std::error_code file_ec;
        if (fs::is_regular_file(cand, file_ec) && fs::file_size(cand, file_ec) > 0 && !file_ec) {
            if (cand.extension() == ".wav") {
                std::string mff_err;
                std::string mff_exe = resolve_ffmpeg_executable(cfg_, false, mff_err);
                if (mff_exe.empty()) {
                    return R"({"ok":false,"missing_runtime":"ffmpeg","error":"WAV to MP3 conversion requires FFmpeg. Install Portable FFmpeg into LAIS or set its path in Settings."})";
                }
                std::string ff = shell_quote(mff_exe) + " -y -i " + shell_quote(cand.string()) +
                                 " -codec:a libmp3lame -qscale:a 2 " +
                                 shell_quote(out_mp3.string()) + null_all_redirect();
                if (run_cmd(ff, true) != 0)
                    return make_error_json("ACE-Step WAV to MP3 conversion failed. Check FFmpeg in Settings.", route);
            } else if (cand != out_mp3) {
                std::error_code ec;
                fs::rename(cand, out_mp3, ec);
                if (ec) return make_error_json("Could not save generated music: " + ec.message(), route);
            }
            break;
        }
    }
    std::error_code ec;
    fs::remove(req_json, ec);
    fs::remove(req_mid, ec);

    MemoryStats mem_after = query_memory_stats_sync();
    {
        std::lock_guard<std::mutex> slk(state_mu_);
        cached_stats_ = mem_after;
    }

    if (!fs::exists(out_mp3) || fs::file_size(out_mp3) == 0) {
        std::error_code remove_ec;
        fs::remove(out_mp3, remove_ec);
        return make_error_json(ace_failure("music synthesis", rc, synth_log,
            "The synthesizer did not produce a nonempty audio file."), route);
    }

    std::string media_url = secret_mode ? ("/media/secret/" + safe_secret_sid + "/" + filename) : ("/media/" + filename);
    std::string download_url = media_url + "?download=1";
    std::string md = "Generated Music Audio: " + filename + " (" + std::to_string(safe_sec) + "s)";
    std::ostringstream mus_details;
    mus_details << "Style / Prompt: " << tags;
    if (!lyrics.empty()) {
        mus_details << "\nLyrics:\n" << lyrics;
    }
    mus_details << "\nDuration: " << safe_sec << "s • Seed: " << eff_seed;
    const std::string prompt_details = mus_details.str();
    std::string saved_chat_id;
    if (!secret_mode) {
        saved_chat_id = ChatStore::append_exchange(
            cfg_, chat_id, tags, attached_name, md, prompt_details,
            route.selected_tier, route.model_name, route.reason,
            media_url, download_url, "audio");
        MemoryStore::record_interaction(cfg_, saved_chat_id, "audio", tags, md);
    }
    keep_output = true;
    return make_media_json(md, media_url, download_url, filename, "audio", saved_chat_id, route, mem_after, prompt_details);
}

bool InferenceCoordinator::is_llama_process_alive_locked() {
    if (llama_pid_ <= 0) return false;
#ifdef _WIN32
    HANDLE hProc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, static_cast<DWORD>(llama_pid_));
    if (!hProc) {
        llama_pid_ = -1;
        return false;
    }
    DWORD wait_rc = ::WaitForSingleObject(hProc, 0);
    ::CloseHandle(hProc);
    if (wait_rc != WAIT_TIMEOUT) {
        llama_pid_ = -1;
        return false;
    }
    return true;
#else
    int status = 0;
    if (::waitpid(llama_pid_, &status, WNOHANG) != 0) {
        llama_pid_ = -1;
        return false;
    }
    return true;
#endif
}

void InferenceCoordinator::stop_llama_server_locked() {
    if (llama_pid_ > 0) {
#ifdef _WIN32
        if (llama_job_) {
            ::TerminateJobObject(static_cast<HANDLE>(llama_job_), 0);
            ::CloseHandle(static_cast<HANDLE>(llama_job_));
            llama_job_ = nullptr;
        }
        HANDLE hProc = ::OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, static_cast<DWORD>(llama_pid_));
        if (hProc) {
            ::TerminateProcess(hProc, 0);
            ::WaitForSingleObject(hProc, 3000);
            ::CloseHandle(hProc);
        }
#else
        ::kill(llama_pid_, SIGTERM);
        for (int i = 0; i < 40; ++i) {
            int status = 0;
            pid_t w = ::waitpid(llama_pid_, &status, WNOHANG);
            if (w == llama_pid_ || w < 0) {
                llama_pid_ = -1;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(i < 10 ? 25 : 75));
        }
        if (llama_pid_ > 0) {
            ::kill(llama_pid_, SIGKILL);
            int status = 0;
            (void)::waitpid(llama_pid_, &status, 0);
            llama_pid_ = -1;
        }
#endif
        llama_pid_ = -1;
        active_llm_path_.clear();
        active_mmproj_path_.clear();
        set_active_badge("None (Idle - 0 MB VRAM)");
        trim_process_memory();
    }
}

bool InferenceCoordinator::ensure_llama_server_locked(
    const std::string& model_path,
    const std::string& mmproj_path,
    const std::string& model_name,
    bool low_vram_offload,
    int ngl_override) {

    generation_checkpoint();
    if (llama_pid_ > 0 && active_llm_path_ == model_path && active_mmproj_path_ == mmproj_path) {
        if (is_llama_process_alive_locked()) {
            return true;
        }
    }

    stop_llama_server_locked();
    purge_dram_and_pagecache(cfg_.models_dir);

    fs::path bin = find_llama_server_binary();
    if (bin.empty()) return false;

    std::string log_path = cfg_.logs_dir + "/llama-server.log";
    std::string port_str = std::to_string(cfg_.llama_port);

    // Progressive DRAM-pressure scaling so other active apps never starve for system RAM
    const MemoryStats mem_now = query_memory_stats_sync();
    const bool high_dram_pressure = (mem_now.dram_used_pct >= 82 || mem_now.dram_avail_mb < 3584);
    const bool mod_dram_pressure  = (mem_now.dram_used_pct >= 70 || mem_now.dram_avail_mb < 6144);
    const int chosen_ctx         = high_dram_pressure ? 2048 : ((low_vram_offload || mod_dram_pressure) ? 4096 : 8192);
    active_llama_ctx_            = chosen_ctx;
    const std::string ctx_str    = std::to_string(chosen_ctx);
    const std::string batch_str  = high_dram_pressure ? "32"   : ((low_vram_offload || mod_dram_pressure) ? "64"   : "128");
    const std::string ubatch_str = high_dram_pressure ? "16"   : ((low_vram_offload || mod_dram_pressure) ? "32"   : "64");
    const std::string kv_type    = high_dram_pressure ? "q4_0" : "q8_0";

#ifdef _WIN32
    std::ostringstream cmd_line;
    cmd_line << shell_quote(bin.string())
             << " --host 127.0.0.1 --port " << port_str
             << " -m " << shell_quote(model_path);
    const std::string par_str = cfg_.experimental_parallel_exec ? "2" : "1";
    if (low_vram_offload) {
        std::string ngl_str = (ngl_override >= 0) ? std::to_string(ngl_override) : "16";
        cmd_line << " -c " << ctx_str << " --parallel " << par_str << " -b " << batch_str << " -ub " << ubatch_str
                 << " -fa on --fit on --gpu-layers " << ngl_str
                 << " --device CUDA0 --cache-type-k " << kv_type << " --cache-type-v " << kv_type
                 << " --ctx-checkpoints 0 --no-warmup --load-mode mmap --jinja"
                 << " --slot-save-path " << shell_quote(cfg_.vram_chunks_dir);
    } else {
        cmd_line << " -c " << ctx_str << " --parallel " << par_str << " -b " << batch_str << " -ub " << ubatch_str
                 << " -fa on --fit off --gpu-layers all --device CUDA0"
                 << " --cache-type-k " << kv_type << " --cache-type-v " << kv_type
                 << " --ctx-checkpoints 0 --no-warmup --load-mode mmap --jinja";
    }
    if (!mmproj_path.empty()) {
        cmd_line << " --mmproj " << shell_quote(mmproj_path);
        if (!low_vram_offload) cmd_line << " --mmproj-offload";
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hLog = ::CreateFileA(
        log_path.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        &sa,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = (hLog != INVALID_HANDLE_VALUE) ? hLog : nullptr;
    si.hStdError  = (hLog != INVALID_HANDLE_VALUE) ? hLog : nullptr;
    si.hStdInput  = nullptr;

    PROCESS_INFORMATION pi{};
    std::string mutable_cmd = cmd_line.str();
    BOOL ok = ::CreateProcessA(
        nullptr,
        mutable_cmd.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP,
        nullptr,
        cfg_.lais_dir.c_str(),
        &si,
        &pi);
    if (hLog != INVALID_HANDLE_VALUE) ::CloseHandle(hLog);
    if (!ok) return false;
    if (llama_job_) {
        ::CloseHandle(static_cast<HANDLE>(llama_job_));
        llama_job_ = nullptr;
    }
    HANDLE hJob = ::CreateJobObjectA(nullptr, nullptr);
    if (hJob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (::SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli)) &&
            ::AssignProcessToJobObject(hJob, pi.hProcess)) {
            llama_job_ = hJob;
        } else {
            ::CloseHandle(hJob);
        }
    }
    ::CloseHandle(pi.hThread);
    ::CloseHandle(pi.hProcess);
    llama_pid_ = static_cast<pid_t>(pi.dwProcessId);
#else
    pid_t pid = ::fork();
    if (pid < 0) return false;
    if (pid == 0) {
        ::setenv("MALLOC_ARENA_MAX", "2", 1);
        ::setenv("MALLOC_TRIM_THRESHOLD_", "65536", 1);
        ::setenv("MALLOC_MMAP_THRESHOLD_", "65536", 1);
        ::setenv("XDG_CACHE_HOME", cfg_.cache_dir.c_str(), 1);

        int fd = ::open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            ::dup2(fd, STDOUT_FILENO);
            ::dup2(fd, STDERR_FILENO);
            ::close(fd);
        }

        std::vector<std::string> args = {
            bin.string(),
            "--host", "127.0.0.1",
            "--port", port_str,
            "-m", model_path,
            "-c", ctx_str,
            "--parallel", cfg_.experimental_parallel_exec ? "2" : "1",
            "-b", batch_str,
            "-ub", ubatch_str,
            "--fit", low_vram_offload ? "on" : "off",
            "--gpu-layers", low_vram_offload ? (ngl_override >= 0 ? std::to_string(ngl_override) : "16") : "all",
            "--device", "CUDA0",
            "-fa", "on",
            "--cache-type-k", kv_type,
            "--cache-type-v", kv_type,
            "--ctx-checkpoints", "0",
            "--no-warmup",
            "--load-mode", "mmap",
            "--jinja"
        };
        if (low_vram_offload && !cfg_.vram_chunks_dir.empty()) {
            args.push_back("--slot-save-path");
            args.push_back(cfg_.vram_chunks_dir);
        }
        if (!mmproj_path.empty()) {
            args.push_back("--mmproj");
            args.push_back(mmproj_path);
            if (!low_vram_offload) args.push_back("--mmproj-offload");
        }
        std::vector<char*> argv;
        for (auto& a : args) argv.push_back(a.data());
        argv.push_back(nullptr);
        ::execv(bin.c_str(), argv.data());
        ::_exit(127);
    }
    llama_pid_ = pid;
#endif

    active_llm_path_    = model_path;
    active_mmproj_path_ = mmproj_path;
    set_active_badge(model_name);

    std::string health_body;
    for (int i = 0; i < 250; ++i) {
        generation_checkpoint();
        if (!is_llama_process_alive_locked()) {
            set_active_badge("None (Failed to start)");
            return false;
        }
        if (local_http_request(cfg_.llama_port, "GET", "/health", "", 2, health_body)) {
            // Weights are now resident in GPU VRAM; immediately release dead GGUF load buffers & OS page cache from DRAM
            purge_dram_and_pagecache(cfg_.models_dir);
            trim_child_process_working_set(llama_pid_);
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(i < 20 ? 50 : (i < 50 ? 150 : 400)));
    }
    stop_llama_server_locked();
    return false;
}

std::string InferenceCoordinator::make_error_json(const std::string& err, const RouteDecision& r) {
    std::ostringstream o;
    o << "{"
      << "\"ok\":false,"
      << "\"error\":\"" << json::escape(err) << "\","
      << "\"reply\":\"[Error] " << json::escape(err) << "\","
      << "\"selected_tier\":\"" << json::escape(r.selected_tier) << "\","
      << "\"selected_model\":\"" << json::escape(r.model_name) << "\","
      << "\"routing_reason\":\"" << json::escape(r.reason) << "\""
      << "}";
    return o.str();
}

std::string InferenceCoordinator::make_media_json(
    const std::string& md,
    const std::string& url,
    const std::string& download_url,
    const std::string& filename,
    const std::string& kind,
    const std::string& chat_id,
    const RouteDecision& r,
    const MemoryStats& after,
    const std::string& thinking) {
    std::ostringstream o;
    o << "{"
      << "\"ok\":true,"
      << "\"chat_id\":\"" << json::escape(chat_id) << "\","
      << "\"kind\":\"" << json::escape(kind) << "\","
      << "\"media_url\":\"" << json::escape(url) << "\","
      << "\"download_url\":\"" << json::escape(download_url) << "\","
      << "\"download_filename\":\"" << json::escape(filename) << "\","
      << "\"thinking\":\"" << json::escape(thinking) << "\","
      << "\"reply\":\"" << json::escape(md) << "\","
      << "\"selected_tier\":\"" << json::escape(r.selected_tier) << "\","
      << "\"selected_model\":\"" << json::escape(r.model_name) << "\","
      << "\"routing_reason\":\"" << json::escape(r.reason) << "\","
      << "\"vram_used_mb\":" << after.vram_used_mb << ","
      << "\"vram_total_mb\":" << after.vram_total_mb << ","
      << "\"dram_used_mb\":" << after.dram_used_mb << ","
      << "\"dram_total_mb\":" << after.dram_total_mb
      << "}";
    return o.str();
}

} // namespace lais
