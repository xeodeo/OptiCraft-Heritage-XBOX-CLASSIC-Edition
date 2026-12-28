# mem-1710 (buzon 247): autotest build of wt-164-mem (XBOX_AUTOPILOT, MC_LOG_LEVEL=2, log to port 9998,
# never deployed). -Mode cycle: D:\autocycle.txt (create/quit worlds); -Mode gen: D:\autogen.txt + D:\gentest.txt
# (terrain fingerprints in the three dimensions). Run under BUILD.lock.
param([string]$Mode = "cycle", [int]$Cycles = 5, [int]$WorldSeconds = 60, [string]$Seeds = "1 20261008 -4172144997902289642", [string]$Regions = "0 S S 8|0 20 -30 8|0 -40 10 8|-1 30 30 6|1 -8 -3 5", [string]$Preset = "xbox-release-exp")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-mem"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
# -Preset xbox-release: the normal build with the same autopilot (own build dir, same bin\xbox-autotest).
$bd= if ($Preset -eq "xbox-release") { "build\xbox-autotest-normal" } else { "build\xbox-autotest" }
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset $Preset -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=2" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" *> "$sp\at164mem-conf.log"
  "configure exit $LASTEXITCODE"
}
$iso="$root\bin\xbox-autotest\iso"
New-Item -ItemType Directory -Force $iso | Out-Null
Remove-Item "$iso\autocycle.txt","$iso\autogen.txt","$iso\gentest.txt","$iso\autoconnect.txt","$iso\bench.txt","$iso\barco.txt" -ErrorAction SilentlyContinue
if ($Mode -eq "cycle") { "$Cycles $WorldSeconds" | Set-Content -Encoding ascii "$iso\autocycle.txt" }
elseif ($Mode -eq "gen") {
  $Seeds | Set-Content -Encoding ascii "$iso\autogen.txt"
  ($Regions -split '\|') | Set-Content -Encoding ascii "$iso\gentest.txt"
}
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at164mem.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at164mem.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
