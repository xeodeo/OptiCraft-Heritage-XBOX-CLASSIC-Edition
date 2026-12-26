# Buzon 235 (nether/autosave/hud): copy of bx164.ps1 for wt-164-opt (branch port164-opt). Data from wt-164.
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-opt"
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
foreach ($p in @("xbox-release-exp","xbox-release")) {
  if (-not (Test-Path "build\$p\CMakeCache.txt")) {
    & $c --preset $p "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" *> "$sp\$p-164opt-conf.log"
    "$p configure exit $LASTEXITCODE"
  }
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-164opt.log"
  "$p exit $LASTEXITCODE"
  Select-String -Path "$sp\$p-164opt.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
}
