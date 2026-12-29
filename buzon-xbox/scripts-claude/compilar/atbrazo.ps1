# render-1710 (buzon 256): autotest build (XBOX_AUTOPILOT, log to 9998, never deployed) of wt-125-brazo
# with the skin-selector scenario (D:\autoskin.txt + D:\skins), stopped after -Seconds (ninja resumes
# next batch). Run under BUILD.lock.
param([int]$Seconds = 300, [string]$Skin = "4 45 custom_brazoA")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-125-brazo"
$Data="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\OptiCraftHeritageEdition\data"
Set-Location $root
. "$sp\depsfix.ps1"
$bd="build\xbox-autotest"
$tag="at-wt-125-brazo"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$Data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=2" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.2.5" *> "$sp\$tag-conf.log"
  "configure exit $LASTEXITCODE"
}
$iso="$root\bin\xbox-autotest\iso"
New-Item -ItemType Directory -Force "$iso\skins" | Out-Null
$Skin | Set-Content -Encoding ascii "$iso\autoskin.txt"
$src="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\contexto-respaldo\buzon-xbox\245-pruebas\arbol7\resources\skins"
$names=@("brazoA","brazoB","brazoC")
$files=Get-ChildItem $src -Filter *.png | Select-Object -First 3
for ($i=0; $i -lt 3; $i++) {
  Copy-Item $files[$i].FullName "$iso\skins\$($names[$i]).png" -Force
  Copy-Item $files[$i].FullName "$iso\skins\$($names[$i])_64.png" -Force
}
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
$p = Start-Process -FilePath $c -ArgumentList "--build `"$bd`" -- -k 0" -RedirectStandardOutput "$sp\$tag.log" -RedirectStandardError "$sp\$tag.err" -PassThru -WindowStyle Hidden
$null = $p.Handle
if (-not $p.WaitForExit($Seconds * 1000)) {
  & taskkill /T /F /PID $p.Id | Out-Null
  "stopped after $Seconds s (resume next batch)"
} else { $p.WaitForExit(); "build exit $($p.ExitCode)" }
Select-String -Path "$sp\$tag.log" -Pattern "error C|error LNK|FAILED:|fatal error" | Select-Object -First 15 | ForEach-Object { $_.Line }
(Get-Content "$sp\$tag.log" -Tail 1)
