# optmenu-1710 (buzon 243): autotest build of wt-1710-optmenu (XBOX_AUTOPILOT, log to port 9998, never
# deployed). D:\menu243.txt drives src/xbox/system/XboxAutotest243.cpp; a second ISO holds "reload"
# for the power-cut check. -Tag keeps copies of both ISOs (before / after). Run under BUILD.lock.
param([string]$Tag = "normal")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-optmenu"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-1710/build/port1710-data"
$bd="build\xbox-autotest-normal"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\at1710opmn-conf.log"
  "configure exit $LASTEXITCODE"
}
$bin = "$root\bin\xbox-autotest"
New-Item -ItemType Directory -Force "$bin\iso" | Out-Null
"menus" | Set-Content -Encoding ascii "$bin\iso\menu243.txt"
if (Test-Path "$bin\OptiCraft.exe") { Remove-Item "$bin\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at1710opmn.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at1710opmn.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 40 | ForEach-Object { $_.Line }
if (Test-Path "$bin\OptiCraft.exe") {
  Copy-Item "$bin\OptiCraft.iso" "$bin\menus-$Tag.iso" -Force
  "reload" | Set-Content -Encoding ascii "$bin\iso\menu243.txt"
  & "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xbox-tools\artifacts\extract-xiso.exe" -c "$bin\iso" "$bin\reload-$Tag.iso" | Select-Object -Last 1
}
Get-ChildItem $bin | Select-Object Name,Length,LastWriteTime
