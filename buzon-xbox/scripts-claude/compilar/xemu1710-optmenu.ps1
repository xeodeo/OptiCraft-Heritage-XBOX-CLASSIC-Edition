# optmenu-1710 (buzon 243): runs menus-<Tag>.iso in a 64 MB xemu (log UDP 9998), one picture of each
# screen, then closes the window (the disk image is flushed, the console just loses power) and boots
# reload-<Tag>.iso to hash the saved world. Closes ONLY the xemu it started. Run under BUILD.lock.
param([string]$Tag = "antes", [int]$MaxSeconds = 1100, [switch]$NoReload)
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$bin = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-optmenu\bin\xbox-autotest"
$dir = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\243-capturas"
New-Item -ItemType Directory -Force $dir | Out-Null
$cfg = "$sp\xemu-optmenu.toml"
(Get-Content "C:\RetroXeo\emulators\xemu\xemu.toml") -replace "mem_limit = '128'", "mem_limit = '64'" | Set-Content -Encoding ascii $cfg
function Run-Iso([string]$iso, [string]$log, [string]$endMark, [int]$max, [bool]$shots) {
  Remove-Item $log -ErrorAction SilentlyContinue
  $l = Start-Process python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$log`"" -PassThru -WindowStyle Hidden
  $x = Start-Process "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-config_path `"$cfg`" -dvd_path `"$iso`"" -PassThru
  $t0 = Get-Date; $done = @{}; $queue = @()
  try {
    while (((Get-Date) - $t0).TotalSeconds -lt $max -and -not $x.HasExited) {
      Start-Sleep -Milliseconds 700
      if (-not (Test-Path $log)) { continue }
      $text = @(Select-String -Path $log -Pattern "menu243\] (begin ([LJ]-\S+|x-done)|reload done)" | ForEach-Object { $_.Matches[0].Groups[1].Value })
      if ($shots) {
        foreach ($m in $text) { if ($m -match "begin ([LJ]-\S+)" -and -not $done[$Matches[1]]) { $done[$Matches[1]] = (Get-Date) ; $queue += $Matches[1] } }
        foreach ($n in @($queue)) { if (((Get-Date) - $done[$n]).TotalSeconds -gt 5) { & "$sp\cap208.ps1" -Out "$dir\$Tag-$n.png" -XPid $x.Id | Out-Null; $queue = @($queue | Where-Object { $_ -ne $n }) } }
      }
      if ($text -contains $endMark) { Start-Sleep 3; break }
      if (@(Select-String -Path $log -SimpleMatch "begin settle").Count -gt 1) { "REBOOTED (crash)"; break }
    }
    "{0}: {1:n0} s, exited={2}" -f $endMark, ((Get-Date) - $t0).TotalSeconds, $x.HasExited
  } finally {
    if (-not $x.HasExited) { $x.CloseMainWindow() | Out-Null; if (-not $x.WaitForExit(15000)) { "forced close"; Stop-Process -Id $x.Id -Force } }
    Start-Sleep 1
    Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue
  }
}
Run-Iso "$bin\menus-$Tag.iso" "$dir\log-$Tag.txt" "begin x-done" $MaxSeconds $true
if (-not $NoReload) { Run-Iso "$bin\reload-$Tag.iso" "$dir\log-$Tag-reload.txt" "reload done" 240 $false }
