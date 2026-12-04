<#
Configures, builds and runs the tests, stopping on the first failure, gently
enough to playtest golf++ alongside.

  tooling\check.ps1 [filter]        # a filter runs only tests whose name contains it

Everything runs at idle priority (the compilers and tests inherit it), so it
only takes CPU time nothing else wants, with the job cap from CMakeLists.txt
(GOLFPP_COMPILE_JOBS). One check runs at a time: a second waits for the first,
so two agents never compile into build\test together.
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$Filter
)

$ErrorActionPreference = "Stop"

$repo_root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
(Get-Process -Id $PID).PriorityClass = "Idle"

# Held open for the whole check; Windows closes it if this process dies.
New-Item -ItemType Directory -Force (Join-Path $repo_root "build") | Out-Null
$lock_path = Join-Path $repo_root "build\check.lock"
$lock = $null
$waiting = $false
while ($null -eq $lock) {
    try {
        $lock = [System.IO.File]::Open($lock_path, "OpenOrCreate", "ReadWrite", "None")
    }
    catch [System.IO.IOException] {
        if (-not $waiting) {
            Write-Host "[check] another check is running: waiting for it"
            $waiting = $true
        }
        Start-Sleep -Seconds 5
    }
}

Push-Location $repo_root
try {
    & cmake --preset test | Out-Null
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & cmake --build build/test
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $tests = Join-Path $repo_root "build\test\golf++-tests.exe"
    if ($Filter) { & $tests $Filter } else { & $tests }
    exit $LASTEXITCODE
}
finally {
    Pop-Location
    $lock.Dispose()
}
