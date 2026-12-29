# Public builds (no log at all, no PC address) of one version. usage: bxpub.ps1 <worktree> <label> <title id> <data dir>
param([string]$Tree, [string]$Label, [string]$Title, [string]$Data, [string[]]$Presets = @("xbox-public","xbox-public-exp"))
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\$Tree"
. "$sp\depsfix.ps1"
foreach ($p in $Presets) {
  # Always configured: an old cache could still hold a test value.
  & $c --preset $p "-DXBOX_DATA_DIR=$Data" "-DXBOX_NETLOG_HOST=" "-DMC_LOG_LEVEL=0" "-DXBOX_AUTOPILOT=OFF" "-DXBOX_TITLE_ID=$Title" "-DXBOX_VERSION_LABEL=$Label" *> "$sp\$p-$Label-conf.log"
  "$p $Label configure exit $LASTEXITCODE"
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-$Label.log"
  "$p $Label exit $LASTEXITCODE"
  Select-String -Path "$sp\$p-$Label.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 10 | ForEach-Object { $_.Line }
}
