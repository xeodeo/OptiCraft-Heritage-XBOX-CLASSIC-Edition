# render-1710 (buzon 256): boots wt-125-brazo autotest ISO in xemu with 64 MB (copy of xemu.toml, the
# user's config untouched) for -Seconds, logs UDP 9998 into -Out, captures ONLY this xemu window on each
# "[autoskin] SNAP <name>" line into -Shots, then closes ONLY the xemu it started. Run under BUILD.lock.
param([string]$Out, [string]$Shots, [int]$Seconds = 420)
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-125-brazo\bin\xbox-autotest\OptiCraft.iso"
$cfg = "$sp\xemu-brazo64.toml"
(Get-Content "C:\RetroXeo\emulators\xemu\xemu.toml") -replace "mem_limit = '128'", "mem_limit = '64'" | Set-Content -Encoding ascii $cfg
New-Item -ItemType Directory -Force $Shots | Out-Null
if (Test-Path $Out) { Remove-Item $Out -Force }
$listener = Start-Process -FilePath python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$Out`"" -PassThru -WindowStyle Hidden
$xemu = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-config_path `"$cfg`" -dvd_path `"$iso`"" -PassThru
"xemu pid $($xemu.Id) listener pid $($listener.Id)"
$end = (Get-Date).AddSeconds($Seconds)
$pos = 0
while ((Get-Date) -lt $end -and -not $xemu.HasExited) {
  Start-Sleep -Milliseconds 700
  if (-not (Test-Path $Out)) { continue }
  $fs = [System.IO.File]::Open($Out, 'Open', 'Read', 'ReadWrite')
  $fs.Seek($pos, 'Begin') | Out-Null
  $sr = New-Object System.IO.StreamReader($fs)
  $text = $sr.ReadToEnd(); $pos = $fs.Position; $sr.Close()
  foreach ($m in [regex]::Matches($text, '\[autoskin\] SNAP (\S+)')) {
    Start-Sleep -Milliseconds 800
    & powershell -NoProfile -ExecutionPolicy Bypass -File "$sp\cap208.ps1" -Out "$Shots\$($m.Groups[1].Value).png" -XPid $xemu.Id | Out-Null
    "captured $($m.Groups[1].Value)"
  }
}
Stop-Process -Id $xemu.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 2
Stop-Process -Id $listener.Id -Force -ErrorAction SilentlyContinue
"log lines: " + (Get-Content $Out -ErrorAction SilentlyContinue | Measure-Object -Line).Lines
