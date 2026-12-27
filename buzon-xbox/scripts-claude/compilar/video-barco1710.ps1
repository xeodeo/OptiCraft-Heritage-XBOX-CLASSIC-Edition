# Boat test of the 1.7.10 shader autotest (buzon 225): 20 s of rowing, then the probe lines.
$sp = $PSScriptRoot; $root = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"; $dir = "$root\buzon-xbox\249-barco1710"
New-Item -ItemType Directory -Force $dir | Out-Null
$out = "$dir\log.txt"; New-Item -ItemType File -Force $out | Out-Null
$bin = "$root\wt-1710-shader\bin\xbox-autotest"; $stage = "$bin\iso"; $iso = "$bin\barco.iso"
Remove-Item "$stage\shaderab.txt","$stage\autoworld.txt" -ErrorAction SilentlyContinue
"1" | Set-Content -Encoding ascii "$stage\barco.txt"
if (Test-Path $iso) { Remove-Item $iso -Force }
& "$root\xbox-tools\artifacts\extract-xiso.exe" -c $stage $iso | Out-Null
Remove-Item "$stage\barco.txt"
$l = Start-Process python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$out`"" -PassThru -WindowStyle Hidden
$x = Start-Process "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`"" -PassThru
try {
  $end = (Get-Date).AddSeconds(120)
  while (-not (Select-String -Path $out -SimpleMatch "player boards" -Quiet)) {
    if ((Get-Date) -gt $end -or $x.HasExited) { "barco: no llego a subirse"; return }
    Start-Sleep -Milliseconds 200
  }
  "barco: " + (& "$sp\grabar-pid.ps1" -Out "$dir\barco.mp4" -XPid $x.Id -Seconds 20)
  $end = (Get-Date).AddSeconds(25)
  while (-not (Select-String -Path $out -SimpleMatch "[PROBE] END" -Quiet) -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 300 }
} finally {
  Stop-Process -Id $x.Id -Force -ErrorAction SilentlyContinue; Start-Sleep 1
  Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue
}
Select-String -Path $out -Pattern "player boards|gets off|hit:|PROBE|crash\]" | ForEach-Object { $_.Line }
