# Post-Grape - make the release zip.
# Result: dist\Post-Grape-v<version>-win64.zip with ONE folder "Post-Grape"
# that contains ONE file "Post-Grape.vst3" (single-file VST3).
# Usage: powershell -ExecutionPolicy Bypass -File tools\package.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$cmake = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
if ($cmake -notmatch 'project\(PostGrape VERSION ([0-9.]+)') { throw "Version not found in CMakeLists.txt" }
$version = $Matches[1]

$plugin = Join-Path $root "bin\Post-Grape\Post-Grape.vst3"
if (-not (Test-Path $plugin -PathType Leaf)) { throw "Build the plugin first: $plugin is missing" }

$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$zip = Join-Path $dist "Post-Grape-v$version-win64.zip"
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$stream = [System.IO.File]::Create($zip)
try {
    $archive = New-Object System.IO.Compression.ZipArchive($stream, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $plugin, "Post-Grape/Post-Grape.vst3") | Out-Null
    } finally { $archive.Dispose() }
} finally { $stream.Dispose() }
Write-Output "Created $zip"
