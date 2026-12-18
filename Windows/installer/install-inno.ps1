# Makes sure Inno Setup 6.7 or later is installed (BaKey.iss uses its page background images) and prints ISCC.exe's path.
# On GitHub's Windows images this is usually there already; otherwise it comes from Chocolatey.
#   $iscc = & Windows/installer/install-inno.ps1
$ErrorActionPreference = 'Stop'

function Find-Iscc {
    $all = Get-ChildItem -Path 'C:\Program Files\Inno Setup*\ISCC.exe', 'C:\Program Files (x86)\Inno Setup*\ISCC.exe' -ErrorAction SilentlyContinue |
        ForEach-Object {
            # product version text such as "6.7.1"
            $text = "$($_.VersionInfo.ProductVersion)"
            $v = if ($text -match '(\d+)\.(\d+)(\.(\d+))?') { [version]('{0}.{1}.{2}' -f $Matches[1], $Matches[2], ($Matches[4] ?? '0')) } else { [version]'0.0' }
            Write-Host "found $($_.FullName): '$text' -> $v"
            [pscustomobject]@{ Path = $_.FullName; Version = $v }
        }
    $all | Where-Object { $_.Version -ge [version]'6.7.0' } | Sort-Object Version -Descending | Select-Object -First 1
}

$found = Find-Iscc
if (-not $found) {
    # Chocolatey's innosetup package follows the Inno Setup 6 line (6.7.x), which is enough
    choco upgrade innosetup -y --no-progress | Out-Host
    $found = Find-Iscc
}
if (-not $found) { throw 'Inno Setup 6.7 or later could not be installed' }
Write-Host "Inno Setup $($found.Version): $($found.Path)"
$found.Path
