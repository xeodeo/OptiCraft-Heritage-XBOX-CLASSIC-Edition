# lejos-1710 copy: if the window is minimized, shows it at the back without focus and minimizes it again.
# Captures the running xemu window (largest visible window of the process).
param([string]$Out, [int]$XemuPid)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class WCap { public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f);
  public struct RECT { public int L,T,R,B; }
  public static IntPtr Largest(uint pid){ IntPtr best=IntPtr.Zero; int ba=0; EnumWindows((h,p)=>{uint wp; GetWindowThreadProcessId(h,out wp); if(wp==pid&&IsWindowVisible(h)){RECT r; GetClientRect(h,out r); int a=(r.R-r.L)*(r.B-r.T); if(a>ba){ba=a;best=h;}} return true;},IntPtr.Zero); return best; } }
"@
$p = Get-Process -Id $XemuPid -ErrorAction SilentlyContinue
if (-not $p) { "xemu no esta abierto"; exit 1 }
$h = $p.MainWindowHandle
$min = [WCap]::IsIconic($h)
"minimizada: $min"
if ($min) { [WCap]::ShowWindow($h, 4) | Out-Null; [WCap]::SetWindowPos($h, [IntPtr]1, 0, 0, 0, 0, 0x13) | Out-Null; Start-Sleep -Milliseconds 700 }
$r = New-Object WCap+RECT
[WCap]::GetClientRect($h, [ref]$r) | Out-Null
$b = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($b)
$hdc = $g.GetHdc()
[WCap]::PrintWindow($h, $hdc, 3) | Out-Null
$g.ReleaseHdc($hdc)
if ($min) { [WCap]::ShowWindow($h, 7) | Out-Null }
$b.Save($Out)
"ok $Out"
