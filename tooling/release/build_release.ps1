<#
Builds what players download: build\dist\golfpp-setup-<version>.exe (the
installer, tooling\release\golfpp.iss), build\dist\golfpp-<version>.zip
(the same files, for anyone who would rather not install) and
build\dist\golfpp-server-<version>.zip (the server module, for owners who
run their own server; server\hosting.md is its README).

  tooling\release\build_release.ps1 [-Emsdk C:\path\to\emsdk]

Runs the tests, builds SDL3 and SDL3_mixer from pinned sources into
build\deps (tooling\release\build_deps.sh in MSYS2's shell: static, without
libiconv, so no SDL DLLs ship; skipped while build\deps is current), builds
the game against them without a console window in its own build folder
(build\installer, the release preset), stages it with `cmake --install`
(the exe, assets\ and the MinGW runtime DLLs it loads), writes
THIRD_PARTY.txt next to it (third_party.py) and compiles the installer.
Then builds the server module and stages it with the hosting guide, the
licence and THIRD_PARTY.txt, and publishes that module to the local server
(tooling\net\dev.ps1) so it always matches the shipped client. The version
is project(VERSION) in CMakeLists.txt.

Needs what the game's build needs (MSYS2's MinGW-w64, CMake, Ninja, Rust;
the game's tests and development builds use MSYS2's SDL3 packages, the
release does not), curl and tar in MSYS2's shell, Python 3, Inno Setup 6
(ISCC.exe on the PATH or in its default folder), the spacetime CLI and the
Emscripten SDK (-Emsdk, else EMSDK, else ~\emsdk).
Release the module built from the same commit first (server/README.md).
#>
[CmdletBinding()]
param(
    [string]$Emsdk = $env:EMSDK
)

$ErrorActionPreference = "Stop"

$repo_root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
$release_dir = Join-Path $repo_root "tooling\release"
$build_dir = Join-Path $repo_root "build\installer"
$dist_dir = Join-Path $repo_root "build\dist"
$deps_dir = Join-Path $repo_root "build\deps"

function Say([string]$message) {
    Write-Host "[release] $message"
}

# Runs a native command, stopping the script when it fails.
function Invoke-Checked([string]$what, [scriptblock]$command) {
    Say $what
    & $command
    if ($LASTEXITCODE -ne 0) {
        throw "$what failed (exit code $LASTEXITCODE)"
    }
}

function Find-Iscc {
    $command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }
    $candidates = @(
        (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
    )
    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) {
            return $candidate
        }
    }
    throw "Inno Setup 6 is not installed (ISCC.exe): https://jrsoftware.org/isdl.php"
}

# The module builds in a shell of its own, so the Emscripten environment
# never reaches the game's build. Started from Git Bash, MSYSTEM would make
# emsdk_env set up a Unix shell instead.
function Build-Module([string]$module_dir) {
    $env_script = Join-Path $Emsdk "emsdk_env.ps1"
    $script = "`$ErrorActionPreference = 'Continue'; `$env:EMSDK_QUIET = '1'; " +
              "Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue; " +
              ". '$env_script' *> `$null; " +
              "& '$spacetime' build --module-path '$module_dir'; exit `$LASTEXITCODE"
    Invoke-Checked "building the server module" { powershell -NoProfile -NonInteractive -Command $script }
}

# Builds the release's SDL3, SDL3_mixer and GLM into <deps> with
# build_deps.sh in MSYS2's MINGW64 shell, unless <deps> was built from the
# same script. Its work folder is short because SDL3's build fails under long
# paths.
function Build-Deps([string]$deps) {
    $gcc = Get-Command gcc.exe -ErrorAction SilentlyContinue
    if (-not $gcc) {
        throw "MSYS2's MinGW-w64 gcc is not on the PATH."
    }
    $msys_root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $gcc.Source))
    $bash = Join-Path $msys_root "usr\bin\bash.exe"
    $script = Join-Path $release_dir "build_deps.sh"
    $stamp_path = Join-Path $deps "build_deps.sha256"
    $stamp = (Get-FileHash -Algorithm SHA256 $script).Hash
    if ((Test-Path $stamp_path) -and ((Get-Content $stamp_path -Raw).Trim() -eq $stamp)) {
        Say "release libraries in $deps are current"
        return
    }
    $saved = @{}
    foreach ($name in "MSYSTEM", "MSYS2_PATH_TYPE", "CHERE_INVOKING", "GOLFPP_DEPS_WORK") {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
    }
    $env:MSYSTEM = "MINGW64"
    $env:MSYS2_PATH_TYPE = "inherit"
    $env:CHERE_INVOKING = "1"
    $env:GOLFPP_DEPS_WORK = Join-Path $env:TEMP "golfpp-deps"
    try {
        $unix_script = ($script -replace '\\', '/')
        $unix_deps = ($deps -replace '\\', '/')
        Invoke-Checked "building the release libraries" { & $bash -lc "bash '$unix_script' '$unix_deps'" }
    }
    finally {
        foreach ($name in $saved.Keys) {
            [Environment]::SetEnvironmentVariable($name, $saved[$name])
        }
    }
    Set-Content -Path $stamp_path -Value $stamp
}

$iscc = Find-Iscc
$spacetime_command = Get-Command spacetime -ErrorAction SilentlyContinue
if (-not $spacetime_command) {
    throw "The spacetime CLI is not on the PATH."
}
$spacetime = $spacetime_command.Source
if (-not $Emsdk) {
    $Emsdk = Join-Path $HOME "emsdk"
}
if (-not (Test-Path -LiteralPath (Join-Path $Emsdk "emsdk_env.ps1"))) {
    throw "Emscripten SDK not found at ${Emsdk}: pass -Emsdk or set EMSDK."
}
$cmake_lists = Get-Content (Join-Path $repo_root "CMakeLists.txt") -Raw
if ($cmake_lists -notmatch 'project\(golfpp VERSION (\d+\.\d+\.\d+)') {
    throw "No project(golfpp VERSION x.y.z) in CMakeLists.txt"
}
$version = $Matches[1]

Push-Location $repo_root
try {
    $commit = (git rev-parse --short HEAD)
    if (git status --porcelain) {
        Write-Warning "The working tree has changes: this build is not exactly commit $commit."
    }
    Say "golf++ $version from commit $commit"

    Invoke-Checked "configuring the tests" { cmake --preset test }
    Invoke-Checked "building the tests" { cmake --build build/test }
    Invoke-Checked "running the tests" { & (Join-Path $repo_root "build\test\golf++-tests.exe") }

    Build-Deps $deps_dir

    # A fresh configure, so a cache from a development SDL3 (MSYS2's) is not
    # reused; the release prefix comes before MSYS2's in the search.
    Invoke-Checked "configuring the release build" {
        cmake --preset release -B $build_dir --fresh -DGOLFPP_NO_CONSOLE=ON "-DCMAKE_PREFIX_PATH=$($deps_dir -replace '\\', '/')"
    }
    Invoke-Checked "building the release" { cmake --build $build_dir }

    # Only this version's files stay in the output folder.
    if (Test-Path $dist_dir) {
        Remove-Item -Recurse -Force $dist_dir
    }

    $stage_dir = Join-Path $dist_dir "golfpp-$version"
    if (Test-Path $stage_dir) {
        Remove-Item -Recurse -Force $stage_dir
    }
    Invoke-Checked "staging the install" { cmake --install $build_dir --prefix $stage_dir }

    # build_deps.sh keeps SDL3's, SDL3_mixer's and GLM's licences in
    # <deps>\share\licenses; MSYS2's, in <prefix>\share\licenses, cover the
    # GCC runtime DLLs.
    $compiler = (Select-String -Path (Join-Path $build_dir "CMakeCache.txt") -Pattern '^CMAKE_CXX_COMPILER:\w+=(.+)$').Matches[0].Groups[1].Value
    $licenses = Join-Path (Split-Path -Parent (Split-Path -Parent $compiler)) "share\licenses"
    Invoke-Checked "writing THIRD_PARTY.txt" {
        py -3 (Join-Path $release_dir "third_party.py") --platform windows --licenses (Join-Path $deps_dir "share\licenses") $licenses --out (Join-Path $stage_dir "THIRD_PARTY.txt")
    }

    $zip_path = Join-Path $dist_dir "golfpp-$version.zip"
    if (Test-Path $zip_path) {
        Remove-Item -Force $zip_path
    }
    Say "zipping $zip_path"
    Compress-Archive -Path $stage_dir -DestinationPath $zip_path

    # Antivirus scanning the new setup exe can make ISCC fail to write its
    # icon and version ("EndUpdateResource failed"); a moment later it works.
    for ($attempt = 1; $attempt -le 3; ++$attempt) {
        Say "building the installer"
        & $iscc /Q "/DAppVersion=$version" "/DStageDir=$stage_dir" "/DOutputDir=$dist_dir" (Join-Path $release_dir "golfpp.iss")
        if ($LASTEXITCODE -eq 0) {
            break
        }
        if ($attempt -eq 3) {
            throw "building the installer failed (exit code $LASTEXITCODE)"
        }
        Start-Sleep -Seconds 3
    }
    $module_dir = Join-Path $repo_root "server\golfpp_module"
    Build-Module $module_dir
    $server_stage_dir = Join-Path $dist_dir "golfpp-server-$version"
    if (Test-Path $server_stage_dir) {
        Remove-Item -Recurse -Force $server_stage_dir
    }
    New-Item -ItemType Directory -Path $server_stage_dir | Out-Null
    Copy-Item (Join-Path $module_dir "build\lib.wasm") (Join-Path $server_stage_dir "golfpp.wasm")
    Copy-Item (Join-Path $repo_root "server\hosting.md") (Join-Path $server_stage_dir "README.md")
    Copy-Item (Join-Path $repo_root "LICENSE") (Join-Path $server_stage_dir "LICENSE.txt")
    Copy-Item (Join-Path $stage_dir "THIRD_PARTY.txt") (Join-Path $server_stage_dir "THIRD_PARTY.txt")
    $server_zip_path = Join-Path $dist_dir "golfpp-server-$version.zip"
    if (Test-Path $server_zip_path) {
        Remove-Item -Force $server_zip_path
    }
    Say "zipping $server_zip_path"
    Compress-Archive -Path $server_stage_dir -DestinationPath $server_zip_path

    # dev.ps1 publishes the module just built (its build is quick when nothing changed).
    Invoke-Checked "publishing the module to the local server" {
        powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $repo_root "tooling\net\dev.ps1") -Emsdk $Emsdk
    }

    Say "done: $(Join-Path $dist_dir "golfpp-setup-$version.exe"), $zip_path and $server_zip_path"
}
finally {
    Pop-Location
}
