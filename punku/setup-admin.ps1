# Copyright 2026 The Punku Authors
# You can use, redistribute, and/or modify this source code under
# the terms of the GPL-3.0 license that can be found in the LICENSE file.

<#
.SYNOPSIS
Installs the parts of Punku's Windows build environment that need administrator
rights. `punku.ps1 bootstrap` does the rest without them.

.DESCRIPTION
Every step is skipped when it is already done, so it is safe to run again:

1. Developer Mode, which lets the build link files into the source tree.
2. Visual Studio Build Tools 2026 with C++, ATL, MFC and the Windows SDK
   10.0.28000. It is installed next to any other Visual Studio.
3. The SDK's Debugging Tools, since gn copies dbghelp.dll from them.

This is devutils\setup.ps1 of helium-windows without the Dev Drive, the second
checkout and the Visual Studio IDE.
#>
param([string]$Log)

$ErrorActionPreference = 'Stop'
if ($Log) { Start-Transcript -Path $Log -Force | Out-Null }

$kits = "${env:ProgramFiles(x86)}\Windows Kits\10"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$components = @(
    'Microsoft.VisualStudio.Workload.VCTools'
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
    'Microsoft.VisualStudio.Component.VC.ATL'
    'Microsoft.VisualStudio.Component.VC.ATLMFC'
    'Microsoft.VisualStudio.Component.Windows11SDK.28000'
)

function Test-Toolchain {
    if (-not (Test-Path $vswhere)) { return $false }
    $found = & $vswhere -products * -version '[18.0,19.0)' -requires $components -property installationPath
    [bool]$found -and (Test-Path "$kits\Include\10.0.28000.0\um\Windows.h")
}

function Enable-DeveloperMode {
    $key = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\AppModelUnlock'
    if ((Get-ItemProperty $key -ErrorAction SilentlyContinue).AllowDevelopmentWithoutDevLicense -eq 1) {
        Write-Host '==> Developer Mode is already on'
        return
    }
    Write-Host '==> Turning on Developer Mode'
    if (-not (Test-Path $key)) { New-Item -Path $key -Force | Out-Null }
    New-ItemProperty $key -Name AllowDevelopmentWithoutDevLicense -Value 1 -PropertyType DWord -Force | Out-Null
}

function Install-Toolchain {
    if (Test-Toolchain) {
        Write-Host '==> The Visual Studio 2026 toolchain is already installed'
        return
    }
    Write-Host '==> Installing Visual Studio Build Tools 2026'
    $arguments = '--quiet --wait --norestart --nocache ' + (($components | ForEach-Object { "--add $_" }) -join ' ')
    winget install --exact --id Microsoft.VisualStudio.BuildTools --source winget --force `
        --accept-package-agreements --accept-source-agreements --disable-interactivity `
        --override $arguments
    Write-Host "winget exit code: $LASTEXITCODE"
    if (-not (Test-Toolchain)) { throw 'the Visual Studio 2026 toolchain is still incomplete' }
}

function Install-Debuggers {
    if (Test-Path "$kits\Debuggers\x64\dbghelp.dll") {
        Write-Host '==> The debugging tools are already installed'
        return
    }
    Write-Host '==> Installing the Windows SDK debugging tools'
    # The same installer as in Helium's setup and CI.
    $installer = "$env:TEMP\punku-winsdksetup.exe"
    Invoke-WebRequest -UseBasicParsing -OutFile $installer 'https://go.microsoft.com/fwlink/?linkid=2370315'
    $signature = Get-AuthenticodeSignature $installer
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation') {
        throw 'the Windows SDK installer is not signed by Microsoft'
    }
    $process = Start-Process $installer -Wait -PassThru -ArgumentList '/features', 'OptionId.WindowsDesktopDebuggers', '/quiet', '/norestart'
    Remove-Item $installer
    if ($process.ExitCode -notin 0, 3010) { throw "the Windows SDK installer failed: $($process.ExitCode)" }
    if (-not (Test-Path "$kits\Debuggers\x64\dbghelp.dll")) { throw 'dbghelp.dll is still missing' }
}

try {
    $identity = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
    if (-not $identity.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'run this from an elevated PowerShell'
    }
    Enable-DeveloperMode
    Install-Toolchain
    Install-Debuggers
    Write-Host 'PUNKU-SETUP: OK'
} catch {
    Write-Host "PUNKU-SETUP: FAILED: $_"
    exit 1
} finally {
    if ($Log) { Stop-Transcript | Out-Null }
}
