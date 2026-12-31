[CmdletBinding(SupportsShouldProcess, ConfirmImpact = 'High')]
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
if (-not (Test-Path -LiteralPath $install)) { Write-Host 'GitHub Companion is not installed at this location.'; return }
$item = Get-Item -LiteralPath $install -Force
if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or -not $item.PSIsContainer -or
    -not (Test-Path -LiteralPath $marker -PathType Leaf)) {
    throw "The installation directory is not a recognized GitHub Companion installation: $install"
}
if (Get-ChildItem -LiteralPath $install -Force -Recurse | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
    throw 'The installation contains a link or junction. Inspect it before uninstalling.'
}
if (Get-Process -Name GitHubCompanion -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $executable }) {
    throw 'Close the installed GitHub Companion app before uninstalling it.'
}
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw "This older installation has no file manifest. No files were removed. Update it first or inspect and remove $install manually."
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.schema -ne 1 -or $null -eq $manifest.files) { throw 'The installation manifest is invalid; no files were removed.' }
$files = @()
$seen = @{}
foreach ($entry in $manifest.files) {
    $relative = [string]$entry.path
    if ([string]::IsNullOrWhiteSpace($relative) -or [IO.Path]::IsPathRooted($relative) -or
        ($relative -split '[\\/]' | Where-Object { $_ -eq '..' -or $_ -eq '.' -or $_ -eq '' }) -or
        $entry.sha256 -notmatch '^[A-Fa-f0-9]{64}$' -or $seen.ContainsKey($relative)) { throw 'The installation manifest is invalid.' }
    $path = [IO.Path]::GetFullPath((Join-Path $install $relative))
    if (-not $path.StartsWith($install + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'The installation manifest is invalid.' }
    $seen[$relative] = $true
    $files += [pscustomobject]@{ Path = $path; Relative = $relative; Hash = [string]$entry.sha256 }
}
$removeShortcut = $false
if (Test-Path -LiteralPath $shortcutPath) {
    $shell = New-Object -ComObject WScript.Shell
    $removeShortcut = $shell.CreateShortcut($shortcutPath).TargetPath -eq $executable
    if (-not $removeShortcut) { Write-Warning 'The existing Start menu shortcut points elsewhere and will not be removed.' }
}
Write-Warning 'Remove Companion hooks in the app before uninstalling. Hooks, device pairing, certificates, and credentials are not removed.'
if (-not $PSCmdlet.ShouldProcess($install, 'Remove unchanged app files and the matching Start menu shortcut')) { return }
if ($removeShortcut) { Remove-Item -LiteralPath $shortcutPath }
$remaining = @()
foreach ($file in $files) {
    if (-not (Test-Path -LiteralPath $file.Path)) { continue }
    if (-not (Test-Path -LiteralPath $file.Path -PathType Leaf) -or
        (Get-FileHash -LiteralPath $file.Path -Algorithm SHA256).Hash -ne $file.Hash) {
        Write-Warning "Preserved modified managed file: $($file.Path)"
        $remaining += [ordered]@{ path = $file.Relative; sha256 = $file.Hash }
        continue
    }
    Remove-Item -LiteralPath $file.Path -Force
}
if ($remaining.Count -gt 0) {
    $json = [ordered]@{ schema = 1; files = @($remaining) } | ConvertTo-Json -Depth 4
    [IO.File]::WriteAllText($manifestPath, $json, [Text.UTF8Encoding]::new($false))
    Write-Warning 'The marker and manifest were retained for the preserved files.'
} else {
    Remove-Item -LiteralPath $manifestPath, $marker -Force
    Get-ChildItem -LiteralPath $install -Directory -Force -Recurse |
        Sort-Object { $_.FullName.Length } -Descending |
        Where-Object { -not (Get-ChildItem -LiteralPath $_.FullName -Force) } |
        Remove-Item -Force
    if (-not (Get-ChildItem -LiteralPath $install -Force)) { Remove-Item -LiteralPath $install -Force }
    else { Write-Warning "Unmanaged files were preserved in $install." }
}
Write-Host 'GitHub Companion app files removed where unchanged.'
