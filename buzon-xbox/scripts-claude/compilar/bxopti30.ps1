$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-opti30"
. "$sp\depsfix.ps1"
foreach ($p in @("xbox-release-exp","xbox-release")) {
  Set-DepsCodepage (Join-Path (Get-Location) "build\$p")
  & $c --build --preset $p -- -k 0 *> "$sp\$p-opti30.log"
  "$p exit $LASTEXITCODE"
  Select-String -Path "$sp\$p-opti30.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 20 | ForEach-Object { $_.Line }
}
