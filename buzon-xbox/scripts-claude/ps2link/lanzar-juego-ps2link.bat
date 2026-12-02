@echo off
rem Manda OptiCraft.elf a la PS2 que tiene ps2link abierto (en "ready").
rem El juego lee data\ desde esta carpeta del PC (host:) y su salida sale aqui.
rem Antes: red-PONER-ps2link.bat. Despues: red-QUITAR-ps2link.bat.
set PS2IP=192.168.1.10
set TOOLS=%~dp0..\..\..\ps2-tools\ps2client\bin
cd /d "%~dp0..\..\..\wt-152-ps2\bin\ps2\usb\MCBETA"
"%TOOLS%\ps2client.exe" -h %PS2IP% execee host:OptiCraft.elf
pause
