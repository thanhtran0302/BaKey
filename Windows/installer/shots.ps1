# Screenshots of every installer screen, for reviewing the installer's look without a Windows machine at hand.
# Used by .github/workflows/installer.yml with a Setup built with /DShots (which holds the Installing page for a moment).
#   shots.ps1 -Setup out\BaKey-shots.exe -OldSetup out\BaKey-old.exe -Out shots
# For each case: a fresh install (Welcome, Installing, Ready); for some, an update over an older version installed silently
# (the update screens) and the same version again (the reinstall screen).
# Files: <lang>-<theme>-<n>-<screen>.png
param([Parameter(Mandatory)] [string] $Setup, [Parameter(Mandatory)] [string] $OldSetup, [Parameter(Mandatory)] [string] $Out)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Win {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumProc f, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern IntPtr PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out RECT r, int n);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassName(h, s, 256); return s.ToString(); }
    public static IntPtr Top(string cls) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => { if (IsWindowVisible(h) && Cls(h) == cls) { found = h; return false; } return true; }, IntPtr.Zero);
        return found;
    }
    // the wizard's visible, enabled buttons, left to right
    public static List<IntPtr> Buttons(IntPtr parent) {
        var list = new List<IntPtr>();
        EnumChildWindows(parent, (h, l) => { if (Cls(h) == "TNewButton" && IsWindowVisible(h) && IsWindowEnabled(h)) list.Add(h); return true; }, IntPtr.Zero);
        list.Sort((a, b) => { RECT ra, rb; GetWindowRect(a, out ra); GetWindowRect(b, out rb); return ra.Left.CompareTo(rb.Left); });
        return list;
    }
    public static RECT Bounds(IntPtr h) {
        RECT r; if (DwmGetWindowAttribute(h, 9, out r, Marshal.SizeOf(typeof(RECT))) != 0) GetWindowRect(h, out r); return r;
    }
}
'@

function Wait-Wizard([int] $seconds = 30) {
    $end = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $end) { $h = [Win]::Top('TWizardForm'); if ($h -ne [IntPtr]::Zero) { return $h }; Start-Sleep -Milliseconds 200 }
    throw 'the wizard did not appear'
}

function Shot([IntPtr] $h, [string] $name) {
    [Win]::SetForegroundWindow($h) | Out-Null
    Start-Sleep -Milliseconds 600
    $r = [Win]::Bounds($h)
    $bmp = New-Object System.Drawing.Bitmap ($r.Right - $r.Left), ($r.Bottom - $r.Top)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, $bmp.Size)
    $bmp.Save((Join-Path $Out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Host "  $name.png"
}

function Next([IntPtr] $h) {
    $b = [Win]::Buttons($h)
    [Win]::PostMessage($b[$b.Count - 1], 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null   # BM_CLICK on the rightmost
}

function Remove-BaKey {
    $u = Join-Path $env:LOCALAPPDATA 'Programs\BaKey\unins000.exe'
    if (Test-Path $u) { Start-Process $u -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES' -Wait; Start-Sleep 2 }
}

function Run-Setup([string] $lang, [string] $prefix, [bool] $full, [bool] $welcomeOnly = $false) {
    $p = Start-Process -FilePath $Setup -ArgumentList "/LANG=$lang" -PassThru
    $h = Wait-Wizard
    Start-Sleep -Milliseconds 1500
    Shot $h "$prefix-1-welcome"
    if ($welcomeOnly) {
        # close without the "exit Setup?" question: Setup runs as <name>.exe and its <name>.tmp child
        $base = [IO.Path]::GetFileNameWithoutExtension($Setup)
        Get-Process | Where-Object { $_.ProcessName -like "$base*" } | Stop-Process -Force
        Start-Sleep 2; return
    }
    Next $h
    if ($full) { Start-Sleep -Milliseconds 1200; Shot $h "$prefix-2-installing" }
    Start-Sleep -Seconds 5
    $h = Wait-Wizard
    Shot $h "$prefix-3-ready"
    # leave "Open BaKey now" as it is: the test build's BaKey.exe is a stand-in that exits at once
    Next $h
    if (-not $p.WaitForExit(30000)) { $p.Kill() }
}

function Set-Theme([bool] $dark) {
    $v = if ($dark) { 0 } else { 1 }
    Set-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize' -Name AppsUseLightTheme -Value $v -Type DWord -Force
}

New-Item -Force 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize' | Out-Null
foreach ($case in @(@('fr', $false, $true), @('fr', $true, $true), @('en', $false, $false), @('vi', $false, $false), @('vi', $true, $false))) {
    $lang, $dark, $full = $case
    $theme = if ($dark) { 'dark' } else { 'light' }
    Write-Host "$lang $theme"
    Set-Theme $dark
    Remove-BaKey
    Run-Setup $lang "$lang-$theme" $full
    if ($full) {
        Run-Setup $lang "$lang-$theme-reinstall" $false $true
        Remove-BaKey
        Start-Process $OldSetup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES' -Wait
        Run-Setup $lang "$lang-$theme-update" $false
    }
}
Set-Theme $false
Remove-BaKey
