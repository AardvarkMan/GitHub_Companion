param(
    [Parameter(Mandatory)] [string] $Package,
    [string] $PreviousPackage
)

$ErrorActionPreference = 'Stop'
function Check([bool] $condition, [string] $message) {
    if (-not $condition) { throw $message }
}
$root = Join-Path ([IO.Path]::GetTempPath()) ("GitHubCompanionPackageTest-" + [Guid]::NewGuid().ToString('N'))
$extract = Join-Path $root 'extracted'
$install = Join-Path $root 'installed'
$shortcut = Join-Path $root 'menu\GitHub Companion.lnk'
$env:DOTNET_ROOT = Join-Path $root 'no-dotnet-runtime'
$env:DOTNET_ROOT_X64 = $env:DOTNET_ROOT
$env:DOTNET_MULTILEVEL_LOOKUP = '0'
try {
    Expand-Archive -LiteralPath $Package -DestinationPath $extract
    if ($PreviousPackage) {
        $previousExtract = Join-Path $root 'previous'
        Expand-Archive -LiteralPath $PreviousPackage -DestinationPath $previousExtract
    }
    $installer = Join-Path $extract 'Install-GitHubCompanion.ps1'
    $uninstaller = Join-Path $extract 'Uninstall-GitHubCompanion.ps1'
    & $installer -InstallDirectory $install -ShortcutPath $shortcut -Confirm:$false
    Check (Test-Path -LiteralPath (Join-Path $install 'GitHubCompanion.exe')) 'App missing after installation.'
    Check (Test-Path -LiteralPath (Join-Path $install 'GitHubCompanion.Hook.exe')) 'Helper missing after installation.'
    Check (Test-Path -LiteralPath $shortcut) 'Start menu shortcut missing.'
    $appRuntime = Get-Content -LiteralPath (Join-Path $install 'GitHubCompanion.runtimeconfig.json') -Raw | ConvertFrom-Json
    $hookRuntime = Get-Content -LiteralPath (Join-Path $install 'GitHubCompanion.Hook.runtimeconfig.json') -Raw | ConvertFrom-Json
    Check ($appRuntime.runtimeOptions.tfm -eq 'net10.0' -and $hookRuntime.runtimeOptions.tfm -eq 'net10.0') 'Unexpected runtime target.'
    Check (@($appRuntime.runtimeOptions.includedFrameworks | Where-Object { $_.name -eq 'Microsoft.WindowsDesktop.App' -and $_.version -like '10.0.*' }).Count -eq 1) 'Self-contained desktop framework missing.'
    Check (@($hookRuntime.runtimeOptions.includedFrameworks | Where-Object { $_.name -eq 'Microsoft.NETCore.App' -and $_.version -like '10.0.*' }).Count -eq 1) 'Self-contained hook runtime missing.'
    $link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
    Check ($link.TargetPath -eq (Join-Path $install 'GitHubCompanion.exe')) 'Incorrect shortcut target.'
    Check ($link.IconLocation -eq "$(Join-Path $install 'GitHubCompanion.exe'),0") 'Incorrect shortcut icon.'

    $app = Start-Process -FilePath (Join-Path $install 'GitHubCompanion.exe') -ArgumentList '--package-check' -PassThru
    Check $app.WaitForExit(30000) 'Offline package check timed out.'
    Check ($app.ExitCode -eq 0) "Offline app package check failed: $($app.ExitCode)."
    $hook = New-Object Diagnostics.Process
    $hook.StartInfo = New-Object Diagnostics.ProcessStartInfo
    $hook.StartInfo.FileName = Join-Path $install 'GitHubCompanion.Hook.exe'
    $hook.StartInfo.Arguments = 'notification'
    $hook.StartInfo.UseShellExecute = $false
    $hook.StartInfo.RedirectStandardInput = $true
    $hook.StartInfo.RedirectStandardOutput = $true
    $hook.StartInfo.RedirectStandardError = $true
    Check $hook.Start() 'Helper could not start.'
    $hook.StandardInput.Write('{"sessionId":"package-check","timestamp":1,"notification_type":"not-supported"}')
    $hook.StandardInput.Close()
    $hookOutput = $hook.StandardOutput.ReadToEnd()
    $hookError = $hook.StandardError.ReadToEnd()
    Check $hook.WaitForExit(30000) 'Offline helper check timed out.'
    Check ($hook.ExitCode -eq 0 -and $hookOutput.Trim() -eq '{}' -and $hookError -eq '') 'Offline helper check failed.'

    $extra = Join-Path $install 'user-file.txt'
    [IO.File]::WriteAllText($extra, 'keep')
    & $installer -InstallDirectory $install -ShortcutPath $shortcut -Confirm:$false
    Check ((Get-Content -LiteralPath $extra -Raw) -eq 'keep') 'Update removed an unmanaged file.'
    $changed = Join-Path $install 'GitHubCompanion.Hook.runtimeconfig.json'
    [IO.File]::AppendAllText($changed, ' ')
    $blocked = $false
    try { & $installer -InstallDirectory $install -ShortcutPath $shortcut -Confirm:$false }
    catch { $blocked = $_.Exception.Message -like '*modified*' }
    Check $blocked 'Update did not protect a modified managed file.'
    & $uninstaller -InstallDirectory $install -ShortcutPath $shortcut -Confirm:$false
    Check (Test-Path -LiteralPath $changed) 'Uninstall removed the modified file.'
    Check (Test-Path -LiteralPath $extra) 'Uninstall removed an unmanaged file.'
    Check (-not (Test-Path -LiteralPath $shortcut)) 'Uninstall left the matching shortcut.'
    Check (Test-Path -LiteralPath (Join-Path $install '.github-companion-files.json')) 'Uninstall lost the modified-file manifest.'
    Copy-Item -LiteralPath (Join-Path $extract 'payload\GitHubCompanion.Hook.runtimeconfig.json') -Destination $changed -Force
    & $uninstaller -InstallDirectory $install -ShortcutPath $shortcut -Confirm:$false
    Check (-not (Test-Path -LiteralPath $changed)) 'Retry did not remove the restored managed file.'
    Check (Test-Path -LiteralPath $extra) 'Retry removed an unmanaged file.'

    $legacy = Join-Path $root 'legacy'
    [IO.Directory]::CreateDirectory($legacy) | Out-Null
    [IO.File]::WriteAllText((Join-Path $legacy '.github-companion-install'), 'GitHub Companion per-user installation')
    [IO.File]::WriteAllText((Join-Path $legacy 'user-file.txt'), 'legacy')
    if ($PreviousPackage) {
        foreach ($name in @('GitHubCompanion.exe', 'GitHubCompanion.Hook.exe', 'GitHubCompanion.Hook.runtimeconfig.json')) {
            Copy-Item -LiteralPath (Join-Path $previousExtract "payload\$name") -Destination $legacy
        }
        [IO.File]::WriteAllText((Join-Path $legacy 'GitHubCompanion.Hook.pdb'), 'legacy debug file')
    }
    & $installer -InstallDirectory $legacy -ShortcutPath $shortcut -Confirm:$false
    if ($PreviousPackage) {
        $legacyRuntime = Get-Content -LiteralPath (Join-Path $legacy 'GitHubCompanion.Hook.runtimeconfig.json') -Raw | ConvertFrom-Json
        Check ($legacyRuntime.runtimeOptions.tfm -eq 'net10.0') 'Legacy no-manifest upgrade did not replace the helper runtime.'
        Check ((Get-Content -LiteralPath (Join-Path $legacy 'GitHubCompanion.Hook.pdb') -Raw) -eq 'legacy debug file') 'Legacy upgrade removed an unmanaged file.'
    }
    & $uninstaller -InstallDirectory $legacy -ShortcutPath $shortcut -Confirm:$false
    Check ((Get-Content -LiteralPath (Join-Path $legacy 'user-file.txt') -Raw) -eq 'legacy') 'Legacy update or uninstall removed an unrelated file.'
    $unrecognized = Join-Path $root 'unrecognized'
    [IO.Directory]::CreateDirectory($unrecognized) | Out-Null
    $blocked = $false
    try { & $installer -InstallDirectory $unrecognized -ShortcutPath $shortcut -Confirm:$false }
    catch { $blocked = $_.Exception.Message -like '*not a recognized*' }
    Check $blocked 'An unrecognized installation directory was accepted.'
    [IO.File]::WriteAllText((Join-Path $unrecognized '.github-companion-install'), 'marker')
    [IO.File]::WriteAllText((Join-Path $root 'outside.txt'), 'outside')
    $invalidManifest = @{ schema = 1; files = @(@{ path = '..\outside.txt'; sha256 = ('0' * 64) }) } | ConvertTo-Json -Depth 4
    [IO.File]::WriteAllText((Join-Path $unrecognized '.github-companion-files.json'), $invalidManifest)
    $blocked = $false
    try { & $uninstaller -InstallDirectory $unrecognized -ShortcutPath $shortcut -Confirm:$false }
    catch { $blocked = $_.Exception.Message -like '*manifest*' }
    Check $blocked 'A manifest with a path outside the installation was accepted.'
    Check ((Get-Content -LiteralPath (Join-Path $root 'outside.txt') -Raw) -eq 'outside') 'A file outside the installation was modified.'
    if ($PreviousPackage) {
        $upgrade = Join-Path $root 'upgrade'
        $upgradeShortcut = Join-Path $root 'upgrade-menu\GitHub Companion.lnk'
        & (Join-Path $previousExtract 'Install-GitHubCompanion.ps1') -InstallDirectory $upgrade -ShortcutPath $upgradeShortcut -Confirm:$false
        $helperPath = Join-Path $upgrade 'GitHubCompanion.Hook.exe'
        $hookFile = Join-Path $root 'simulated-hook.json'
        [IO.File]::WriteAllText($hookFile, (@{ exec = $helperPath } | ConvertTo-Json))
        $hookHash = (Get-FileHash -LiteralPath $hookFile -Algorithm SHA256).Hash
        $runtimePath = Join-Path $upgrade 'GitHubCompanion.Hook.runtimeconfig.json'
        Check ((Get-Content -LiteralPath $runtimePath -Raw | ConvertFrom-Json).runtimeOptions.tfm -eq 'net9.0') 'Previous package was not the expected .NET 9 build.'
        $obsolete = @(Get-ChildItem -LiteralPath $upgrade -Filter 'mscordaccore_amd64_amd64_9*.dll')
        Check ($obsolete.Count -eq 1) 'Expected previous-runtime diagnostic file missing.'
        $modifiedObsolete = Join-Path $upgrade 'old-managed-test.dat'
        [IO.File]::WriteAllText($modifiedObsolete, 'original')
        $manifestPath = Join-Path $upgrade '.github-companion-files.json'
        $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        $manifest.files = @($manifest.files) + @([pscustomobject]@{
            path = 'old-managed-test.dat'; sha256 = (Get-FileHash -LiteralPath $modifiedObsolete -Algorithm SHA256).Hash
        })
        [IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 4))
        [IO.File]::WriteAllText($modifiedObsolete, 'changed')
        & $installer -InstallDirectory $upgrade -ShortcutPath $upgradeShortcut -Confirm:$false
        Check (-not (Test-Path -LiteralPath $obsolete[0].FullName)) 'Upgrade left the obsolete managed .NET 9 diagnostic file.'
        Check ((Get-Content -LiteralPath $modifiedObsolete -Raw) -eq 'changed') 'Upgrade removed a modified obsolete managed file.'
        Check ((Get-FileHash -LiteralPath $hookFile -Algorithm SHA256).Hash -eq $hookHash) 'Upgrade modified a simulated hook registration.'
        Check ((Get-Content -LiteralPath $hookFile -Raw | ConvertFrom-Json).exec -eq $helperPath -and
               (Test-Path -LiteralPath $helperPath)) 'Upgrade changed the registered helper path.'
        Check ((Get-Content -LiteralPath $runtimePath -Raw | ConvertFrom-Json).runtimeOptions.tfm -eq 'net10.0') 'Upgrade did not replace the helper runtime.'
        $upgradedApp = Start-Process -FilePath (Join-Path $upgrade 'GitHubCompanion.exe') -ArgumentList '--package-check' -PassThru
        Check $upgradedApp.WaitForExit(30000) 'Upgraded app package check timed out.'
        Check ($upgradedApp.ExitCode -eq 0) 'Upgraded app package check failed.'
        $upgradedHook = New-Object Diagnostics.Process
        $upgradedHook.StartInfo = New-Object Diagnostics.ProcessStartInfo
        $upgradedHook.StartInfo.FileName = $helperPath
        $upgradedHook.StartInfo.Arguments = 'notification'
        $upgradedHook.StartInfo.UseShellExecute = $false
        $upgradedHook.StartInfo.RedirectStandardInput = $true
        $upgradedHook.StartInfo.RedirectStandardOutput = $true
        $upgradedHook.StartInfo.RedirectStandardError = $true
        Check $upgradedHook.Start() 'Upgraded helper could not start.'
        $upgradedHook.StandardInput.Write('{"sessionId":"package-check","timestamp":1,"notification_type":"not-supported"}')
        $upgradedHook.StandardInput.Close()
        $output = $upgradedHook.StandardOutput.ReadToEnd()
        $errorOutput = $upgradedHook.StandardError.ReadToEnd()
        Check $upgradedHook.WaitForExit(30000) 'Upgraded helper check timed out.'
        Check ($upgradedHook.ExitCode -eq 0 -and $output.Trim() -eq '{}' -and $errorOutput -eq '') 'Upgraded helper check failed.'
        & $uninstaller -InstallDirectory $upgrade -ShortcutPath $upgradeShortcut -Confirm:$false
        Check ((Get-FileHash -LiteralPath $hookFile -Algorithm SHA256).Hash -eq $hookHash) 'Uninstall modified a simulated hook registration.'
    }
    Write-Host 'Package install, offline launch, update and uninstall checks passed.'
} finally {
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}
