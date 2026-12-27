# mem-1710 (buzon 239): autotest build of wt-1710 (XBOX_AUTOPILOT, MC_LOG_LEVEL=2 so the
# world-load stages log free memory, log to port 9998, never deployed). D:\autocycle.txt makes
# it create a world, quit after N s and create the next. Run under BUILD.lock.
param([int]$Cycles = 3, [int]$WorldSeconds = 60)
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-1710/build/port1710-data"
$bd="build\xbox-autotest"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=2" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\at1710tex-conf.log"
  "configure exit $LASTEXITCODE"
}
New-Item -ItemType Directory -Force "$root\bin\xbox-autotest\iso" | Out-Null
"$Cycles $WorldSeconds" | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\autocycle.txt"
Remove-Item "$root\bin\xbox-autotest\iso\autoworld.txt","$root\bin\xbox-autotest\iso\postfxcycle.txt","$root\bin\xbox-autotest\iso\perfab.txt","$root\bin\xbox-autotest\iso\pots.txt" -ErrorAction SilentlyContinue
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at1710tex.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at1710tex.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 40 | ForEach-Object { $_.Line }
Get-ChildItem "$root\bin\xbox-autotest" | Select-Object Name,Length,LastWriteTime
