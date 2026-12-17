$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"
& $c --build --preset ps2-release -- -k 0 *> "$sp\ps2.log"
"ps2 exit $LASTEXITCODE"
Select-String -Path "$sp\ps2.log" -Pattern "error:|FAILED|undefined reference" | Select-Object -First 30 | ForEach-Object { $_.Line }
