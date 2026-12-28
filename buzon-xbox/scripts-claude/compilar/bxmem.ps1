# mem-1710 (buzon 250): builds one preset of one of my worktrees for at most -Seconds, then stops
# the whole build tree (ninja resumes where it stopped next time). Run under BUILD.lock.
param([string]$Tree, [string]$Preset = "xbox-release-exp", [string]$Data, [string]$Label, [int]$Seconds = 260, [string]$Extra = "")
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$root="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\$Tree"
Set-Location $root
. "$sp\depsfix.ps1"
$bd = "build\$Preset"
$tag = "$Tree-$Preset"
if (-not (Test-Path "$bd\CMakeCache.txt")) {
  $args0 = @("--preset", $Preset, "-DXBOX_DATA_DIR=$Data", "-DXBOX_NETLOG_HOST=192.168.0.18", "-DMC_LOG_LEVEL=1", "-DXBOX_TITLE_ID=0xFFFF4F43", "-DXBOX_VERSION_LABEL=$Label")
  if ($Extra) { $args0 += ($Extra -split ' ') }
  & $c @args0 *> "$sp\$tag-conf.log"
  "configure exit $LASTEXITCODE"
}
Set-DepsCodepage (Join-Path $root $bd)
$p = Start-Process -FilePath $c -ArgumentList "--build `"$bd`" -- -k 0" -RedirectStandardOutput "$sp\$tag.log" -RedirectStandardError "$sp\$tag.err" -PassThru -WindowStyle Hidden
$null = $p.Handle  # without this ExitCode stays empty (PowerShell quirk)
if (-not $p.WaitForExit($Seconds * 1000)) {
  & taskkill /T /F /PID $p.Id | Out-Null
  "stopped after $Seconds s (resume next batch)"
} else { $p.WaitForExit(); "build exit $($p.ExitCode)" }
Select-String -Path "$sp\$tag.log" -Pattern "error C|error LNK|FAILED:|fatal error" | Select-Object -First 15 | ForEach-Object { $_.Line }
(Get-Content "$sp\$tag.log" -Tail 1)
