# optgen-1710 (buzon 242): packs bin\xbox-autotest\<Tag>.xbe with a region list and a world line into
# a test ISO, boots it in xemu (copy of the user's xemu.toml, the original is untouched), logs UDP
# 9998 into -Out until "[gentest] done" or -Seconds, then closes ONLY the xemu it started.
# Run under BUILD.lock.
param([string]$Tag, [string]$World, [string]$Regions, [string]$Out, [int]$Seconds = 900, [string]$Dump = "")
$sp = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$bin = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-optgen\bin\xbox-autotest"
$iso = "$bin\gentest.iso"
Copy-Item "$bin\$Tag.xbe" "$bin\iso\default.xbe" -Force
Remove-Item "$bin\iso\OptiCraft_720p.xbe","$bin\iso\default_720p.xbe" -ErrorAction SilentlyContinue
Copy-Item $Regions "$bin\iso\gentest.txt" -Force
Remove-Item "$bin\iso\gendump.txt" -ErrorAction SilentlyContinue
if ($Dump) { Copy-Item $Dump "$bin\iso\gendump.txt" -Force }
$World | Set-Content -Encoding ascii "$bin\iso\autoworld.txt"
Remove-Item $iso -ErrorAction SilentlyContinue
& "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xbox-tools\artifacts\extract-xiso.exe" -c "$bin\iso" $iso | Select-Object -Last 1
$cfg = "$sp\xemu-optgen.toml"
Copy-Item "C:\RetroXeo\emulators\xemu\xemu.toml" $cfg -Force
Remove-Item $Out -ErrorAction SilentlyContinue
$listener = Start-Process -FilePath python -ArgumentList "-u `"$sp\escuchar235.py`" 9998 `"$Out`"" -PassThru -WindowStyle Hidden
$xemu = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-config_path `"$cfg`" -dvd_path `"$iso`"" -PassThru
"xemu pid $($xemu.Id) listener pid $($listener.Id)"
$t = 0
while ($t -lt $Seconds -and -not $xemu.HasExited) {
  Start-Sleep -Seconds 5; $t += 5
  if ((Test-Path $Out) -and (Select-String -Path $Out -SimpleMatch "[gentest] done" -Quiet)) { break }
}
Start-Sleep -Seconds 3
Stop-Process -Id $xemu.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 2
Stop-Process -Id $listener.Id -Force -ErrorAction SilentlyContinue
"after $t s, log lines: " + (Get-Content $Out -ErrorAction SilentlyContinue | Measure-Object -Line).Lines
