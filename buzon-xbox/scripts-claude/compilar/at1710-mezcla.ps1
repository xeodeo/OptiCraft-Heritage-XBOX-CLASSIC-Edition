# optgen-1710 (buzon 242): autotest build of wt-1710 (XBOX_AUTOPILOT, MC_LOG_LEVEL=2 so the
# region test files (D:\gentest.txt, D:\autoworld.txt) are written by xemu1710-optgen.ps1.
# The finished XBE is kept as bin\xbox-autotest\<Tag>.xbe. Run under BUILD.lock.
param([string]$Tag = "base")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-1710/build/port1710-data"
$bd="build\xbox-autotest"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset xbox-release-exp -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=2" "-DXBOX_TITLE_ID=0xFFFF4F47" "-DXBOX_VERSION_LABEL=1.7.10" *> "$sp\at1710merge-conf.log"
  "configure exit $LASTEXITCODE"
}
New-Item -ItemType Directory -Force "$root\bin\xbox-autotest\iso" | Out-Null
"ab" | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\shaderab.txt"; "20261008 1" | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\autoworld.txt"; Remove-Item "$root\bin\xbox-autotest\iso\gentest.txt" -ErrorAction SilentlyContinue
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at1710merge.log"
"autotest build exit $LASTEXITCODE"
Select-String -Path "$sp\at1710merge.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 40 | ForEach-Object { $_.Line }
Get-ChildItem "$root\bin\xbox-autotest" | Select-Object Name,Length,LastWriteTime

if ($LASTEXITCODE -eq 0) { Copy-Item "$root\bin\xbox-autotest\iso\default.xbe" "$root\bin\xbox-autotest\$Tag.xbe" -Force }

