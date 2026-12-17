$l="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
while (Test-Path $l) { Start-Sleep 10 }
"claude build barras 152+125" | Out-File $l
"== 1.5.2"; & "$sp\bx.ps1" 2>&1 | Select-Object -Last 12
"== 1.2.5"; & "$sp\bxopti30.ps1" 2>&1 | Select-Object -Last 12
Remove-Item $l
