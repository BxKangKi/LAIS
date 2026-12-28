// ==============================================================================
// LAIS (Local AI Studio) v3.9.3 - Portable Python Runtime, Per-Chat Venv & Cache
// All execution, venvs, extracted projects, and caches live inside LAIS folder.
// SPDX-License-Identifier: MIT
// ==============================================================================
#include "python_runtime.hpp"

#include <set>

#ifdef _WIN32
#include <shellapi.h>
#endif

namespace lais {

namespace {

std::string find_portable_python_exe(const Config& cfg) {
    std::error_code ec;
    fs::path root(cfg.python_dir);
#ifdef _WIN32
    const std::vector<fs::path> candidates = {
        root / "python" / "python.exe",
        root / "python.exe",
        root / "install" / "python.exe",
        root / "Scripts" / "python.exe"
    };
#else
    const std::vector<fs::path> candidates = {
        root / "python" / "bin" / "python3",
        root / "python" / "bin" / "python",
        root / "bin" / "python3",
        root / "bin" / "python",
        root / "install" / "bin" / "python3"
    };
#endif
    for (const auto& c : candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) {
            return c.lexically_normal().make_preferred().string();
        }
    }
    return {};
}

std::string find_system_python_exe() {
#ifdef _WIN32
    if (command_exists("python")) return "python";
    if (command_exists("python3")) return "python3";
    return {};
#else
    if (command_exists("python3")) return "python3";
    if (command_exists("python")) return "python";
    return {};
#endif
}

std::string query_python_version(const std::string& exe) {
    if (exe.empty()) return {};
    std::string out = capture_cmd(shell_quote(exe) + " --version 2>&1");
    std::size_t nl = out.find('\n');
    if (nl != std::string::npos) out.resize(nl);
    return trim_copy(out);
}

void ensure_pip_available(const std::string& exe) {
    if (exe.empty()) return;
    if (run_cmd(shell_quote(exe) + " -m pip --version" +
#ifdef _WIN32
                " >NUL 2>&1"
#else
                " >/dev/null 2>&1"
#endif
                , true) == 0) {
        return;
    }
    log_info("Bootstrapping pip via ensurepip for " + exe + " ...");
    (void)run_cmd(shell_quote(exe) + " -m ensurepip --upgrade" +
#ifdef _WIN32
                  " >NUL 2>&1"
#else
                  " >/dev/null 2>&1"
#endif
                  , true);
}

fs::path venv_python_path(const fs::path& venv_dir) {
#ifdef _WIN32
    return venv_dir / "Scripts" / "python.exe";
#else
    return venv_dir / "bin" / "python";
#endif
}

fs::path venv_bin_dir(const fs::path& venv_dir) {
#ifdef _WIN32
    return venv_dir / "Scripts";
#else
    return venv_dir / "bin";
#endif
}

std::string build_lais_python_env_prefix(const Config& cfg, const fs::path& workspace_dir) {
    fs::path pip_cache = fs::path(cfg.cache_dir) / "pip";
    fs::path tmp_dir   = fs::path(cfg.cache_dir) / "tmp";
    std::error_code ec;
    fs::create_directories(pip_cache, ec);
    fs::create_directories(tmp_dir, ec);
    fs::create_directories(workspace_dir, ec);

    std::ostringstream env;
#ifdef _WIN32
    env << "set \"PYTHONUTF8=1\" && "
        << "set \"PYTHONIOENCODING=utf-8\" && "
        << "set \"PIP_CACHE_DIR=" << pip_cache.string() << "\" && "
        << "set \"TMP=" << tmp_dir.string() << "\" && "
        << "set \"TEMP=" << tmp_dir.string() << "\" && "
        << "set \"LAIS_WORKSPACE=" << workspace_dir.string() << "\" && "
        << "cd /d " << shell_quote(workspace_dir.string()) << " && ";
#else
    env << "PYTHONUTF8=1 PYTHONIOENCODING=utf-8 "
        << "PIP_CACHE_DIR=" << shell_quote(pip_cache.string()) << " "
        << "TMPDIR=" << shell_quote(tmp_dir.string()) << " "
        << "LAIS_WORKSPACE=" << shell_quote(workspace_dir.string()) << " "
        << "cd " << shell_quote(workspace_dir.string()) << " && ";
#endif
    return env.str();
}

bool ends_with_ci(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    std::string tail = to_lower_ascii(s.substr(s.size() - suffix.size()));
    return tail == to_lower_ascii(suffix);
}

std::string build_workspace_tree_summary(const fs::path& root, std::size_t max_entries = 120) {
    std::error_code ec;
    if (!fs::exists(root, ec)) return "(empty workspace)";
    std::ostringstream oss;
    std::size_t count = 0;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) continue;
        fs::path rel = fs::relative(it->path(), root, ec);
        if (ec) continue;
        std::string rel_str = rel.generic_string();
        if (rel_str.rfind("_lais_run_", 0) == 0 || rel_str.find("/__pycache__") != std::string::npos ||
            rel_str.find("/.git/") != std::string::npos) {
            continue;
        }
        if (it->is_regular_file(ec)) {
            uint64_t sz = it->file_size(ec);
            oss << "  - " << rel_str << " (" << sz << " bytes)\n";
            ++count;
            if (count >= max_entries) {
                oss << "  ... (more files truncated)\n";
                break;
            }
        }
    }
    if (count == 0) return "(no files found)";
    return oss.str();
}

} // namespace

PythonRuntimeStatus inspect_python_runtime(const Config& cfg) {
    PythonRuntimeStatus st;
    st.python_dir     = cfg.python_dir;
    st.venvs_dir      = cfg.venvs_dir;
    st.workspaces_dir = cfg.workspaces_dir;

    std::error_code ec;
    if (!cfg.python_executable.empty() && fs::exists(cfg.python_executable, ec)) {
        st.executable_path = cfg.python_executable;
        st.is_custom       = true;
        st.available       = true;
        st.version         = query_python_version(st.executable_path);
        return st;
    }

    std::string portable = find_portable_python_exe(cfg);
    if (!portable.empty()) {
        st.executable_path = portable;
        st.is_portable     = true;
        st.available       = true;
        st.version         = query_python_version(st.executable_path);
        return st;
    }

    std::string sys_py = find_system_python_exe();
    if (!sys_py.empty()) {
        st.executable_path = sys_py;
        st.available       = true;
        st.version         = query_python_version(st.executable_path);
    }
    return st;
}

bool ensure_portable_python(const Config& cfg, std::string& out_error) {
    std::string existing = find_portable_python_exe(cfg);
    if (!existing.empty()) return true;

    std::error_code ec;
    fs::create_directories(cfg.python_dir, ec);
    fs::create_directories(fs::path(cfg.cache_dir) / "tmp", ec);

#ifdef _WIN32
    std::string url = cfg.python_portable_win_url;
    if (url.empty()) {
        url = "https://github.com/astral-sh/python-build-standalone/releases/download/20250317/"
              "cpython-3.12.9+20250317-x86_64-pc-windows-msvc-install_only.tar.gz";
    }
#else
    std::string url = cfg.python_portable_linux_url;
    if (url.empty()) {
        url = "https://github.com/astral-sh/python-build-standalone/releases/download/20250317/"
              "cpython-3.12.9+20250317-x86_64-unknown-linux-gnu-install_only.tar.gz";
    }
#endif

    fs::path archive = fs::path(cfg.cache_dir) / "tmp" / "python-portable.tar.gz";
    log_info("Downloading portable Python runtime into " + cfg.python_dir + " ...");
    if (!download_hf_asset(url, archive, "Portable Python 3.12 Runtime", 0.04)) {
        out_error = "Failed to download portable Python runtime from " + url;
        return false;
    }

    std::string extract_cmd = "tar -xzf " + shell_quote(archive.string()) +
                              " -C " + shell_quote(cfg.python_dir);
    int rc = run_cmd(extract_cmd, true);
    fs::remove(archive, ec);
    if (rc != 0) {
        out_error = "Failed to extract portable Python archive (tar exit " + std::to_string(rc) + ").";
        return false;
    }

    std::string installed = find_portable_python_exe(cfg);
    if (installed.empty()) {
        out_error = "Portable Python archive extracted, but python binary was not found in " + cfg.python_dir;
        return false;
    }
    ensure_pip_available(installed);
    log_ok("Portable Python runtime ready at " + installed);
    return true;
}

std::string resolve_base_python(const Config& cfg, bool auto_install, std::string& out_error) {
    std::error_code ec;
    if (!cfg.python_executable.empty()) {
        if (fs::exists(cfg.python_executable, ec)) {
            return cfg.python_executable;
        }
        if (command_exists(cfg.python_executable)) {
            return cfg.python_executable;
        }
        out_error = "Configured Python path does not exist: " + cfg.python_executable;
        return {};
    }

    std::string portable = find_portable_python_exe(cfg);
    if (!portable.empty()) return portable;

    if (auto_install) {
        std::string dl_err;
        if (ensure_portable_python(cfg, dl_err)) {
            portable = find_portable_python_exe(cfg);
            if (!portable.empty()) return portable;
        } else {
            log_warn("Portable Python auto-download skipped/failed: " + dl_err + " (trying system Python fallback)");
        }
    }

    std::string sys_py = find_system_python_exe();
    if (!sys_py.empty()) return sys_py;

    out_error = "No Python runtime available. Install Portable Python or set a custom Python path in Settings.";
    return {};
}

bool ensure_chat_venv(
    const Config& cfg,
    const std::string& chat_id,
    std::string& out_python_exe,
    std::string& out_workspace_dir,
    std::string& out_error) {

    std::string safe_id = ChatStore::sanitize_id(chat_id);
    if (safe_id.empty()) safe_id = "default";

    fs::path venv_dir = fs::path(cfg.venvs_dir) / safe_id;
    fs::path ws_dir   = fs::path(cfg.workspaces_dir) / safe_id;
    std::error_code ec;
    fs::create_directories(cfg.venvs_dir, ec);
    fs::create_directories(ws_dir, ec);
    out_workspace_dir = ws_dir.lexically_normal().make_preferred().string();

    fs::path vpy = venv_python_path(venv_dir).lexically_normal().make_preferred();
    if (fs::exists(vpy, ec) && fs::is_regular_file(vpy, ec)) {
        out_python_exe = vpy.string();
        return true;
    }

    std::string base_py = resolve_base_python(cfg, true, out_error);
    if (base_py.empty()) return false;

    log_info("Creating isolated Python virtual environment for chat " + safe_id + " in " + venv_dir.string() + " ...");
    std::string cmd = shell_quote(base_py) + " -m venv " + shell_quote(venv_dir.string()) + " 2>&1";
    std::string out = capture_cmd(cmd);
    if (!fs::exists(vpy, ec)) {
        // Fallback: retry without pip if ensurepip is missing on minimal Linux distros
        std::string cmd_nopip = shell_quote(base_py) + " -m venv --without-pip " + shell_quote(venv_dir.string()) + " 2>&1";
        out += "\n" + capture_cmd(cmd_nopip);
    }
    if (!fs::exists(vpy, ec)) {
        out_error = "Failed to create Python venv for " + safe_id + ": " + out;
        return false;
    }
    out_python_exe = vpy.lexically_normal().make_preferred().string();
    ensure_pip_available(out_python_exe);
    log_ok("Virtual environment ready: " + out_python_exe);
    return true;
}

bool stage_and_extract_attachment(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& filename,
    std::string_view raw_bytes,
    std::string& out_summary,
    std::string& out_error) {

    std::string safe_id = ChatStore::sanitize_id(chat_id);
    if (safe_id.empty()) safe_id = "default";

    fs::path ws_dir      = (fs::path(cfg.workspaces_dir) / safe_id).lexically_normal().make_preferred();
    fs::path uploads_dir = (ws_dir / "uploads").lexically_normal().make_preferred();
    fs::path project_dir = (ws_dir / "project").lexically_normal().make_preferred();
    std::error_code ec;
    fs::create_directories(uploads_dir, ec);
    fs::create_directories(project_dir, ec);

    std::string clean_name = fs::path(filename).filename().string();
    if (clean_name.empty()) clean_name = "upload.bin";
    fs::path saved_path = uploads_dir / clean_name;
    if (!write_file_atomic(saved_path, raw_bytes, 0644)) {
        out_error = "Failed to write uploaded file into LAIS workspace: " + saved_path.string();
        return false;
    }

    const bool is_zip = ends_with_ci(clean_name, ".zip");
    const bool is_tar = ends_with_ci(clean_name, ".tar") ||
                        ends_with_ci(clean_name, ".tar.gz") ||
                        ends_with_ci(clean_name, ".tgz") ||
                        ends_with_ci(clean_name, ".tar.bz2") ||
                        ends_with_ci(clean_name, ".tar.xz");

    if (is_zip || is_tar) {
        std::string py_exe, ws_out, py_err;
        if (ensure_chat_venv(cfg, safe_id, py_exe, ws_out, py_err)) {
            // Streaming safe extraction via Python with CP949/UTF-8 & path-traversal protection
            fs::path helper = (ws_dir / "_lais_extract.py").lexically_normal().make_preferred();
            std::string script =
                "import os, sys, shutil, zipfile, tarfile\n"
                "src, dst = sys.argv[1], sys.argv[2]\n"
                "dst_abs = os.path.abspath(dst)\n"
                "os.makedirs(dst_abs, exist_ok=True)\n"
                "def decode_zip_name(info):\n"
                "    name = info.filename\n"
                "    if not (info.flag_bits & 0x800):\n"
                "        try:\n"
                "            raw = name.encode('cp437')\n"
                "            for enc in ('utf-8', 'cp949', 'euc-kr'):\n"
                "                try:\n"
                "                    return raw.decode(enc)\n"
                "                except Exception:\n"
                "                    pass\n"
                "        except Exception:\n"
                "            pass\n"
                "    return name\n"
                "def safe_path(member_name):\n"
                "    norm = member_name.replace('\\\\', '/').lstrip('/')\n"
                "    if not norm or norm.startswith('__MACOSX/') or '/__MACOSX/' in norm:\n"
                "        return None\n"
                "    target = os.path.abspath(os.path.join(dst_abs, *norm.split('/')))\n"
                "    if not (target == dst_abs or target.startswith(dst_abs + os.sep)):\n"
                "        raise ValueError('Unsafe archive path: ' + member_name)\n"
                "    return target\n"
                "count = 0\n"
                "if src.lower().endswith('.zip'):\n"
                "    with zipfile.ZipFile(src, 'r') as zf:\n"
                "        for m in zf.infolist():\n"
                "            if m.is_dir(): continue\n"
                "            t = safe_path(decode_zip_name(m))\n"
                "            if not t: continue\n"
                "            os.makedirs(os.path.dirname(t), exist_ok=True)\n"
                "            with zf.open(m) as s, open(t, 'wb') as o:\n"
                "                shutil.copyfileobj(s, o, 1048576)\n"
                "            count += 1\n"
                "else:\n"
                "    with tarfile.open(src, 'r:*') as tf:\n"
                "        for m in tf.getmembers():\n"
                "            if not m.isfile(): continue\n"
                "            t = safe_path(m.name)\n"
                "            if not t: continue\n"
                "            os.makedirs(os.path.dirname(t), exist_ok=True)\n"
                "            f = tf.extractfile(m)\n"
                "            if f is not None:\n"
                "                with open(t, 'wb') as o:\n"
                "                    shutil.copyfileobj(f, o, 1048576)\n"
                "                count += 1\n"
                "print(f'EXTRACTED_OK {count}')\n";
            write_file_atomic(helper, script, 0644);
            std::string cmd = build_lais_python_env_prefix(cfg, ws_dir) +
                              shell_quote(py_exe) + " " + shell_quote(helper.string()) + " " +
                              shell_quote(saved_path.string()) + " " +
                              shell_quote(project_dir.string()) + " 2>&1";
            std::string out = capture_cmd(cmd);
            fs::remove(helper, ec);
            if (out.find("EXTRACTED_OK") == std::string::npos) {
                out_error = "Archive extraction failed: " + out;
                return false;
            }
        } else {
            // Cross-platform fallback if Python is unavailable (Windows bsdtar handles both zip & tar)
#ifdef _WIN32
            std::string cmd = "tar -xf " + shell_quote(saved_path.string()) +
                              " -C " + shell_quote(project_dir.string());
#else
            std::string cmd = is_zip
                ? ("unzip -o " + shell_quote(saved_path.string()) + " -d " + shell_quote(project_dir.string()))
                : ("tar -xf " + shell_quote(saved_path.string()) + " -C " + shell_quote(project_dir.string()));
#endif
            if (run_cmd(cmd, true) != 0) {
                out_error = "Failed to extract archive (and Python unavailable): " + py_err;
                return false;
            }
        }

        std::ostringstream sum;
        sum << "[LAIS Workspace Archive Auto-Extracted]\n"
            << "Workspace Dir: " << ws_dir.string() << "\n"
            << "Extracted Project Dir: " << project_dir.string() << "\n"
            << "Archive File: " << clean_name << " (" << raw_bytes.size() << " bytes)\n"
            << "Extracted Files:\n" << build_workspace_tree_summary(project_dir, 100);
        out_summary = sum.str();
        return true;
    }

    // Non-archive file: also copy into project_dir for convenience
    fs::copy_file(saved_path, project_dir / clean_name, fs::copy_options::overwrite_existing, ec);
    std::ostringstream sum;
    sum << "[LAIS Workspace File Staged]\n"
        << "Workspace Dir: " << ws_dir.string() << "\n"
        << "File: project/" << clean_name << " (" << raw_bytes.size() << " bytes)\n";
    out_summary = sum.str();
    return true;
}

PythonExecResult execute_python_in_chat_venv(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& code,
    int timeout_sec) {

    (void)timeout_sec;
    PythonExecResult res;
    std::string py_exe, ws_dir_str, err;
    if (!ensure_chat_venv(cfg, chat_id, py_exe, ws_dir_str, err)) {
        res.stderr_text = err;
        return res;
    }
    res.venv_python   = py_exe;
    res.workspace_dir = ws_dir_str;

    fs::path ws_dir(ws_dir_str);
    std::error_code ec;

    // Snapshot existing files + mtimes to detect created/updated outputs
    std::map<std::string, fs::file_time_type> before_files;
    for (auto it = fs::recursive_directory_iterator(ws_dir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_regular_file(ec)) continue;
        fs::path rel = fs::relative(it->path(), ws_dir, ec);
        if (!ec) before_files[rel.generic_string()] = it->last_write_time(ec);
    }

    static std::atomic<uint64_t> run_seq{1};
    const uint64_t seq = run_seq.fetch_add(1, std::memory_order_relaxed);
    fs::path script_path = ws_dir / ("_lais_run_" + std::to_string(seq) + ".py");
    fs::path stdout_path = ws_dir / ("_lais_stdout_" + std::to_string(seq) + ".txt");
    fs::path stderr_path = ws_dir / ("_lais_stderr_" + std::to_string(seq) + ".txt");

    if (!write_file_atomic(script_path, code, 0644)) {
        res.stderr_text = "Failed to write temporary Python script in workspace.";
        return res;
    }

    std::string cmd = build_lais_python_env_prefix(cfg, ws_dir) +
                      shell_quote(py_exe) + " -u " + shell_quote(script_path.string()) +
#ifdef _WIN32
                      " <NUL"
#else
                      " </dev/null"
#endif
                      " >" + shell_quote(stdout_path.string()) +
                      " 2>" + shell_quote(stderr_path.string());

    res.exit_code   = run_cmd(cmd, false);
    res.stdout_text = read_file_bytes(stdout_path);
    res.stderr_text = read_file_bytes(stderr_path);
    res.ok          = (res.exit_code == 0);

    // Truncate huge outputs to keep LLM context and memory bounded
    constexpr std::size_t kMaxCapture = 24576;
    if (res.stdout_text.size() > kMaxCapture) {
        res.stdout_text = res.stdout_text.substr(0, kMaxCapture) + "\n... [stdout truncated]";
    }
    if (res.stderr_text.size() > kMaxCapture) {
        res.stderr_text = res.stderr_text.substr(0, kMaxCapture) + "\n... [stderr truncated]";
    }

    fs::remove(script_path, ec);
    fs::remove(stdout_path, ec);
    fs::remove(stderr_path, ec);

    // Detect newly created or modified files inside workspace
    for (auto it = fs::recursive_directory_iterator(ws_dir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_regular_file(ec)) continue;
        fs::path rel = fs::relative(it->path(), ws_dir, ec);
        if (ec) continue;
        std::string rstr = rel.generic_string();
        if (rstr.rfind("_lais_", 0) == 0 || rstr.find("__pycache__") != std::string::npos) continue;
        auto mt = it->last_write_time(ec);
        auto bit = before_files.find(rstr);
        if (bit == before_files.end() || bit->second != mt) {
            res.created_files.push_back(rstr);
        }
    }
    return res;
}

bool run_pip_command(
    const Config& cfg,
    const std::string& chat_id,
    const std::string& pip_args,
    std::string& out_output) {

    std::string trimmed_args = trim_copy(pip_args);
    if (trimmed_args.empty()) {
        out_output = "No pip arguments provided (e.g. list, install numpy).";
        return false;
    }

    std::string py_exe;
    std::string ws_dir_str = cfg.workspaces_dir;
    std::string err;
    if (!chat_id.empty()) {
        if (!ensure_chat_venv(cfg, chat_id, py_exe, ws_dir_str, err)) {
            out_output = err;
            return false;
        }
    } else {
        py_exe = resolve_base_python(cfg, true, err);
        if (py_exe.empty()) {
            out_output = err;
            return false;
        }
    }

    ensure_pip_available(py_exe);
    // Tokenize safely and quote each token so shell metacharacters cannot inject commands
    auto tokens = split_command_tokens(trimmed_args);
    std::ostringstream cmd;
    cmd << build_lais_python_env_prefix(cfg, fs::path(ws_dir_str))
        << shell_quote(py_exe) << " -m pip";
    for (const auto& tok : tokens) {
        if (tok == "pip" && &tok == &tokens.front()) continue; // allow users typing "pip install x"
        cmd << " " << shell_quote(tok);
    }
    cmd << " 2>&1";

    out_output = capture_cmd(cmd.str());
    return true;
}

bool open_python_console(
    const Config& cfg,
    const std::string& chat_id,
    std::string& out_error) {

    std::string py_exe;
    std::string ws_dir_str = cfg.workspaces_dir;
    fs::path bin_to_prepend;
    fs::path venv_dir;
    std::string err;

    if (!chat_id.empty()) {
        if (!ensure_chat_venv(cfg, chat_id, py_exe, ws_dir_str, err)) {
            out_error = err;
            return false;
        }
        venv_dir = (fs::path(cfg.venvs_dir) / ChatStore::sanitize_id(chat_id)).lexically_normal().make_preferred();
        bin_to_prepend = venv_bin_dir(venv_dir).lexically_normal().make_preferred();
    } else {
        py_exe = resolve_base_python(cfg, true, err);
        if (py_exe.empty()) {
            out_error = err;
            return false;
        }
        bin_to_prepend = fs::path(py_exe).parent_path().lexically_normal().make_preferred();
    }

    std::error_code ec;
    fs::create_directories(ws_dir_str, ec);
    fs::path pip_cache = (fs::path(cfg.cache_dir) / "pip").lexically_normal().make_preferred();
    fs::path tmp_dir   = (fs::path(cfg.cache_dir) / "tmp").lexically_normal().make_preferred();
    fs::create_directories(pip_cache, ec);
    fs::create_directories(tmp_dir, ec);

    py_exe = fs::path(py_exe).lexically_normal().make_preferred().string();
    ws_dir_str = fs::path(ws_dir_str).lexically_normal().make_preferred().string();
    ensure_pip_available(py_exe);

#ifdef _WIN32
    std::string path_prefix = bin_to_prepend.string();
    fs::path scripts_dir = (bin_to_prepend / "Scripts").lexically_normal().make_preferred();
    if (fs::exists(scripts_dir, ec)) {
        path_prefix += ";" + scripts_dir.string();
    }
    fs::path activate_bat = venv_dir.empty()
        ? fs::path{}
        : (venv_dir / "Scripts" / "activate.bat").lexically_normal().make_preferred();

    fs::path init_bat = (tmp_dir / "lais_py_console.cmd").lexically_normal().make_preferred();
    std::ostringstream bat;
    bat << "@echo off\r\n"
        << "chcp 65001 >nul\r\n"
        << "title LAIS Python Console\r\n"
        << "set \"PYTHONUTF8=1\"\r\n"
        << "set \"PYTHONIOENCODING=utf-8\"\r\n"
        << "set \"PIP_CACHE_DIR=" << pip_cache.string() << "\"\r\n"
        << "set \"LAIS_WORKSPACE=" << ws_dir_str << "\"\r\n"
        << "set \"PATH=" << path_prefix << ";%PATH%\"\r\n";
    if (!activate_bat.empty() && fs::exists(activate_bat, ec)) {
        bat << "call \"" << activate_bat.string() << "\"\r\n";
    }
    bat << "doskey python=\"" << py_exe << "\" $*\r\n"
        << "doskey python3=\"" << py_exe << "\" $*\r\n"
        << "doskey pip=\"" << py_exe << "\" -m pip $*\r\n"
        << "doskey pip3=\"" << py_exe << "\" -m pip $*\r\n"
        << "cd /d \"" << ws_dir_str << "\"\r\n"
        << "echo [LAIS Python Console]\r\n"
        << "echo Python   : " << py_exe << "\r\n"
        << "echo Workspace: " << ws_dir_str << "\r\n"
        << "\"" << py_exe << "\" --version\r\n"
        << "\"" << py_exe << "\" -m pip --version\r\n"
        << "echo Type 'pip list' or 'pip install PACKAGE_NAME' to manage packages.\r\n"
        << "echo.\r\n";

    if (!write_file_atomic(init_bat, bat.str(), 0644)) {
        out_error = "Failed to create Python console launcher script: " + init_bat.string();
        return false;
    }

    std::string cmd_args = "/K \"" + init_bat.string() + "\"";
    HINSTANCE h = ::ShellExecuteA(
        nullptr, "open", "cmd.exe", cmd_args.c_str(), ws_dir_str.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<intptr_t>(h) <= 32) {
        out_error = "Failed to open Windows Command Prompt for Python console.";
        return false;
    }
    return true;
#else
    fs::path activate_sh = venv_dir.empty()
        ? fs::path{}
        : (venv_dir / "bin" / "activate").lexically_normal().make_preferred();
    fs::path rc_file = (tmp_dir / "lais_py_console.rc").lexically_normal().make_preferred();
    std::ostringstream rc;
    rc << "[ -f \"$HOME/.bashrc\" ] && source \"$HOME/.bashrc\"\n"
       << "export PATH=" << shell_quote(bin_to_prepend.string()) << ":\"$PATH\"\n"
       << "export PIP_CACHE_DIR=" << shell_quote(pip_cache.string()) << "\n"
       << "export LAIS_WORKSPACE=" << shell_quote(ws_dir_str) << "\n"
       << "export PYTHONUTF8=1\n";
    if (!activate_sh.empty() && fs::exists(activate_sh, ec)) {
        rc << "source " << shell_quote(activate_sh.string()) << "\n";
    }
    rc << "python() { " << shell_quote(py_exe) << " \"$@\"; }\n"
       << "python3() { " << shell_quote(py_exe) << " \"$@\"; }\n"
       << "pip() { " << shell_quote(py_exe) << " -m pip \"$@\"; }\n"
       << "pip3() { " << shell_quote(py_exe) << " -m pip \"$@\"; }\n"
       << "cd " << shell_quote(ws_dir_str) << "\n"
       << "echo '[LAIS Python Console]'\n"
       << "echo 'Python   : " << py_exe << "'\n"
       << "echo 'Workspace: " << ws_dir_str << "'\n"
       << shell_quote(py_exe) << " --version\n"
       << shell_quote(py_exe) << " -m pip --version\n"
       << "echo 'Type pip list or pip install PACKAGE_NAME to manage packages.'\n";

    if (!write_file_atomic(rc_file, rc.str(), 0644)) {
        out_error = "Failed to create Python console rc script: " + rc_file.string();
        return false;
    }

    std::string bash_cmd = "bash --rcfile " + shell_quote(rc_file.string());
    std::string term_cmd;
    if (command_exists("x-terminal-emulator")) {
        term_cmd = "x-terminal-emulator -e " + bash_cmd + " >/dev/null 2>&1 &";
    } else if (command_exists("gnome-terminal")) {
        term_cmd = "gnome-terminal -- " + bash_cmd + " >/dev/null 2>&1 &";
    } else if (command_exists("konsole")) {
        term_cmd = "konsole -e " + bash_cmd + " >/dev/null 2>&1 &";
    } else if (command_exists("xfce4-terminal")) {
        term_cmd = "xfce4-terminal -e " + shell_quote(bash_cmd) + " >/dev/null 2>&1 &";
    } else if (command_exists("xterm")) {
        term_cmd = "xterm -e " + bash_cmd + " >/dev/null 2>&1 &";
    } else {
        out_error = "No terminal emulator (gnome-terminal, konsole, xfce4-terminal, xterm) found. Use the built-in pip runner below.";
        return false;
    }
    (void)run_cmd(term_cmd, true);
    return true;
#endif
}

std::vector<VenvInfo> list_chat_venvs(const Config& cfg) {
    std::vector<VenvInfo> list;
    std::error_code ec;
    if (!fs::exists(cfg.venvs_dir, ec)) return list;
    for (auto it = fs::directory_iterator(cfg.venvs_dir, ec); it != fs::directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_directory(ec)) continue;
        VenvInfo info;
        info.chat_id        = it->path().filename().string();
        info.venv_path      = it->path().string();
        fs::path ws         = fs::path(cfg.workspaces_dir) / info.chat_id;
        info.workspace_path = fs::exists(ws, ec) ? ws.string() : "";
        uint64_t bytes      = directory_size_bytes(it->path());
        if (!info.workspace_path.empty()) bytes += directory_size_bytes(ws);
        info.size_mb        = static_cast<double>(bytes) / (1024.0 * 1024.0);
        list.push_back(std::move(info));
    }
    std::sort(list.begin(), list.end(), [](const VenvInfo& a, const VenvInfo& b) {
        return a.chat_id > b.chat_id;
    });
    return list;
}

bool clean_chat_venvs(
    const Config& cfg,
    const std::string& target_chat_id,
    bool include_workspaces,
    double& out_freed_mb,
    int& out_removed_count) {

    out_freed_mb = 0.0;
    out_removed_count = 0;
    std::error_code ec;
    uint64_t freed_bytes = 0;

    if (!target_chat_id.empty()) {
        std::string safe = ChatStore::sanitize_id(target_chat_id);
        if (safe.empty()) return false;
        fs::path vp = fs::path(cfg.venvs_dir) / safe;
        if (fs::exists(vp, ec)) {
            freed_bytes += directory_size_bytes(vp);
            fs::remove_all(vp, ec);
            ++out_removed_count;
        }
        if (include_workspaces) {
            fs::path wp = fs::path(cfg.workspaces_dir) / safe;
            if (fs::exists(wp, ec)) {
                freed_bytes += directory_size_bytes(wp);
                fs::remove_all(wp, ec);
            }
        }
    } else {
        if (fs::exists(cfg.venvs_dir, ec)) {
            for (auto it = fs::directory_iterator(cfg.venvs_dir, ec); it != fs::directory_iterator(); it.increment(ec)) {
                if (ec) continue;
                freed_bytes += directory_size_bytes(it->path());
                fs::remove_all(it->path(), ec);
                ++out_removed_count;
            }
        }
        if (include_workspaces && fs::exists(cfg.workspaces_dir, ec)) {
            for (auto it = fs::directory_iterator(cfg.workspaces_dir, ec); it != fs::directory_iterator(); it.increment(ec)) {
                if (ec) continue;
                freed_bytes += directory_size_bytes(it->path());
                fs::remove_all(it->path(), ec);
            }
        }
    }

    out_freed_mb = static_cast<double>(freed_bytes) / (1024.0 * 1024.0);
    trim_process_memory();
    return true;
}

CacheUsageInfo inspect_cache_usage(const Config& cfg) {
    CacheUsageInfo info;
    auto mb = [](const fs::path& p) -> double {
        return static_cast<double>(directory_size_bytes(p)) / (1024.0 * 1024.0);
    };
    info.tmp_mb         = mb(fs::path(cfg.cache_dir) / "tmp");
    info.hf_mb          = mb(fs::path(cfg.cache_dir) / "hf");
    info.pip_mb         = mb(fs::path(cfg.cache_dir) / "pip");
    info.vram_chunks_mb = mb(cfg.vram_chunks_dir);
    info.logs_mb        = mb(cfg.logs_dir);
    info.total_mb       = info.tmp_mb + info.hf_mb + info.pip_mb + info.vram_chunks_mb + info.logs_mb;
    return info;
}

bool clear_cache_data(const Config& cfg, double& out_freed_mb) {
    out_freed_mb = 0.0;
    std::error_code ec;
    uint64_t freed_bytes = 0;

    // Never touch bin_dir or engines_dir — only safe temporary/cache directories.
    const std::vector<fs::path> dirs_to_clean = {
        fs::path(cfg.cache_dir) / "tmp",
        fs::path(cfg.cache_dir) / "hf",
        fs::path(cfg.cache_dir) / "pip",
        fs::path(cfg.vram_chunks_dir),
        fs::path(cfg.logs_dir)
    };

    for (const auto& d : dirs_to_clean) {
        if (!fs::exists(d, ec)) continue;
        freed_bytes += directory_size_bytes(d);
        for (auto it = fs::directory_iterator(d, ec); it != fs::directory_iterator(); it.increment(ec)) {
            if (ec) continue;
            fs::remove_all(it->path(), ec);
        }
        fs::create_directories(d, ec);
    }

    // Remove stale .part incomplete model download fragments in models_dir
    if (fs::exists(cfg.models_dir, ec)) {
        for (auto it = fs::recursive_directory_iterator(cfg.models_dir, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec || !it->is_regular_file(ec)) continue;
            if (it->path().extension() == ".part") {
                freed_bytes += it->file_size(ec);
                fs::remove(it->path(), ec);
            }
        }
    }

    out_freed_mb = static_cast<double>(freed_bytes) / (1024.0 * 1024.0);
    purge_dram_and_pagecache(cfg.models_dir);
    return true;
}

namespace {

std::string find_portable_ffmpeg_exe(const Config& cfg) {
    std::error_code ec;
    fs::path root(cfg.ffmpeg_dir);
    if (!fs::exists(root, ec)) return {};
#ifdef _WIN32
    const std::string target_name = "ffmpeg.exe";
#else
    const std::string target_name = "ffmpeg";
#endif
    const std::vector<fs::path> fast_candidates = {
        root / target_name,
        root / "bin" / target_name
    };
    for (const auto& c : fast_candidates) {
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) {
            return c.lexically_normal().make_preferred().string();
        }
    }
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec || !it->is_regular_file(ec)) continue;
        if (to_lower_ascii(it->path().filename().string()) == target_name) {
            return it->path().lexically_normal().make_preferred().string();
        }
    }
    return {};
}

std::string query_ffmpeg_version(const std::string& exe) {
    if (exe.empty()) return {};
    std::string out = capture_cmd(shell_quote(exe) + " -version 2>&1");
    std::size_t nl = out.find('\n');
    if (nl != std::string::npos) out.resize(nl);
    out = trim_copy(out);
    if (out.size() > 72) out.resize(72);
    return out;
}

} // namespace

FfmpegRuntimeStatus inspect_ffmpeg_runtime(const Config& cfg) {
    FfmpegRuntimeStatus st;
    st.ffmpeg_dir = cfg.ffmpeg_dir;
    std::error_code ec;

    if (!cfg.ffmpeg_executable.empty()) {
        if (fs::exists(cfg.ffmpeg_executable, ec) && fs::is_regular_file(cfg.ffmpeg_executable, ec)) {
            st.executable_path = fs::path(cfg.ffmpeg_executable).lexically_normal().make_preferred().string();
            st.is_custom = true;
            st.available = true;
            st.version = query_ffmpeg_version(st.executable_path);
            return st;
        }
        if (command_exists(cfg.ffmpeg_executable)) {
            st.executable_path = cfg.ffmpeg_executable;
            st.is_custom = true;
            st.available = true;
            st.version = query_ffmpeg_version(st.executable_path);
            return st;
        }
    }

    std::string portable = find_portable_ffmpeg_exe(cfg);
    if (!portable.empty()) {
        st.executable_path = portable;
        st.is_portable = true;
        st.available = true;
        st.version = query_ffmpeg_version(portable);
        return st;
    }

    if (command_exists("ffmpeg")) {
        st.executable_path = "ffmpeg";
        st.available = true;
        st.version = query_ffmpeg_version("ffmpeg");
    }
    return st;
}

bool ensure_portable_ffmpeg(const Config& cfg, std::string& out_error) {
    if (!find_portable_ffmpeg_exe(cfg).empty()) return true;

    std::error_code ec;
    fs::create_directories(cfg.ffmpeg_dir, ec);
    fs::path tmp_dir = fs::path(cfg.cache_dir) / "tmp";
    fs::create_directories(tmp_dir, ec);

#ifdef _WIN32
    std::string url = cfg.ffmpeg_portable_win_url;
    if (url.empty()) {
        url = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip";
    }
    fs::path archive = tmp_dir / "ffmpeg-portable.zip";
#else
    std::string url = cfg.ffmpeg_portable_linux_url;
    if (url.empty()) {
        url = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-linux64-gpl.tar.xz";
    }
    fs::path archive = tmp_dir / "ffmpeg-portable.tar.xz";
#endif

    log_info("Downloading portable FFmpeg into " + cfg.ffmpeg_dir + " ...");
    if (!download_hf_asset(url, archive, "Portable FFmpeg Runtime", 0.08)) {
        out_error = "Failed to download portable FFmpeg from " + url;
        return false;
    }

    std::string extract_cmd = "tar -xf " + shell_quote(archive.string()) +
                              " -C " + shell_quote(cfg.ffmpeg_dir);
    int rc = run_cmd(extract_cmd, true);
#ifdef _WIN32
    if (rc != 0) {
        std::string ps_cmd = "powershell -NoProfile -NonInteractive -Command \"Expand-Archive -Force -Path '" +
                             archive.string() + "' -DestinationPath '" + cfg.ffmpeg_dir + "'\"";
        rc = run_cmd(ps_cmd, true);
    }
#endif
    fs::remove(archive, ec);
    if (rc != 0) {
        out_error = "Failed to extract portable FFmpeg archive (exit " + std::to_string(rc) + ").";
        return false;
    }

    std::string installed = find_portable_ffmpeg_exe(cfg);
    if (installed.empty()) {
        out_error = "Portable FFmpeg archive extracted, but ffmpeg binary was not found in " + cfg.ffmpeg_dir;
        return false;
    }
#ifndef _WIN32
    ::chmod(installed.c_str(), 0755);
#endif
    log_ok("Portable FFmpeg ready at " + installed);
    return true;
}

std::string resolve_ffmpeg_executable(const Config& cfg, bool auto_install, std::string& out_error) {
    FfmpegRuntimeStatus st = inspect_ffmpeg_runtime(cfg);
    if (st.available && !st.executable_path.empty()) {
        return st.executable_path;
    }
    if (auto_install) {
        std::string dl_err;
        if (ensure_portable_ffmpeg(cfg, dl_err)) {
            std::string portable = find_portable_ffmpeg_exe(cfg);
            if (!portable.empty()) return portable;
        } else {
            out_error = dl_err;
            return {};
        }
    }
    out_error = "FFmpeg is not installed. Install Portable FFmpeg into LAIS or configure its path in Settings.";
    return {};
}

} // namespace lais
