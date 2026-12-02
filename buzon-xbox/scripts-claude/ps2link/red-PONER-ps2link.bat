@echo off
rem Prepara la red del PC para lanzar el juego en la PS2 real con ps2link.
rem
rem Por que: ps2link lanzado desde OPL no puede leer su IPCONFIG.DAT (OPL
rem reinicia el IOP y la USB desaparece) y arranca con la IP por defecto
rem 192.168.1.10, en otra red que el PC (192.168.0.x). Se le da al cable
rem "Ethernet" una segunda IP en esa red (192.168.1.50).
rem
rem Ojo: al poner una IP fija Windows apaga el DHCP del cable y se pierde
rem 192.168.0.18 (la del log UDP), por eso tambien se pone fija aqui.
rem Internet sigue por el Wi-Fi. Para deshacerlo: red-QUITAR-ps2link.bat
rem No toca el firewall.

net session >nul 2>&1
if errorlevel 1 (
    echo Pidiendo permisos de administrador...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

powershell -NoProfile -Command ^
  "New-NetIPAddress -InterfaceAlias Ethernet -IPAddress 192.168.0.18 -PrefixLength 24 -ErrorAction SilentlyContinue | Out-Null;" ^
  "New-NetIPAddress -InterfaceAlias Ethernet -IPAddress 192.168.1.50 -PrefixLength 24 -ErrorAction SilentlyContinue | Out-Null;" ^
  "Set-NetIPAddress -IPAddress 192.168.1.50 -SkipAsSource $false -ErrorAction SilentlyContinue"

echo.
echo Listo. IPs del cable:
powershell -NoProfile -Command "Get-NetIPAddress -InterfaceAlias Ethernet -AddressFamily IPv4 | Format-Table IPAddress,SkipAsSource -AutoSize"
echo Cuando termines las pruebas ejecuta red-QUITAR-ps2link.bat
pause
