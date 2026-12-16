<#
.SYNOPSIS
    Populate self-contained Windows tools under .\tools\ for Realme GT Neo 2 (RMX3370).
#>
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$ToolsDir = Join-Path $Root "tools"
New-Item -ItemType Directory -Force -Path $ToolsDir | Out-Null

Write-Host "[1/5] Downloading Android platform-tools..."
$ptZip = Join-Path $env:TEMP "platform-tools.zip"
$ptDest = Join-Path $ToolsDir "platform-tools"
if (-not (Test-Path (Join-Path $ptDest "adb.exe"))) {
    Invoke-WebRequest -Uri "https://dl.google.com/android/repository/platform-tools-latest-windows.zip" -OutFile $ptZip
    Expand-Archive -Path $ptZip -DestinationPath $ToolsDir -Force
    Remove-Item -Force $ptZip
}

Write-Host "[2/5] Downloading payload-dumper-go (v2.1.0)..."
$pdZip = Join-Path $env:TEMP "payload-dumper-go.zip"
$pdDest = Join-Path $ToolsDir "payload-dumper-go"
New-Item -ItemType Directory -Force -Path $pdDest | Out-Null
if (-not (Test-Path (Join-Path $pdDest "payload-dumper-go.exe"))) {
    $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/ssut/payload-dumper-go/releases/latest"
    $asset = $rel.assets | Where-Object { $_.name -match "windows_amd64\.zip$" } | Select-Object -First 1
    if (-not $asset) { throw "Could not find Windows amd64 asset for payload-dumper-go" }
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $pdZip
    Expand-Archive -Path $pdZip -DestinationPath $pdDest -Force
    Remove-Item -Force $pdZip
}

Write-Host "[3/5] Cloning AnyKernel3 with Unix LF endings..."
$akDest = Join-Path $ToolsDir "AnyKernel3"
if (-not (Test-Path $akDest)) {
    git clone --depth=1 -c core.autocrlf=false -c core.eol=lf https://github.com/osm0sis/AnyKernel3.git $akDest
}
Copy-Item -Path (Join-Path $Root "anykernel\anykernel.sh") -Destination (Join-Path $akDest "anykernel.sh") -Force

Write-Host "[4/5] Cloning AOSP mkbootimg..."
$mkDest = Join-Path $ToolsDir "mkbootimg"
if (-not (Test-Path $mkDest)) {
    git clone --depth=1 https://android.googlesource.com/platform/system/tools/mkbootimg $mkDest
}

Write-Host "[5/5] Downloading SukiSU-Nova KPM patcher (kptools-linux + kpimg v0xe00)..."
$kpmDest = Join-Path $ToolsDir "kpm"
New-Item -ItemType Directory -Force -Path $kpmDest | Out-Null
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/SukiSU-Nova/SukiSU_patch/main/kpm/kptools-linux" -OutFile (Join-Path $kpmDest "kptools-linux")
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/SukiSU-Nova/SukiSU_patch/main/kpm/kpimg" -OutFile (Join-Path $kpmDest "kpimg")

Write-Host ""
Write-Host "Setup complete under $ToolsDir"
Write-Host "Note: Place your own Sahara Firehose programmer at tools\edl\prog_firehose_ddr4_fwupdate.elf before using EDL 9008 flashing."
