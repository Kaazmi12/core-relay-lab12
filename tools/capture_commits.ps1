# Opens the GitHub commit history in an Edge app window and saves two overlapping screenshots.
param([string]$Url = "https://github.com/Kaazmi12/core-relay-lab12/commits/main")
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public static class WinFind {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public static IntPtr Find(string part) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, p) => { if (!IsWindowVisible(h)) return true; var sb = new StringBuilder(512);
      GetWindowText(h, sb, 512); if (sb.ToString().Contains(part)) { found = h; return false; } return true; }, IntPtr.Zero);
    return found;
  }
}
"@
[WinFind]::SetProcessDPIAware() | Out-Null
$dir = Join-Path (Split-Path $PSScriptRoot -Parent) "screenshots"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"
$head = (git -c safe.directory=* rev-parse HEAD).Trim()
$pages = @(@($Url, "commit_history_1"), @("$Url`?after=$head+6", "commit_history_2"))
foreach ($pg in $pages) {
    $p = Start-Process $edge -ArgumentList "--app=$($pg[0])", "--window-size=1280,1000", "--new-window" -PassThru
    Start-Sleep -Seconds 7
    $h = [WinFind]::Find("Commits")
    if ($h -eq [IntPtr]::Zero) { Write-Host "Commit window not found"; continue }
    $r = New-Object WinFind+RECT; [WinFind]::GetWindowRect($h, [ref]$r) | Out-Null
    $bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
    $g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
    [WinFind]::PrintWindow($h, $dc, 2) | Out-Null; $g.ReleaseHdc($dc); $g.Dispose()
    $bmp.Save((Join-Path $dir "$($pg[1]).png"), [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
    Add-Type -AssemblyName Microsoft.VisualBasic
    Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WinClose$($pg[1]) { [DllImport("user32.dll")] public static extern IntPtr PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }
"@
    [void]("WinClose$($pg[1])" -as [type])::PostMessage($h, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Seconds 1
}
Write-Host "done"
