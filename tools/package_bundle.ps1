param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('embed', 'zip')]
    [string]$Mode,

    [string]$BinDir = '',
    [string]$OutBin = '',
    [string]$CacheTmpDir = '',
    [string]$ScriptDir = '',
    [string]$ConfigsDir = '',
    [string]$DataDir = '',
    [string]$BuildZip = '',
    [string]$RootZip = ''
)

$ErrorActionPreference = 'Stop'

if ($Mode -eq 'embed') {
    if (-not (Test-Path -LiteralPath $OutBin)) {
        throw "Output binary not found: $OutBin"
    }
    if (-not (Test-Path -LiteralPath $BinDir)) {
        exit 0
    }

    $items = @(Get-ChildItem -LiteralPath $BinDir |
        Where-Object { $_.Name -ine 'LAIS.exe' -and $_.Name -ne '.lais_bundle_stamp' } |
        Select-Object -ExpandProperty Name)

    if ($items.Count -eq 0) {
        Write-Host "  -> No extra engine/config items to embed; keeping standalone build\LAIS.exe"
        exit 0
    }

    New-Item -ItemType Directory -Force -Path $CacheTmpDir | Out-Null
    $tarPath = Join-Path $CacheTmpDir 'engines_bundle.tar.gz'
    if (Test-Path -LiteralPath $tarPath) {
        Remove-Item -LiteralPath $tarPath -Force
    }

    & tar.exe -czf $tarPath -C $BinDir @items
    if ($LASTEXITCODE -ne 0) {
        throw "tar.exe failed with exit code $LASTEXITCODE"
    }

    $offset = (Get-Item -LiteralPath $OutBin).Length
    $payload = [IO.File]::ReadAllBytes($tarPath)
    $trailerText = "`nLAIS_BUNDLE_V1|$offset|$($payload.Length)|END_LAIS_BUNDLE`n"
    $trailer = [Text.Encoding]::ASCII.GetBytes($trailerText)

    $fs = [IO.File]::Open($OutBin, [IO.FileMode]::Append, [IO.FileAccess]::Write)
    try {
        $fs.Write($payload, 0, $payload.Length)
        $fs.Write($trailer, 0, $trailer.Length)
    } finally {
        $fs.Close()
    }

    Remove-Item -LiteralPath $tarPath -Force -ErrorAction SilentlyContinue
    $mb = [Math]::Round($payload.Length / 1MB, 2)
    Write-Host "  -> Embedded $($items.Count) bundle item(s) ($mb MB compressed) into build\LAIS.exe"
    exit 0
}

if ($Mode -eq 'zip') {
    New-Item -ItemType Directory -Force -Path $CacheTmpDir | Out-Null
    $stageRoot = Join-Path $CacheTmpDir 'lais_win_stage'
    $stage = Join-Path $stageRoot 'lais'

    if (Test-Path -LiteralPath $stageRoot) {
        Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue
    }

    foreach ($sub in @('build', 'bin', 'configs', 'data', 'src')) {
        New-Item -ItemType Directory -Force -Path (Join-Path $stage $sub) | Out-Null
    }

    Copy-Item -LiteralPath $OutBin -Destination (Join-Path $stage 'build\LAIS.exe') -Force

    if (Test-Path -LiteralPath $BinDir) {
        Get-ChildItem -LiteralPath $BinDir -File |
            Where-Object { $_.Name -ine 'LAIS.exe' -and $_.Name -ne '.lais_bundle_stamp' } |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage 'bin') -Force }
    }

    if (Test-Path -LiteralPath $ConfigsDir) {
        Get-ChildItem -LiteralPath $ConfigsDir -File |
            Where-Object { $_.Extension -in @('.json', '.lang') } |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage 'configs') -Force }
    }


    $srcDir = Join-Path $ScriptDir 'src'
    if (Test-Path -LiteralPath $srcDir) {
        Get-ChildItem -LiteralPath $srcDir -File |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage 'src') -Force }
    }

    foreach ($dirName in @('tools', 'tests')) {
        $dirPath = Join-Path $ScriptDir $dirName
        if (Test-Path -LiteralPath $dirPath) {
            Copy-Item -LiteralPath $dirPath -Destination (Join-Path $stage $dirName) -Recurse -Force
        }
    }

    foreach ($fileName in @('build.bat', 'build.sh', 'CMakeLists.txt', 'README.md', 'MODEL_UPDATE_KO.md', 'LICENSE', '.gitignore')) {
        $fp = Join-Path $ScriptDir $fileName
        if (Test-Path -LiteralPath $fp) {
            Copy-Item -LiteralPath $fp -Destination $stage -Force
        }
    }

    if (Test-Path -LiteralPath $BuildZip) {
        Remove-Item -LiteralPath $BuildZip -Force
    }
    Compress-Archive -Path $stage -DestinationPath $BuildZip -Force
    if ($RootZip -and ($BuildZip -ine $RootZip)) {
        Copy-Item -LiteralPath $BuildZip -Destination $RootZip -Force
    }
    Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host "  -> Packaged $BuildZip"
    exit 0
}
