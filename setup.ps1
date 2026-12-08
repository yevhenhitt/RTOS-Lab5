# FreeRTOS laboratory project setup

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$freertos = Join-Path $root "FreeRTOS"
$commit = "881f542f23a85141254a73b3326a66e24dfbcd31"

function Invoke-Git {
    & git @args
    if ($LASTEXITCODE -ne 0) {
        throw "Git command failed: $args"
    }
}

# Prevent overwriting an existing project
if (Test-Path "$PSScriptRoot\WIN32.vcxproj") {
    throw "Project already exists. Use a clean clone."
}

# Download FreeRTOS
if (!(Test-Path $freertos)) {
    Invoke-Git clone https://github.com/FreeRTOS/FreeRTOS.git $freertos
    Invoke-Git -C $freertos checkout $commit
}

$currentCommit = Invoke-Git -C $freertos rev-parse HEAD

if ($currentCommit -ne $commit) {
    throw "Unexpected FreeRTOS version."
}

Invoke-Git -C $freertos submodule update --init --recursive

# Copy the original demo project
$demo = Join-Path $freertos "FreeRTOS\Demo\WIN32-MSVC"

$files = @(
    "WIN32.sln",
    "WIN32.vcxproj",
    "WIN32.vcxproj.filters",
    "FreeRTOSConfig.h",
    "main.c",
    "main_blinky.c",
    "main_full.c",
    "Run-time-stats-utils.c",
    "Trace_Recorder_Configuration"
)

foreach ($file in $files) {
    Copy-Item (Join-Path $demo $file) $PSScriptRoot -Recurse
}

# Adapt relative paths
$projectFiles = @(
    "WIN32.vcxproj",
    "WIN32.vcxproj.filters"
)

foreach ($file in $projectFiles) {
    $path = Join-Path $PSScriptRoot $file
    $content = [System.IO.File]::ReadAllText($path)

    $content = $content.Replace(
        '..\..\..\FreeRTOS-Plus\',
        '..\FreeRTOS\FreeRTOS-Plus\'
    )

    $content = $content.Replace(
        '..\..\Source\',
        '..\FreeRTOS\FreeRTOS\Source\'
    )

    $content = $content.Replace(
        '..\Common\',
        '..\FreeRTOS\FreeRTOS\Demo\Common\'
    )

    $content = $content.Replace(
        '<PlatformToolset>v143</PlatformToolset>',
        '<PlatformToolset>v145</PlatformToolset>'
    )

    if ($file -eq "WIN32.vcxproj.filters") {
        $content = $content.TrimEnd("`r", "`n") + "`r`n"
    }

    $encoding = [System.Text.UTF8Encoding]::new(
        $file -eq "WIN32.vcxproj.filters"
    )

    [System.IO.File]::WriteAllText(
        $path, $content, $encoding
    )
}

# Apply laboratory changes
Push-Location $PSScriptRoot

try {
    Invoke-Git apply --check lab5.patch
    Invoke-Git apply lab5.patch
}
finally {
    Pop-Location
}

Write-Host "Setup completed." -ForegroundColor Green
Write-Host "Open WIN32.sln in Visual Studio."



