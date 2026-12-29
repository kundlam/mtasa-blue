#!/usr/bin/env pwsh

$ErrorActionPreference = "Stop"

if (-not $IsLinux) {
    throw "This targeted formatter script is intended for the Ubuntu ABI CI runner."
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$buildTmp = Join-Path $repoRoot "Build" "tmp"
New-Item -ItemType Directory -Force -Path $buildTmp | Out-Null

$toolPath = Join-Path $buildTmp "clang-format"
$toolUrl = "https://github.com/multitheftauto/clang-tools-static-binaries/releases/download/v21.1.7/clang-format-21_linux-amd64"
$expectedHash = "3d75779cdc69b06f7e39946b0e50d6ce3dccda1d766e355bf4cf507b1ae13303"

$needsDownload = $true
if (Test-Path $toolPath) {
    $existingHash = (Get-FileHash -Path $toolPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $needsDownload = ($existingHash -ne $expectedHash)
}

if ($needsDownload) {
    Remove-Item $toolPath -Force -ErrorAction SilentlyContinue
    Invoke-WebRequest -Uri $toolUrl -OutFile $toolPath
}

$actualHash = (Get-FileHash -Path $toolPath -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actualHash -ne $expectedHash) {
    Remove-Item $toolPath -Force -ErrorAction SilentlyContinue
    throw "clang-format SHA256 mismatch. Expected $expectedHash, got $actualHash."
}

& chmod +x $toolPath
if ($LASTEXITCODE -ne 0) {
    throw "Could not mark clang-format executable."
}

$relativeFiles = @(
    "Client/sdk/game_sa_modern/MtaSaModernApi.h",
    "Client/sdk/game_sa_modern/MtaSaModernApiClient.h",
    "Client/sdk/game_sa_modern/MtaSaModernApiClient.cpp",
    "Client/sdk/game_sa_modern/MtaSaModernGameApi.h",
    "Client/sdk/game_sa_modern/MtaSaModernGameApi.cpp",
    "Client/sdk/game_sa_modern/MtaSaModernGameSession.h",
    "Client/sdk/game_sa_modern/MtaSaModernGameSession.cpp",
    "Client/sdk/game_sa_modern/MtaSaModernGameModuleApi.h",
    "Client/sdk/game_sa_modern/MtaSaModernGameModuleClient.h",
    "Client/sdk/game_sa_modern/MtaSaModernGameModuleClient.cpp",
    "Client/sdk/game_sa_modern/MtaSaModernPadAdapter.h",
    "Client/sdk/game_sa_modern/MtaSaModernPadAdapter.cpp",
    "Client/sdk/game_sa_modern/MtaSaModernInputBridge.h",
    "Client/sdk/game_sa_modern/MtaSaModernInputBridge.cpp",
    "Tests/game_sa_modern_abi/api_client_tests.cpp",
    "Tests/game_sa_modern_abi/game_module_api_c_smoke.c",
    "Tests/game_sa_modern_abi/game_module_client_tests.cpp",
    "Tests/game_sa_modern_abi/game_module_smoke.cpp",
    "Tests/game_sa_modern_abi/pad_adapter_tests.cpp",
    "Tests/game_sa_modern_abi/input_bridge_tests.cpp"
)

$files = @($relativeFiles | ForEach-Object { Join-Path $repoRoot $_ })
foreach ($file in $files) {
    if (-not (Test-Path $file)) {
        throw "Expected bridge source file not found: $file"
    }
}

& $toolPath -i @files
if ($LASTEXITCODE -ne 0) {
    throw "clang-format failed while formatting the sa_modern bridge files."
}

& $toolPath --dry-run --Werror @files
if ($LASTEXITCODE -ne 0) {
    throw "clang-format idempotency check failed for the sa_modern bridge files."
}

Write-Host "Targeted sa_modern ABI formatting and idempotency checks passed."
