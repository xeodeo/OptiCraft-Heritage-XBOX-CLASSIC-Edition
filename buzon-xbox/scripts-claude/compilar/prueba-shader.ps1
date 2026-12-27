# shader (buzon 241): boots the autotest ISO, takes one picture 9 s into each step, then lets it
# fly for -FlySeconds. Closes ONLY the xemu it started. Run under BUILD.lock.
param([int]$FlySeconds = 240)
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$dir = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\241-capturas"
New-Item -ItemType Directory -Force $dir | Out-Null
$out = "$dir\log.txt"; Remove-Item $out -ErrorAction SilentlyContinue
# Select-String stops the script when the log does not exist yet, so create it empty.
New-Item -ItemType File $out | Out-Null
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-shader\bin\xbox-autotest\OptiCraft.iso"
$l = Start-Process python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$out`"" -PassThru -WindowStyle Hidden
$x = Start-Process "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`"" -PassThru
try {
  $end = (Get-Date).AddSeconds(300)
  for ($n = 0; $n -lt 6; $n++) {
    while (-not (Select-String -Path $out -SimpleMatch "shaderab step=$n " -Quiet -ErrorAction SilentlyContinue)) {
      if ((Get-Date) -gt $end -or $x.HasExited) { "no llego al paso $n"; return }
      Start-Sleep -Milliseconds 500
    }
    Start-Sleep -Seconds 7
    & "$sp\cap208.ps1" -Out "$dir\paso$n.png" -XPid $x.Id
    # A second picture with the option on: the difference between both is what moves.
    if ($n % 2 -eq 1) { Start-Sleep -Milliseconds 700; & "$sp\cap208.ps1" -Out "$dir\paso${n}b.png" -XPid $x.Id }
  }
  Start-Sleep -Seconds $FlySeconds
} finally {
  Stop-Process -Id $x.Id -Force -ErrorAction SilentlyContinue
  Start-Sleep 2
  Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue
}
Select-String -Path $out -Pattern "height 0|non-positive" | Group-Object Pattern | ForEach-Object { "$($_.Name): $($_.Count)" }
Select-String -Path $out -Pattern "height 0" | Select-Object -First 30 | ForEach-Object { $_.Line }
