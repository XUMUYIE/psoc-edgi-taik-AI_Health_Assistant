param(
    [string]$InstallDir = "C:\health-cloud",
    [int]$Port = 80,
    [string]$UploadToken = "",
    [string]$TaskName = "HealthCloudReceiver"
)

$ErrorActionPreference = "Stop"

function Find-Python {
    $commands = @("py", "python")
    foreach ($cmd in $commands) {
        $found = Get-Command $cmd -ErrorAction SilentlyContinue
        if ($found) { return $found.Source }
    }
    throw "Python was not found. Install Python 3 first, then rerun this script."
}

$SourceDir = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Python = Find-Python
$DataDir = Join-Path $InstallDir "data"
$LogDir = Join-Path $InstallDir "logs"

New-Item -ItemType Directory -Force -Path $InstallDir, $DataDir, $LogDir | Out-Null

Copy-Item -LiteralPath (Join-Path $SourceDir "server.py") -Destination $InstallDir -Force
Copy-Item -LiteralPath (Join-Path $SourceDir "index.html") -Destination $InstallDir -Force
if (Test-Path -LiteralPath (Join-Path $SourceDir "assets")) {
    Copy-Item -LiteralPath (Join-Path $SourceDir "assets") -Destination $InstallDir -Recurse -Force
}

$Runner = Join-Path $InstallDir "run-health-cloud.ps1"
$OutLog = Join-Path $LogDir "server.out.log"
$ErrLog = Join-Path $LogDir "server.err.log"

@"
`$env:HEALTH_CLOUD_HOST = "0.0.0.0"
`$env:HEALTH_CLOUD_PORT = "$Port"
`$env:HEALTH_CLOUD_DATA_DIR = "$DataDir"
`$env:HEALTH_UPLOAD_TOKEN = "$UploadToken"
Set-Location "$InstallDir"
& "$Python" -u server.py 1>> "$OutLog" 2>> "$ErrLog"
"@ | Set-Content -LiteralPath $Runner -Encoding UTF8

if (Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue) {
    Unregister-ScheduledTask -TaskName $TaskName -Confirm:$false
}

$Action = New-ScheduledTaskAction `
    -Execute "powershell.exe" `
    -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$Runner`""
$Trigger = New-ScheduledTaskTrigger -AtStartup
$Principal = New-ScheduledTaskPrincipal -UserId "SYSTEM" -RunLevel Highest
$Settings = New-ScheduledTaskSettingsSet -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1)
Register-ScheduledTask -TaskName $TaskName -Action $Action -Trigger $Trigger -Principal $Principal -Settings $Settings | Out-Null

New-NetFirewallRule `
    -DisplayName "Health Cloud Receiver $Port" `
    -Direction Inbound `
    -Action Allow `
    -Protocol TCP `
    -LocalPort $Port `
    -ErrorAction SilentlyContinue | Out-Null

Start-ScheduledTask -TaskName $TaskName
Start-Sleep -Seconds 2

Write-Host "Health cloud receiver installed." -ForegroundColor Green
Write-Host "Dashboard: http://<ECS_PUBLIC_IP>:$Port/" -ForegroundColor Cyan
Write-Host "Upload API: http://<ECS_PUBLIC_IP>:$Port/api/health" -ForegroundColor Cyan
Write-Host "Health check: http://<ECS_PUBLIC_IP>:$Port/healthz" -ForegroundColor Cyan
if ($UploadToken) {
    Write-Host "Upload token is enabled. Configure the board with your own token." -ForegroundColor Yellow
}

