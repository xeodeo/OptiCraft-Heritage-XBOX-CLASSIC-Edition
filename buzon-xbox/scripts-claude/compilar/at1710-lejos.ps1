# lejos-1710 (buzon 262): autotest build of wt-1710-lejos (XBOX_AUTOPILOT, log to 9998, never deployed). Under BUILD.lock.
param([string]$Part = "1")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-lejos"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-1710/build/port1710-data"
$bd="build\xbox-autotest"
if (-not (Test-Path "$bd\build.ninja")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\at1710lejos-conf.log"
  "configure exit $LASTEXITCODE"
}
New-Item -ItemType Directory -Force "$root\bin\xbox-autotest\iso" | Out-Null
$Part | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\t263.txt"
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at1710lejos.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at1710lejos.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 30 | ForEach-Object { $_.Line }
Get-ChildItem "$root\bin\xbox-autotest" | Select-Object Name,Length,LastWriteTime
