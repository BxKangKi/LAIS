// ==============================================================================
// LAIS (Local AI Studio) v3.9.4 - In-Process Local IPC API Dispatcher
// (Zero HTTP server, built-in model/HF manager, Python venvs, Settings & Cache)
// SPDX-License-Identifier: MIT
// ==============================================================================
#pragma once

#include "common.hpp"
#include <condition_variable>
#include <queue>

namespace lais {

struct BridgeResponse {
    int status = 200;
    std::string content_type = "application/json";
    std::string body;
};

class LocalApiDispatcher {
public:
    LocalApiDispatcher(const Config& cfg, InferenceCoordinator& coord);
    ~LocalApiDispatcher();

    BridgeResponse dispatch(std::string_view method, std::string_view raw_path, std::string_view body);
    std::string dispatch_envelope_json(std::string_view envelope_json);
    std::string current_media_out_dir() const;
    fs::path resolve_media_path(std::string_view rel_media_subpath) const;

    static std::string mime_for_filename(std::string_view fname);

private:
    mutable std::mutex cfg_mu_;
    Config cfg_;
    InferenceCoordinator& coord_;

    struct GenerationEntry {
        std::shared_ptr<GenerationState> state = std::make_shared<GenerationState>();
        std::chrono::steady_clock::time_point created = std::chrono::steady_clock::now();
        bool started = false;
    };
    std::mutex generations_mu_;
    std::map<std::string, GenerationEntry> generations_;

    struct DownloadStatus {
        bool running = false;
        std::string selector;
        std::string current_key;
        std::string current_filename;
        fs::path current_dest;
        double current_approx_gb = 0.0;
        int completed_files = 0;
        int total_files = 0;
        std::string status = "idle";
        std::string error;
    };
    std::mutex dl_mu_;
    DownloadStatus dl_status_;
    std::shared_ptr<GenerationState> dl_cancel_state_;
    std::thread dl_thread_;

    static bool valid_request_id(const std::string& id);
    void prune_generations_locked();
    std::string build_models_catalog_json();
    BridgeResponse start_model_download(const std::string& selector, const std::vector<std::string>& keys = {});
    BridgeResponse start_direct_hf_download(const std::string& url, const std::string& filename, const std::string& subdir, double approx_gb, const std::string& token);
    BridgeResponse cancel_model_download();
};

} // namespace lais
