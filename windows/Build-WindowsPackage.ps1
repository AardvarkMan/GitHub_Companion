[CmdletBinding()]
param(
    [string] $OutputPath = (Join-Path $PSScriptRoot 'dist\GitHubCompanion-win-x64.zip')
)

$ErrorActionPreference = 'Stop'
$output = [IO.Path]::GetFullPath($OutputPath)
if ([IO.Path]::GetExtension($output) -ne '.zip') { throw 'OutputPath must be a .zip file.' }
if (Test-Path -LiteralPath $output) { throw "Output already exists; choose a new path or remove it explicitly: $output" }
$checksumPath = "$output.sha256"
if (Test-Path -LiteralPath $checksumPath) { throw "Checksum already exists; choose a new path or remove it explicitly: $checksumPath" }
$stage = Join-Path ([IO.Path]::GetTempPath()) ("GitHubCompanionPackage-" + [Guid]::NewGuid().ToString('N'))
try {
    $package = Join-Path $stage 'package'
    $payload = Join-Path $package 'payload'
    $project = Join-Path $PSScriptRoot 'GitHubCompanion\GitHubCompanion.csproj'
    & dotnet publish $project --configuration Release --runtime win-x64 --self-contained true `
        --artifacts-path (Join-Path $stage 'artifacts') --output $payload --nologo `
        '-p:DebugType=None' '-p:DebugSymbols=false'
    if ($LASTEXITCODE -ne 0) { throw "Publishing failed with exit code $LASTEXITCODE." }
    foreach ($required in @('GitHubCompanion.exe', 'GitHubCompanion.Hook.exe', 'GitHubCompanion.Hook.runtimeconfig.json')) {
        if (-not (Test-Path -LiteralPath (Join-Path $payload $required) -PathType Leaf)) { throw "Published file is missing: $required" }
    }
    if (Get-ChildItem -LiteralPath $payload -Recurse -File -Filter '*.pdb') { throw 'Debug symbols must not be included in the distributable.' }
    foreach ($file in @('Install-GitHubCompanion.ps1', 'Uninstall-GitHubCompanion.ps1', 'Install.cmd', 'Uninstall.cmd', 'INSTALL.txt')) {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $package
    }
    $dotnetDirectory = Split-Path -Parent (Get-Command dotnet -CommandType Application).Source
    foreach ($notice in @('LICENSE.txt', 'ThirdPartyNotices.txt')) {
        $source = Join-Path $dotnetDirectory $notice
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "The .NET redistribution notice is missing: $source" }
        Copy-Item -LiteralPath $source -Destination (Join-Path $package ("DOTNET-" + $notice))
    }
    [IO.Directory]::CreateDirectory((Split-Path -Parent $output)) | Out-Null
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $paths = [string[]]@(Get-ChildItem -LiteralPath $package -Recurse -File | ForEach-Object {
        $_.FullName.Substring($package.Length + 1)
    })
    [Array]::Sort($paths, [StringComparer]::Ordinal)
    $outputStream = [IO.File]::Open($output, [IO.FileMode]::CreateNew)
    try {
        $archive = [IO.Compression.ZipArchive]::new($outputStream, [IO.Compression.ZipArchiveMode]::Create, $true)
        try {
            foreach ($path in $paths) {
                $entry = $archive.CreateEntry($path.Replace('\', '/'), [IO.Compression.CompressionLevel]::Optimal)
                $entry.LastWriteTime = [DateTimeOffset]::new(1980, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
                $inputStream = [IO.File]::OpenRead((Join-Path $package $path))
                try {
                    $entryStream = $entry.Open()
                    try { $inputStream.CopyTo($entryStream) } finally { $entryStream.Dispose() }
                } finally { $inputStream.Dispose() }
            }
        } finally { $archive.Dispose() }
    } finally { $outputStream.Dispose() }
    $hash = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash
    [IO.File]::WriteAllText($checksumPath, "$hash  $([IO.Path]::GetFileName($output))`n", [Text.Encoding]::ASCII)
    Write-Host "Created $output"
    Write-Host "SHA-256: $hash"
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
}
