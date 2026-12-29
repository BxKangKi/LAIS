@echo off
REM ==============================================================================
REM LAIS (Local AI Studio) v3.9.4 - Single Static Windows x64 Builder & Packager
REM ------------------------------------------------------------------------------
REM Stores ALL build caches & artifacts under .\build\ (engines, cache, obj,
REM LAIS.exe, lais.zip, build.log) and installs runtime files into %LAIS_DIR%.
REM
REM Options:
REM   --rebuild / --force : Force rebuild of C++ inference engines and LAIS.exe
REM   --lais-only         : Skip C++ inference engine builds; build only LAIS.exe
REM   --no-pause          : Exit without waiting for key press
REM ==============================================================================

setlocal EnableDelayedExpansion
set "EXIT_CODE=0"

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
cd /d "%SCRIPT_DIR%"

REM Keep ALL build outputs, caches, and engine build trees inside .\build\
set "BUILD_OUT_DIR=%SCRIPT_DIR%\build"
set "BUILD_CACHE_DIR=%BUILD_OUT_DIR%\cache"
set "BUILD_TMP_DIR=%BUILD_CACHE_DIR%\tmp"
set "ENGINES_DIR=%BUILD_OUT_DIR%\engines"
set "BUILD_LOG=%BUILD_OUT_DIR%\build.log"
REM Clean distributable release root: build\LAIS\{LAIS.exe, bin\, lang\}
set "DIST_DIR=%BUILD_OUT_DIR%\LAIS"
set "OUT_BIN=%DIST_DIR%\LAIS.exe"
set "BIN_DIR=%DIST_DIR%\bin"
set "LANG_DIR=%DIST_DIR%\lang"

REM User runtime data root defaults to %USERPROFILE%\LAIS
if "%LAIS_DIR%"=="" set "LAIS_DIR=%USERPROFILE%\LAIS"
set "CONFIGS_DIR=%LAIS_DIR%\configs"
set "DATA_DIR=%LAIS_DIR%\cache\data"
set "CHATS_DIR=%LAIS_DIR%\chats"
set "MODELS_DIR=%LAIS_DIR%\models"
set "OUTPUTS_DIR=%LAIS_DIR%\outputs"
set "LOGS_DIR=%LAIS_DIR%\logs"

set "FORCE_REBUILD=0"
set "LAIS_ONLY=0"
set "NO_PAUSE=0"

:parse_args
if "%~1"=="" goto args_done
if /I "%~1"=="--rebuild" set "FORCE_REBUILD=1"
if /I "%~1"=="--force" set "FORCE_REBUILD=1"
if /I "%~1"=="--lais-only" set "LAIS_ONLY=1"
if /I "%~1"=="--no-pause" set "NO_PAUSE=1"
shift
goto parse_args
:args_done

if not exist "%BUILD_OUT_DIR%" mkdir "%BUILD_OUT_DIR%"
if not defined LAIS_LOGGING_ACTIVE (
    set "LAIS_LOGGING_ACTIVE=1"
    set "LAIS_BUILD_ARGS=%*"
    if exist "%BUILD_OUT_DIR%\.exitcode" del /Q "%BUILD_OUT_DIR%\.exitcode"
    if exist "%SCRIPT_DIR%\tools\run_with_log.ps1" (
        powershell -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%SCRIPT_DIR%\tools\run_with_log.ps1" -ScriptPath "%~f0" -LogPath "%BUILD_LOG%"
    ) else (
        powershell -NoLogo -NoProfile -NonInteractive -Command "& { $ErrorActionPreference = 'Continue'; & cmd.exe /d /c call '%~f0' %* --no-pause 2>&1 | ForEach-Object { \"$_\" } | Tee-Object -FilePath '%BUILD_LOG%' }"
    )
    set "WRAP_RC=1"
    if exist "%BUILD_OUT_DIR%\.exitcode" (
        set /p WRAP_RC=<"%BUILD_OUT_DIR%\.exitcode"
        del /Q "%BUILD_OUT_DIR%\.exitcode" 2>NUL
    )
    echo [LOG] Build log saved to: %BUILD_LOG%
    echo.
    if "%NO_PAUSE%"=="0" pause
    endlocal & exit /b !WRAP_RC!
)

set "BUILD_JOBS=%NUMBER_OF_PROCESSORS%"
if "%BUILD_JOBS%"=="" set "BUILD_JOBS=8"
if %BUILD_JOBS% GTR 16 set "BUILD_JOBS=16"
if %BUILD_JOBS% LSS 2 set "BUILD_JOBS=2"

if not exist "%LAIS_DIR%" mkdir "%LAIS_DIR%"
if not exist "%CONFIGS_DIR%" mkdir "%CONFIGS_DIR%"
if not exist "%CHATS_DIR%" mkdir "%CHATS_DIR%"
if not exist "%MODELS_DIR%" mkdir "%MODELS_DIR%"
if not exist "%OUTPUTS_DIR%" mkdir "%OUTPUTS_DIR%"
if not exist "%LOGS_DIR%" mkdir "%LOGS_DIR%"
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%"
if not exist "%BIN_DIR%" mkdir "%BIN_DIR%"
if not exist "%LANG_DIR%" mkdir "%LANG_DIR%"
if not exist "%ENGINES_DIR%" mkdir "%ENGINES_DIR%"
if not exist "%BUILD_TMP_DIR%" mkdir "%BUILD_TMP_DIR%"
if not exist "%BUILD_OUT_DIR%\obj" mkdir "%BUILD_OUT_DIR%\obj"

REM Upgrade older model/engine catalogs once, preserving backups and user settings.
if exist "%SCRIPT_DIR%\tools\update_configs.ps1" (
    powershell -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%SCRIPT_DIR%\tools\update_configs.ps1" -Source "%SCRIPT_DIR%\configs" -Destination "%CONFIGS_DIR%"
    if errorlevel 1 goto :fail
)

REM Stage UI language packs into release lang\ folder next to LAIS.exe
for %%l in (en-us.lang ko-kr.lang) do (
    if exist "%SCRIPT_DIR%\lang\%%l" copy /Y "%SCRIPT_DIR%\lang\%%l" "%LANG_DIR%\%%l" >NUL
)
REM Seed user configs under %USERPROFILE%\LAIS\configs only when missing
for %%c in (settings.json sources.json models.json) do (
    if not exist "%CONFIGS_DIR%\%%c" (
        if exist "%SCRIPT_DIR%\configs\%%c" copy /Y "%SCRIPT_DIR%\configs\%%c" "%CONFIGS_DIR%\%%c" >NUL
    )
)


set "SOURCES_JSON=%CONFIGS_DIR%\sources.json"
if not exist "%SOURCES_JSON%" set "SOURCES_JSON=%SCRIPT_DIR%\configs\sources.json"

for /f "usebackq tokens=*" %%i in (`powershell -NoLogo -NoProfile -NonInteractive -Command "(Get-Content -Raw -Encoding UTF8 '%SOURCES_JSON%' | ConvertFrom-Json).llama_cpp_repo"`) do set "LLAMA_REPO=%%i"
for /f "usebackq tokens=*" %%i in (`powershell -NoLogo -NoProfile -NonInteractive -Command "(Get-Content -Raw -Encoding UTF8 '%SOURCES_JSON%' | ConvertFrom-Json).stable_diffusion_cpp_repo"`) do set "SD_REPO=%%i"
for /f "usebackq tokens=*" %%i in (`powershell -NoLogo -NoProfile -NonInteractive -Command "(Get-Content -Raw -Encoding UTF8 '%SOURCES_JSON%' | ConvertFrom-Json).stable_diffusion_cpp_tag"`) do set "SD_TAG=%%i"
for /f "usebackq tokens=*" %%i in (`powershell -NoLogo -NoProfile -NonInteractive -Command "(Get-Content -Raw -Encoding UTF8 '%SOURCES_JSON%' | ConvertFrom-Json).acestep_cpp_repo"`) do set "ACE_REPO=%%i"

echo ==============================================================================
echo  LAIS (Local AI Studio) v3.9.4 - Single Static Windows x64 Builder ^& Packager
echo ==============================================================================

set "VS_PATH="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "!VSWHERE!" (
    REM Prefer VS 2022 (v17) for CUDA 13.0 cudafe++ compatibility; fall back to latest VS.
    for /f "usebackq tokens=*" %%i in (`powershell -NoLogo -NoProfile -NonInteractive -Command "& '!VSWHERE!' -version '[17.0,18.0)' -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do (
        set "VS_PATH=%%i"
    )
    if not defined VS_PATH (
        for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%i"
        )
    )
)

set "VCVARS_VER_ARG="
if defined VS_PATH if exist "!VS_PATH!\VC\Tools\MSVC" (
    REM Prefer side-by-side MSVC v143 (14.4x / 14.3x) so CUDA 13.0 cudafe++ does not crash on VS 18.
    for /f "delims=" %%v in ('dir /b /ad /o-n "!VS_PATH!\VC\Tools\MSVC\14.4*" 2^>NUL') do (
        if not defined VCVARS_VER_ARG set "VCVARS_VER_ARG=-vcvars_ver=%%v"
    )
    if not defined VCVARS_VER_ARG (
        for /f "delims=" %%v in ('dir /b /ad /o-n "!VS_PATH!\VC\Tools\MSVC\14.3*" 2^>NUL') do (
            if not defined VCVARS_VER_ARG set "VCVARS_VER_ARG=-vcvars_ver=%%v"
        )
    )
)

where cl.exe >NUL 2>&1
if errorlevel 1 (
    if defined VS_PATH (
        if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
            if defined VCVARS_VER_ARG (
                echo [1/5] Initializing Visual Studio x64 Developer Environment ^(!VCVARS_VER_ARG!^)...
                call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" !VCVARS_VER_ARG! >NUL
            ) else (
                echo [1/5] Initializing Visual Studio x64 Developer Environment...
                call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >NUL
            )
        )
    )
)

set "HAS_CUDA=0"
set "CUDA_CMAKE_FLAGS="
where nvcc.exe >NUL 2>&1
if errorlevel 1 (
    if defined CUDA_PATH (
        if exist "%CUDA_PATH%\bin\nvcc.exe" set "PATH=%CUDA_PATH%\bin;!PATH!"
    )
)
where nvcc.exe >NUL 2>&1
if errorlevel 1 (
    echo [2/5] CUDA nvcc.exe not detected in PATH; building with CPU fallback ^(or existing engines^).
    goto :cuda_done
)
set "HAS_CUDA=1"
set "NVCC_EXE="
for /f "usebackq tokens=*" %%n in (`where nvcc.exe 2^>NUL`) do (
    if "!NVCC_EXE!"=="" set "NVCC_EXE=%%n"
)
set "NVCC_CMAKE=!NVCC_EXE:\=/!"
set "GPU_ARCH="
for /f "usebackq tokens=*" %%g in (`powershell -NoLogo -NoProfile -NonInteractive -Command "$out = (& nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>$null | Select-Object -First 1); if ($out -and $out -match '([0-9]+)\.([0-9]+)') { $matches[1] + $matches[2] }"`) do (
    set "GPU_ARCH=%%g"
)
if "!GPU_ARCH!"=="" set "GPU_ARCH=native"
set "NVCC_APPEND_FLAGS=-diag-suppress=221 -diag-suppress=177 -diag-suppress=550"
set "NVCC_THREADS=2"
set "CUDA_CMAKE_FLAGS=-DCMAKE_CUDA_ARCHITECTURES=!GPU_ARCH! -DCMAKE_CUDA_FLAGS=-allow-unsupported-compiler"
if defined NVCC_CMAKE set "CUDACXX=!NVCC_CMAKE!"
echo [2/5] Detected NVIDIA CUDA Toolkit (GPU Arch: !GPU_ARCH!)
:cuda_done

if "%LAIS_ONLY%"=="1" goto :skip_engines

REM Auto-detect git.exe in common install locations if not already in PATH.
where git.exe >NUL 2>&1
if errorlevel 1 (
    set "GIT_ADDED=0"
    for %%d in (
        "%ProgramFiles%\Git\cmd"
        "%ProgramFiles%\Git\bin"
        "%ProgramFiles(x86)%\Git\cmd"
        "%LocalAppData%\Programs\Git\cmd"
        "!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd"
    ) do (
        if "!GIT_ADDED!"=="0" if exist "%%~d\git.exe" (
            set "PATH=%%~d;!PATH!"
            set "GIT_ADDED=1"
        )
    )
)

REM Auto-detect cmake.exe and ninja.exe (Visual Studio bundled Ninja bypasses MSBuild CUDA toolset issues).
where cmake.exe >NUL 2>&1
if errorlevel 1 (
    set "CMAKE_ADDED=0"
    for %%d in (
        "%ProgramFiles%\CMake\bin"
        "%ProgramFiles(x86)%\CMake\bin"
        "!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    ) do (
        if "!CMAKE_ADDED!"=="0" if exist "%%~d\cmake.exe" (
            set "PATH=%%~d;!PATH!"
            set "CMAKE_ADDED=1"
        )
    )
)
where ninja.exe >NUL 2>&1
if errorlevel 1 (
    set "NINJA_ADDED=0"
    for %%d in (
        "!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
        "%ProgramFiles%\Ninja"
    ) do (
        if "!NINJA_ADDED!"=="0" if exist "%%~d\ninja.exe" (
            set "PATH=%%~d;!PATH!"
            set "NINJA_ADDED=1"
        )
    )
)
set "CMAKE_GEN_FLAGS="
where ninja.exe >NUL 2>&1
if not errorlevel 1 (
    set "CMAKE_GEN_FLAGS=-G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl"
    echo [INFO] Using Ninja generator with MSVC + CUDA ^(bypasses MSBuild CUDA toolset issues^).
)

echo [3/5] Building C++ AI Inference Engines in "%ENGINES_DIR%" (Jobs: %BUILD_JOBS%)...

set "LLAMA_DIR=%ENGINES_DIR%\llama.cpp"
set "BUILD_LLAMA=%FORCE_REBUILD%"
if "%FORCE_REBUILD%"=="0" (
    if not exist "!LLAMA_DIR!\build\bin\Release\llama-server.exe" if not exist "!LLAMA_DIR!\build\bin\llama-server.exe" if not exist "%BIN_DIR%\llama-server.exe" (
        set "BUILD_LLAMA=1"
    )
)

set "SD_DIR=%ENGINES_DIR%\stable-diffusion.cpp"
set "BUILD_SD=%FORCE_REBUILD%"
if "%FORCE_REBUILD%"=="0" (
    if not exist "!SD_DIR!\build\bin\Release\sd-cli.exe" if not exist "!SD_DIR!\build\bin\sd-cli.exe" if not exist "%BIN_DIR%\sd-cli.exe" (
        set "BUILD_SD=1"
    )
)

set "ACE_DIR=%ENGINES_DIR%\acestep.cpp"
set "BUILD_ACE=%FORCE_REBUILD%"
if "%FORCE_REBUILD%"=="0" (
    call :ace_pair_ready "!ACE_DIR!"
    if errorlevel 1 (
        call :ace_bin_ready "%BIN_DIR%"
        if errorlevel 1 set "BUILD_ACE=1"
    )
)

set "NEED_ENGINES=0"
if "!BUILD_LLAMA!"=="1" set "NEED_ENGINES=1"
if "!BUILD_SD!"=="1" set "NEED_ENGINES=1"
if "!BUILD_ACE!"=="1" set "NEED_ENGINES=1"

if "!NEED_ENGINES!"=="1" (
    where git.exe >NUL 2>&1
    if errorlevel 1 (
        echo [ERROR] 'git' was not found in PATH or standard installation folders.
        echo         Install Git for Windows: winget install --id Git.Git -e --source winget
        echo         Then reopen the terminal and re-run build.bat.
        echo         ^(Or run "build.bat --lais-only" to compile only LAIS.exe.^)
        goto :fail
    )
    where cmake.exe >NUL 2>&1
    if errorlevel 1 (
        echo [ERROR] 'cmake' was not found in PATH or standard installation folders.
        echo         Install CMake or Visual Studio C++ CMake tools, then re-run build.bat.
        echo         ^(Or run "build.bat --lais-only" to compile only LAIS.exe.^)
        goto :fail
    )
) else (
    echo   -^> Reusing already-built inference engines ^(use --rebuild to recompile engines^).
)

REM Enable Windows long paths for all git operations (including nested submodules like cutlass).
set "GIT_CONFIG_COUNT=1"
set "GIT_CONFIG_KEY_0=core.longpaths"
set "GIT_CONFIG_VALUE_0=true"

if "!BUILD_LLAMA!"=="1" (
    if not exist "!LLAMA_DIR!\.git" (
        if exist "!LLAMA_DIR!" rmdir /S /Q "!LLAMA_DIR!"
        git -c core.longpaths=true clone "!LLAMA_REPO!" "!LLAMA_DIR!"
        if errorlevel 1 goto :fail
    ) else (
        git -C "!LLAMA_DIR!" config core.longpaths true
        git -C "!LLAMA_DIR!" fetch origin master
        if errorlevel 1 goto :fail
        git -C "!LLAMA_DIR!" reset --hard origin/master
        if errorlevel 1 goto :fail
    )
    if "%HAS_CUDA%"=="1" (set "GGML_CUDA_OPT=-DGGML_CUDA=ON") else (set "GGML_CUDA_OPT=-DGGML_CUDA=OFF")
    if exist "!LLAMA_DIR!\build\CMakeCache.txt" del /Q "!LLAMA_DIR!\build\CMakeCache.txt"
    if exist "!LLAMA_DIR!\build\CMakeFiles" rmdir /S /Q "!LLAMA_DIR!\build\CMakeFiles"
    cmake -S "!LLAMA_DIR!" -B "!LLAMA_DIR!\build" !CMAKE_GEN_FLAGS! -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc /wd4267 /wd4244" !GGML_CUDA_OPT! -DBUILD_SHARED_LIBS=OFF -DLLAMA_CURL=OFF -DLLAMA_BUILD_TESTS=OFF -DLLAMA_BUILD_EXAMPLES=OFF -DLLAMA_BUILD_SERVER=ON !CUDA_CMAKE_FLAGS!
    if errorlevel 1 goto :fail
    cmake --build "!LLAMA_DIR!\build" --config Release --target llama-server llama-cli -j %BUILD_JOBS%
    if errorlevel 1 goto :fail
)

if "!BUILD_SD!"=="1" (
    if not exist "!SD_DIR!\.git" (
        if exist "!SD_DIR!" rmdir /S /Q "!SD_DIR!"
        git -c core.longpaths=true clone --depth 1 --branch !SD_TAG! --recurse-submodules "!SD_REPO!" "!SD_DIR!"
        if errorlevel 1 (
            if exist "!SD_DIR!" rmdir /S /Q "!SD_DIR!"
            git -c core.longpaths=true clone --depth 1 --recurse-submodules "!SD_REPO!" "!SD_DIR!"
            if errorlevel 1 goto :fail
        )
    ) else (
        git -C "!SD_DIR!" config core.longpaths true
        git -C "!SD_DIR!" fetch --depth 1 origin tag !SD_TAG!
        if errorlevel 1 goto :fail
        git -C "!SD_DIR!" checkout -f !SD_TAG!
        if errorlevel 1 goto :fail
        git -C "!SD_DIR!" submodule sync --recursive
        git -c core.longpaths=true -C "!SD_DIR!" submodule update --init --recursive --force
        if errorlevel 1 (
            echo [WARN] Existing stable-diffusion.cpp submodules were incomplete; re-cloning cleanly with long paths enabled...
            rmdir /S /Q "!SD_DIR!"
            git -c core.longpaths=true clone --depth 1 --branch !SD_TAG! --recurse-submodules "!SD_REPO!" "!SD_DIR!"
            if errorlevel 1 goto :fail
        )
    )
    if "%HAS_CUDA%"=="1" (set "SD_CUDA_OPT=-DSD_CUDA=ON") else (set "SD_CUDA_OPT=-DSD_CUDA=OFF")
    if exist "!SD_DIR!\build\CMakeCache.txt" del /Q "!SD_DIR!\build\CMakeCache.txt"
    if exist "!SD_DIR!\build\CMakeFiles" rmdir /S /Q "!SD_DIR!\build\CMakeFiles"
    cmake -S "!SD_DIR!" -B "!SD_DIR!\build" !CMAKE_GEN_FLAGS! -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHs /EHc- /wd4267 /wd4244" !SD_CUDA_OPT! -DSD_BUILD_SHARED_LIBS=OFF !CUDA_CMAKE_FLAGS!
    if errorlevel 1 goto :fail
    cmake --build "!SD_DIR!\build" --config Release -j %BUILD_JOBS%
    if errorlevel 1 goto :fail
)

if "!BUILD_ACE!"=="1" (
    if not exist "!ACE_DIR!\.git" (
        if exist "!ACE_DIR!" rmdir /S /Q "!ACE_DIR!"
        git -c core.longpaths=true clone --depth 1 --recurse-submodules "!ACE_REPO!" "!ACE_DIR!"
        if errorlevel 1 goto :fail
    ) else (
        REM Fetch the remote default branch even after a detached checkout.
        git -C "!ACE_DIR!" config core.longpaths true
        git -C "!ACE_DIR!" fetch --depth 1 origin HEAD
        if errorlevel 1 goto :fail
        git -C "!ACE_DIR!" checkout --detach --force FETCH_HEAD
        if errorlevel 1 goto :fail
        git -c core.longpaths=true -C "!ACE_DIR!" submodule update --init --recursive --force
        if errorlevel 1 goto :fail
    )
    if "%HAS_CUDA%"=="1" (set "ACE_CUDA_OPT=-DGGML_CUDA=ON") else (set "ACE_CUDA_OPT=-DGGML_CUDA=OFF")
    REM Discard stale executable layouts before linking the new pair.
    for %%n in (ace-lm ace-synth) do (
        for %%p in ("!ACE_DIR!\build\Release\%%n.exe" "!ACE_DIR!\build\%%n.exe" "!ACE_DIR!\build\bin\Release\%%n.exe" "!ACE_DIR!\build\bin\%%n.exe") do (
            if exist "%%~p" del /Q "%%~p"
        )
    )
    if exist "!ACE_DIR!\build\CMakeCache.txt" del /Q "!ACE_DIR!\build\CMakeCache.txt"
    if exist "!ACE_DIR!\build\CMakeFiles" rmdir /S /Q "!ACE_DIR!\build\CMakeFiles"
    cmake -S "!ACE_DIR!" -B "!ACE_DIR!\build" !CMAKE_GEN_FLAGS! -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc /wd4267 /wd4244" !ACE_CUDA_OPT! -DBUILD_SHARED_LIBS=OFF !CUDA_CMAKE_FLAGS!
    if errorlevel 1 goto :fail
    cmake --build "!ACE_DIR!\build" --config Release -j %BUILD_JOBS%
    if errorlevel 1 goto :fail
    call :ace_pair_ready "!ACE_DIR!"
    if errorlevel 1 (
        echo [ERROR] Rebuilt ACE-Step binaries must support --models, --request and --device.
        goto :fail
    )
)

for %%f in (
    "!LLAMA_DIR!\build\bin\Release\llama-server.exe"
    "!LLAMA_DIR!\build\bin\llama-server.exe"
    "!LLAMA_DIR!\build\bin\Release\llama-cli.exe"
    "!LLAMA_DIR!\build\bin\llama-cli.exe"
    "!SD_DIR!\build\bin\Release\sd-cli.exe"
    "!SD_DIR!\build\bin\sd-cli.exe"
    "!ACE_DIR!\build\Release\ace-lm.exe"
    "!ACE_DIR!\build\ace-lm.exe"
    "!ACE_DIR!\build\bin\Release\ace-lm.exe"
    "!ACE_DIR!\build\bin\ace-lm.exe"
    "!ACE_DIR!\build\Release\ace-synth.exe"
    "!ACE_DIR!\build\ace-synth.exe"
    "!ACE_DIR!\build\bin\Release\ace-synth.exe"
    "!ACE_DIR!\build\bin\ace-synth.exe"
) do (
    if exist "%%~f" copy /Y "%%~f" "%BIN_DIR%\" >NUL
)
for %%d in ("!LLAMA_DIR!\build\bin\Release\*.dll" "!LLAMA_DIR!\build\bin\*.dll" "!SD_DIR!\build\bin\Release\*.dll" "!SD_DIR!\build\bin\*.dll" "!ACE_DIR!\build\Release\*.dll" "!ACE_DIR!\build\bin\Release\*.dll") do (
    if exist "%%~d" copy /Y "%%~d" "%BIN_DIR%\" >NUL
)

:skip_engines

REM Ensure static WebView2 SDK (WebView2.h + WebView2LoaderStatic.lib) is cached under .\build\cache\webview2_sdk
set "WV2_CACHE=%BUILD_CACHE_DIR%\webview2_sdk"
set "WV2_INC=%WV2_CACHE%\pkg\build\native\include"
set "WV2_LIB=%WV2_CACHE%\pkg\build\native\x64\WebView2LoaderStatic.lib"
if not exist "%WV2_LIB%" if exist "%LAIS_DIR%\cache\webview2_sdk\pkg\build\native\x64\WebView2LoaderStatic.lib" (
    xcopy /E /I /Q /Y "%LAIS_DIR%\cache\webview2_sdk" "%WV2_CACHE%" >NUL
)
if not exist "%WV2_LIB%" (
    echo [INFO] Caching Microsoft.Web.WebView2 static SDK under build\cache\webview2_sdk...
    powershell -NoLogo -NoProfile -NonInteractive -Command ^
        "try { " ^
        "  $dir = '%WV2_CACHE%'; New-Item -ItemType Directory -Force -Path $dir | Out-Null; " ^
        "  $zip = Join-Path $dir 'webview2.zip'; $pkg = Join-Path $dir 'pkg'; " ^
        "  [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; " ^
        "  Invoke-WebRequest -UseBasicParsing -Uri 'https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2' -OutFile $zip; " ^
        "  if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }; " ^
        "  Expand-Archive -Path $zip -DestinationPath $pkg -Force; " ^
        "  Remove-Item -Force $zip -ErrorAction SilentlyContinue; " ^
        "} catch { Write-Host '[WARN] Could not fetch WebView2 static SDK; building CLI-capable fallback.' }"
)

echo [4/5] Statically compiling ^& linking single build\LAIS.exe (C++20 /MT /LTCG)...
set "RAW_BIN=%BUILD_OUT_DIR%\LAIS.raw.exe"

set "APP_RES="
where cl.exe >NUL 2>&1
if not errorlevel 1 (
    if exist "%SCRIPT_DIR%\src\lais.rc" (
        where rc.exe >NUL 2>&1
        if not errorlevel 1 (
            rc.exe /nologo /I"%SCRIPT_DIR%\src" /fo "%BUILD_OUT_DIR%\obj\lais.res" "%SCRIPT_DIR%\src\lais.rc"
            if not errorlevel 1 set "APP_RES=%BUILD_OUT_DIR%\obj\lais.res"
        )
    )
    if exist "%WV2_INC%\WebView2.h" if exist "%WV2_LIB%" (
        cl.exe /nologo /std:c++20 /O2 /Oi /GL /MT /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /EHsc /utf-8 /MP /W3 /DLAIS_HAS_WEBVIEW2=1 ^
            /I"%SCRIPT_DIR%\src" /I"%WV2_INC%" ^
            "%SCRIPT_DIR%\src\common.cpp" ^
            "%SCRIPT_DIR%\src\telemetry.cpp" ^
            "%SCRIPT_DIR%\src\python_runtime.cpp" ^
            "%SCRIPT_DIR%\src\coordinator.cpp" ^
            "%SCRIPT_DIR%\src\local_bridge.cpp" ^
            "%SCRIPT_DIR%\src\engine_manager.cpp" ^
            "%SCRIPT_DIR%\src\win_desktop.cpp" ^
            "%SCRIPT_DIR%\src\main.cpp" ^
            "%SCRIPT_DIR%\src\line_editor.cpp" ^
            /Fo"%BUILD_OUT_DIR%\obj\\" /Fe:"%RAW_BIN%" ^
            /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /LTCG /OPT:REF /OPT:ICF ^
            !APP_RES! "%WV2_LIB%" ws2_32.lib psapi.lib advapi32.lib user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib shlwapi.lib dwmapi.lib version.lib
    ) else (
        cl.exe /nologo /std:c++20 /O2 /Oi /GL /MT /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /EHsc /utf-8 /MP /W3 ^
            /I"%SCRIPT_DIR%\src" ^
            "%SCRIPT_DIR%\src\common.cpp" ^
            "%SCRIPT_DIR%\src\telemetry.cpp" ^
            "%SCRIPT_DIR%\src\python_runtime.cpp" ^
            "%SCRIPT_DIR%\src\coordinator.cpp" ^
            "%SCRIPT_DIR%\src\local_bridge.cpp" ^
            "%SCRIPT_DIR%\src\engine_manager.cpp" ^
            "%SCRIPT_DIR%\src\win_desktop.cpp" ^
            "%SCRIPT_DIR%\src\main.cpp" ^
            "%SCRIPT_DIR%\src\line_editor.cpp" ^
            /Fo"%BUILD_OUT_DIR%\obj\\" /Fe:"%RAW_BIN%" ^
            /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /LTCG /OPT:REF /OPT:ICF ^
            !APP_RES! ws2_32.lib psapi.lib advapi32.lib user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib shlwapi.lib dwmapi.lib version.lib
    )
    if errorlevel 1 goto :fail
) else (
    where g++.exe >NUL 2>&1
    if not errorlevel 1 (
        if exist "%SCRIPT_DIR%\src\lais.rc" (
            where windres.exe >NUL 2>&1
            if not errorlevel 1 (
                windres.exe "%SCRIPT_DIR%\src\lais.rc" -O coff -o "%BUILD_OUT_DIR%\obj\lais.res"
                if not errorlevel 1 set "APP_RES=%BUILD_OUT_DIR%\obj\lais.res"
            )
        )
        g++.exe -std=c++20 -O3 -flto -static -mwindows -DNDEBUG -pthread -I"%SCRIPT_DIR%\src" ^
            "%SCRIPT_DIR%\src\common.cpp" ^
            "%SCRIPT_DIR%\src\telemetry.cpp" ^
            "%SCRIPT_DIR%\src\python_runtime.cpp" ^
            "%SCRIPT_DIR%\src\coordinator.cpp" ^
            "%SCRIPT_DIR%\src\local_bridge.cpp" ^
            "%SCRIPT_DIR%\src\engine_manager.cpp" ^
            "%SCRIPT_DIR%\src\win_desktop.cpp" ^
            "%SCRIPT_DIR%\src\main.cpp" ^
            "%SCRIPT_DIR%\src\line_editor.cpp" !APP_RES! ^
            -o "%RAW_BIN%" -lws2_32 -lpsapi -ladvapi32 -luser32 -lgdi32 -lshell32 -lole32 -loleaut32 -lshlwapi -ldwmapi -lversion
        if errorlevel 1 goto :fail
    ) else (
        echo [ERROR] Neither MSVC ^(cl.exe^) nor MinGW-w64 ^(g++.exe^) was found in PATH.
        goto :fail
    )
)

if not exist "%RAW_BIN%" (
    echo [ERROR] Expected compiled binary not found: %RAW_BIN%
    goto :fail
)

copy /Y "%RAW_BIN%" "%OUT_BIN%" >NUL
del /Q "%RAW_BIN%" 2>NUL

set "LAIS_VERSION=3.9.4"
set "LAIS_ARCH=amd64"
if /I "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "LAIS_ARCH=arm64"
if /I "%PROCESSOR_ARCHITECTURE%"=="x86" set "LAIS_ARCH=x86"
if /I "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "LAIS_ARCH=amd64"
if /I "%PROCESSOR_ARCHITEW6432%"=="ARM64" set "LAIS_ARCH=arm64"
set "BUILD_ZIP=%BUILD_OUT_DIR%\LAIS-release-%LAIS_VERSION%-windows-%LAIS_ARCH%.zip"
echo [5/5] Packaging clean release bundle (LAIS\LAIS.exe, LAIS\bin, LAIS\lang) into "%BUILD_ZIP%"...
powershell -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%SCRIPT_DIR%\tools\package_bundle.ps1" -Mode zip -DistDir "%DIST_DIR%" -BinDir "%BIN_DIR%" -LangDir "%LANG_DIR%" -OutBin "%OUT_BIN%" -CacheTmpDir "%BUILD_TMP_DIR%" -ScriptDir "%SCRIPT_DIR%" -BuildZip "%BUILD_ZIP%"
if errorlevel 1 goto :fail

echo ==============================================================================
echo [BUILD ^& RELEASE PACKAGE COMPLETE]
echo   * Release Folder  : %DIST_DIR%\{LAIS.exe, bin\, lang\}
echo   * User Data Root  : %LAIS_DIR%\{configs, models, outputs, chats, memory, workspaces, cache, logs}
echo   * Release ZIP     : %BUILD_ZIP%
echo ==============================================================================
set "EXIT_CODE=0"
goto :finish

:fail
set "EXIT_CODE=1"
echo.
echo ==============================================================================
echo [BUILD FAILED] Please review the error messages above.
if "%HAS_CUDA%"=="1" if not defined VCVARS_VER_ARG (
    echo   * Tip: CUDA 13.0 cudafe++ crashes on VS 18 ^(MSVC 14.5x^).
    echo     In Visual Studio Installer -^> Modify -^> Individual Components, install:
    echo       "MSVC v143 - VS 2022 C++ x64/x86 build tools ^(Latest^)"
    echo     Then re-run build.bat ^(it will automatically select v143^).
)
echo ==============================================================================

:finish
if defined LAIS_LOGGING_ACTIVE >"%BUILD_OUT_DIR%\.exitcode" echo %EXIT_CODE%
if "%NO_PAUSE%"=="0" (
    echo.
    pause
)
endlocal & exit /b %EXIT_CODE%

:ace_pair_ready
setlocal EnableDelayedExpansion
set "ACE_PROBE_LOG=%BUILD_TMP_DIR%\ace-build-help.txt"
for %%n in (ace-lm ace-synth) do (
    set "ACE_PROBE_BIN="
    REM Keep the same candidate precedence as the installation loop.
    for %%p in ("%~1\build\Release\%%n.exe" "%~1\build\%%n.exe" "%~1\build\bin\Release\%%n.exe" "%~1\build\bin\%%n.exe") do (
        if exist "%%~p" set "ACE_PROBE_BIN=%%~p"
    )
    if not defined ACE_PROBE_BIN (
        endlocal
        exit /b 1
    )
    "!ACE_PROBE_BIN!" --help >"!ACE_PROBE_LOG!" 2>&1
    for %%o in (--models --request --device) do (
        findstr /L /C:"%%o" "!ACE_PROBE_LOG!" >NUL
        if errorlevel 1 (
            del /Q "!ACE_PROBE_LOG!" 2>NUL
            endlocal
            exit /b 1
        )
    )
)
del /Q "!ACE_PROBE_LOG!" 2>NUL
endlocal
exit /b 0

:ace_bin_ready
setlocal EnableDelayedExpansion
set "ACE_PROBE_LOG=%BUILD_TMP_DIR%\ace-bin-help.txt"
for %%n in (ace-lm ace-synth) do (
    if not exist "%~1\%%n.exe" (
        endlocal
        exit /b 1
    )
    "%~1\%%n.exe" --help >"!ACE_PROBE_LOG!" 2>&1
    for %%o in (--models --request --device) do (
        findstr /L /C:"%%o" "!ACE_PROBE_LOG!" >NUL
        if errorlevel 1 (
            del /Q "!ACE_PROBE_LOG!" 2>NUL
            endlocal
            exit /b 1
        )
    )
)
del /Q "!ACE_PROBE_LOG!" 2>NUL
endlocal
exit /b 0
