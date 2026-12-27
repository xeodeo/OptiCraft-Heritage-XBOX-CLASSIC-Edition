# Texture release on back-to-menu (buzon 239): 64 MB xemu, autocycle, one picture every 20 s so the
# second and third worlds can be checked for wrong textures. Closes ONLY the xemu it started.
param([int]$Shots = 15)
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$dir = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\239-capturas"
New-Item -ItemType Directory -Force $dir | Out-Null
$out = "$dir\log-tex.txt"; Remove-Item $out -ErrorAction SilentlyContinue
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710\bin\xbox-autotest\OptiCraft.iso"
$l = Start-Process python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$out`"" -PassThru -WindowStyle Hidden
$x = Start-Process "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-config_path `"$sp\xemu-mem64.toml`" -dvd_path `"$iso`"" -PassThru
try {
  Start-Sleep -Seconds 30
  for ($n = 0; $n -lt $Shots -and -not $x.HasExited; $n++) { Start-Sleep -Seconds 20; & "$sp\cap208.ps1" -Out "$dir\tex$n.png" -XPid $x.Id }
} finally {
  Stop-Process -Id $x.Id -Force -ErrorAction SilentlyContinue
  Start-Sleep 2
  Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue
}
Select-String -Path $out -Pattern "world textures freed|autocycle menu|autocycle quit|out of memory" | ForEach-Object { $_.Line }
