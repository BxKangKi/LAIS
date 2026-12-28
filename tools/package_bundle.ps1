param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('embed', 'zip')]
    [string]$Mode,

    [string]$DistDir = '',
    [string]$BinDir = '',
    [string]$LangDir = '',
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
    Write-Host "  -> Skipping binary embedding (external engines live in LAIS\bin\)."
    exit 0
}

if ($Mode -eq 'zip') {
    New-Item -ItemType Directory -Force -Path $CacheTmpDir | Out-Null
    $stageRoot = Join-Path $CacheTmpDir 'lais_release_stage'
    $stage = Join-Path $stageRoot 'LAIS'

    if (Test-Path -LiteralPath $stageRoot) {
        Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue
    }

    New-Item -ItemType Directory -Force -Path (Join-Path $stage 'bin') | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $stage 'lang') | Out-Null

    if (-not (Test-Path -LiteralPath $OutBin)) {
        throw "Output binary not found: $OutBin"
    }
    Copy-Item -LiteralPath $OutBin -Destination (Join-Path $stage 'LAIS.exe') -Force

    if ($BinDir -and (Test-Path -LiteralPath $BinDir)) {
        Get-ChildItem -LiteralPath $BinDir -File |
            Where-Object { $_.Name -ine 'LAIS.exe' -and $_.Name -ne '.lais_bundle_stamp' } |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage 'bin') -Force }
    }

    $srcLang = if ($LangDir -and (Test-Path -LiteralPath $LangDir)) { $LangDir } elseif ($ScriptDir) { Join-Path $ScriptDir 'lang' } else { '' }
    if ($srcLang -and (Test-Path -LiteralPath $srcLang)) {
        Get-ChildItem -LiteralPath $srcLang -File -Filter '*.lang' |
            ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage 'lang') -Force }
    }

    if (Test-Path -LiteralPath $BuildZip) {
        Remove-Item -LiteralPath $BuildZip -Force
    }
    Compress-Archive -Path $stage -DestinationPath $BuildZip -Force
    if ($RootZip -and ($BuildZip -ine $RootZip)) {
        Copy-Item -LiteralPath $BuildZip -Destination $RootZip -Force
    }
    Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host "  -> Packaged clean release archive: $BuildZip (LAIS\LAIS.exe, LAIS\bin\, LAIS\lang\)"
    exit 0
}
