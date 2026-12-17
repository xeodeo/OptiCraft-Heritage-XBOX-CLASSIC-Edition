# Test build (XBOX_AUTOPILOT, never deployed) for buzon 209, built under BUILD.lock. The lock
# stays while xemu tests run; release it with -Release.
param([string]$Connect = "10.0.2.2 25574 78", [switch]$NoLock)
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164"
$L = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
if (-not $NoLock) {
  while (Test-Path $L) { Start-Sleep 30 }
  "subagente-209 hud test-build+xemu $(Get-Date -Format HH:mm)" | Set-Content $L
}
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
$bd="build\xbox-test208"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_BIN_SUBDIR=xbox-test208" "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" *> "$sp\t208-conf.log"
  "configure exit $LASTEXITCODE"
}
New-Item -ItemType Directory -Force "$root\bin\xbox-autotest\iso" | Out-Null
if ($Connect) { $Connect | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\autoconnect.txt" } else { Remove-Item "$root\bin\xbox-autotest\iso\autoconnect.txt" -ErrorAction SilentlyContinue }
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\t209.log"
"test build exit $LASTEXITCODE"
Select-String -Path "$sp\t209.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
Get-ChildItem "$root\bin\xbox-autotest" | Select-Object Name,Length,LastWriteTime
