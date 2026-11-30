param(
    [Parameter(Mandatory = $true)]
    [string]$ScriptPath,

    [Parameter(Mandatory = $true)]
    [string]$LogPath
)

$ErrorActionPreference = 'Continue'

$logDir = Split-Path -Parent $LogPath
if ($logDir -and -not (Test-Path -LiteralPath $logDir)) {
    New-Item -ItemType Directory -Force -Path $logDir | Out-Null
}

$errorPattern = '(?i)(\[ERROR\]|\[BUILD FAILED\]|\bCMake Error\b|\bfatal(?:\s+error)?\s*:|\berror(?:\s+[A-Z]+\d+|\s+#\d+[-A-Z]*)?\s*:|\bninja:\s*(?:error|fatal|build stopped)\b|^FAILED:\s|\bMSB\d+\b.*\berror\b|\bis not recognized as an internal or external command\b)'
$warnPattern  = '(?i)(\[WARN(?:ING)?\]|\bCMake Warning\b|\bwarning(?:\s+[A-Z]+\d+|\s+#\d+[-A-Z]*)?\s*:|^--\s*Warning:|\bWARN\s*:)'

$extraArgs = @()
if ($env:LAIS_BUILD_ARGS) {
    $extraArgs = @($env:LAIS_BUILD_ARGS -split '\s+' | Where-Object { $_ -ne '' })
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$writer = New-Object System.IO.StreamWriter($LogPath, $false, $utf8NoBom)
$writer.AutoFlush = $true

try {
    & cmd.exe /d /c call $ScriptPath @extraArgs --no-pause 2>&1 | ForEach-Object {
        if ($_ -is [System.Management.Automation.ErrorRecord]) {
            if ($_.TargetObject -is [string]) {
                $line = $_.TargetObject
            } elseif ($_.Exception -and $_.Exception.Message -and $_.Exception.Message -ne 'System.Management.Automation.RemoteException') {
                $line = $_.Exception.Message
            } else {
                $line = ''
            }
        } else {
            $line = [string]$_
        }

        $writer.WriteLine($line)

        if ($line -match $errorPattern) {
            Write-Host $line -ForegroundColor Red
        } elseif ($line -match $warnPattern) {
            Write-Host $line -ForegroundColor Yellow
        } else {
            Write-Host $line
        }
    }
} finally {
    $writer.Close()
}
