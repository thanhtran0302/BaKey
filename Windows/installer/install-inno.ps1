# Makes sure Inno Setup is installed and prints ISCC.exe's path. BaKey.iss needs 6.7 or later (page background images)
# and stops with a clear error on an older one; GitHub's Windows images have 6.7, Chocolatey installs it otherwise.
#   $iscc = & Windows/installer/install-inno.ps1
$ErrorActionPreference = 'Stop'

function Find-Iscc {
    Get-ChildItem -Path 'C:\Program Files\Inno Setup*\ISCC.exe', 'C:\Program Files (x86)\Inno Setup*\ISCC.exe' -ErrorAction SilentlyContinue |
        Sort-Object { $_.Directory.Name } -Descending | Select-Object -First 1
}

$found = Find-Iscc
if (-not $found) {
    choco install innosetup -y --no-progress | Out-Host
    $found = Find-Iscc
}
if (-not $found) { throw 'Inno Setup could not be installed' }
Write-Host "Inno Setup: $($found.FullName)"
$found.FullName
