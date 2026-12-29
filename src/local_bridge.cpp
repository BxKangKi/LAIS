// ==============================================================================
// LAIS (Local AI Studio) v3.8.0 - In-Process Local IPC API Dispatcher
// (Zero HTTP server, zero login overhead, built-in model manager & downloader)
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "local_bridge.hpp"
#include "python_runtime.hpp"
#include "webui.hpp"
#include <unordered_set>
#include <functional>

#ifdef _WIN32
#include <shellapi.h>
#endif

namespace lais {

static std::string extract_query_param(std::string_view raw_path, std::string_view key) {
    std::size_t qpos = raw_path.find('?');
    if (qpos == std::string_view::npos) return {};
    std::string_view qs = raw_path.substr(qpos + 1);
    while (!qs.empty()) {
        std::size_t amp = qs.find('&');
        std::string_view pair = (amp == std::string_view::npos) ? qs : qs.substr(0, amp);
        std::size_t eq = pair.find('=');
        if (eq != std::string_view::npos && pair.substr(0, eq) == key) {
            std::string_view val = pair.substr(eq + 1);
            std::string decoded;
            decoded.reserve(val.size());
            for (std::size_t i = 0; i < val.size(); ++i) {
                if (val[i] == '+') {
                    decoded.push_back(' ');
                } else if (val[i] == '%' && i + 2 < val.size()) {
                    auto hex = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                        return -1;
                    };
                    int hi = hex(val[i + 1]);
                    int lo = hex(val[i + 2]);
                    if (hi >= 0 && lo >= 0) {
                        decoded.push_back(static_cast<char>((hi << 4) | lo));
                        i += 2;
                        continue;
                    }
                    decoded.push_back(val[i]);
                } else {
                    decoded.push_back(val[i]);
                }
            }
            return decoded;
        }
        if (amp == std::string_view::npos) break;
        qs = qs.substr(amp + 1);
    }
    return {};
}

LocalApiDispatcher::LocalApiDispatcher(const Config& cfg, InferenceCoordinator& coord)
    : cfg_(cfg), coord_(coord) {
    purge_all_secret_sessions(cfg_);
}

std::string LocalApiDispatcher::current_media_out_dir() const {
    std::lock_guard<std::mutex> lk(cfg_mu_);
    return cfg_.media_out_dir;
}

fs::path LocalApiDispatcher::resolve_media_path(std::string_view rel_media_subpath) const {
    Config c;
    {
        std::lock_guard<std::mutex> lk(cfg_mu_);
        c = cfg_;
    }
    if (rel_media_subpath.rfind("secret/", 0) == 0) {
        std::string_view rest = rel_media_subpath.substr(7);
        std::size_t slash = rest.find('/');
        if (slash == std::string_view::npos || slash == 0 || slash + 1 >= rest.size()) return {};
        std::string sid = ChatStore::sanitize_id(rest.substr(0, slash));
        std::string fname = fs::path(std::string(rest.substr(slash + 1))).filename().string();
        if (sid.empty() || fname.empty() || fname == "." || fname == "..") return {};
        return secret_session_dir(c, sid) / fname;
    }
    std::string fname = fs::path(std::string(rel_media_subpath)).filename().string();
    if (fname.empty() || fname == "." || fname == "..") return {};
    return fs::path(c.media_out_dir) / fname;
}

LocalApiDispatcher::~LocalApiDispatcher() {
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        if (dl_cancel_state_) dl_cancel_state_->request_cancel();
    }
    if (dl_thread_.joinable()) {
        dl_thread_.join();
    }
    purge_all_secret_sessions(cfg_);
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

BridgeResponse LocalApiDispatcher::start_direct_hf_download(
    const std::string& url,
    const std::string& filename,
    const std::string& subdir,
    double approx_gb,
    const std::string& token) {

    std::string clean_url = trim_copy(url);
    std::string clean_fname = fs::path(trim_copy(filename)).filename().string();
    std::string clean_sub = trim_copy(subdir);
    if (clean_url.empty()) {
        return {400, "application/json", "{\"ok\":false,\"error\":\"Missing Hugging Face URL or repo/file\"}"};
    }
    if (clean_fname.empty()) {
        std::size_t slash = clean_url.find_last_of('/');
        if (slash != std::string::npos && slash + 1 < clean_url.size()) {
            clean_fname = clean_url.substr(slash + 1);
            std::size_t q = clean_fname.find('?');
            if (q != std::string::npos) clean_fname.resize(q);
        }
    }
    if (clean_fname.empty()) {
        return {400, "application/json", "{\"ok\":false,\"error\":\"Could not determine destination filename\"}"};
    }
    static const std::set<std::string> kAllowedSubdirs = {
        "llm", "diffusion", "text_encoders", "vae", "music", "lora", "custom"
    };
    if (!kAllowedSubdirs.count(clean_sub)) clean_sub = "llm";

    Config cfg_copy;
    {
        std::lock_guard<std::mutex> lk(cfg_mu_);
        cfg_copy = cfg_;
    }
    if (!token.empty()) {
        set_env_var("HF_TOKEN", token.c_str());
    }

    fs::path dest = fs::path(cfg_copy.models_dir) / clean_sub / clean_fname;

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
        dl_status_.selector = "hf:" + clean_fname;
        dl_status_.current_key = "hf:" + clean_sub + "/" + clean_fname;
        dl_status_.current_filename = clean_fname;
        dl_status_.current_dest = dest;
        dl_status_.current_approx_gb = approx_gb;
        dl_status_.total_files = 1;
        dl_status_.status = "downloading";
    }

    dl_thread_ = std::thread([this, cfg_copy = std::move(cfg_copy), clean_url, dest, clean_fname, approx_gb, cancel_state]() mutable {
        GenerationScope scope(cancel_state);
        bool ok = false;
        bool was_cancelled = false;
        std::string last_err;
        try {
            ok = download_hf_asset(clean_url, dest, "HF Direct (" + clean_fname + ")", approx_gb);
            if (!ok && cancel_state->cancelled.load()) was_cancelled = true;
            else if (!ok) last_err = "Failed to download " + clean_fname + " from Hugging Face.";
            else purge_dram_and_pagecache(cfg_copy.models_dir);
        } catch (const GenerationCancelled&) {
            was_cancelled = true;
        } catch (const std::exception& ex) {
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
        } else if (ok) {
            dl_status_.completed_files = 1;
            dl_status_.status = "completed";
            dl_status_.error.clear();
        } else {
            dl_status_.status = "error";
            dl_status_.error = last_err.empty() ? "Direct Hugging Face download failed" : last_err;
        }
    });

    return {200, "application/json", "{\"ok\":true,\"status\":\"downloading\",\"dest\":\"" + json::escape(dest.string()) + "\"}"};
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
        std::string bundle;
        const std::string lang_file = locale + ".lang";
        const std::vector<fs::path> lang_candidates = {
            fs::path(cfg_.lang_dir) / lang_file,
            fs::path(cfg_.app_dir).parent_path() / "lang" / lang_file,
            fs::path("lang") / lang_file,
            fs::path(cfg_.configs_dir) / lang_file
        };
        for (const auto& cand : lang_candidates) {
            std::error_code lec;
            if (!cand.empty() && fs::exists(cand, lec) && fs::is_regular_file(cand, lec)) {
                bundle = read_file_bytes(cand);
                if (!bundle.empty()) break;
            }
        }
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

    // Download Profiles API (Built-in combinations + user-created & shareable JSON profiles)
    if (method == "GET" && path == "/api/models/profiles") {
        Config c;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            cfg_.reload_if_changed();
            c = cfg_;
        }
        std::unordered_map<std::string, const ModelAsset*> by_key;
        for (const auto& m : c.models) by_key[m.key] = &m;

        auto expand_keys = [&](const std::vector<std::string>& seed_keys) -> std::vector<std::string> {
            std::vector<std::string> out;
            std::unordered_set<std::string> seen;
            std::function<void(const std::string&)> add_rec = [&](const std::string& k) {
                if (k.empty() || seen.count(k)) return;
                auto it = by_key.find(k);
                if (it == by_key.end()) return;
                seen.insert(k);
                out.push_back(k);
                for (const auto& dep : it->second->dependencies) add_rec(dep);
            };
            for (const auto& k : seed_keys) add_rec(k);
            return out;
        };

        auto match_catalog = [&](const std::string& safety_mode, const std::string& tier_want,
                                 const std::unordered_set<std::string>& cats) -> std::vector<std::string> {
            std::vector<std::string> seeds;
            for (const auto& m : c.models) {
                if (!cats.empty() && !cats.count(m.category)) continue;
                bool safety_ok = (safety_mode == "all") ||
                                 (m.safety == safety_mode) ||
                                 (m.safety == "universal");
                if (!safety_ok) continue;
                bool tier_ok = (tier_want == "all") ||
                               (std::find(m.tiers.begin(), m.tiers.end(), tier_want) != m.tiers.end());
                if (!tier_ok) continue;
                seeds.push_back(m.key);
            }
            return expand_keys(seeds);
        };

        struct ProfileItem {
            std::string id;
            std::string name;
            std::string description;
            bool builtin = true;
            std::vector<std::string> keys;
        };
        std::vector<ProfileItem> profiles;
        const std::unordered_set<std::string> all_cats{};
        const std::unordered_set<std::string> text_cats{"llm", "coder", "vision"};
        const std::unordered_set<std::string> media_cats{"image", "video", "music"};

        auto push_builtin = [&](std::string id, std::string name, std::string desc, std::vector<std::string> ks) {
            if (!ks.empty()) profiles.push_back(ProfileItem{std::move(id), std::move(name), std::move(desc), true, std::move(ks)});
        };

        push_builtin("standard_eco", "Standard Eco Essential",
                     "All standard (safe) models in Eco tier for lower VRAM usage.",
                     match_catalog("standard", "eco", all_cats));
        push_builtin("standard_high", "Standard High Essential",
                     "All standard (safe) models in High quality tier.",
                     match_catalog("standard", "high", all_cats));
        push_builtin("uncensored_eco", "Uncensored Eco Essential",
                     "All uncensored models in Eco tier for lower VRAM usage.",
                     match_catalog("uncensored", "eco", all_cats));
        push_builtin("uncensored_high", "Uncensored High Essential",
                     "All uncensored models in High quality tier.",
                     match_catalog("uncensored", "high", all_cats));
        push_builtin("chat_tasks_eco", "Chat & Tasks Eco",
                     "Standard LLM, Coder (Tasks), and Vision models in Eco tier.",
                     match_catalog("standard", "eco", text_cats));
        push_builtin("chat_tasks_high", "Chat & Tasks High",
                     "Standard LLM, Coder (Tasks), and Vision models in High tier.",
                     match_catalog("standard", "high", text_cats));
        push_builtin("media_standard_eco", "Media (Image/Video/Music) Eco",
                     "Standard Image, Video, and Music generation models in Eco tier.",
                     match_catalog("standard", "eco", media_cats));
        push_builtin("media_uncensored_high", "Media Uncensored High",
                     "Uncensored Image, Video, and Music generation models in High tier.",
                     match_catalog("uncensored", "high", media_cats));

        // Load user-saved profiles from LAIS/configs/download_profiles.json
        fs::path pf = fs::path(c.configs_dir) / "download_profiles.json";
        std::error_code ec;
        if (fs::exists(pf, ec)) {
            json::Value pj = json::parse(read_file_bytes(pf));
            if (const json::Value* arr = pj.get("profiles"); arr && arr->is_array()) {
                for (const auto& item : std::get<json::Array>(arr->v)) {
                    if (!item.is_object()) continue;
                    ProfileItem pi;
                    pi.id = trim_copy(item.get_string("id", ""));
                    pi.name = trim_copy(item.get_string("name", ""));
                    pi.description = trim_copy(item.get_string("description", ""));
                    pi.builtin = false;
                    if (const json::Value* karr = item.get("keys"); karr && karr->is_array()) {
                        for (const auto& kv : std::get<json::Array>(karr->v)) {
                            std::string ks = trim_copy(kv.as_string());
                            if (!ks.empty()) pi.keys.push_back(ks);
                        }
                    }
                    if (!pi.id.empty() && !pi.name.empty() && !pi.keys.empty()) {
                        profiles.push_back(std::move(pi));
                    }
                }
            }
        }

        std::ostringstream o;
        o << "{\"ok\":true,\"profiles\":[";
        for (std::size_t i = 0; i < profiles.size(); ++i) {
            if (i > 0) o << ",";
            const auto& pr = profiles[i];
            std::size_t installed_cnt = 0;
            double total_gb = 0.0;
            for (const auto& k : pr.keys) {
                auto it = by_key.find(k);
                if (it == by_key.end()) continue;
                total_gb += it->second->approx_gb;
                fs::path mp = fs::path(c.models_dir) / it->second->subdir / it->second->filename;
                std::error_code fec;
                if (fs::exists(mp, fec) && fs::file_size(mp, fec) > 1024 * 1024) {
                    ++installed_cnt;
                }
            }
            o << "{"
              << "\"id\":\"" << json::escape(pr.id) << "\","
              << "\"name\":\"" << json::escape(pr.name) << "\","
              << "\"description\":\"" << json::escape(pr.description) << "\","
              << "\"builtin\":" << (pr.builtin ? "true" : "false") << ","
              << "\"total_count\":" << pr.keys.size() << ","
              << "\"installed_count\":" << installed_cnt << ","
              << "\"approx_gb\":" << std::fixed << std::setprecision(2) << total_gb << ","
              << "\"keys\":[";
            for (std::size_t ki = 0; ki < pr.keys.size(); ++ki) {
                if (ki > 0) o << ",";
                o << "\"" << json::escape(pr.keys[ki]) << "\"";
            }
            o << "]}";
        }
        o << "]}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && (path == "/api/models/profiles" || path == "/api/models/profiles/import" || path == "/api/models/profiles/delete")) {
        Config c;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            c = cfg_;
        }
        json::Value j = json::parse(body);
        if (!j.is_object()) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid JSON\"}"};
        }
        fs::path pf = fs::path(c.configs_dir) / "download_profiles.json";
        struct UserProf { std::string id; std::string name; std::string description; std::vector<std::string> keys; };
        std::vector<UserProf> existing;
        std::error_code ec;
        if (fs::exists(pf, ec)) {
            json::Value pj = json::parse(read_file_bytes(pf));
            if (const json::Value* arr = pj.get("profiles"); arr && arr->is_array()) {
                for (const auto& item : std::get<json::Array>(arr->v)) {
                    if (!item.is_object()) continue;
                    UserProf up;
                    up.id = trim_copy(item.get_string("id", ""));
                    up.name = trim_copy(item.get_string("name", ""));
                    up.description = trim_copy(item.get_string("description", ""));
                    if (const json::Value* karr = item.get("keys"); karr && karr->is_array()) {
                        for (const auto& kv : std::get<json::Array>(karr->v)) {
                            std::string ks = trim_copy(kv.as_string());
                            if (!ks.empty()) up.keys.push_back(ks);
                        }
                    }
                    if (!up.id.empty() && !up.name.empty() && !up.keys.empty()) existing.push_back(std::move(up));
                }
            }
        }

        auto save_profiles = [&]() -> bool {
            std::ostringstream out;
            out << "{\n  \"lais_profiles_version\": 1,\n  \"profiles\": [\n";
            for (std::size_t i = 0; i < existing.size(); ++i) {
                if (i > 0) out << ",\n";
                const auto& up = existing[i];
                out << "    {\"id\":\"" << json::escape(up.id)
                    << "\",\"name\":\"" << json::escape(up.name)
                    << "\",\"description\":\"" << json::escape(up.description)
                    << "\",\"keys\":[";
                for (std::size_t ki = 0; ki < up.keys.size(); ++ki) {
                    if (ki > 0) out << ",";
                    out << "\"" << json::escape(up.keys[ki]) << "\"";
                }
                out << "]}";
            }
            out << "\n  ]\n}\n";
            return write_file_atomic(pf, out.str(), 0644);
        };

        auto upsert_one = [&](const json::Value& obj) -> bool {
            if (!obj.is_object()) return false;
            std::string name = trim_copy(obj.get_string("name", ""));
            std::string desc = trim_copy(obj.get_string("description", ""));
            std::string id = trim_copy(obj.get_string("id", ""));
            std::vector<std::string> keys;
            std::unordered_set<std::string> seen;
            if (const json::Value* karr = obj.get("keys"); karr && karr->is_array()) {
                for (const auto& kv : std::get<json::Array>(karr->v)) {
                    std::string ks = trim_copy(kv.as_string());
                    if (!ks.empty() && !seen.count(ks)) { seen.insert(ks); keys.push_back(ks); }
                }
            }
            if (name.empty() || keys.empty()) return false;
            if (id.empty() || id.rfind("user_", 0) != 0) {
                static std::atomic<int> pseq{1};
                id = "user_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(pseq.fetch_add(1));
            }
            bool updated = false;
            for (auto& up : existing) {
                if (up.id == id) { up.name = name; up.description = desc; up.keys = keys; updated = true; break; }
            }
            if (!updated) existing.push_back(UserProf{id, name, desc, keys});
            return true;
        };

        if (path == "/api/models/profiles/delete") {
            std::string del_id = trim_copy(j.get_string("id", ""));
            auto old_sz = existing.size();
            existing.erase(std::remove_if(existing.begin(), existing.end(),
                [&](const UserProf& u) { return u.id == del_id; }), existing.end());
            if (existing.size() == old_sz) {
                return {404, "application/json", "{\"ok\":false,\"error\":\"Profile not found or built-in\"}"};
            }
            save_profiles();
            return {200, "application/json", "{\"ok\":true}"};
        }
        if (path == "/api/models/profiles/import") {
            int imported = 0;
            if (const json::Value* arr = j.get("profiles"); arr && arr->is_array()) {
                for (const auto& item : std::get<json::Array>(arr->v)) {
                    if (upsert_one(item)) ++imported;
                }
            } else if (upsert_one(j)) {
                imported = 1;
            }
            if (imported == 0) {
                return {400, "application/json", "{\"ok\":false,\"error\":\"No valid profile (name + keys) found in JSON\"}"};
            }
            save_profiles();
            return {200, "application/json", "{\"ok\":true,\"imported\":" + std::to_string(imported) + "}"};
        }
        if (!upsert_one(j)) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Profile name and at least one model are required\"}"};
        }
        save_profiles();
        return {200, "application/json", "{\"ok\":true}"};
    }

    if (method == "GET" && path == "/api/models/assignments") {
        Config c;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            cfg_.reload_if_changed();
            c = cfg_;
        }
        std::unordered_set<std::string> catalog_rel_set;
        for (const auto& m : c.models) {
            std::string rel = m.subdir.empty() ? m.filename : (m.subdir + "/" + m.filename);
            catalog_rel_set.insert(rel);
        }
        struct FoundModel {
            std::string rel_path;
            std::string filename;
            std::string subdir;
            double size_gb = 0.0;
            bool is_catalog = false;
        };
        std::vector<FoundModel> found;
        std::error_code ec;
        if (fs::exists(c.models_dir, ec)) {
            for (auto it = fs::recursive_directory_iterator(c.models_dir, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec || !it->is_regular_file(ec)) continue;
                std::string ext = to_lower_ascii(it->path().extension().string());
                if (ext != ".gguf" && ext != ".safetensors" && ext != ".bin" && ext != ".ckpt" && ext != ".pt") continue;
                std::string fn = it->path().filename().string();
                if (fn.ends_with(".part") || fn.starts_with("mmproj")) continue;
                fs::path rel_p = fs::relative(it->path(), c.models_dir, ec);
                if (ec) continue;
                std::string rel_str = rel_p.generic_string();
                std::string sub = rel_p.has_parent_path() ? rel_p.parent_path().generic_string() : "";
                auto sz = fs::file_size(it->path(), ec);
                FoundModel fm;
                fm.rel_path = rel_str;
                fm.filename = fn;
                fm.subdir = sub;
                fm.size_gb = ec ? 0.0 : (static_cast<double>(sz) / (1024.0 * 1024.0 * 1024.0));
                fm.is_catalog = catalog_rel_set.count(rel_str) > 0;
                found.push_back(std::move(fm));
            }
        }
        std::sort(found.begin(), found.end(), [](const FoundModel& a, const FoundModel& b) {
            if (a.is_catalog != b.is_catalog) return !a.is_catalog; // HF / custom models first
            if (a.subdir != b.subdir) return a.subdir < b.subdir;
            return a.filename < b.filename;
        });

        auto catalog_default_for = [&](const std::string& profile_key, const std::string& comp) -> std::string {
            const auto& prof = c.generation_profile(profile_key);
            if (const auto* rmap = prof.get("roles"); rmap && rmap->is_object()) {
                std::string rkey = rmap->get_string(comp, "");
                std::string fn = c.role_filename(rkey);
                if (!fn.empty()) return fn;
            }
            return prof.get_string("label", "Auto Catalog");
        };

        struct RoleDef { std::string key; std::string profile; std::string comp; };
        const std::vector<RoleDef> role_defs = {
            {"chat",            "text_standard_high",    "model"},
            {"chat_uncensored", "text_uncensored_high",  "model"},
            {"coder",           "coder_standard_high",   "model"},
            {"vision",          "vision_standard_high",  "model"},
            {"image",           "image_standard_high",   "diffusion_model"},
            {"image_uncensored","image_uncensored_high", "diffusion_model"},
            {"video",           "video_standard_high",   "diffusion_model"},
            {"music",           "music_standard_high",   "diffusion_model"}
        };

        std::ostringstream o;
        o << "{\"ok\":true,\"roles\":[";
        for (std::size_t i = 0; i < role_defs.size(); ++i) {
            if (i > 0) o << ",";
            const auto& rd = role_defs[i];
            std::string assigned;
            if (auto it = c.model_assignments.find(rd.key); it != c.model_assignments.end()) {
                assigned = it->second;
            }
            o << "{"
              << "\"key\":\"" << json::escape(rd.key) << "\","
              << "\"assigned\":\"" << json::escape(assigned) << "\","
              << "\"default_label\":\"" << json::escape(catalog_default_for(rd.profile, rd.comp)) << "\""
              << "}";
        }
        o << "],\"available_models\":[";
        for (std::size_t i = 0; i < found.size(); ++i) {
            if (i > 0) o << ",";
            const auto& fm = found[i];
            o << "{"
              << "\"rel_path\":\"" << json::escape(fm.rel_path) << "\","
              << "\"filename\":\"" << json::escape(fm.filename) << "\","
              << "\"subdir\":\"" << json::escape(fm.subdir) << "\","
              << "\"size_gb\":" << std::fixed << std::setprecision(2) << fm.size_gb << ","
              << "\"source\":\"" << (fm.is_catalog ? "catalog" : "huggingface") << "\""
              << "}";
        }
        o << "]}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/models/assignments") {
        json::Value j = json::parse(body);
        if (!j.is_object()) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid JSON\"}"};
        }
        Config updated;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            if (j.get_bool("reset", false)) {
                cfg_.model_assignments.clear();
            } else if (const json::Value* ma = j.get("assignments"); ma && ma->is_object()) {
                cfg_.model_assignments.clear();
                for (const auto& [k, v] : std::get<json::Object>(ma->v)) {
                    std::string val = trim_copy(v.as_string());
                    if (!val.empty() && val != "auto" && val.find("..") == std::string::npos) {
                        cfg_.model_assignments[k] = val;
                    }
                }
            }
            cfg_.save_config_file();
            updated = cfg_;
        }
        coord_.update_config(updated);
        return {200, "application/json", "{\"ok\":true}"};
    }

    // Settings API (Custom paths, Python executable, VRAM chunked offload, HF Token)
    if (method == "GET" && path == "/api/settings") {
        Config c;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            c = cfg_;
        }
        std::string py_err, ff_err;
        std::string resolved_py = resolve_base_python(c, false, py_err);
        std::string resolved_ff = resolve_ffmpeg_executable(c, false, ff_err);
        std::ostringstream o;
        o << "{"
          << "\"ok\":true,"
          << "\"lais_dir\":\"" << json::escape(c.lais_dir) << "\","
          << "\"models_dir\":\"" << json::escape(c.models_dir) << "\","
          << "\"chats_dir\":\"" << json::escape(c.chats_dir) << "\","
          << "\"media_out_dir\":\"" << json::escape(c.media_out_dir) << "\","
          << "\"cache_dir\":\"" << json::escape(c.cache_dir) << "\","
          << "\"python_dir\":\"" << json::escape(c.python_dir) << "\","
          << "\"venvs_dir\":\"" << json::escape(c.venvs_dir) << "\","
          << "\"workspaces_dir\":\"" << json::escape(c.workspaces_dir) << "\","
          << "\"memory_dir\":\"" << json::escape(c.memory_dir) << "\","
          << "\"python_executable\":\"" << json::escape(c.python_executable) << "\","
          << "\"resolved_python_executable\":\"" << json::escape(resolved_py) << "\","
          << "\"ffmpeg_executable\":\"" << json::escape(c.ffmpeg_executable) << "\","
          << "\"resolved_ffmpeg_executable\":\"" << json::escape(resolved_ff) << "\","
          << "\"custom_models_dir\":\"" << json::escape(c.custom_models_dir) << "\","
          << "\"custom_chats_dir\":\"" << json::escape(c.custom_chats_dir) << "\","
          << "\"custom_media_out_dir\":\"" << json::escape(c.custom_media_out_dir) << "\","
          << "\"custom_cache_dir\":\"" << json::escape(c.custom_cache_dir) << "\","
          << "\"custom_venvs_dir\":\"" << json::escape(c.custom_venvs_dir) << "\","
          << "\"custom_workspaces_dir\":\"" << json::escape(c.custom_workspaces_dir) << "\","
          << "\"custom_memory_dir\":\"" << json::escape(c.custom_memory_dir) << "\","
          << "\"vram_chunk_offload\":" << (c.vram_chunk_offload ? "true" : "false") << ","
          << "\"experimental_parallel_exec\":" << (c.experimental_parallel_exec ? "true" : "false") << ","
          << "\"default_uncensored\":" << (c.default_uncensored ? "true" : "false") << ","
          << "\"hf_token_set\":" << (!c.hf_token.empty() ? "true" : "false")
          << "}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/settings") {
        json::Value j = json::parse(body);
        if (!j.is_object()) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid settings JSON\"}"};
        }
        Config updated;
        {
            std::lock_guard<std::mutex> lk(cfg_mu_);
            if (j.get("python_executable"))     cfg_.python_executable     = trim_copy(j.get_string("python_executable", ""));
            if (j.get("ffmpeg_executable"))     cfg_.ffmpeg_executable     = trim_copy(j.get_string("ffmpeg_executable", ""));
            if (j.get("custom_models_dir"))     cfg_.custom_models_dir     = trim_copy(j.get_string("custom_models_dir", ""));
            if (j.get("custom_chats_dir"))      cfg_.custom_chats_dir      = trim_copy(j.get_string("custom_chats_dir", ""));
            if (j.get("custom_media_out_dir"))  cfg_.custom_media_out_dir  = trim_copy(j.get_string("custom_media_out_dir", ""));
            if (j.get("custom_cache_dir"))      cfg_.custom_cache_dir      = trim_copy(j.get_string("custom_cache_dir", ""));
            if (j.get("custom_venvs_dir"))      cfg_.custom_venvs_dir      = trim_copy(j.get_string("custom_venvs_dir", ""));
            if (j.get("custom_workspaces_dir")) cfg_.custom_workspaces_dir = trim_copy(j.get_string("custom_workspaces_dir", ""));
            if (j.get("custom_memory_dir"))     cfg_.custom_memory_dir     = trim_copy(j.get_string("custom_memory_dir", ""));
            if (j.get("vram_chunk_offload"))    cfg_.vram_chunk_offload    = j.get_bool("vram_chunk_offload", cfg_.vram_chunk_offload);
            if (j.get("experimental_parallel_exec")) cfg_.experimental_parallel_exec = j.get_bool("experimental_parallel_exec", cfg_.experimental_parallel_exec);
            if (j.get("default_uncensored"))    cfg_.default_uncensored    = j.get_bool("default_uncensored", cfg_.default_uncensored);
            if (const json::Value* tk = j.get("hf_token"); tk && tk->is_string()) {
                std::string tval = trim_copy(tk->as_string());
                if (tval != "__KEEP__") cfg_.hf_token = tval;
            }
            cfg_.apply_custom_paths();
            cfg_.ensure_directories();
            cfg_.save_config_file();
            updated = cfg_;
        }
        coord_.update_config(updated);
        return {200, "application/json", "{\"ok\":true}"};
    }

    // Persistent User Memory & Fine-Tuning Dataset API (LAIS/memory - base weights untouched)
    if (method == "GET" && path == "/api/memory/status") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        return {200, "application/json", MemoryStore::status_json(c)};
    }
    if (method == "POST" && path == "/api/memory/add") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        bool ok = MemoryStore::add_manual_memory(c, j.get_string("text", ""), j.get_string("category", "user"));
        return {200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Empty memory text\"}"};
    }
    if (method == "POST" && path == "/api/memory/delete") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        bool ok = MemoryStore::delete_memory(c, j.get_string("id", ""));
        return {200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}"};
    }
    if (method == "POST" && path == "/api/memory/clear") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        bool clear_prof = j.get_bool("clear_profile", true);
        bool clear_ds   = j.get_bool("clear_finetune_dataset", false);
        MemoryStore::clear_memory(c, clear_prof, clear_ds);
        return {200, "application/json", "{\"ok\":true}"};
    }
    if (method == "POST" && path == "/api/memory/web-refresh") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        std::string topic = trim_copy(j.get_string("topic", ""));
        if (topic.empty()) {
            return {200, "application/json", "{\"ok\":false,\"error\":\"Empty web refresh topic\"}"};
        }
        std::string rag = fetch_duckduckgo_rag(c, topic, 4);
        if (rag.empty()) {
            return {200, "application/json", "{\"ok\":false,\"error\":\"Web search returned no results for this topic.\"}"};
        }
        bool ok = MemoryStore::ingest_web_search_knowledge(c, topic, rag, {});
        if (!ok) {
            return {200, "application/json", "{\"ok\":false,\"error\":\"Failed to update weighted memory from web results.\"}"};
        }
        return {200, "application/json", MemoryStore::status_json(c)};
    }
    if (method == "POST" && path == "/api/memory/open-folder") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        std::error_code ec;
        fs::create_directories(c.memory_dir, ec);
#ifdef _WIN32
        std::wstring wpath = fs::path(c.memory_dir).wstring();
        ::ShellExecuteW(nullptr, L"open", wpath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
        run_cmd("xdg-open " + shell_quote(c.memory_dir) + " >/dev/null 2>&1 &", true);
#endif
        return {200, "application/json", "{\"ok\":true}"};
    }
    if (method == "POST" && path == "/api/secret/purge") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        std::string sid = j.get_string("session_id", "");
        if (sid.empty()) {
            purge_all_secret_sessions(c);
        } else {
            purge_secret_session(c, sid);
        }
        return {200, "application/json", "{\"ok\":true}"};
    }

    // Python Runtime, Venv & Console Management API
    if (method == "GET" && path == "/api/python/status") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        PythonRuntimeStatus st = inspect_python_runtime(c);
        auto venvs = list_chat_venvs(c);
        double total_venv_mb = 0.0;
        for (const auto& v : venvs) total_venv_mb += v.size_mb;

        std::ostringstream o;
        o << std::fixed << std::setprecision(2);
        o << "{"
          << "\"ok\":true,"
          << "\"available\":" << (st.available ? "true" : "false") << ","
          << "\"is_portable\":" << (st.is_portable ? "true" : "false") << ","
          << "\"is_custom\":" << (st.is_custom ? "true" : "false") << ","
          << "\"executable_path\":\"" << json::escape(st.executable_path) << "\","
          << "\"version\":\"" << json::escape(st.version) << "\","
          << "\"python_dir\":\"" << json::escape(st.python_dir) << "\","
          << "\"venvs_dir\":\"" << json::escape(st.venvs_dir) << "\","
          << "\"workspaces_dir\":\"" << json::escape(st.workspaces_dir) << "\","
          << "\"venv_count\":" << venvs.size() << ","
          << "\"total_venv_mb\":" << total_venv_mb << ","
          << "\"venvs\":[";
        for (std::size_t i = 0; i < venvs.size(); ++i) {
            if (i) o << ",";
            o << "{\"chat_id\":\"" << json::escape(venvs[i].chat_id) << "\","
              << "\"size_mb\":" << venvs[i].size_mb << "}";
        }
        o << "]}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/python/install-portable") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        std::string err;
        bool ok = ensure_portable_python(c, err);
        if (!ok) {
            return {500, "application/json", "{\"ok\":false,\"error\":\"" + json::escape(err) + "\"}"};
        }
        return {200, "application/json", "{\"ok\":true}"};
    }
    if (method == "POST" && path == "/api/python/open-console") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        std::string cid = j.get_string("chat_id", "");
        std::string err;
        bool ok = open_python_console(c, cid, err);
        if (!ok) {
            return {500, "application/json", "{\"ok\":false,\"error\":\"" + json::escape(err) + "\"}"};
        }
        return {200, "application/json", "{\"ok\":true}"};
    }
    if (method == "POST" && path == "/api/python/pip") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        std::string cid  = j.get_string("chat_id", "");
        std::string args = j.get_string("args", "");
        std::string out;
        bool ok = run_pip_command(c, cid, args, out);
        return {200, "application/json",
                std::string("{\"ok\":") + (ok ? "true" : "false") +
                ",\"output\":\"" + json::escape(out) + "\"}"};
    }
    if (method == "POST" && path == "/api/python/clean-venvs") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        json::Value j = json::parse(body);
        std::string cid = j.get_string("chat_id", "");
        bool inc_ws = j.get_bool("include_workspaces", true);
        double freed_mb = 0.0;
        int removed = 0;
        clean_chat_venvs(c, cid, inc_ws, freed_mb, removed);
        std::ostringstream o;
        o << std::fixed << std::setprecision(2)
          << "{\"ok\":true,\"removed_count\":" << removed << ",\"freed_mb\":" << freed_mb << "}";
        return {200, "application/json", o.str()};
    }

    // FFmpeg Portable Runtime Management API
    if (method == "GET" && path == "/api/ffmpeg/status") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        FfmpegRuntimeStatus st = inspect_ffmpeg_runtime(c);
        std::ostringstream o;
        o << "{"
          << "\"ok\":true,"
          << "\"available\":" << (st.available ? "true" : "false") << ","
          << "\"is_portable\":" << (st.is_portable ? "true" : "false") << ","
          << "\"is_custom\":" << (st.is_custom ? "true" : "false") << ","
          << "\"executable_path\":\"" << json::escape(st.executable_path) << "\","
          << "\"version\":\"" << json::escape(st.version) << "\","
          << "\"ffmpeg_dir\":\"" << json::escape(st.ffmpeg_dir) << "\""
          << "}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/ffmpeg/install-portable") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        std::string err;
        bool ok = ensure_portable_ffmpeg(c, err);
        if (!ok) {
            return {500, "application/json", "{\"ok\":false,\"error\":\"" + json::escape(err) + "\"}"};
        }
        return {200, "application/json", "{\"ok\":true}"};
    }

    // Cache Management API
    if (method == "GET" && path == "/api/cache/status") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        CacheUsageInfo ci = inspect_cache_usage(c);
        std::ostringstream o;
        o << std::fixed << std::setprecision(2)
          << "{\"ok\":true,"
          << "\"tmp_mb\":" << ci.tmp_mb << ","
          << "\"hf_mb\":" << ci.hf_mb << ","
          << "\"pip_mb\":" << ci.pip_mb << ","
          << "\"vram_chunks_mb\":" << ci.vram_chunks_mb << ","
          << "\"logs_mb\":" << ci.logs_mb << ","
          << "\"total_mb\":" << ci.total_mb << "}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/cache/clear") {
        Config c;
        { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
        double freed_mb = 0.0;
        clear_cache_data(c, freed_mb);
        std::ostringstream o;
        o << std::fixed << std::setprecision(2)
          << "{\"ok\":true,\"freed_mb\":" << freed_mb << "}";
        return {200, "application/json", o.str()};
    }

    // Hugging Face Hub Direct Search, File Browser & Download API
    if (method == "GET" && path == "/api/hf/search") {
        std::string q = trim_copy(extract_query_param(raw_path, "q"));
        if (q.empty()) {
            return {200, "application/json", "{\"ok\":true,\"results\":[]}"};
        }
        std::string api_url = "https://huggingface.co/api/models?search=" + url_encode(q) +
                              "&limit=20&sort=downloads&direction=-1";
        std::string cmd = "curl --fail --silent --location --max-time 12 " + shell_quote(api_url) + null_stderr_redirect();
        std::string raw = capture_cmd(cmd);
        json::Value arr = json::parse(raw);
        if (!arr.is_array()) {
            return {502, "application/json", "{\"ok\":false,\"error\":\"Failed to reach Hugging Face API\"}"};
        }
        std::ostringstream o;
        o << "{\"ok\":true,\"results\":[";
        bool first = true;
        for (const auto& item : std::get<json::Array>(arr.v)) {
            if (!item.is_object()) continue;
            std::string repo_id = item.get_string("id", item.get_string("modelId", ""));
            if (repo_id.empty()) continue;
            if (!first) o << ",";
            first = false;
            o << "{"
              << "\"id\":\"" << json::escape(repo_id) << "\","
              << "\"downloads\":" << item.get_int("downloads", 0) << ","
              << "\"likes\":" << item.get_int("likes", 0) << ","
              << "\"pipeline_tag\":\"" << json::escape(item.get_string("pipeline_tag", "")) << "\","
              << "\"gated\":" << (item.get_bool("gated", false) ? "true" : "false")
              << "}";
        }
        o << "]}";
        return {200, "application/json", o.str()};
    }
    if (method == "GET" && path == "/api/hf/files") {
        std::string repo = trim_copy(extract_query_param(raw_path, "repo"));
        if (repo.empty() || repo.find("..") != std::string::npos) {
            return {400, "application/json", "{\"ok\":false,\"error\":\"Invalid Hugging Face repo\"}"};
        }
        std::string api_url = "https://huggingface.co/api/models/" + repo + "/tree/main?recursive=1";
        std::string cmd = "curl --fail --silent --location --max-time 15 " + shell_quote(api_url) + null_stderr_redirect();
        std::string raw = capture_cmd(cmd);
        json::Value arr = json::parse(raw);
        if (!arr.is_array()) {
            return {502, "application/json", "{\"ok\":false,\"error\":\"Could not list repository files on Hugging Face\"}"};
        }
        std::ostringstream o;
        o << std::fixed << std::setprecision(2);
        o << "{\"ok\":true,\"repo\":\"" << json::escape(repo) << "\",\"files\":[";
        bool first = true;
        for (const auto& item : std::get<json::Array>(arr.v)) {
            if (!item.is_object()) continue;
            if (item.get_string("type", "") != "file") continue;
            std::string fpath = item.get_string("path", "");
            std::string low = to_lower_ascii(fpath);
            if (!(low.ends_with(".gguf") || low.ends_with(".safetensors") ||
                  low.ends_with(".bin") || low.ends_with(".onnx") || low.ends_with(".ckpt"))) {
                continue;
            }
            double size_bytes = 0.0;
            if (const json::Value* sz = item.get("size"); sz && sz->is_number()) {
                size_bytes = sz->as_double(0.0);
            }
            if (const json::Value* lfs = item.get("lfs"); lfs && lfs->is_object()) {
                if (const json::Value* lsz = lfs->get("size"); lsz && lsz->is_number()) {
                    size_bytes = std::max(size_bytes, lsz->as_double(0.0));
                }
            }
            double gb = size_bytes / (1024.0 * 1024.0 * 1024.0);
            std::string dl_url = "https://huggingface.co/" + repo + "/resolve/main/" + fpath + "?download=true";
            if (!first) o << ",";
            first = false;
            o << "{"
              << "\"path\":\"" << json::escape(fpath) << "\","
              << "\"filename\":\"" << json::escape(fs::path(fpath).filename().string()) << "\","
              << "\"size_gb\":" << gb << ","
              << "\"url\":\"" << json::escape(dl_url) << "\""
              << "}";
        }
        o << "]}";
        return {200, "application/json", o.str()};
    }
    if (method == "POST" && path == "/api/hf/download") {
        json::Value j = json::parse(body);
        std::string url      = trim_copy(j.get_string("url", ""));
        std::string repo     = trim_copy(j.get_string("repo", ""));
        std::string filepath = trim_copy(j.get_string("file", ""));
        std::string subdir   = trim_copy(j.get_string("subdir", "llm"));
        std::string token    = trim_copy(j.get_string("hf_token", ""));
        double approx_gb     = 0.0;
        if (const json::Value* g = j.get("approx_gb"); g && g->is_number()) approx_gb = g->as_double(0.0);
        if (url.empty() && !repo.empty() && !filepath.empty()) {
            url = "https://huggingface.co/" + repo + "/resolve/main/" + filepath + "?download=true";
        }
        std::string fname = filepath.empty() ? "" : fs::path(filepath).filename().string();
        return start_direct_hf_download(url, fname, subdir, approx_gb, token);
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
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            return {200, "application/json", ChatStore::list_sessions_json(c)};
        }
        if (method == "POST" && path == "/api/chats/create") {
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            json::Value j = json::parse(body);
            return {200, "application/json",
                    ChatStore::create_session_json(c, j.get_string("title", ""))};
        }
        if (method == "POST" && path == "/api/chats/rename") {
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            json::Value j = json::parse(body);
            return {200, "application/json",
                    ChatStore::rename_session_json(c, j.get_string("chat_id", j.get_string("id", "")), j.get_string("title", ""))};
        }
        if (method == "POST" && path == "/api/chats/branch") {
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            json::Value j = json::parse(body);
            return {200, "application/json",
                    ChatStore::branch_session_json(
                        c,
                        j.get_string("source_chat_id", j.get_string("chat_id", "")),
                        static_cast<int>(j.get_int("message_index", -1)),
                        j.get_string("title", ""))};
        }
        if (method == "GET" && path.rfind("/api/chats/", 0) == 0) {
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            return {200, "application/json", ChatStore::load_session_json(c, path.substr(11))};
        }
        if (method == "DELETE" && path.rfind("/api/chats/", 0) == 0) {
            Config c;
            { std::lock_guard<std::mutex> lk(cfg_mu_); c = cfg_; }
            bool ok = ChatStore::delete_session(c, path.substr(11));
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
            std::string att_name = j.get_string("attached_name", j.get_string("file_name", ""));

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

            std::string mode = j.get_string("task_mode", j.get_string("task", "chat"));
            std::string req_model = to_lower_ascii(j.get_string("model", ""));
            if (req_model.find("coder") != std::string::npos) mode = "coder";

            bool thinking = j.get_bool("thinking", false) ||
                            j.get_bool("think", false) ||
                            j.get_bool("reasoning", false) ||
                            (req_model.find("thinking") != std::string::npos);
            bool web_search   = j.get_bool("web_search", false);
            bool default_unc = false;
            { std::lock_guard<std::mutex> lk(cfg_mu_); default_unc = cfg_.default_uncensored; }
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

            bool python_exec = j.get_bool("python_exec", mode == "coder");
            std::string file64 = j.get_string("file_base64", "");
            std::string file_text = j.get_string("file_text", "");
            if (file64.empty() && !file_text.empty()) {
                file64 = base64_encode_bytes(file_text);
                if (!att_name.empty()) {
                    prompt = "[Attached file: " + att_name + "]\n```\n" +
                             (file_text.size() > 16000 ? file_text.substr(0, 16000) + "\n...(truncated)" : file_text) +
                             "\n```\n\n" + prompt;
                }
            }
            bool secret_mode = j.get_bool("secret_mode", false);
            std::string secret_sid = j.get_string("secret_session_id", "");
            std::vector<ChatTurn> ephemeral_history;
            if (secret_mode) {
                if (const json::Value* harr = j.get("history"); harr && harr->is_array()) {
                    const auto& hvec = std::get<json::Array>(harr->v);
                    ephemeral_history.reserve(std::min<std::size_t>(hvec.size(), 12));
                    std::size_t start = hvec.size() > 12 ? hvec.size() - 12 : 0;
                    for (std::size_t hi = start; hi < hvec.size(); ++hi) {
                        if (!hvec[hi].is_object()) continue;
                        std::string hr = hvec[hi].get_string("role", "user");
                        std::string hc = hvec[hi].get_string("content", "");
                        if (!hc.empty()) ephemeral_history.push_back(ChatTurn{hr, hc});
                    }
                }
            }
            std::string resp = coord_.handle_chat_completion(
                prompt, sys, mode, thinking, web_search, img64, tier, uncensored, chat_id, att_name, python_exec, file64,
                secret_mode, secret_sid, ephemeral_history);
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
                j.get_bool("uncensored", [&]{ std::lock_guard<std::mutex> lk(cfg_mu_); return cfg_.default_uncensored; }()),
                static_cast<int64_t>(j.get_int("seed", -1)),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""),
                j.get_bool("secret_mode", false),
                j.get_string("secret_session_id", ""));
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
                j.get_bool("uncensored", [&]{ std::lock_guard<std::mutex> lk(cfg_mu_); return cfg_.default_uncensored; }()),
                static_cast<int64_t>(j.get_int("seed", -1)),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""),
                static_cast<int>(j.get_int("duration_sec", 0)),
                j.get_bool("secret_mode", false),
                j.get_string("secret_session_id", ""));
            return {200, "application/json", resp};
        }
        if (method == "POST" && path == "/api/generate-music") {
            json::Value j = json::parse(body);
            std::string resp = coord_.handle_music_generation(
                j.get_string("tags", j.get_string("prompt", "")),
                j.get_string("lyrics", "[instrumental]"),
                static_cast<int>(j.get_int("seconds", 60)),
                j.get_string("tier", "auto"),
                j.get_bool("uncensored", [&]{ std::lock_guard<std::mutex> lk(cfg_mu_); return cfg_.default_uncensored; }()),
                j.get_string("chat_id", ""),
                j.get_string("attached_name", ""),
                j.get_bool("secret_mode", false),
                j.get_string("secret_session_id", ""));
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
