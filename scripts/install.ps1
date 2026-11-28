<#
.SYNOPSIS
    Sakura Editor 2.4.3 installer / uninstaller for bregonig-pcre2.

.DESCRIPTION
    Downloads the specified bregonig-pcre2 release ZIP and SHA256SUMS.txt from GitHub Releases,
    verifies the SHA-256 checksum, backs up the existing bregonig.dll (as bregonig.dll.orig.bak),
    and installs the new DLL(s) into the Sakura Editor folder.
    Use -Uninstall to restore the original bregonig.dll cleanly.

.PARAMETER SakuraDir
    Path to the folder containing sakura.exe. If omitted, common installation paths are searched.

.PARAMETER Flavor
    "standalone" (1-file bregonig.dll, default) or "dynamic" (bregonig.dll + pcre2-16.dll).

.PARAMETER Arch
    "win32" (default, for standard Sakura Editor 2.4.3), "x64", or "arm64".

.PARAMETER Version
    GitHub Release tag (e.g. "v1.2.0") or "latest" (default).

.PARAMETER Uninstall
    Removes bregonig-pcre2 DLL(s) and restores bregonig.dll.orig.bak if present.

.EXAMPLE
    .\install.ps1
    Installs the latest Win32 standalone bregonig.dll into the detected Sakura Editor folder.

.EXAMPLE
    .\install.ps1 -SakuraDir "C:\Tools\sakura" -Flavor dynamic
    Installs the latest Win32 dynamic build (bregonig.dll + pcre2-16.dll) into C:\Tools\sakura.

.EXAMPLE
    .\install.ps1 -Uninstall
    Restores the backed-up original bregonig.dll.
#>
[CmdletBinding()]
param(
    [string]$SakuraDir = "",
    [ValidateSet("standalone", "dynamic")]
    [string]$Flavor = "standalone",
    [ValidateSet("win32", "x64", "arm64")]
    [string]$Arch = "win32",
    [string]$Version = "latest",
    [switch]$Uninstall
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$Repo = "ShutenOishi/bregonig-pcre2"

function Find-SakuraDir {
    param([string]$ExplicitDir)
    if ($ExplicitDir) {
        if (-not (Test-Path (Join-Path $ExplicitDir "sakura.exe"))) {
            throw "sakura.exe not found in specified directory: $ExplicitDir"
        }
        return (Resolve-Path $ExplicitDir).Path
    }

    $candidates = @(
        (Join-Path ${env:ProgramFiles(x86)} "sakura"),
        (Join-Path $env:ProgramFiles "sakura"),
        (Join-Path $env:LOCALAPPDATA "Programs\sakura")
    ) | Where-Object { $_ -and (Test-Path (Join-Path $_ "sakura.exe")) }

    if ($candidates.Count -ge 1) {
        return (Resolve-Path $candidates[0]).Path
    }

    throw "Could not auto-detect Sakura Editor folder. Please specify -SakuraDir <path-to-sakura-folder>."
}

function Assert-SakuraNotRunning {
    $procs = Get-Process -Name "sakura" -ErrorAction SilentlyContinue
    if ($procs) {
        throw "Sakura Editor (sakura.exe) is currently running. Please close all windows and re-run this script."
    }
}

$targetDir = Find-SakuraDir -ExplicitDir $SakuraDir
Write-Host "Target Sakura Editor directory: $targetDir"

Assert-SakuraNotRunning

$dllPath    = Join-Path $targetDir "bregonig.dll"
$pcre2Path  = Join-Path $targetDir "pcre2-16.dll"
$backupPath = Join-Path $targetDir "bregonig.dll.orig.bak"

if ($Uninstall) {
    if (Test-Path $pcre2Path) {
        Remove-Item -Path $pcre2Path -Force
        Write-Host "Removed: $pcre2Path"
    }
    if (Test-Path $backupPath) {
        Copy-Item -Path $backupPath -Destination $dllPath -Force
        Write-Host "Restored original bregonig.dll from: $backupPath"
    } else {
        Write-Warning "Backup file not found ($backupPath). Existing bregonig.dll was left untouched."
    }
    Write-Host "Uninstall complete."
    exit 0
}

# Build asset name
$suffix = if ($Flavor -eq "standalone") { "$Arch-standalone" } else { $Arch }
$zipName = "bregonig-pcre2-$suffix.zip"

# Resolve release URLs
if ($Version -eq "latest") {
    $baseUrl = "https://github.com/$Repo/releases/latest/download"
} else {
    $baseUrl = "https://github.com/$Repo/releases/download/$Version"
}

$zipUrl  = "$baseUrl/$zipName"
$sumsUrl = "$baseUrl/SHA256SUMS.txt"

$tempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("bregonig-pcre2-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $tempDir -Force | Out-Null

try {
    $zipPath  = Join-Path $tempDir $zipName
    $sumsPath = Join-Path $tempDir "SHA256SUMS.txt"

    Write-Host "Downloading $zipUrl ..."
    Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath -UseBasicParsing

    Write-Host "Downloading $sumsUrl ..."
    Invoke-WebRequest -Uri $sumsUrl -OutFile $sumsPath -UseBasicParsing

    # Verify SHA-256 checksum
    $expectedLine = Get-Content $sumsPath | Where-Object { $_ -match ([regex]::Escape($zipName) + '$') } | Select-Object -First 1
    if (-not $expectedLine) {
        throw "Could not find checksum entry for $zipName in SHA256SUMS.txt"
    }
    $expectedHash = ($expectedLine -split '\s+')[0].ToLowerInvariant()
    $actualHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -ne $expectedHash) {
        throw "SHA-256 mismatch for $zipName! Expected: $expectedHash, Actual: $actualHash"
    }
    Write-Host "SHA-256 verified OK: $actualHash"

    # Extract archive
    $extractDir = Join-Path $tempDir "extract"
    Expand-Archive -Path $zipPath -DestinationPath $extractDir -Force

    # Backup original bregonig.dll once (never overwrite an existing original backup)
    if ((Test-Path $dllPath) -and -not (Test-Path $backupPath)) {
        Copy-Item -Path $dllPath -Destination $backupPath -Force
        Write-Host "Backed up original bregonig.dll to: $backupPath"
    }

    # Deploy new DLL(s)
    Copy-Item -Path (Join-Path $extractDir "bregonig.dll") -Destination $dllPath -Force
    Write-Host "Installed: $dllPath"

    if ($Flavor -eq "dynamic") {
        Copy-Item -Path (Join-Path $extractDir "pcre2-16.dll") -Destination $pcre2Path -Force
        Write-Host "Installed: $pcre2Path"
    } elseif (Test-Path $pcre2Path) {
        # Remove leftover pcre2-16.dll when switching from dynamic to standalone
        Remove-Item -Path $pcre2Path -Force
        Write-Host "Removed unused pcre2-16.dll (switched to standalone)."
    }

    Write-Host ""
    Write-Host "Installation complete! Launch Sakura Editor and check Ctrl+F or Help -> About for 'Bregonig-PCRE2'."
}
finally {
    if (Test-Path $tempDir) {
        Remove-Item -Path $tempDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
