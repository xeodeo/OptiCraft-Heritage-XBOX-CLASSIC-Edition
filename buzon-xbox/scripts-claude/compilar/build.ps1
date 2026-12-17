$L = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
$S = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
while (Test-Path $L) { Start-Sleep -Seconds 30 }
Set-Content -Path $L -Value "claude nether1165 paso2 build" -Encoding utf8
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"
$C = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $C --build --preset ps2-release *> "$S\ps2.log"
$r1 = $LASTEXITCODE
& $C --build --preset xbox-release *> "$S\xbox.log"
$r2 = $LASTEXITCODE
Remove-Item $L -Force
"ps2 rc=$r1 xbox rc=$r2" | Out-File "$S\rc.txt" -Encoding utf8
"ps2 rc=$r1 xbox rc=$r2"
