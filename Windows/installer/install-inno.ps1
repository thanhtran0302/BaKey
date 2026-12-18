# Makes sure Inno Setup 6.7 or later is installed (BaKey.iss uses its page background images) and prints ISCC.exe's path.
# On GitHub's Windows images this is usually there already; otherwise it comes from Chocolatey.
#   $iscc = & Windows/installer/install-inno.ps1
$ErrorActionPreference = 'Stop'

# ISCC.exe itself carries no version, so read the other files of its folder (Compil32.exe, ISCmplr.dll, Setup.e32...)
function Find-Iscc {
    $all = Get-ChildItem -Path 'C:\Program Files\Inno Setup*\ISCC.exe', 'C:\Program Files (x86)\Inno Setup*\ISCC.exe' -ErrorAction SilentlyContinue |
        ForEach-Object {
            $v = Get-ChildItem $_.DirectoryName -File | Where-Object { $_.Extension -in '.exe', '.dll', '.e32', '.e64' } |
                ForEach-Object { $i = $_.VersionInfo; [version]('{0}.{1}.{2}' -f $i.FileMajorPart, $i.FileMinorPart, $i.FileBuildPart) } |
                Sort-Object -Descending | Select-Object -First 1
            Write-Host "found $($_.FullName): $v"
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
