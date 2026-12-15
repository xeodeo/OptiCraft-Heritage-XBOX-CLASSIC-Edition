# Controla PCSX2 desde fuera para probar la PS2 sin el usuario (02-12-2026).
# Uso: . .\pcsx2-control.ps1 ; Send-Pcsx2Key K 150 ; Save-Pcsx2Shot C:\ruta\foto.png
# Teclas (inis/PCSX2.ini Pad1): X=K O=L Cuadrado=J Triangulo=I Start=Return Select=Back
# L1=Q R1=E L2=1 R2=3, cruceta = flechas, stick izq = WASD, stick der = TFGH.
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;
public static class Pcsx2Ctl {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  public static void Key(byte vk, int ms) {
    byte sc = (byte)MapVirtualKey(vk, 0);
    uint ext = (vk >= 0x25 && vk <= 0x28) ? 1u : 0u;
    keybd_event(vk, sc, ext, UIntPtr.Zero);
    System.Threading.Thread.Sleep(ms);
    keybd_event(vk, sc, ext | 2u, UIntPtr.Zero);
  }
  public static void Shot(IntPtr h, string path) {
    RECT r; GetWindowRect(h, out r);
    using (var bmp = new Bitmap(r.R - r.L, r.B - r.T)) {
      using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
      bmp.Save(path, System.Drawing.Imaging.ImageFormat.Png);
    }
  }
}
"@ -ReferencedAssemblies System.Drawing

function Get-Pcsx2Window {
    $p = Get-Process pcsx2-qt -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } |
         Sort-Object { $_.MainWindowTitle.Length } -Descending | Select-Object -First 1
    if ($null -eq $p) { throw "PCSX2 no esta abierto" }
    return $p.MainWindowHandle
}

$script:VK = @{ K=0x4B; L=0x4C; J=0x4A; I=0x49; Return=0x0D; Back=0x08; Q=0x51; E=0x45; '1'=0x31; '3'=0x33;
    Up=0x26; Down=0x28; Left=0x25; Right=0x27; W=0x57; A=0x41; S=0x53; D=0x44; T=0x54; F=0x46; G=0x47; H=0x48 }

function Send-Pcsx2Key([string]$name, [int]$ms = 120) {
    $h = Get-Pcsx2Window
    [Pcsx2Ctl]::SetForegroundWindow($h) | Out-Null
    Start-Sleep -Milliseconds 60
    [Pcsx2Ctl]::Key([byte]$script:VK[$name], $ms)
    Start-Sleep -Milliseconds 150
}

function Save-Pcsx2Shot([string]$path) {
    [Pcsx2Ctl]::Shot((Get-Pcsx2Window), $path)
}
