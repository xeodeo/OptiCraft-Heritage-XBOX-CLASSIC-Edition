# Buzon 234 (push buffer + XADPCM): test build with XBOX_AUTOPILOT in wt-164-pbxa, never deployed.
# Run it only while holding BUILD.lock (bench234.sh does that). Log to UDP 9997 (9998 is the 1.7.10 agents').
param([string]$Root = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-pbxa")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location $Root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
$bd="build\xbox-bench"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9997" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" "-DXBOX_ASSETS_PAK=$($Root -replace '\\','/')/build/pak/assets.pak" *> "$sp\bench234-conf.log"
  "configure exit $LASTEXITCODE"
}
Set-DepsCodepage (Join-Path $Root $bd)
& $c --build $bd -- -k 0 *> "$sp\bench234.log"
"bench build exit $LASTEXITCODE"
Select-String -Path "$sp\bench234.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
Get-ChildItem "$Root\bin\xbox-autotest" -ErrorAction SilentlyContinue | Select-Object Name,Length,LastWriteTime
