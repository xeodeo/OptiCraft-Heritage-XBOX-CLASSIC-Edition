# receta-pak (buzon 254): autotest build of wt-1710-sinarte (XBOX_AUTOPILOT, log to port 9998, never
# deployed). No game data is staged: 254-pruebas/prueba1b.py adds the assets.pak under test. Run under BUILD.lock.
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-sinarte"
Set-Location $root
. "$sp\depsfix.ps1"
$bd="build\xbox-autotest"
if (-not (Test-Path "$bd\build.ninja")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\at1710sa-conf.log"
  "configure exit $LASTEXITCODE"
}
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at1710sa.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at1710sa.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 40 | ForEach-Object { $_.Line }
