param(
    [Parameter(Mandatory = $true)]
    [string]$Source,
    [Parameter(Mandatory = $true)]
    [string]$Destination
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $Destination)) {
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
}

function Get-ConfigVersion {
    param(
        [string]$Content,
        [string]$Key
    )
    $pattern = '"' + [regex]::Escape($Key) + '"\s*:\s*([0-9]+)'
    $match = [regex]::Match($Content, $pattern)
    if ($match.Success) {
        return [int64]$match.Groups[1].Value
    }
    return [int64]0
}

$configs = @(
    @{ Name = 'models.json'; Key = 'catalog_version' },
    @{ Name = 'sources.json'; Key = 'engine_config_version' }
)

foreach ($cfg in $configs) {
    $seedPath = Join-Path $Source $cfg.Name
    $destPath = Join-Path $Destination $cfg.Name

    if (-not (Test-Path -LiteralPath $seedPath) -or -not (Test-Path -LiteralPath $destPath)) {
        continue
    }

    $seedFull = [IO.Path]::GetFullPath($seedPath)
    $destFull = [IO.Path]::GetFullPath($destPath)
    if ($seedFull -ieq $destFull) {
        continue
    }

    $seedText = [IO.File]::ReadAllText($seedFull, [Text.Encoding]::UTF8)
    $destText = [IO.File]::ReadAllText($destFull, [Text.Encoding]::UTF8)

    $seedVersion = Get-ConfigVersion -Content $seedText -Key $cfg.Key
    $destVersion = Get-ConfigVersion -Content $destText -Key $cfg.Key

    $needsRepair = $false
    if ($cfg.Name -eq 'models.json' -and $seedVersion -eq $destVersion) {
        if ($seedText.Contains('"llm_std_high"') -and -not $destText.Contains('"llm_std_high"')) {
            $needsRepair = $true
        } elseif (-not $seedText.Contains('587cfbf3dc3eb82a594366b0fc9a7d6d4ec1c5b3') -and
                  ($destText.Contains('587cfbf3dc3eb82a594366b0fc9a7d6d4ec1c5b3') -or $destText.Contains('LeeAeron/'))) {
            $needsRepair = $true
        }
    }

    if ($seedVersion -gt $destVersion -or $needsRepair) {
        $backupPath = "$destFull.pre-$seedVersion.bak"
        if (-not (Test-Path -LiteralPath $backupPath)) {
            Copy-Item -LiteralPath $destFull -Destination $backupPath -Force
        }
        Copy-Item -LiteralPath $seedFull -Destination $destFull -Force
        Write-Host "[INFO] Updated $($cfg.Name) ($destVersion -> $seedVersion; backup: $(Split-Path -Leaf $backupPath))"
    }
}

exit 0
