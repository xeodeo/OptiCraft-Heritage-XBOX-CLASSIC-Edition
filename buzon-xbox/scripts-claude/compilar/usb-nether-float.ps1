# Copia newfeatures.pak (necesario para los bloques del Nether 1.16.5) y luego el ELF con verificación y expulsión.
$b = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
$dst = "E:\APPS\OptiCraft152"
while (-not (Test-Path $dst)) { Start-Sleep -Seconds 3 }
Start-Sleep -Seconds 3
Copy-Item "$b\buzon-xbox\newfeatures.pak" "$dst\newfeatures.pak" -Force
if ((Get-FileHash "$b\buzon-xbox\newfeatures.pak").Hash -ne (Get-FileHash "$dst\newfeatures.pak").Hash) { "PAK HASH DISTINTO"; exit 4 }
"pak copiado"
& "$b\scripts-claude\usb-ps2-esperar-y-subir.ps1" -Elf "$b\buzon-xbox\OptiCraft-ps2-nether1165-float-06-12.elf"
