param([string[]]$Presets = @("xbox-release-exp","xbox-release"), [string]$Native = "ON")
$Presets = @($Presets | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710-net"
. "$sp\depsfix.ps1"
# 1.7.10 data dir: the 1.6.4 one with the 1.7.10 jar art (wt-1710/scripts/port1710/build_data_1710.py).
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-1710/build/port1710-data"
foreach ($p in $Presets) {
  $cache = "build\$p\CMakeCache.txt"
  if (-not (Test-Path $cache) -or -not (Select-String -Path $cache -SimpleMatch "XBOX_DATA_DIR:PATH=$data" -Quiet)) {
    & $c --preset $p "-DXBOX_DATA_DIR=$data" "-DXBOX_DEPLOY_DIR=" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\$p-1710net-conf.log"
    "$p configure exit $LASTEXITCODE"
  }
  # La cache guarda la opcion de la primera vez: se fija siempre (buzon 245, paso 8).
  & $c -B "build\$p" "-DOPTICRAFT_NATIVE17=$Native" *> "$sp\$p-1710net-conf.log"
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-1710net.log"
  "$p exit $LASTEXITCODE"
  Select-String -Path "$sp\$p-1710net.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
  $bin = if ($p -eq "xbox-release-exp") { "bin\xbox-exp" } else { "bin\xbox" }
  New-Item -ItemType Directory -Force "bin\paso8" | Out-Null
  Copy-Item "$bin\iso\default.xbe" "bin\paso8\$p-$Native.xbe" -Force; Copy-Item "$bin\OptiCraft.exe.map" "bin\paso8\$p-$Native.map" -Force
}
