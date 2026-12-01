<#
Frees disk space by removing what can be rebuilt, and reports what it freed.

  tooling\clean.ps1 [-DryRun] [-ImportCache]

Removes build\ (every build, the release libraries and the installers),
net\client_bridge\target (cargo's build output, rebuilt by the next CMake
build), server\golfpp_module\build, __pycache__ folders under tooling\,
%TEMP%\golfpp-* work folders, and MSYS2's pacman package cache.
tooling\osm_import\.osm_cache (downloaded elevation, aerial photos and OSM
responses; downloading again is slow) is only reported, and removed with
-ImportCache. -DryRun lists everything and deletes nothing.

Never touches sources, assets\, docs\, .git, the Dataforsyningen token,
tooling\osm_import\.local or any database.
#>
[CmdletBinding()]
param(
    [switch]$DryRun,
    [switch]$ImportCache
)

$ErrorActionPreference = "Stop"

$repo_root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
if (-not ((Test-Path -LiteralPath (Join-Path $repo_root "CMakeLists.txt")) -and
          (Test-Path -LiteralPath (Join-Path $repo_root "AGENTS.md")))) {
    throw "$repo_root does not look like the golf++ repository (no CMakeLists.txt and AGENTS.md)."
}

$script:freed = 0

function Get-FolderBytes([string]$path) {
    $sum = (Get-ChildItem -LiteralPath $path -Recurse -Force -File -ErrorAction SilentlyContinue |
            Measure-Object -Property Length -Sum).Sum
    if ($sum) { return [int64]$sum }
    return [int64]0
}

function Format-Size([int64]$bytes) {
    if ($bytes -ge 1GB) { return "{0:N2} GB" -f ($bytes / 1GB) }
    return "{0:N0} MB" -f ($bytes / 1MB)
}

# Reports <path> and deletes it unless this is a dry run or <report_only>.
function Clear-Folder([string]$path, [string]$note = "", [switch]$report_only) {
    if (-not (Test-Path -LiteralPath $path)) {
        return
    }
    $bytes = Get-FolderBytes $path
    $label = "{0,10}  {1}" -f (Format-Size $bytes), $path
    if ($report_only) {
        Write-Host "$label  (kept: $note)"
        return
    }
    if ($DryRun) {
        Write-Host "$label  (would remove)"
        $script:freed += $bytes
        return
    }
    Remove-Item -LiteralPath $path -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $path) {
        Write-Host "$label  (partly in use, some of it remains)"
        $script:freed += $bytes - (Get-FolderBytes $path)
    }
    else {
        Write-Host "$label  (removed)"
        $script:freed += $bytes
    }
}

if ($DryRun) {
    Write-Host "Dry run: nothing is deleted."
}

Clear-Folder (Join-Path $repo_root "build")
Clear-Folder (Join-Path $repo_root "net\client_bridge\target")
Clear-Folder (Join-Path $repo_root "server\golfpp_module\build")

$tooling_dir = Join-Path $repo_root "tooling"
$pycaches = Get-ChildItem -LiteralPath $tooling_dir -Recurse -Force -Directory -Filter "__pycache__" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -notlike "*\.osm_cache\*" }
foreach ($pycache in $pycaches) {
    Clear-Folder $pycache.FullName
}

foreach ($work in Get-ChildItem -LiteralPath $env:TEMP -Force -Directory -Filter "golfpp-*" -ErrorAction SilentlyContinue) {
    Clear-Folder $work.FullName
}

$import_cache = Join-Path $repo_root "tooling\osm_import\.osm_cache"
if ($ImportCache) {
    Clear-Folder $import_cache
}
else {
    Clear-Folder $import_cache "pass -ImportCache to remove it" -report_only
}

# MSYS2's package cache, through the shell next to the MinGW gcc.
$gcc = Get-Command gcc.exe -ErrorAction SilentlyContinue
$bash = $null
if ($gcc) {
    $msys_root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $gcc.Source))
    $candidate = Join-Path $msys_root "usr\bin\bash.exe"
    if (Test-Path -LiteralPath $candidate) {
        $bash = $candidate
        $pacman_cache = Join-Path $msys_root "var\cache\pacman\pkg"
    }
}
if (-not $bash) {
    Write-Host "MSYS2 not found (no MinGW gcc on the PATH): its package cache is skipped."
}
elseif (-not (Test-Path -LiteralPath $pacman_cache)) {
    Write-Host "MSYS2 package cache: nothing to remove."
}
else {
    $before = Get-FolderBytes $pacman_cache
    $label = "{0,10}  {1}" -f (Format-Size $before), $pacman_cache
    if ($DryRun) {
        Write-Host "$label  (would clear with pacman -Sc)"
        $script:freed += $before
    }
    else {
        $saved = @{}
        foreach ($name in "MSYSTEM", "CHERE_INVOKING") {
            $saved[$name] = [Environment]::GetEnvironmentVariable($name)
        }
        $env:MSYSTEM = "MINGW64"
        $env:CHERE_INVOKING = "1"
        try {
            & $bash -lc "pacman -Sc --noconfirm" | Out-Null
        }
        finally {
            foreach ($name in $saved.Keys) {
                [Environment]::SetEnvironmentVariable($name, $saved[$name])
            }
        }
        $after = Get-FolderBytes $pacman_cache
        Write-Host ("{0}  (cleared, {1} left)" -f $label, (Format-Size $after))
        $script:freed += [Math]::Max([int64]0, $before - $after)
    }
}

if ($DryRun) {
    Write-Host ("Would free {0}." -f (Format-Size $script:freed))
}
else {
    Write-Host ("Freed {0}." -f (Format-Size $script:freed))
}
