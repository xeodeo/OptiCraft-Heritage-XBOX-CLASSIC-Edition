# receta-pak (buzon 254): normal and experimental builds of wt-1710-sinarte, only to check they compile
# (no data staged, not for the console). Run under BUILD.lock.
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-sinarte"
. "$sp\depsfix.ps1"
foreach ($p in "xbox-release-exp","xbox-release") {
  if (-not (Test-Path "build\$p\build.ninja")) {
    & $c --preset $p "-DXBOX_DATA_DIR=" "-DXBOX_DEPLOY_DIR=" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\$p-1710sa-conf.log"
  }
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-1710sa.log"
  "$p exit $LASTEXITCODE"
}
