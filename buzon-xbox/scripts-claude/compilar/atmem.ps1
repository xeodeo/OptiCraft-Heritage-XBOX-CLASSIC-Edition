# mem-1710 (buzon 250): autotest (XBOX_AUTOPILOT, log to 9998, never deployed) build of one of my
# worktrees, gen or cycle mode, stopped after -Seconds (ninja resumes next batch). Run under BUILD.lock.
param([string]$Tree, [string]$Data, [string]$Label, [string]$Preset = "xbox-release-exp", [string]$Mode = "gen",
      [string]$Seeds = "1 12345", [string]$Regions = "", [int]$Cycles = 2, [int]$WorldSeconds = 40, [int]$Seconds = 260, [string]$Touch = "", [string]$TitleId = "0xFFFF4F43")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\$Tree"
Set-Location $root
. "$sp\depsfix.ps1"
$bd= if ($Preset -eq "xbox-release") { "build\xbox-autotest-normal" } else { "build\xbox-autotest" }
$tag="at-$Tree-$Preset"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  & $c --preset $Preset -B $bd "-DXBOX_AUTOPILOT=ON" "-DXBOX_DEPLOY_DIR=" "-DXBOX_DATA_DIR=$Data" "-DXBOX_NETLOG_HOST=192.168.0.18" "-DXBOX_NETLOG_PORT=9998" "-DMC_LOG_LEVEL=2" "-DXBOX_TITLE_ID=$TitleId" "-DXBOX_VERSION_LABEL=$Label" *> "$sp\$tag-conf.log"
  "configure exit $LASTEXITCODE"
}
$iso="$root\bin\xbox-autotest\iso"
New-Item -ItemType Directory -Force $iso | Out-Null
Remove-Item "$iso\autocycle.txt","$iso\autogen.txt","$iso\gentest.txt","$iso\autoconnect.txt","$iso\bench.txt","$iso\barco.txt","$iso\autopilot.txt","$iso\autochest.txt","$iso\autowalk.txt" -ErrorAction SilentlyContinue
if ($Mode -eq "cycle") { "$Cycles $WorldSeconds" | Set-Content -Encoding ascii "$iso\autocycle.txt" }
elseif ($Mode -eq "gen") {
  $Seeds | Set-Content -Encoding ascii "$iso\autogen.txt"
  ($Regions -split '\|') | Set-Content -Encoding ascii "$iso\gentest.txt"
}
# -Touch "a.txt b.txt=3 600 200": extra D:\ files for the test, "name=content" (default 1).
foreach ($t in ($Touch -split ',' | Where-Object { $_ })) { $kv = $t -split '=',2; $v = if ($kv.Count -gt 1) { $kv[1] } else { "1" }; $v | Set-Content -Encoding ascii "$iso\$($kv[0])" }
if (Test-Path "$root\bin\xbox-autotest\OptiCraft.exe") { Remove-Item "$root\bin\xbox-autotest\OptiCraft.exe" -Force }
Set-DepsCodepage (Join-Path $root $bd)
$p = Start-Process -FilePath $c -ArgumentList "--build `"$bd`" -- -k 0" -RedirectStandardOutput "$sp\$tag.log" -RedirectStandardError "$sp\$tag.err" -PassThru -WindowStyle Hidden
$null = $p.Handle  # without this ExitCode stays empty (PowerShell quirk)
if (-not $p.WaitForExit($Seconds * 1000)) {
  & taskkill /T /F /PID $p.Id | Out-Null
  "stopped after $Seconds s (resume next batch)"
} else { $p.WaitForExit(); "build exit $($p.ExitCode)" }
Select-String -Path "$sp\$tag.log" -Pattern "error C|error LNK|FAILED:|fatal error" | Select-Object -First 15 | ForEach-Object { $_.Line }
(Get-Content "$sp\$tag.log" -Tail 1)
