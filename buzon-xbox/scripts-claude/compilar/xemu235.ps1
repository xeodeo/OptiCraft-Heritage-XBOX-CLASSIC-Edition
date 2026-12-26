# Buzon 235: boots wt-164-opt\bin\xbox-autotest\OptiCraft.iso in xemu for -Seconds, logging UDP 9996
# into -Out, then closes ONLY the xemu it started. Run under BUILD.lock.
param([string]$Out, [int]$Seconds = 230, [string]$IsoName = "OptiCraft.iso")
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-opt\bin\xbox-autotest\$IsoName"
$listener = Start-Process -FilePath python -ArgumentList "-u `"$sp\escuchar235.py`" 9996 `"$Out`"" -PassThru -WindowStyle Hidden
$xemu = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`"" -PassThru
"xemu pid $($xemu.Id) listener pid $($listener.Id)"
Start-Sleep -Seconds $Seconds
Stop-Process -Id $xemu.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 2
Stop-Process -Id $listener.Id -Force -ErrorAction SilentlyContinue
"log lines: " + (Get-Content $Out -ErrorAction SilentlyContinue | Measure-Object -Line).Lines
