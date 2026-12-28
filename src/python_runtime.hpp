// ==============================================================================
// LAIS (Local AI Studio) v3.9.3 - Portable Python Runtime, Per-Chat Venv & Cache
// SPDX-License-Identifier: MIT
// ==============================================================================
#pragma once

#include "common.hpp"

namespace lais {

struct PythonRuntimeStatus {
    bool available = false;
    bool is_portable = false;
    bool is_custom = false;
    std::string executable_path;
    std::string version;
    std::string python_dir;
    std::string venvs_dir;
    std::string workspaces_dir;
};

struct VenvInfo {
    std::string chat_id;
    std::string venv_path;
    std::string workspace_path;
    double size_mb = 0.0;
};

struct PythonExecResult {
    bool ok = false;
    int exit_code = -1;
    std::string stdout_text;
    std::string stderr_text;
    std::string venv_python;
    std::string workspace_dir;
    std::vector<std::string> created_files;
};

struct CacheUsageInfo {
    double tmp_mb = 0.0;
    double hf_mb = 0.0;
    double pip_mb = 0.0;
    double vram_chunks_mb = 0.0;
    double logs_mb = 0.0;
    double total_mb = 0.0;
};

PythonRuntimeStatus inspect_python_runtime(const Config& cfg);
bool ensure_portable_python(const Config& cfg, std::string& out_error);
std::string resolve_base_python(const Config& cfg, bool auto_install, std::string& out_error);

bool ensure_chat_venv(
    const Config& cfg,
    const std::string& chat_id,
    std::string& out_python_exe,
    std::string& out_workspace_dir,
    std::string& out_error);

bool stage_and_extract_attachment(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& filename,
    std::string_view raw_bytes,
    std::string& out_summary,
    std::string& out_error);

PythonExecResult execute_python_in_chat_venv(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& code,
    int timeout_sec = 120);

bool run_pip_command(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& pip_args,
    std::string& out_output);

bool open_python_console(
    const Config& cfg,
    const std::string& chat_id,
    std::string& out_error);

std::vector<VenvInfo> list_chat_venvs(const Config& cfg);
bool clean_chat_venvs(
    const Config& cfg,
    const std::string& target_chat_id,
    bool include_workspaces,
    double& out_freed_mb,
    int& out_removed_count);

CacheUsageInfo inspect_cache_usage(const Config& cfg);
bool clear_cache_data(const Config& cfg, double& out_freed_mb);

struct FfmpegRuntimeStatus {
    bool available = false;
    bool is_portable = false;
    bool is_custom = false;
    std::string executable_path;
    std::string version;
    std::string ffmpeg_dir;
};

FfmpegRuntimeStatus inspect_ffmpeg_runtime(const Config& cfg);
bool ensure_portable_ffmpeg(const Config& cfg, std::string& out_error);
std::string resolve_ffmpeg_executable(const Config& cfg, bool auto_install, std::string& out_error);

} // namespace lais
