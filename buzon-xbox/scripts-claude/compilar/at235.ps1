# Buzon 235: autotest build of wt-164-opt (XBOX_AUTOPILOT, experimental async build, log to UDP 9996,
# never deployed). D:\nether.txt makes a fresh creative NewFeatures world and travels to the Nether.
# -Normal builds the normal (non-async) preset instead. Run only while holding BUILD.lock.
param([switch]$Normal)
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164-opt"
Set-Location $root
. "$sp\depsfix.ps1"
$data="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-164/build/port164-data"
$preset = "xbox-release-exp"; $bd = "build\xbox-autotest-exp"; $tag = "exp"
if ($Normal) { $preset = "xbox-release"; $bd = "build\xbox-autotest-normal"; $tag = "normal" }
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset $preset -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9996" "-DMC_LOG_LEVEL=1" "-DXBOX_TITLE_ID=0xFFFF4F43" "-DXBOX_VERSION_LABEL=1.6.4" *> "$sp\at235-$tag-conf.log"
  "configure exit $LASTEXITCODE"
}
New-Item -ItemType Directory -Force "$root\bin\xbox-autotest\iso" | Out-Null
"235" | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\nether.txt"
Copy-Item "$sp\autopilot235.txt" "$root\bin\xbox-autotest\iso\autopilot.txt" -Force
Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe","$root\bin\xbox-autotest\OptiCraft.iso" -Force -ErrorAction SilentlyContinue
Set-DepsCodepage (Join-Path $root $bd)
& $c --build $bd -- -k 0 *> "$sp\at235-$tag.log"
"autotest $tag build exit $LASTEXITCODE"
Select-String -Path "$sp\at235-$tag.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 40 | ForEach-Object { $_.Line }
Get-ChildItem "$root\bin\xbox-autotest" | Select-Object Name,Length,LastWriteTime
# Second ISO of the same binary with D:\nether_sync.txt (worker off) for before/after runs.
$xiso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xbox-tools\artifacts\extract-xiso.exe"
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.iso") {
  "sync" | Set-Content -Encoding ascii "$root\bin\xbox-autotest\iso\nether_sync.txt"
  Remove-Item "$root\bin\xbox-autotest\OptiCraft_sync.iso" -Force -ErrorAction SilentlyContinue
  & $xiso -c "$root\bin\xbox-autotest\iso" "$root\bin\xbox-autotest\OptiCraft_sync.iso" *> $null
  Remove-Item "$root\bin\xbox-autotest\iso\nether_sync.txt" -Force
  "sync iso: " + (Test-Path "$root\bin\xbox-autotest\OptiCraft_sync.iso")
}
