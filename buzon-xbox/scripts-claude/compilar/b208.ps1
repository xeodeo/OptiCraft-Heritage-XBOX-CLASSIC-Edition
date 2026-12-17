$L = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock"
while (Test-Path $L) { Start-Sleep 30 }
"subagente-208 red78 build $(Get-Date -Format HH:mm)" | Set-Content $L
try { & powershell -NoProfile -File "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar\bx164.ps1" }
finally { Remove-Item $L -ErrorAction SilentlyContinue }
