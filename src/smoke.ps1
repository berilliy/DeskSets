# Windows PowerShell 5.1 or later, in a signed-in Explorer session.
# No changes to startup or Desktop settings. No administrator privileges.
param([string]$Exe = (Join-Path $PSScriptRoot '..\DeskSets.exe'))
$ErrorActionPreference = 'Stop'
$binary = Get-Item -LiteralPath $Exe
$version = $binary.VersionInfo
if ($version.ProductName -ne 'DeskSets' -or $version.FileMajorPart -ne 1 -or
    $version.FileMinorPart -ne 0 -or $version.FileBuildPart -ne 0 -or
    $version.FilePrivatePart -ne 1 -or !$version.IsPreRelease) {
    throw 'Unexpected version information'
}
function Get-DeskSetsState {
    $base = 'Software\Microsoft\Windows\CurrentVersion'
    $root = [Microsoft.Win32.Registry]::CurrentUser
    $state = foreach ($pair in @(
        @{Key="$base\Explorer\User Shell Folders"; Name='Desktop'},
        @{Key="$base\Run"; Name='DeskSets'},
        @{Key='Software\DeskSetsLite'; Name='HomeId'},
        @{Key='Software\DeskSetsLite'; Name='PendingSwitch1'},
        @{Key='Software\DeskSetsLite'; Name='PendingArchive1'}
    )) {
        $key = $root.OpenSubKey($pair.Key)
        if ($null -eq $key) { '<missing>'; continue }
        try {
            $item = $key.GetValue($pair.Name,$null,[Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
            if ($item -is [byte[]]) { [Convert]::ToBase64String($item) }
            else { [string]$item }
        } finally { $key.Dispose() }
    }
    return $state -join '|'
}
$before = Get-DeskSetsState
$proc = Start-Process -FilePath $binary.FullName -ArgumentList '--check' -PassThru
if (!$proc.WaitForExit(30000)) { throw 'Desktop check took over 30 seconds' }
if ((Get-DeskSetsState) -ne $before) { throw 'State changed during check. Repeat with no desktop switches.' }
if ($proc.ExitCode -ne 0) { throw "Shell check returned $($proc.ExitCode). See README.md." }
Get-FileHash -LiteralPath $binary.FullName -Algorithm SHA256
Write-Output 'PASS Windows: version, Explorer view enumeration and unchanged user configuration.'
