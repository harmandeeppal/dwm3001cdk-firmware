param(
    [switch]$Clean,

    [string]$SdkDir = $(if ($env:COMP971_QORVO_SDK_DIR) { $env:COMP971_QORVO_SDK_DIR } else { 'C:\COMP971_QORVO_SDK_1_1_1' }),

    [string]$BuildDir = ''
)

$ErrorActionPreference = 'Stop'

function Resolve-ToolPath {
    param(
        [Parameter(Mandatory = $true)][string]$CommandName,
        [string[]]$FallbackPaths = @()
    )
    $cmd = Get-Command $CommandName -ErrorAction SilentlyContinue
    if ($cmd) {
        return $cmd.Source
    }
    foreach ($candidate in $FallbackPaths) {
        if ($candidate -and (Test-Path $candidate)) {
            return $candidate
        }
    }
    throw "Required tool '$CommandName' was not found on PATH or in known fallback locations."
}

if (-not (Test-Path $SdkDir)) {
    throw "Qorvo QM33 SDK directory not found: '$SdkDir'. Set `$env:COMP971_QORVO_SDK_DIR or pass -SdkDir <path>."
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$srcDir = Join-Path $repoRoot 'firmware\qorvo_qm33_motion_node\official_sdk_project\DWM3001CDK'
$projectCommon = Join-Path $repoRoot 'firmware\qorvo_qm33_motion_node\official_sdk_project\Common'
$targetScript = Join-Path $srcDir 'project_COMP971.cmake'

if (-not $BuildDir) {
    $BuildDir = Join-Path $SdkDir 'BuildOutput\COMP971\FreeRTOS\DWM3001CDK\Debug_UNIFIED_star'
}

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "Building Unified COMP971 Motion Node (FICR Auto-Discovery)" -ForegroundColor Cyan
Write-Host "Target: Single firmware image for all 6 boards" -ForegroundColor Cyan
Write-Host "SDK Directory: $SdkDir" -ForegroundColor Cyan
Write-Host "Build Directory: $BuildDir" -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan

if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "Cleaning build directory..." -ForegroundColor Yellow
    Remove-Item -Path $BuildDir -Recurse -Force
}

if (-not (Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
}

$cmakeExe = Resolve-ToolPath -CommandName 'cmake' -FallbackPaths @(
    'C:\Program Files\CMake\bin\cmake.exe'
)
$makeExe = Resolve-ToolPath -CommandName 'mingw32-make' -FallbackPaths @(
    'C:\Strawberry\c\bin\mingw32-make.exe',
    'C:\msys64\ucrt64\bin\mingw32-make.exe'
)

$sdkDirForward = ($SdkDir -replace '\\', '/').TrimEnd('/')
$toolchain = "$sdkDirForward/Projects/Common/cmakefiles/arm-none-eabi-gcc.cmake"
$commonPath = "$sdkDirForward/Projects/Common/cmakefiles"
$projectBase = $sdkDirForward
$uwbstackDir = "$sdkDirForward/Libs/uwbstack_libs/delivery/fira/Release/lib/arm-cortex-m4-hard_floating/uwbstack_bundle/cmake"

$cmakeArgs = @(
    '-G', 'MinGW Makefiles',
    '-B', $BuildDir,
    '-S', $srcDir,
    "-DCMAKE_MAKE_PROGRAM=$makeExe",
    "-DCMAKE_TOOLCHAIN_FILE=$toolchain",
    "-DCOMMON_PATH=$commonPath",
    "-DPROJECT_BASE=$projectBase",
    "-DPROJECT_COMMON=$projectCommon",
    "-DMY_TARGET_SCRIPT=$targetScript",
    "-DLIBS_PATH=Libs",
    "-Duwbstack_bundle_DIR=$uwbstackDir",
    "-DCOMP971_NODE_INDEX=0",
    "-DCOMP971_DEVICE_NAME=COMP971-NODE",
    "-DCOMP971_UWB_ROLE=1",
    "-DCOMP971_NUM_CONTROLEES=5"
)

Write-Host "Configuring CMake..." -ForegroundColor Green
& $cmakeExe @cmakeArgs
if ($LASTEXITCODE -ne 0) {
    throw "CMake configuration failed with exit code $LASTEXITCODE"
}

Write-Host "Compiling with mingw32-make..." -ForegroundColor Green
& $makeExe -C $BuildDir -j4
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

$hexPath = Join-Path $BuildDir 'DWM3001CDK-COMP971-FreeRTOS.hex'
if (-not (Test-Path $hexPath)) {
    throw "Build completed but output HEX not found: $hexPath"
}

$hexItem = Get-Item $hexPath
$hash = (Get-FileHash -Path $hexPath -Algorithm SHA256).Hash

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "UNIFIED BUILD SUCCESSFUL!" -ForegroundColor Green
Write-Host "HEX File: $hexPath" -ForegroundColor Green
Write-Host "Size: $($hexItem.Length) bytes" -ForegroundColor Green
Write-Host "SHA256: $hash" -ForegroundColor Green
Write-Host "==========================================================" -ForegroundColor Cyan
