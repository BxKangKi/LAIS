# LAIS — Local AI Studio (v3.9.4)

LAIS is a native C++20 local AI desktop application for multilingual chat, reasoning, coding & workspace automation (**Tasks**), image understanding, image generation, long-form video generation, and music/vocal synthesis. Built around an embedded native UI (WebView2 on Windows, WebKitGTK on Linux) with an in-process IPC bridge—requiring no external web server—LAIS is engineered for local NVIDIA CUDA GPUs (targeting 16 GiB VRAM / 32 GiB RAM while scaling gracefully on tighter VRAM/DRAM budgets).

## ⚠️ Security Notice: "Unrecognized / Untrusted App" Warning

> **LAIS is 100% open-source, virus-free, and safe to run.**

When launching `LAIS.exe` for the first time on Windows, Microsoft Defender SmartScreen may display a *"Windows protected your PC"* or *"Unrecognized app / Unknown publisher"* warning.

- **No virus or malware**: This warning does **not** mean LAIS contains any virus, trojan, or malicious code.
- **Code-signing certificate cost**: Because LAIS is a free, open-source project, we do not pay for expensive annual EV/OV code-signing certificate issuance and renewal. Unsigned Windows executables automatically trigger SmartScreen until signed with a paid certificate.
- **Full transparency**: All source code is publicly available in this repository, runs strictly locally without telemetry, and can be inspected and compiled directly from source using `build.bat` (Windows) or `build.sh` (Linux).
- **How to run safely on Windows**:
  1. Click **More info** on the SmartScreen warning dialog.
  2. Click **Run anyway** to launch LAIS normally.

---

## Core Capabilities

### Multimodal Local Engines
- **Chat & Reasoning (`llama.cpp`)**: Multilingual conversation (100+ languages) with toggleable `<think>` reasoning, live DuckDuckGo web-search augmentation, and vision projector (`mmproj`) image analysis.
- **Tasks & Isolated Workspaces**: Upload source files or project archives (`.zip`, `.tar`, etc.) for automatic extraction into per-chat isolated Python virtual environments (`LAIS/workspaces/<chat_id>`). The agent inspects projects, runs scripts, installs packages, and exports packaged deliverables to `./output/` with one-click chat download links. Supports auto-installed **Portable Python** and **Portable FFmpeg** or custom executable paths.
- **Image Generation (`stable-diffusion.cpp`)**: Mode-specific diffusion pipelines (FLUX / MOSS) with CUDA flash attention, tiled VAE decoding, automatic prompt translation, and two-stage VRAM-safe upscaling when target resolutions exceed free VRAM.
- **Long-Form Video Generation (`stable-diffusion.cpp` + FFmpeg)**: Multi-chunk Wan video generation with storyboard continuity planning, last-frame image-to-video bridging, and hierarchical FFmpeg `xfade` stitching.
- **Music & Vocal Synthesis (`acestep.cpp`)**: Sequential CUDA LM + DiT synthesis with tiled VAE decoding and automatic MP3/WAV export.

### Workflow, Safety & Privacy
- **Safe Mode & Uncensored Mode**: One-click toggle between aligned **Safe Mode** and **Uncensored Mode** across text, vision, image, video, and music with dedicated mode-locked catalog profiles.
- **Non-Blocking Navigation & Generation Queue**: Browse other conversations, create/rename/delete chats (via the sidebar `⋮` menu), and submit new prompts while a task is running. Requests enter a collapsible top **Generation Queue** (sequential 1-at-a-time by default) supporting individual cancellation, queue pause/resume, and an optional **Experimental Parallel Execution** toggle (up to 2 concurrent jobs) in Settings.
- **Context-Aware Code & Long-Text Chunking**: Inputs exceeding the active `n_ctx` budget are automatically split along logical code/document boundaries (functions, classes, sections, and line numbers) with a global symbol map, rolling continuity state, and boundary overlap so full architectural context is preserved without HTTP 400 context-overflow errors.
- **Persistent Memory & Fine-Tuning Dataset (`LAIS/memory`)**: Stores user preferences (`profile_memory.json`), web-search refreshed knowledge weights (`adapter_weights_meta.json`), and weighted LoRA fine-tuning samples (`finetune_dataset.jsonl`) separately—**never modifying original base model weights**.
- **Secret Mode**: Ephemeral session mode that stores zero chat history, zero memory updates, and zero persistent outputs; temporary media is viewable/downloadable only during the active session and purged immediately upon exit.

### Model Management & Customization
- **Model Catalog & Download Profiles**: Install individual models, download all, or open **Profiles** to download curated essential bundles (Standard/Uncensored × Eco/High, Chat & Tasks, Media) in one click. Users can create custom profiles and share/import them as `.json` files.
- **Hugging Face Direct Browser**: Search Hugging Face repositories, expand repository file trees inline inside each result card, and download GGUF/Safetensors weights directly into `LAIS/models/`.
- **Per-Feature Model Role Assignment**: Assign any installed catalog or Hugging Face model to each LAIS role (General Chat, Uncensored Chat, Tasks/Coding, Vision, Standard/Uncensored Image, Video, Music) while defaulting automatically to catalog recommendations.
- **Interface & Themes**: Switch instantly between English (`lang/en-us.lang`) and Korean (`lang/ko-kr.lang`), toggle dark/light themes, and customize all storage paths from Settings.

---

## Memory & Performance Policy

- **Progressive DRAM & VRAM Scaling**: `llama-server` launches with `--no-warmup`, memory-mapped weights, and dynamic context/batch/KV-cache scaling (`n_ctx` 8192 → 4096 → 2048, Q8_0 → Q4_0) based on live DRAM pressure so other desktop applications remain responsive.
- **Immediate Memory Reclamation**: Working-set trimming and page-cache purges run after model load and after generation completes; idle LLM servers automatically unload after the configured timeout (or earlier under high DRAM pressure).
- **VRAM Chunk Offload**: Optional temporary slot/chunk offloading (`LAIS/cache/vram_chunks`) handles oversized inputs, long outputs, high-resolution images, and multi-clip videos safely within available VRAM, with automatic cleanup.

---

## Directory Layout

### Clean Distributable Release Folder
Release archives are packaged as `LAIS-release-<version>-<os>-<arch>.zip` (for example, `LAIS-release-3.9.4-windows-amd64.zip`) containing only the portable runtime layout:

```text
LAIS/
├── LAIS.exe          # (or LAIS on Linux)
├── bin/              # External CUDA inference engines (llama-server, sd-cli, ace-lm, ace-synth)
└── lang/             # UI language packs (en-us.lang, ko-kr.lang)
```

### User Data Directory
All user data and configuration files are created and seeded automatically on first launch under `%USERPROFILE%\LAIS` (Windows) or `$HOME/LAIS` (Linux), and can be overridden via `LAIS_HOME` or Settings:

```text
<UserHome>/LAIS/
├── configs/          # settings.json, sources.json, models.json, download_profiles.json
├── models/           # Catalog & Hugging Face model weights
├── chats/            # Saved conversation history (skipped in Secret Mode)
├── outputs/          # Generated images, videos, audio, and workspace deliverables
├── memory/           # User memory & LoRA fine-tuning dataset (base weights untouched)
├── workspaces/       # Per-chat Tasks working directories
├── venvs/            # Per-chat isolated Python virtual environments
├── cache/            # Temporary downloads, pip cache, and VRAM chunk staging
└── logs/             # Engine and application logs
```

---

## Build & Run from Source

### Prerequisites
- **Windows**: Visual Studio x64 C++20 toolchain (MSVC v143 recommended for CUDA 13.x), CMake, Ninja, Git, curl, and NVIDIA CUDA Toolkit.
- **Linux / WSL**: C++20 compiler (`g++`), CMake, Ninja, Git, curl, WebKitGTK / GTK3 dev headers, and NVIDIA CUDA Toolkit.

### Windows
```bat
build.bat                REM Build LAIS + engines and package LAIS-release-3.9.4-windows-amd64.zip
build.bat --lais-only    REM Rebuild only LAIS.exe (fast iteration)
build.bat --rebuild      REM Clean rebuild of CUDA inference engines and LAIS.exe
```

### Linux
```bash
bash build.sh                # Build LAIS + engines and package LAIS-release-3.9.4-linux-amd64.zip
bash build.sh --lais-only    # Rebuild only the LAIS binary
bash build.sh --rebuild      # Clean rebuild of CUDA inference engines and LAIS
```

### CLI Mode
Running `LAIS` with CLI arguments (or without GUI) supports direct model management and interactive shell commands:
```bash
LAIS models
LAIS install standard eco
LAIS install uncensored image high
```

---

## Primary Model & Engine Sources

Pinned revisions, exact file sizes, and hashes are recorded in `configs/models.json`.

- [Standard Qwen3.8 GGUF](https://huggingface.co/unsloth/Qwen3.8-27B-GGUF), [Huihui abliterated GGUF](https://huggingface.co/huihui-ai/Huihui-Qwen3.8-27B-abliterated-GGUF)
- [Standard Qwen3.5 GGUF](https://huggingface.co/unsloth/Qwen3.5-9B-GGUF), [HauhauCS aggressive uncensored checkpoint and projector](https://huggingface.co/HauhauCS/Qwen3.5-9B-Uncensored-HauhauCS-Aggressive)
- [T8 abliterated diffusion GGUFs](https://huggingface.co/t8star/flux.1-dev-abliterated-V2-GGUF), [abliterated FLUX component bundle](https://huggingface.co/georgesung/flux.1-dev-abliterated-merged)
- [Standard FLUX.3 Base GGUF](https://huggingface.co/leejet/flux-3-image-klein-base-GGUF), [FLUX.3 TE modification scope](https://huggingface.co/hellmans/FLUX-3-Image-Klein-TE-Uncensored-GGUF)
- [NSFW Wan E14 checkpoint](https://huggingface.co/NSFW-API/NSFW_Wan_1.3b), [NSFW Wan UMT5](https://huggingface.co/NSFW-API/NSFW-Wan-UMT5-XXL), [Wan 2.1 components](https://huggingface.co/Comfy-Org/Wan_2.1_ComfyUI_repackaged)
- [ACE-Step GGUFs](https://huggingface.co/Serveurperso/ACE-Step-1.5-GGUF), [native ACE-Step engine](https://github.com/ServeurpersoCom/acestep.cpp), [native diffusion engine](https://github.com/leejet/stable-diffusion.cpp)
