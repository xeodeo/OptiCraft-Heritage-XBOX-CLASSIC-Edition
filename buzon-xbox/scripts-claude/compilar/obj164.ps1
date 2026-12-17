$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$l="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
while (Test-Path $l) { Start-Sleep 10 }
"claude obj 1.6.4" | Out-File $l
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164"
. "$sp\depsfix.ps1"
Set-DepsCodepage (Join-Path (Get-Location) "build\xbox-release")
& $c --build --preset xbox-release --target "CMakeFiles/OptiCraft.dir/src/net/minecraft/src/commands/ServerCommandManager.cpp.obj" *> "$sp\obj164.log"
"exit $LASTEXITCODE"
Remove-Item $l
Select-String -Path "$sp\obj164.log" -Pattern "error|warning C" | Select-Object -First 25 | ForEach-Object { $_.Line }
