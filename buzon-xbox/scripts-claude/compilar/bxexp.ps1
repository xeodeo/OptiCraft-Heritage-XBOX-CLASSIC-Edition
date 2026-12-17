$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-xbox-igualada"
& $c --build --preset xbox-release-exp -- -k 0 *> "$sp\exp.log"
"exp exit $LASTEXITCODE"
Select-String -Path "$sp\exp.log" -Pattern "error C|error LNK|fatal error" | Select-Object -First 10 | ForEach-Object { $_.Line }
