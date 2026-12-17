$l="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
while (Test-Path $l) { Start-Sleep 10 }
"claude build 200 152+164" | Out-File $l
"== 1.5.2"; & "$sp\bx.ps1" 2>&1 | Where-Object { $_ -notmatch "LNK4229" } | Select-Object -Last 6
"== 1.6.4"; & "$sp\bx164.ps1" 2>&1 | Where-Object { $_ -notmatch "LNK4229" } | Select-Object -Last 6
Remove-Item $l
