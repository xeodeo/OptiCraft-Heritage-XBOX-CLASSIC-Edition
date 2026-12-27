# Boots the shader autotest ISO and records 10 s of day, sunset and night with the option on.
$sp = $PSScriptRoot; $dir = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\247-mezcla"
$out = "$dir\log.txt"; New-Item -ItemType File -Force $out | Out-Null
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710\bin\xbox-autotest\OptiCraft.iso"
$l = Start-Process python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$out`"" -PassThru -WindowStyle Hidden
$x = Start-Process "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`"" -PassThru
try {
  $end = (Get-Date).AddSeconds(300)
  foreach ($s in @(@(1,"dia"),@(7,"sol"),@(8,"vuelo"))) {
    while (-not (Select-String -Path $out -SimpleMatch "$(if ($s[0] -eq 8) {"shaderab fly"} else {"shaderab step=$($s[0]) "})" -Quiet)) {
      if ((Get-Date) -gt $end -or $x.HasExited) { "no llego al paso $($s[0])"; return }
      Start-Sleep -Milliseconds 200
    }
    Start-Sleep -Milliseconds 1200
    "$($s[1]): " + (& "$sp\grabar-pid.ps1" -Out "$dir\$($s[1]).mp4" -XPid $x.Id -Seconds 10)
  }
} finally {
  Stop-Process -Id $x.Id -Force -ErrorAction SilentlyContinue; Start-Sleep 1
  Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue
}
