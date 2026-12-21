# Build & locally sign SuSFS Jetpack Compose APK (1:1 SukiSU-Nova Miuix + Material 3)
$ErrorActionPreference = "Stop"

$Root = (Resolve-Path "$PSScriptRoot\..").Path
$AppRoot = Join-Path $Root "android\susfs_manager"
$KeystoreDir = Join-Path $Root "out\keystore"
$KeystoreFile = Join-Path $KeystoreDir "susfs_release.jks"
$OutApkDir = Join-Path $Root "out\apk"
$OutApk = Join-Path $OutApkDir "SuSFS-v2.4.0-release.apk"

New-Item -ItemType Directory -Force -Path $KeystoreDir, $OutApkDir | Out-Null

if (-not (Test-Path $KeystoreFile)) {
    Write-Host "[1/3] Generating local release keystore at $KeystoreFile..."
    keytool -genkeypair -v -keystore $KeystoreFile -storetype PKCS12 `
        -alias susfs -keyalg RSA -keysize 2048 -validity 10000 `
        -storepass susfs240 -keypass susfs240 `
        -dname "CN=SuSFS, OU=APatch, O=simonpunk, C=US"
}

$SdkDir = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } elseif (Test-Path "$env:LOCALAPPDATA\Android\Sdk") { "$env:LOCALAPPDATA\Android\Sdk" } else { throw "Android SDK not found" }
$LocalProps = Join-Path $AppRoot "local.properties"
$EscSdk = ($SdkDir -replace '\\', '\\' -replace ':', '\:')
[System.IO.File]::WriteAllText($LocalProps, "sdk.dir=$EscSdk`n")

Write-Host "[2/3] Building :app:assembleRelease with Gradle..."
Push-Location $AppRoot
try {
    & .\gradlew.bat :app:assembleRelease --no-daemon
    if ($LASTEXITCODE -ne 0) { throw "Gradle build failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$BuiltApk = Join-Path $AppRoot "app\build\outputs\apk\release\app-release.apk"
if (-not (Test-Path $BuiltApk)) { throw "Built APK not found: $BuiltApk" }

Copy-Item -Force $BuiltApk $OutApk
$Hash = (Get-FileHash -Algorithm SHA256 $OutApk).Hash.ToLower()
"$Hash  SuSFS-v2.4.0-release.apk" | Out-File -Encoding ascii "$OutApk.sha256"
Write-Host "[3/3] Built & signed: $OutApk ($((Get-Item $OutApk).Length) bytes)"
Write-Host "$Hash  SuSFS-v2.4.0-release.apk"
