# mem-1710 (buzon 247): boots wt-164-mem\bin\xbox-autotest\OptiCraft.iso in xemu limited to 64 MB
# (a copy of xemu.toml with mem_limit 64, the user's config is untouched) for -Seconds, logging
# UDP 9998 into -Out, then closes ONLY the xemu it started. Run under BUILD.lock.
param([string]$Out, [int]$Seconds = 300, [string]$Mem = "64", [string]$Iso = "")
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$iso = if ($Iso) { $Iso } else { "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-mem\bin\xbox-autotest\OptiCraft.iso" }
$cfg = "$sp\xemu-mem$Mem.toml"
(Get-Content "C:\RetroXeo\emulators\xemu\xemu.toml") -replace "mem_limit = '128'", "mem_limit = '$Mem'" | Set-Content -Encoding ascii $cfg
$listener = Start-Process -FilePath python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$Out`"" -PassThru -WindowStyle Hidden
$xemu = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-config_path `"$cfg`" -dvd_path `"$iso`"" -PassThru
"xemu pid $($xemu.Id) listener pid $($listener.Id)"
Start-Sleep -Seconds $Seconds
Stop-Process -Id $xemu.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 2
Stop-Process -Id $listener.Id -Force -ErrorAction SilentlyContinue
"log lines: " + (Get-Content $Out -ErrorAction SilentlyContinue | Measure-Object -Line).Lines
