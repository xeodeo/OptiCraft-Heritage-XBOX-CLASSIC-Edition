param([string[]]$Presets = @("xbox-release-exp","xbox-release"))
$Presets = @($Presets | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-mem"
. "$sp\depsfix.ps1"
# 1.6.4 data dir: read from wt-164 (not modified).
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
foreach ($p in $Presets) {
  $cache = "build\$p\CMakeCache.txt"
  if (-not (Test-Path $cache) -or -not (Select-String -Path $cache -SimpleMatch "XBOX_DATA_DIR:PATH=$data" -Quiet)) {
    & $c --preset $p "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" *> "$sp\$p-164mem-conf.log"
    "$p configure exit $LASTEXITCODE"
  }
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-164mem.log"
  "$p exit $LASTEXITCODE"
  Select-String -Path "$sp\$p-164mem.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
}
