# LAIS — Local AI Studio

LAIS is a C++20 local application for multilingual chat, coding, image understanding,
image generation, video generation and music generation. This configuration targets
an NVIDIA CUDA GPU with **16 GiB VRAM and 32 GiB system RAM**, with GPU model offload
to the CPU disabled.

## GPU memory policy

- llama.cpp: CUDA0, all model layers on the GPU, automatic fitting off, Q8 KV cache,
  one 8192-token context and small prompt batches. Vision uses the matching GPU projector.
- stable-diffusion.cpp: parameters and compute on CUDA, automatic fitting off,
  flash attention and tiled VAE decoding. Each model family gets its own encoders,
  VAE, sampling settings and size limits.
- ACE-Step: sequential CUDA language-model and synthesis processes, with chunked VAE decoding.
- Auto/High select High only when its memory threshold is met. A detected GPU
  allocation failure retries **Eco in the same mode**. If Eco cannot fit, generation
  reports an error; it does not start CPU model offloading.

VRAM thresholds are conservative routing estimates, not measurements on every GPU.
Host RAM is still needed for the program, model loading, file mappings, operating-system
caches and media. A zero-DRAM-use claim or prevention of OS/driver paging is not implied.

## Interface language and command editing

The language selector is available on both the sign-in screen and the main web page.
It switches between **English** and **한국어** and remembers the browser's choice.
`configs/en-us.lang` and `configs/ko-kr.lang` are UTF-8 JSON dictionaries with matching
105-key sets. Edit the installed files to change labels; bundles are read on language
selection. Only the interface changes: conversation content and model language
settings are preserved, and models continue to accept multilingual input.

The interactive CLI supports Left/Right, Home/End, Delete/Backspace, Up/Down history,
insertion in the middle of a command, UTF-8 text, Ctrl+A/E and Ctrl+Left/Right.
Ctrl+W deletes a word, Ctrl+U/K delete before/after the cursor and Ctrl+C clears input.

## Stop generation

While a request is running, **Send** changes to **■ Stop generating**
(**■ 생성 중지** in Korean). Click it to cancel that request. **Stopping…** remains
visible until the server confirms cleanup; then Send becomes available again.
Enter does not submit another request while one is active, and text typed for the
next request is preserved.

Stop works for chat, coding, image analysis, images, videos and music, including
LLM startup and queued requests. It cancels the local LLM request and unloads its
server, or terminates the request's generator/converter process tree. Cancelled
exchanges are not appended to saved conversation history. Since responses are
currently returned as a complete JSON result, stopping does not return a partial
answer. A response already committed to history is kept if completion wins the race.
If the Stop request fails, the UI reports the failure and lets you try again.

Rebuild the C++ application after updating these sources and restart the running
LAIS service. Updating only the language/configuration files does not install the
button or the server cancellation behavior. On Windows, use `build.bat --rebuild`.

API clients may send a unique `request_id` (8–128 ASCII letters, digits, `_` or `-`)
on generation requests, then POST `{"request_id":"<same-id>"}` to
`/api/generation/stop` using the same authenticated session. IDs cannot be reused
within the retention window. The cancellation acknowledgement returns
`status: "stopping"`; the original generation request returns `cancelled: true`
and `status: "stopped"` after the engine has stopped. A late Stop returns
`cancelled: false` and `status: "completed"`. Clients omitting the ID still work.

The new regressions run without downloading models or requiring a GPU:

```bash
python3 tests/run_generation_stop.py  # Linux, Python 3 and g++
node tests/run_generation_ui.js
```

They exercise authenticated HTTP cancellation with mock engines, LLM startup,
queued requests, session isolation, child-process termination, normal requests
after cancellation, late completion and UI state recovery. Actual GPU inference
and the Windows process-job path require validation on the target machine.

## Build and install

### ACE-Step CUDA LM recovery

If the log lists `acestep-5Hz-lm-4B-Q8_0.gguf -> LM` but rejects
`lm_model 'acestep-5Hz-lm-4B-Q8_0'`, rebuild only the application with
`bash build.sh --lais-only` from this project directory, then restart LAIS
(`./build/lais restart`). On Windows use `build.bat --lais-only` instead.
This update sends the complete `.gguf` filename for both LM and DiT selection.
Only an exact registry lookup rejection retries the same selected model's stem
once, independently for each stage. It never sends an empty/default model name,
so installed 1.7B/Turbo models cannot silently replace the selected 4B/XL-SFT.
Synthesis name retries preserve the LM-generated audio codes and metadata.

For incompatible engine CLI options or unsupported GPU kernels, use
`bash build.sh --rebuild` (Windows: `build.bat --rebuild`) to rebuild the CUDA
engines for the local GPU, then restart LAIS.

Both ACE executables are checked for the required `--models`, `--request` and
`--device` options before reuse. Existing incompatible or missing executables
are updated and rebuilt by the normal builder or `install engines`. Engine
updates also work when a previous build left the checkout at a detached HEAD.

Music failures now include the exit code and the last 4 KiB of the engine log.
Both stdout and stderr are preserved in `~/lais/logs/ace-lm.log` and
`ace-synth.log`. On an LM allocation or recognized CUDA kernel failure, LAIS
retries once on CUDA with graphs disabled and supported compatibility options.
An allocation retry also sets LM CFG to 1 to reduce KV-cache memory; this can
change the generated audio codes. The first failure is kept in
`ace-lm-first-attempt.log`. No retry changes to CPU inference.

Invalid intermediate requests and empty audio are rejected. Failure and Stop
clean up request files and reset the active-engine indicator. GPU-free
regressions: `python3 tests/run_music_generation.py` (Linux, Python 3, g++).
Actual CUDA inference and Windows execution require testing on that machine.

### Installation commands

Rebuild the application and CUDA engines for this catalog. Windows requires a
Visual Studio x64 developer environment; Linux/WSL requires a C++20 toolchain,
CMake, Ninja, Git, curl and CUDA. The build scripts may install missing dependencies.

```bat
build.bat --rebuild
build\lais.exe models
build\lais.exe install uncensored image high
build\lais.exe serve
```

```bash
bash build.sh --rebuild
./build/lais models
./build/lais install uncensored image high
./build/lais serve
```

Use `install standard`, `install uncensored`, `install standard llm eco`, or an exact
model key to limit downloads. `install all` includes both modes and optional assets.
Compound selectors are combined with AND; required same-mode components are included
automatically. Running without a command opens the editable interactive shell.
Linux should run as the normal user, as required by the existing application guard.

An older catalog is backed up as `models.json.pre-2026103103.bak` during migration.
Existing settings and same-version catalog edits are preserved. The new `.lang`
files are included in seed copying, installation, restore and generated bundles.
Changing only `models.json` is insufficient for this update: the coordinator,
language endpoint and CLI editor also require the new application build.

The delivered source archive includes a Linux application build, source, tests and
configs. It does not include model weights or CUDA inference-engine binaries.
Windows users must build their executable locally.

## Primary sources

Pinned revisions, exact file sizes and hashes are recorded in `configs/models.json`.

- [Standard Qwen3.8 GGUF](https://huggingface.co/unsloth/Qwen3.8-27B-GGUF), [Huihui abliterated GGUF](https://huggingface.co/huihui-ai/Huihui-Qwen3.8-27B-abliterated-GGUF)
- [Standard Qwen3.5 GGUF](https://huggingface.co/unsloth/Qwen3.5-9B-GGUF), [HauhauCS aggressive uncensored checkpoint and projector](https://huggingface.co/HauhauCS/Qwen3.5-9B-Uncensored-HauhauCS-Aggressive)
- [T8 abliterated diffusion GGUFs](https://huggingface.co/t8star/flux.1-dev-abliterated-V2-GGUF), [abliterated FLUX component bundle](https://huggingface.co/georgesung/flux.1-dev-abliterated-merged)
- [Standard FLUX.3 Base GGUF](https://huggingface.co/leejet/flux-3-image-klein-base-GGUF), [FLUX.3 TE modification scope](https://huggingface.co/hellmans/FLUX-3-Image-Klein-TE-Uncensored-GGUF)
- [NSFW Wan E14 checkpoint](https://huggingface.co/NSFW-API/NSFW_Wan_1.3b), [NSFW Wan UMT5](https://huggingface.co/NSFW-API/NSFW-Wan-UMT5-XXL), [Wan 2.1 components](https://huggingface.co/Comfy-Org/Wan_2.1_ComfyUI_repackaged)
- [ACE-Step GGUFs](https://huggingface.co/Serveurperso/ACE-Step-1.5-GGUF), [native ACE-Step engine](https://github.com/ServeurpersoCom/acestep.cpp), [native diffusion engine](https://github.com/leejet/stable-diffusion.cpp)
