// ==============================================================================
// LAIS (Local AI Studio) v3.8.0 - In-Process Local IPC API Dispatcher
// (Zero HTTP server, zero login overhead, built-in model manager & downloader)
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "local_bridge.hpp"
#include "webui.hpp"

#ifdef _WIN32
#include <shellapi.h>
#endif

namespace lais {

LocalApiDispatcher::LocalApiDispatcher(const Config& cfg, InferenceCoordinator& coord)
    : cfg_(cfg), coord_(coord) {}

LocalApiDispatcher::~LocalApiDispatcher() {
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        if (dl_cancel_state_) dl_cancel_state_->request_cancel();
    }
    if (dl_thread_.joinable()) {
        dl_thread_.join();
    }
}

bool LocalApiDispatcher::valid_request_id(const std::string& id) {
    return id.size() >= 8 && id.size() <= 128 &&
        std::all_of(id.begin(), id.end(), [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_';
        });
}

void LocalApiDispatcher::prune_generations_locked() {
    const auto cutoff = std::chrono::steady_clock::now() - std::chrono::minutes(10);
    for (auto it = generations_.begin(); it != generations_.end();) {
        if (it->second.created < cutoff && (!it->second.started || it->second.state->finished.load())) {
            it = generations_.erase(it);
        } else {
            ++it;
        }
    }
}

std::string LocalApiDispatcher::mime_for_filename(std::string_view fname) {
    if (fname.ends_with(".png"))  return "image/png";
    if (fname.ends_with(".jpg") || fname.ends_with(".jpeg")) return "image/jpeg";
    if (fname.ends_with(".webp")) return "image/webp";
    if (fname.ends_with(".mp4"))  return "video/mp4";
    if (fname.ends_with(".webm")) return "video/webm";
    if (fname.ends_with(".mp3"))  return "audio/mpeg";
    if (fname.ends_with(".wav"))  return "audio/wav";
    if (fname.ends_with(".md"))   return "text/markdown; charset=utf-8";
    if (fname.ends_with(".txt"))  return "text/plain; charset=utf-8";
    if (fname.ends_with(".json")) return "application/json; charset=utf-8";
    return "application/octet-stream";
}

std::string LocalApiDispatcher::build_models_catalog_json() {
    DownloadStatus ds;
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        ds = dl_status_;
    }

    std::error_code ec;
    uint64_t total_installed_bytes = 0;
    int installed_count = 0;

    // Live bytes downloaded for the currently active download (.part or final file)
    double active_dl_mb = 0.0;
    double active_exp_mb = std::max(1.0, ds.current_approx_gb * 1024.0);
    int active_pct = 0;
    if (ds.running && !ds.current_dest.empty()) {
        fs::path part = ds.current_dest.string() + ".part";
        uint64_t sz = 0;
        if (fs::exists(part, ec)) sz = fs::file_size(part, ec);
        else if (fs::exists(ds.current_dest, ec)) sz = fs::file_size(ds.current_dest, ec);
        active_dl_mb = static_cast<double>(sz) / (1024.0 * 1024.0);
        if (ds.current_approx_gb > 0.01) {
            active_pct = std::clamp(static_cast<int>((active_dl_mb * 100.0) / active_exp_mb), 0, 99);
        }
    }

    std::ostringstream o;
    o << std::fixed << std::setprecision(2);
    o << "{\"models\":[";
    bool first = true;
    for (const auto& m : cfg_.models) {
        fs::path p = fs::path(cfg_.models_dir) / m.subdir / m.filename;
        fs::path part = p.string() + ".part";
        uint64_t sz = (fs::exists(p, ec) && fs::is_regular_file(p, ec)) ? fs::file_size(p, ec) : 0ULL;
        const bool installed = (sz >= 65536ULL);
        if (installed) {
            ++installed_count;
            total_installed_bytes += sz;
        }
        const bool is_downloading = ds.running && (ds.current_key == m.key);
        double part_mb = 0.0;
        if (!installed && fs::exists(part, ec)) {
            part_mb = static_cast<double>(fs::file_size(part, ec)) / (1024.0 * 1024.0);
        }
        int item_pct = installed ? 100 : (is_downloading ? active_pct : 0);

        if (!first) o << ",";
        first = false;
        o << "{"
          << "\"key\":\"" << json::escape(m.key) << "\","
          << "\"filename\":\"" << json::escape(m.filename) << "\","
          << "\"subdir\":\"" << json::escape(m.subdir) << "\","
          << "\"category\":\"" << json::escape(m.category) << "\","
          << "\"safety\":\"" << json::escape(m.safety) << "\","
          << "\"approx_gb\":" << m.approx_gb << ","
          << "\"installed\":" << (installed ? "true" : "false") << ","
          << "\"size_mb\":" << (installed ? (static_cast<double>(sz) / (1024.0 * 1024.0)) : part_mb) << ","
          << "\"downloading\":" << (is_downloading ? "true" : "false") << ","
          << "\"progress_pct\":" << item_pct << ","
          << "\"tiers\":[";
        for (std::size_t i = 0; i < m.tiers.size(); ++i) {
            if (i) o << ",";
            o << "\"" << json::escape(m.tiers[i]) << "\"";
        }
        o << "],\"dependencies\":[";
        for (std::size_t i = 0; i < m.dependencies.size(); ++i) {
            if (i) o << ",";
            o << "\"" << json::escape(m.dependencies[i]) << "\"";
        }
        o << "]}";
    }
    o << "],"
      << "\"installed_count\":" << installed_count << ","
      << "\"total_count\":" << cfg_.models.size() << ","
      << "\"disk_used_gb\":" << (static_cast<double>(total_installed_bytes) / (1024.0 * 1024.0 * 1024.0)) << ","
      << "\"models_dir\":\"" << json::escape(cfg_.models_dir) << "\","
      << "\"active_download\":{"
      << "\"running\":" << (ds.running ? "true" : "false") << ","
      << "\"selector\":\"" << json::escape(ds.selector) << "\","
      << "\"current_key\":\"" << json::escape(ds.current_key) << "\","
      << "\"current_filename\":\"" << json::escape(ds.current_filename) << "\","
      << "\"downloaded_mb\":" << active_dl_mb << ","
      << "\"expected_mb\":" << (ds.running ? active_exp_mb : 0.0) << ","
      << "\"progress_pct\":" << (ds.running ? active_pct : 0) << ","
      << "\"completed_files\":" << ds.completed_files << ","
      << "\"total_files\":" << ds.total_files << ","
      << "\"status\":\"" << json::escape(ds.status) << "\","
      << "\"error\":\"" << json::escape(ds.error) << "\""
      << "}}";
    return o.str();
}

BridgeResponse LocalApiDispatcher::start_model_download(const std::string& selector, const std::vector<std::string>& keys) {
    std::vector<ModelAsset> targets;
    std::string effective_selector = selector;
    if (!keys.empty()) {
        std::set<std::string> wanted(keys.begin(), keys.end());
        for (const auto& m : cfg_.models) {
            if (wanted.count(m.key)) targets.push_back(m);
        }
        if (effective_selector.empty()) {
            effective_selector = std::to_string(targets.size()) + " selected";
        }
    } else {
        if (selector.empty()) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Missing model selector\"}"};
        }
        targets = match_models_by_selector(cfg_, selector);
    }
    if (targets.empty()) {
        return {404, "application/json", "{\"ok\":false,\"error\":\"No matching model found in catalog\"}"};
    }

    // Resolve dependencies cleanly in order
    std::vector<ModelAsset> ordered;
    std::set<std::string> visited;
    std::function<void(const ModelAsset&)> include = [&](const ModelAsset& asset) {
        if (!visited.insert(asset.key).second) return;
        for (const auto& dep_key : asset.dependencies) {
            auto it = std::find_if(cfg_.models.begin(), cfg_.models.end(),
                                   [&](const auto& m) { return m.key == dep_key; });
            if (it != cfg_.models.end() && (it->safety == asset.safety || it->safety == "universal")) {
                include(*it);
            }
        }
        ordered.push_back(asset);
    };
    for (const auto& t : targets) include(t);

    std::shared_ptr<GenerationState> cancel_state;
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        if (dl_status_.running) {
            return {409, "application/json", "{\"ok\":false,\"error\":\"Another model download is already in progress\"}"};
        }
        if (dl_thread_.joinable()) {
            dl_thread_.join();
        }
        cancel_state = std::make_shared<GenerationState>();
        dl_cancel_state_ = cancel_state;
        dl_status_ = DownloadStatus{};
        dl_status_.running = true;
        dl_status_.selector = effective_selector;
        dl_status_.total_files = static_cast<int>(ordered.size());
        dl_status_.status = "downloading";
    }

    Config cfg_copy = cfg_;
    dl_thread_ = std::thread([this, cfg_copy = std::move(cfg_copy), ordered = std::move(ordered), cancel_state]() mutable {
        GenerationScope scope(cancel_state);
        bool all_ok = true;
        bool was_cancelled = false;
        std::string last_err;

        try {
            int done_cnt = 0;
            for (const auto& m : ordered) {
                if (cancel_state->cancelled.load() || g_shutdown_requested.load(std::memory_order_relaxed)) {
                    was_cancelled = true;
                    break;
                }
                fs::path dest = fs::path(cfg_copy.models_dir) / m.subdir / m.filename;
                {
                    std::lock_guard<std::mutex> lk(dl_mu_);
                    dl_status_.current_key = m.key;
                    dl_status_.current_filename = m.filename;
                    dl_status_.current_dest = dest;
                    dl_status_.current_approx_gb = m.approx_gb;
                    dl_status_.completed_files = done_cnt;
                }
                bool ok = false;
                try {
                    ok = download_hf_asset(m.url, dest, m.key + " (" + m.filename + ")", m.approx_gb);
                } catch (const GenerationCancelled&) {
                    was_cancelled = true;
                    break;
                }
                if (!ok) {
                    if (cancel_state->cancelled.load()) {
                        was_cancelled = true;
                        break;
                    }
                    all_ok = false;
                    last_err = "Failed to download " + m.filename;
                } else {
                    ++done_cnt;
                }
            }
            if (!was_cancelled && all_ok) {
                maybe_quantize_wan_eco(cfg_copy);
                purge_dram_and_pagecache(cfg_copy.models_dir);
            }
        } catch (const GenerationCancelled&) {
            was_cancelled = true;
        } catch (const std::exception& ex) {
            all_ok = false;
            last_err = ex.what();
        }

        cancel_state->finish();
        std::lock_guard<std::mutex> lk(dl_mu_);
        dl_status_.running = false;
        dl_status_.current_key.clear();
        dl_status_.current_filename.clear();
        dl_status_.current_dest.clear();
        if (was_cancelled) {
            dl_status_.status = "cancelled";
            dl_status_.error.clear();
        } else if (all_ok) {
            dl_status_.completed_files = dl_status_.total_files;
            dl_status_.status = "completed";
            dl_status_.error.clear();
        } else {
            dl_status_.status = "error";
            dl_status_.error = last_err.empty() ? "Model download failed" : last_err;
        }
    });

    return {200, "application/json", "{\"ok\":true,\"status\":\"downloading\"}"};
}

BridgeResponse LocalApiDispatcher::cancel_model_download() {
    std::lock_guard<std::mutex> lk(dl_mu_);
    if (!dl_status_.running || !dl_cancel_state_) {
        return {200, "application/json", "{\"ok\":true,\"cancelled\":false}"};
    }
    dl_cancel_state_->request_cancel();
    dl_status_.status = "cancelling";
    return {200, "application/json", "{\"ok\":true,\"cancelled\":true}"};
}

BridgeResponse LocalApiDispatcher::dispatch(std::string_view method_sv, std::string_view raw_path, std::string_view body) {
    std::string method(method_sv);
    std::string path(raw_path);
    std::size_t qpos = path.find('?');
    if (qpos != std::string::npos) {
        path = path.substr(0, qpos);
    }

    if (method == "GET" && (path == "/" || path == "/index.html")) {
        return {200, "text/html; charset=utf-8", get_webui_html()};
    }
    if (method == "GET" && path == "/health") {
        return {200, "application/json",
                std::string("{\"status\":\"ok\",\"service\":\"lais\",\"mode\":\"local\",\"version\":\"") + LAIS_VERSION + "\"}"};
    }
    if (method == "GET" && path.rfind("/api/locales/", 0) == 0) {
        const std::string locale = path.substr(std::string("/api/locales/").size());
        if (locale != "en-us" && locale != "ko-kr") {
            return {404, "application/json", "{\"error\":\"Unknown interface language\"}"};
        }
        const std::string bundle = read_file_bytes(fs::path(cfg_.configs_dir) / (locale + ".lang"));
        if (bundle.size() > 262144 || !json::parse(bundle).is_object()) {
            return {503, "application/json", "{\"error\":\"Language bundle unavailable\"}"};
        }
        return {200, "application/json; charset=utf-8", bundle};
    }

    // Model Management & Download endpoints
    if (method == "GET" && path == "/api/models") {
        return {200, "application/json", build_models_catalog_json()};
    }
    if (method == "POST" && path == "/api/models/install") {
        json::Value j = json::parse(body);
        std::vector<std::string> keys;
        if (const json::Value* arr = j.get("keys"); arr && arr->is_array()) {
            for (const auto& item : std::get<json::Array>(arr->v)) {
                if (item.is_string() && !item.as_string().empty()) {
                    keys.push_back(item.as_string());
                }
            }
        }
        return start_model_download(j.get_string("selector", ""), keys);
    }
    if (method == "POST" && path == "/api/models/cancel") {
        return cancel_model_download();
    }
    if (method == "POST" && path == "/api/models/uninstall") {
        json::Value j = json::parse(body);
        std::string selector = trim_copy(j.get_string("selector", ""));
        if (selector.empty()) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Missing model selector\"}"};
        }
        // Release any loaded LLM handle so Windows does not lock the GGUF file during deletion.
        coord_.force_purge_all_memory();
        bool ok = uninstall_models_by_selector(cfg_, selector);
        return {200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Model uninstall failed\"}"};
    }
    if (method == "POST" && path == "/api/models/open-folder") {
        std::error_code ec;
        fs::create_directories(cfg_.models_dir, ec);
#ifdef _WIN32
        std::wstring wpath = fs::path(cfg_.models_dir).wstring();
        ::ShellExecuteW(nullptr, L"open", wpath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
        run_cmd("xdg-open " + shell_quote(cfg_.models_dir) + " >/dev/null 2>&1 &", true);
#endif
        return {200, "application/json", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/generation/stop") {
        const std::string id = json::parse(body).get_string("request_id");
        if (!valid_request_id(id)) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid request_id\"}"};
        }
        std::shared_ptr<GenerationState> state;
        {
            std::lock_guard<std::mutex> lock(generations_mu_);
            prune_generations_locked();
            if (!generations_.count(id) && generations_.size() >= 4096) {
                return {503, "application/json", "{\"ok\":false,\"error\":\"Too many generation requests\"}"};
            }
            state = generations_[id].state;
        }
        const bool cancelled = state->request_cancel();
        return {200, "application/json", cancelled
            ? "{\"ok\":true,\"cancelled\":true,\"status\":\"stopping\"}"
            : "{\"ok\":true,\"cancelled\":false,\"status\":\"completed\"}"};
    }

    std::shared_ptr<GenerationState> generation;
    const bool generating = method == "POST" && (
        path == "/api/chat" || path == "/v1/chat/completions" ||
        path == "/api/generate-image" || path == "/api/generate-video" || path == "/api/generate-music");

    if (generating) {
        const std::string id = json::parse(body).get_string("request_id");
        if (id.empty()) {
            generation = std::make_shared<GenerationState>();
        } else {
            if (!valid_request_id(id)) {
                return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid request_id\"}"};
            }
            std::lock_guard<std::mutex> lock(generations_mu_);
            prune_generations_locked();
            if (!generations_.count(id) && generations_.size() >= 4096) {
                return {503, "application/json", "{\"ok\":false,\"error\":\"Too many generation requests\"}"};
            }
            auto& entry = generations_[id];
            if (entry.started) {
                return {409, "application/json", "{\"ok\":false,\"error\":\"request_id already used\"}"};
            }
            entry.started = true;
            generation = entry.state;
        }
    }

    struct GenerationEnd {
        std::shared_ptr<GenerationState> state;
        ~GenerationEnd() { if (state) state->finish(); }
    } generation_end{generation};
    GenerationScope generation_scope(generation);

    try {
        generation_checkpoint();

        if (method == "GET" && path == "/v1/models") {
            std::ostringstream mlist;
            mlist << "{\"object\":\"list\",\"data\":["
                  << "{\"id\":\"lais-standard\",\"object\":\"model\",\"owned_by\":\"lais\",\"safety\":\"standard\"},"
                  << "{\"id\":\"lais-uncensored\",\"object\":\"model\",\"owned_by\":\"lais\",\"safety\":\"uncensored\"}";
            for (const auto& m : cfg_.models) {
                mlist << ",{\"id\":\"" << json::escape(m.key) << "\","
                      << "\"filename\":\"" << json::escape(m.filename) << "\","
                      << "\"category\":\"" << json::escape(m.category) << "\","
                      << "\"tiers\":[";
                for (std::size_t i = 0; i < m.tiers.size(); ++i) {
                    if (i) mlist << ",";
                    mlist << "\"" << json::escape(m.tiers[i]) << "\"";
                }
                mlist << "],"
                      << "\"safety\":\"" << json::escape(m.safety) << "\","
                      << "\"object\":\"model\",\"owned_by\":\"lais\"}";
            }
            mlist << "]}";
            return {200, "application/json", mlist.str()};
        }
        if (method == "GET" && path == "/api/chats") {
            return {200, "application/json", ChatStore::list_sessions_json(cfg_)};
        }
        if (method == "POST" && path == "/api/chats/branch") {
            json::Value j = json::parse(body);
            return {200, "application/json",
                    ChatStore::branch_session_json(
                        cfg_,
                        j.get_string("source_chat_id", ""),
                        static_cast<int>(j.get_int("message_index", -1)),
                        j.get_string("title", ""))};
        }
        if (method == "GET" && path.rfind("/api/chats/", 0) == 0) {
            return {200, "application/json", ChatStore::load_session_json(cfg_, path.substr(11))};
        }
        if (method == "DELETE" && path.rfind("/api/chats/", 0) == 0) {
            bool ok = ChatStore::delete_session(cfg_, path.substr(11));
            return {200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"};
        }
        if (method == "GET" && path == "/api/system-stats") {
            MemoryStats st = coord_.get_cached_stats();
            std::ostringstream o;
            o << "{"
              << "\"gpu_name\":\"" << json::escape(st.gpu_name) << "\","
              << "\"vram_total_mb\":" << st.vram_total_mb << ","
              << "\"vram_used_mb\":" << st.vram_used_mb << ","
              << "\"vram_free_mb\":" << st.vram_free_mb << ","
              << "\"vram_used_pct\":" << st.vram_used_pct << ","
              << "\"dram_total_mb\":" << st.dram_total_mb << ","
              << "\"dram_used_mb\":" << st.dram_used_mb << ","
              << "\"dram_avail_mb\":" << st.dram_avail_mb << ","
              << "\"dram_cached_mb\":" << st.dram_cached_mb << ","
              << "\"dram_used_pct\":" << st.dram_used_pct << ","
              << "\"active_llm\":\"" << json::escape(coord_.active_llm_model()) << "\","
              << "\"lais_dir\":\"" << json::escape(cfg_.lais_dir) << "\""
              << "}";
            return {200, "application/json", o.str()};
        }
        if (method == "POST" && path == "/api/purge-memory") {
            coord_.force_purge_all_memory();
            return {200, "application/json", "{\"ok\":true,\"status\":\"VRAM and DRAM page cache purged\"}"};
        }
        if (method == "POST" && (path == "/api/chat" || path == "/v1/chat/completions")) {
            json::Value j = json::parse(body);
            std::string prompt   = j.get_string("prompt", "");
            std::string sys      = j.get_string("system", "");
            std::string img64    = j.get_string("image_base64", "");
            std::string chat_id  = j.get_string("chat_id", "");
            std::string att_name = j.get_string("attached_name", "");

            if (prompt.empty()) {
                if (const json::Value* msgs = j.get("messages"); msgs && msgs->is_array()) {
                    std::ostringstream conv;
                    const auto& arr = std::get<json::Array>(msgs->v);
                    for (std::size_t idx = 0; idx < arr.size(); ++idx) {
                        const auto& m = arr[idx];
                        std::string role = m.get_string("role", "");
                        std::string content_text;
                        if (const json::Value* cval = m.get("content")) {
                            if (cval->is_string()) {
                                content_text = cval->as_string();
                            } else if (cval->is_array()) {
                                for (const auto& part : std::get<json::Array>(cval->v)) {
                                    std::string ptype = part.get_string("type", "");
                                    if (ptype == "text") {
                                        content_text += part.get_string("text", "");
                                    } else if (ptype == "image_url") {
                                        if (const json::Value* iu = part.get("image_url")) {
                                            std::string u = iu->get_string("url", "");
                                            if (!u.empty()) img64 = u;
                                        }
                                    }
                                }
                            }
                        }
                        if (role == "system" && sys.empty()) {
                            sys = content_text;
                        } else if (!content_text.empty()) {
                            if (arr.size() <= 2 && role == "user") {
                                prompt = content_text;
                            } else {
                                conv << (role == "assistant" ? "Assistant: " : "User: ")
                                     << content_text << "\n";
                            }
                        }
                    }
                    if (prompt.empty()) prompt = trim_copy(conv.str());
                }
            }

            std::string mode = j.get_string("task_mode", "chat");
            std::string req_model = to_lower_ascii(j.get_string("model", ""));
            if (req_model.find("coder") != std::string::npos) mode = "coder";

            bool thinking = j.get_bool("thinking", false) ||
                            j.get_bool("think", false) ||
                            j.get_bool("reasoning", false) ||
                            (req_model.find("thinking") != std::string::npos);
            bool web_search   = j.get_bool("web_search", false);
            bool default_unc  = cfg_.default_uncensored;
            if (req_model.find("uncensored") != std::string::npos ||
                req_model.find("abliterated") != std::string::npos ||
                req_model == "llm_high" || req_model == "llm_eco" ||
                req_model == "coder_high" || req_model == "coder_eco" ||
                req_model == "vision_high" || req_model == "vision_eco") {
                default_unc = true;
            } else if (req_model.find("standard") != std::string::npos ||
                       req_model.find("_std_") != std::string::npos) {
                default_unc = false;
            }
            bool uncensored = j.get_bool("uncensored", default_unc);
            std::string default_tier = "auto";
            if (req_model.find("27b") != std::string::npos || req_model.find("high") != std::string::npos) {
                default_tier = "high";
            } else if (req_model.find("9b") != std::string::npos || req_model.find("eco") != std::string::npos) {
                default_tier = "eco";
            }
            std::string tier = j.get_string("tier", default_tier);

            std::string resp = coord_.handle_chat_completion(
                prompt, sys, mode, thinking, web_search, img64, tier, uncensored, chat_id, att_name);
            return {200, "application/json", resp};
        }
        if (method == "POST" && path == "/api/generate-image") {
            json::Value j = json::parse(body);
            std::string resp = coord_.handle_image_generation(
                j.get_string("prompt", ""),
                static_cast<int>(j.get_int("width", 1024)),
                static_cast<int>(j.get_int("height", 1024)),
                static_cast<int>(j.get_int("steps", 0)),
                j.get_string("tier", "auto"),
                j.get_bool("uncensored", cfg_.default_uncensored),
                static_cast<int64_t>(j.get_int("seed", -1)),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""));
            return {200, "application/json", resp};
        }
        if (method == "POST" && path == "/api/generate-video") {
            json::Value j = json::parse(body);
            std::string resp = coord_.handle_video_generation(
                j.get_string("prompt", ""),
                j.get_string("negative_prompt", ""),
                static_cast<int>(j.get_int("width", 832)),
                static_cast<int>(j.get_int("height", 480)),
                static_cast<int>(j.get_int("frames", 33)),
                j.get_string("tier", "auto"),
                j.get_bool("uncensored", cfg_.default_uncensored),
                static_cast<int64_t>(j.get_int("seed", -1)),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""));
            return {200, "application/json", resp};
        }
        if (method == "POST" && path == "/api/generate-music") {
            json::Value j = json::parse(body);
            std::string resp = coord_.handle_music_generation(
                j.get_string("tags", j.get_string("prompt", "")),
                j.get_string("lyrics", "[instrumental]"),
                static_cast<int>(j.get_int("seconds", 60)),
                j.get_string("tier", "auto"),
                j.get_bool("uncensored", cfg_.default_uncensored),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""));
            return {200, "application/json", resp};
        }

        return {404, "application/json", "{\"error\":\"Endpoint not found\"}"};
    } catch (const GenerationCancelled&) {
        return {200, "application/json", "{\"ok\":false,\"cancelled\":true,\"status\":\"stopped\"}"};
    } catch (const std::exception&) {
        return {500, "application/json", "{\"ok\":false,\"error\":\"Request failed\"}"};
    }
}

std::string LocalApiDispatcher::dispatch_envelope_json(std::string_view envelope_json) {
    json::Value env = json::parse(envelope_json);
    const std::string id     = env.get_string("id", "");
    const std::string method = env.get_string("method", "GET");
    const std::string path   = env.get_string("path", "/");
    const std::string body   = env.get_string("body", "");

    BridgeResponse res = dispatch(method, path, body);

    std::string out;
    out.reserve(res.body.size() + id.size() + 128);
    out += "{\"id\":\"";
    out += json::escape(id);
    out += "\",\"status\":";
    out += std::to_string(res.status);
    out += ",\"content_type\":\"";
    out += json::escape(res.content_type);
    out += "\",\"body\":\"";
    out += json::escape(res.body);
    out += "\"}";
    return out;
}

} // namespace lais
