param([string]$Out, [int]$XemuPid)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class W6 { [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r); public struct RECT { public int L,T,R,B; } }
"@
$h=(Get-Process -Id $XemuPid).MainWindowHandle
# Own xemu only: raise it without taking focus, grab it, send it back to the bottom.
[W6]::SetWindowPos($h, [IntPtr](-1), 0,0,0,0, 0x13) | Out-Null
Start-Sleep -Milliseconds 400
$r=New-Object W6+RECT; [W6]::GetClientRect($h,[ref]$r)|Out-Null
$b=New-Object System.Drawing.Bitmap 1296,999; $g=[System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(312,9,0,0,$b.Size)
[W6]::SetWindowPos($h, [IntPtr](-2), 0,0,0,0, 0x13) | Out-Null
[W6]::SetWindowPos($h, [IntPtr](1), 0,0,0,0, 0x13) | Out-Null
$b.Save($Out); "ok $Out $($b.GetPixel(640,480))"
