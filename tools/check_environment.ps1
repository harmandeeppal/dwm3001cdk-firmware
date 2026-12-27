param(
    [string]$SdkDir = $(if ($env:COMP971_QORVO_SDK_DIR) { $env:COMP971_QORVO_SDK_DIR } else { 'C:\COMP971_QORVO_SDK_1_1_1' }),
    [switch]$RequireFirmwareToolchain
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$firmwareMissing = $false
$hostFailed = $false

function Test-CliTool {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][string]$Category,
        [Parameter(Mandatory = $true)][bool]$Required,
        [string[]]$FallbackPaths = @()
    )
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) {
        return [pscustomobject]@{ Category = $Category; Tool = $Name; Status = 'FOUND'; Detail = $cmd.Source }
    }
    foreach ($candidate in $FallbackPaths) {
        if ($candidate -and (Test-Path $candidate)) {
            return [pscustomobject]@{ Category = $Category; Tool = $Name; Status = 'FOUND'; Detail = $candidate }
        }
    }
    $status = if ($Required) { 'MISSING' } else { 'OPTIONAL_MISSING' }
    return [pscustomobject]@{ Category = $Category; Tool = $Name; Status = $status; Detail = 'not on PATH' }
}

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "COMP971 Environment Preflight Check" -ForegroundColor Cyan
Write-Host "Repo Root: $repoRoot" -ForegroundColor Gray
Write-Host "==========================================================" -ForegroundColor Cyan

$rows = @(
    (Test-CliTool -Name 'python' -Category 'host' -Required $true)
    (Test-CliTool -Name 'pytest' -Category 'host' -Required $true)
    (Test-CliTool -Name 'gcc' -Category 'host' -Required $true)
    (Test-CliTool -Name 'gh' -Category 'host' -Required $false)
    (Test-CliTool -Name 'ruff' -Category 'lint' -Required $false)
    (Test-CliTool -Name 'mypy' -Category 'lint' -Required $false)
    (Test-CliTool -Name 'cppcheck' -Category 'lint' -Required $false)
    (Test-CliTool -Name 'clang-format' -Category 'lint' -Required $false)
    (Test-CliTool -Name 'cmake' -Category 'firmware' -Required $RequireFirmwareToolchain.IsPresent -FallbackPaths @('C:\Program Files\CMake\bin\cmake.exe'))
    (Test-CliTool -Name 'mingw32-make' -Category 'firmware' -Required $RequireFirmwareToolchain.IsPresent -FallbackPaths @('C:\Strawberry\c\bin\mingw32-make.exe', 'C:\msys64\ucrt64\bin\mingw32-make.exe'))
    (Test-CliTool -Name 'arm-none-eabi-gcc' -Category 'firmware' -Required $RequireFirmwareToolchain.IsPresent)
    (Test-CliTool -Name 'nrfjprog' -Category 'firmware' -Required $RequireFirmwareToolchain.IsPresent)
)

$sdkToolchainFile = Join-Path $SdkDir 'Projects\Common\cmakefiles\arm-none-eabi-gcc.cmake'
if ((Test-Path $SdkDir) -and (Test-Path $sdkToolchainFile)) {
    $rows += [pscustomobject]@{ Category = 'firmware'; Tool = 'Qorvo QM33 SDK'; Status = 'FOUND'; Detail = $SdkDir }
} else {
    $sdkStatus = if ($RequireFirmwareToolchain) { 'MISSING' } else { 'OPTIONAL_MISSING' }
    $rows += [pscustomobject]@{
        Category = 'firmware'
        Tool     = 'Qorvo QM33 SDK'
        Status   = $sdkStatus
        Detail   = "not found at '$SdkDir' (set COMP971_QORVO_SDK_DIR or pass -SdkDir)"
    }
    $firmwareMissing = $true
}

$rows | Format-Table -AutoSize

foreach ($row in $rows) {
    if ($row.Status -eq 'MISSING') {
        if ($row.Category -eq 'firmware') {
            $firmwareMissing = $true
        } else {
            $hostFailed = $true
        }
    }
}

Write-Host "--- Running hardware config validation ---" -ForegroundColor Green
& python (Join-Path $repoRoot 'tools\validation\validate_config.py')
if ($LASTEXITCODE -ne 0) {
    $hostFailed = $true
}

Write-Host "--- Running static flash-safety guard ---" -ForegroundColor Green
& python (Join-Path $repoRoot 'tools\ci\check_flash_safety.py')
if ($LASTEXITCODE -ne 0) {
    $hostFailed = $true
}

if ($firmwareMissing) {
    Write-Host ""
    Write-Host "Hint: To enable local firmware builds, install Qorvo QM33 SDK 1.1.1 and set:" -ForegroundColor Yellow
    Write-Host '  $env:COMP971_QORVO_SDK_DIR = "<path-to-sdk>"' -ForegroundColor Yellow
}

if ($hostFailed) {
    throw "Environment preflight failed on required host checks."
}
if ($RequireFirmwareToolchain -and $firmwareMissing) {
    throw "Environment preflight failed: missing required firmware toolchain or Qorvo SDK."
}

Write-Host "Environment preflight: OK" -ForegroundColor Green
