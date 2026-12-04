# Release build helper.
#   .\tooling\gb        configure and build build/release
#   .\tooling\gb -r     bring up the local server (tooling\net\dev.ps1), build,
#                       then launch golf++ on it, so PLAY OFFLINE and PLAY
#                       ONLINE both work; if the server does not come up it
#                       still launches, and offline play works; it runs in
#                       this window and, once it closes, stops the server
#                       if this run started it
#   .\tooling\gb -rr    the same, stopping running golf++ from this build first
#   .\tooling\gb -m     bring up the local server (tooling\net\dev.ps1), build,
#                       then launch two clients on it signed in anonymously,
#                       stopping the server it started once both close
#   .\tooling\gb -mm    the same, stopping running golf++ from this build first
#   .\tooling\gb -x     stop golf++ from this build and the local server
[CmdletBinding()]
param(
    [Alias("r")]
    [switch]$Run,

    [Alias("rr")]
    [switch]$Rerun,

    [Alias("m")]
    [switch]$Multiplayer,

    [Alias("mm")]
    [switch]$Remultiplayer,

    [Alias("x")]
    [switch]$Stop
)

$ErrorActionPreference = "Stop"

$repo_root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$build_dir = Join-Path $repo_root "build\release"
$exe_path = Join-Path $build_dir "golf++.exe"
$dev_script = Join-Path $repo_root "tooling\net\dev.ps1"
$server_args = @("--server", "http://localhost:3000", "--db", "golfpp")
$client_args = $server_args + @("--anonymous")
$client_count = 2

function Stop-GolfProcess {
    param([string]$TargetPath)

    Write-Host "[gb] stopping running golf++ instances from this build"
    $procs = Get-Process -Name "golf++" -ErrorAction SilentlyContinue
    foreach ($proc in $procs) {
        try {
            if ($proc.Path -eq $TargetPath) {
                Stop-Process -Id $proc.Id -Force
                Wait-Process -Id $proc.Id -Timeout 2 -ErrorAction SilentlyContinue
            }
        }
        catch {
            # Ignore processes we cannot inspect or stop.
        }
    }
}

# In its own process: the Emscripten environment it sets up stays out of
# this build. True when it succeeded; `Required` stops here when it did not.
function Invoke-DevServer {
    param([string[]]$Arguments, [switch]$Required)
    & powershell -NoProfile -ExecutionPolicy Bypass -File $dev_script @Arguments | Out-Host
    if ($LASTEXITCODE -ne 0 -and $Required) {
        exit $LASTEXITCODE
    }
    return $LASTEXITCODE -eq 0
}

# Whether something listens on the local server's port.
function Test-ServerPort {
    $client = New-Object System.Net.Sockets.TcpClient
    try {
        $connect = $client.BeginConnect("127.0.0.1", 3000, $null, $null)
        return $connect.AsyncWaitHandle.WaitOne(300) -and $client.Connected
    }
    catch {
        return $false
    }
    finally {
        $client.Close()
    }
}

$modes = @($Run, $Rerun, $Multiplayer, $Remultiplayer, $Stop) | Where-Object { $_ }
if ($modes.Count -gt 1) {
    throw "Use only one of -r, -rr, -m, -mm and -x."
}

Push-Location $repo_root
try {
    if ($Stop) {
        Stop-GolfProcess -TargetPath $exe_path
        Invoke-DevServer @("-Down") -Required | Out-Null
        return
    }

    if ($Rerun -or $Remultiplayer) {
        Stop-GolfProcess -TargetPath $exe_path
    }

    # Before the game's build: a new module regenerates the client bindings
    # it compiles.
    $server_up = $false
    # A server this run starts is stopped once the game it launched closes;
    # one that was already running is left alone.
    $server_started = $modes.Count -gt 0 -and -not (Test-ServerPort)
    if ($Multiplayer -or $Remultiplayer) {
        $server_up = Invoke-DevServer @() -Required
    }
    elseif ($Run -or $Rerun) {
        $server_up = Invoke-DevServer @()
        if (-not $server_up) {
            Write-Host "[gb] the local server did not come up: launching anyway; PLAY OFFLINE works, PLAY ONLINE will not"
        }
    }

    Write-Host "[gb] configuring release preset"
    & cmake --preset release
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

    # Idle priority, inherited by the compilers, so a game being played keeps
    # the CPU; restored before the game launches.
    Write-Host "[gb] building release"
    $self = Get-Process -Id $PID
    $self.PriorityClass = "Idle"
    & cmake --build $build_dir
    $self.PriorityClass = "Normal"
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

    if ($modes.Count -eq 0) {
        Write-Host "[gb] release build ready: $exe_path"
        return
    }

    if (-not (Test-Path -LiteralPath $exe_path)) {
        throw "Expected executable was not produced: $exe_path"
    }

    # The game runs in this window, its log here; this waits until it closes.
    if ($Run -or $Rerun) {
        Write-Host "[gb] launching golf++"
        if ($server_up) {
            Start-Process -FilePath $exe_path -WorkingDirectory $build_dir -ArgumentList $server_args -NoNewWindow -Wait
        }
        else {
            Start-Process -FilePath $exe_path -WorkingDirectory $build_dir -NoNewWindow -Wait
        }
        return
    }

    $clients = @()
    for ($i = 1; $i -le $client_count; $i++) {
        Write-Host "[gb] launching client $i of $client_count (local server, anonymous)"
        $clients += Start-Process -FilePath $exe_path -WorkingDirectory $build_dir -ArgumentList $client_args -PassThru
    }
    Write-Host "[gb] waiting for the clients to close"
    $clients | Wait-Process
}
finally {
    Pop-Location
    if ($server_started) {
        Invoke-DevServer @("-Down") | Out-Null
    }
}
