# render-1710 (buzon 240): boots wt-1710-render\bin\xbox-autotest\OptiCraft.iso in xemu (log UDP 9998
# into -Out) and leaves it open; writes the pid to xemu1710render.pid so cap208.ps1 can shoot ONLY
# this window. Close it with Stop-Process on that pid. Run under BUILD.lock.
param([string]$Out)
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-render\bin\xbox-autotest\OptiCraft.iso"
$listener = Start-Process -FilePath python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$Out`"" -PassThru -WindowStyle Hidden
$xemu = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`"" -PassThru
"$($xemu.Id) $($listener.Id)" | Set-Content -Encoding ascii "$sp\xemu1710render.pid"
"xemu pid $($xemu.Id) listener pid $($listener.Id)"
