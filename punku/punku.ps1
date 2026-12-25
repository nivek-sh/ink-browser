# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.

# Runs Punku's development commands: .\punku\punku.ps1 <command>. Without a command,
# it lists them. The first run downloads what they need into build\, which
# doesn't need administrator rights; see setup-admin.ps1 for what does.

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tools = "$root\build\tools"
$pins = Get-Content "$PSScriptRoot\upstream.json" -Raw | ConvertFrom-Json

function Get-Pinned($url, $sha256, $path) {
    Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile "$path.partial"
    $actual = (Get-FileHash "$path.partial" -Algorithm SHA256).Hash
    if ($actual -ne $sha256) {
        Remove-Item "$path.partial"
        throw "$url has the wrong SHA-256: $actual"
    }
    Move-Item -Force "$path.partial" $path
}

New-Item -ItemType Directory -Force $tools | Out-Null

if (-not (Test-Path "$tools\python\python3.exe")) {
    Write-Host "==> Downloading Python $($pins.python.version)"
    $version = $pins.python.version
    Get-Pinned "https://api.nuget.org/v3-flatcontainer/python/$version/python.$version.nupkg" `
        $pins.python.sha256 "$tools\python.zip"
    Expand-Archive -Force "$tools\python.zip" "$tools\python-package"
    Move-Item "$tools\python-package\tools" "$tools\python"
    Remove-Item -Recurse "$tools\python-package", "$tools\python.zip"
    & "$tools\python\python.exe" -m pip install --quiet --disable-pip-version-check `
        --no-warn-script-location requests Pillow httplib2
    if ($LASTEXITCODE -ne 0) { throw 'pip failed' }
    # Last, because it marks a complete installation.
    Copy-Item "$tools\python\python.exe" "$tools\python\python3.exe"
}

if (-not (Test-Path "$tools\q.exe")) {
    Write-Host "==> Downloading q $($pins.q.version)"
    Get-Pinned "https://github.com/imputnet/q/releases/download/$($pins.q.version)/q-x86_64-windows.exe" `
        $pins.q.sha256 "$tools\q.exe"
}

if (-not (Test-Path "$root\build\win\.git")) {
    Write-Host "==> Cloning helium-windows $($pins.helium_windows)"
    git clone --quiet -c core.autocrlf=false -c advice.detachedHead=false `
        --branch $pins.helium_windows https://github.com/imputnet/helium-windows.git "$root\build\win"
    if ($LASTEXITCODE -ne 0) { throw 'git clone failed' }
}

& "$tools\python\python.exe" "$PSScriptRoot\punku.py" @args
exit $LASTEXITCODE
