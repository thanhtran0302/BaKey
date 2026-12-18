# Makes sure Inno Setup 6.7 or later is installed (BaKey.iss uses its page background images) and prints ISCC.exe's path.
# GitHub's Windows images ship an older Inno Setup 6, so CI installs the current release (Inno Setup 7) first.
#   $iscc = & Windows/installer/install-inno.ps1
$ErrorActionPreference = 'Stop'

function Find-Iscc {
    Get-ChildItem -Path 'C:\Program Files\Inno Setup*\ISCC.exe', 'C:\Program Files (x86)\Inno Setup*\ISCC.exe' -ErrorAction SilentlyContinue |
        ForEach-Object { [pscustomobject]@{ Path = $_.FullName; Version = [version]('{0}.{1}.{2}' -f $_.VersionInfo.FileMajorPart, $_.VersionInfo.FileMinorPart, $_.VersionInfo.FileBuildPart) } } |
        Where-Object { $_.Version -ge [version]'6.7.0' } |
        Sort-Object Version -Descending | Select-Object -First 1
}

$found = Find-Iscc
if (-not $found) {
    $setup = Join-Path $env:RUNNER_TEMP 'innosetup.exe'
    if (-not $env:RUNNER_TEMP) { $setup = Join-Path $env:TEMP 'innosetup.exe' }
    try {
        Invoke-WebRequest -Uri 'https://jrsoftware.org/download.php/is.exe?site=1' -OutFile $setup -UseBasicParsing
        $p = Start-Process -FilePath $setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', '/ALLUSERS' -Wait -PassThru
        if ($p.ExitCode) { throw "Inno Setup installer exit code $($p.ExitCode)" }
    } catch {
        Write-Host "Direct download failed ($_), trying Chocolatey"
        choco upgrade innosetup -y --no-progress | Out-Host
    }
    $found = Find-Iscc
}
if (-not $found) { throw 'Inno Setup 6.7 or later could not be installed' }
Write-Host "Inno Setup $($found.Version): $($found.Path)"
$found.Path
