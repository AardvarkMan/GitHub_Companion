[CmdletBinding(SupportsShouldProcess)]
param(
    [string] $InstallDirectory = (Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Programs\GitHubCompanion'),
    [string] $ShortcutPath = (Join-Path ([Environment]::GetFolderPath('Programs')) 'GitHub Companion.lnk')
)

$ErrorActionPreference = 'Stop'
$install = [IO.Path]::GetFullPath($InstallDirectory).TrimEnd('\')
$shortcutPath = [IO.Path]::GetFullPath($ShortcutPath)
$executable = Join-Path $install 'GitHubCompanion.exe'
$marker = Join-Path $install '.github-companion-install'
$manifestPath = Join-Path $install '.github-companion-files.json'
$project = Join-Path $PSScriptRoot 'GitHubCompanion\GitHubCompanion.csproj'

function Resolve-ManagedPath([string] $root, [string] $relative) {
    if ([string]::IsNullOrWhiteSpace($relative) -or [IO.Path]::IsPathRooted($relative) -or
        ($relative -split '[\\/]' | Where-Object { $_ -eq '..' -or $_ -eq '.' -or $_ -eq '' })) {
        throw "Invalid managed path: $relative"
    }
    $path = [IO.Path]::GetFullPath((Join-Path $root $relative))
    if (-not $path.StartsWith($root + '\', [StringComparison]::OrdinalIgnoreCase)) { throw "Invalid managed path: $relative" }
    return $path
}

if (Test-Path -LiteralPath $install) {
    $item = Get-Item -LiteralPath $install -Force
    if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        -not $item.PSIsContainer -or -not (Test-Path -LiteralPath $marker -PathType Leaf)) {
        throw "The installation directory is not a recognized GitHub Companion installation: $install"
    }
    if (Get-ChildItem -LiteralPath $install -Force -Recurse | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
        throw 'The installation contains a link or junction. Inspect it before updating.'
    }
}
if (Get-Process -Name GitHubCompanion -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $executable }) {
    throw 'Close the installed GitHub Companion app before updating it.'
}
$shell = New-Object -ComObject WScript.Shell
if (Test-Path -LiteralPath $shortcutPath) {
    $existing = $shell.CreateShortcut($shortcutPath)
    if ($existing.TargetPath -ne $executable) {
        throw "The Start menu shortcut already exists and points elsewhere: $shortcutPath"
    }
}
if (-not $PSCmdlet.ShouldProcess($install, 'Install GitHub Companion and create its Start menu shortcut')) { return }

$stage = Join-Path ([IO.Path]::GetTempPath()) ("GitHubCompanion-" + [Guid]::NewGuid().ToString('N'))
try {
    $payload = Join-Path $PSScriptRoot 'payload'
    if (-not (Test-Path -LiteralPath $payload -PathType Container)) {
        if (-not (Test-Path -LiteralPath $project -PathType Leaf)) { throw 'Neither a packaged payload nor the source project was found.' }
        $payload = Join-Path $stage 'publish'
        & dotnet publish $project --configuration Release --output $payload --nologo
        if ($LASTEXITCODE -ne 0) { throw "Publishing failed with exit code $LASTEXITCODE." }
    }
    foreach ($required in @('GitHubCompanion.exe', 'GitHubCompanion.Hook.exe', 'GitHubCompanion.Hook.runtimeconfig.json')) {
        if (-not (Test-Path -LiteralPath (Join-Path $payload $required) -PathType Leaf)) { throw "Published file is missing: $required" }
    }
    if (Get-ChildItem -LiteralPath $payload -Force -Recurse | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
        throw 'The package payload contains a link or junction.'
    }
    $previous = @{}
    $hasManifest = Test-Path -LiteralPath $manifestPath -PathType Leaf
    if ($hasManifest) {
        $old = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        if ($old.schema -ne 1 -or $null -eq $old.files) { throw 'The installation manifest is invalid; no files were changed.' }
        foreach ($entry in $old.files) {
            $null = Resolve-ManagedPath $install $entry.path
            if ($entry.sha256 -notmatch '^[A-Fa-f0-9]{64}$' -or $previous.ContainsKey($entry.path)) { throw 'The installation manifest is invalid.' }
            $previous[$entry.path] = $entry.sha256
        }
    }
    $sources = @{}
    foreach ($file in Get-ChildItem -LiteralPath $payload -Force -Recurse -File) {
        $relative = $file.FullName.Substring($payload.TrimEnd('\').Length + 1)
        $null = Resolve-ManagedPath $install $relative
        $sources[$relative] = $file.FullName
    }
    $sources['Uninstall-GitHubCompanion.ps1'] = Join-Path $PSScriptRoot 'Uninstall-GitHubCompanion.ps1'
    foreach ($relative in $sources.Keys) {
        $destination = Resolve-ManagedPath $install $relative
        if (Test-Path -LiteralPath $destination) {
            if (-not (Test-Path -LiteralPath $destination -PathType Leaf)) { throw "A directory blocks an app file: $destination" }
            if ($hasManifest -and -not $previous.ContainsKey($relative)) { throw "An unmanaged file would be overwritten: $destination" }
            if ($previous.ContainsKey($relative) -and (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $previous[$relative]) {
                throw "A managed file has been modified; it was not overwritten: $destination"
            }
        }
    }
    [IO.Directory]::CreateDirectory($install) | Out-Null
    [IO.File]::WriteAllText($marker, 'GitHub Companion per-user installation')
    foreach ($relative in $sources.Keys) {
        $destination = Resolve-ManagedPath $install $relative
        [IO.Directory]::CreateDirectory((Split-Path -Parent $destination)) | Out-Null
        Copy-Item -LiteralPath $sources[$relative] -Destination $destination -Force
        $previous[$relative] = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    }
    foreach ($relative in @($previous.Keys)) {
        if ($sources.ContainsKey($relative)) { continue }
        $obsolete = Resolve-ManagedPath $install $relative
        if (Test-Path -LiteralPath $obsolete) {
            if (-not (Test-Path -LiteralPath $obsolete -PathType Leaf) -or
                (Get-FileHash -LiteralPath $obsolete -Algorithm SHA256).Hash -ne $previous[$relative]) {
                Write-Warning "Preserved modified obsolete app file: $obsolete"
                continue
            }
            Remove-Item -LiteralPath $obsolete -Force
        }
        $previous.Remove($relative)
    }
    $entries = @($previous.Keys | Sort-Object | ForEach-Object { [ordered]@{ path = $_; sha256 = $previous[$_] } })
    $json = [ordered]@{ schema = 1; files = $entries } | ConvertTo-Json -Depth 4
    [IO.File]::WriteAllText($manifestPath, $json, [Text.UTF8Encoding]::new($false))
    [IO.Directory]::CreateDirectory((Split-Path -Parent $shortcutPath)) | Out-Null
    $shortcut = $shell.CreateShortcut($shortcutPath)
    $shortcut.TargetPath = $executable
    $shortcut.WorkingDirectory = $install
    $shortcut.IconLocation = "$executable,0"
    $shortcut.Description = 'GitHub Companion'
    $shortcut.Save()
    Write-Host "Installed GitHub Companion at $install and created its Start menu shortcut."
    Write-Warning 'Hooks, pairing, credentials, and existing user data were not changed. Enable or update hooks explicitly in the app.'
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
}
