# Helper: Save-WindowShot saves a PNG of one application's window (not the whole screen).
Add-Type -AssemblyName System.Drawing
if (-not ("WinCap" -as [type])) {
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WinCap {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out RECT r, int size);
}
"@
}
[WinCap]::SetProcessDPIAware() | Out-Null

function Find-AppWindow([string]$Process, [string]$TitleLike = "*") {
    Get-Process -Name $Process -ErrorAction SilentlyContinue |
        Where-Object { $_.MainWindowHandle -ne 0 -and $_.MainWindowTitle -like $TitleLike } |
        Select-Object -First 1
}

function Save-WindowShot([string]$Process, [string]$Name, [string]$TitleLike = "*") {
    $p = Find-AppWindow $Process $TitleLike
    if (-not $p) { Write-Host "No window found for '$Process'"; return }
    $h = $p.MainWindowHandle
    [WinCap]::SetForegroundWindow($h) | Out-Null
    Start-Sleep -Milliseconds 400
    $r = New-Object WinCap+RECT
    # extended frame bounds = the visible window without the invisible resize border
    if ([WinCap]::DwmGetWindowAttribute($h, 9, [ref]$r, 16) -ne 0) { [WinCap]::GetWindowRect($h, [ref]$r) | Out-Null }
    $w = $r.R - $r.L; $hgt = $r.B - $r.T
    # Whole window rect (PrintWindow draws relative to it), then crop to the visible frame.
    $full = New-Object WinCap+RECT
    [WinCap]::GetWindowRect($h, [ref]$full) | Out-Null
    $fw = $full.R - $full.L; $fh = $full.B - $full.T
    $raw = New-Object System.Drawing.Bitmap $fw, $fh
    $g = [System.Drawing.Graphics]::FromImage($raw)
    $dc = $g.GetHdc()
    $ok = [WinCap]::PrintWindow($h, $dc, 2)      # draws only this window, so overlapping windows are not captured
    $g.ReleaseHdc($dc); $g.Dispose()
    $crop = New-Object System.Drawing.Rectangle ($r.L - $full.L), ($r.T - $full.T), $w, $hgt
    $bmp = $raw.Clone($crop, $raw.PixelFormat); $raw.Dispose()
    # Fallback: copy from the screen if PrintWindow gave an empty (black) image.
    $black = $true
    foreach ($fx in 0.25, 0.5, 0.75) { foreach ($fy in 0.25, 0.5, 0.75) {
        $c = $bmp.GetPixel([int]($w * $fx), [int]($hgt * $fy)); if ($c.R + $c.G + $c.B -gt 30) { $black = $false } } }
    if (-not $ok -or $black) {
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size); $g.Dispose()
    }
    $dir = Join-Path (Split-Path $PSScriptRoot -Parent) "screenshots"
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $file = Join-Path $dir "$Name.png"
    $bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
    Write-Host "[saved screenshots\$Name.png]"
}
