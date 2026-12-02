@echo off
rem Deja la red del PC como estaba antes de las pruebas con ps2link (02-12-2026).
rem Quita las IP fijas 192.168.1.50 y 192.168.0.18 del cable "Ethernet"
rem y vuelve a activar la IP automatica (DHCP), que es lo que tenia el PC.
rem No toca el firewall ni el Wi-Fi.

net session >nul 2>&1
if errorlevel 1 (
    echo Pidiendo permisos de administrador...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

powershell -NoProfile -Command ^
  "Remove-NetIPAddress -InterfaceAlias Ethernet -IPAddress 192.168.1.50 -Confirm:$false -ErrorAction SilentlyContinue;" ^
  "Remove-NetIPAddress -InterfaceAlias Ethernet -IPAddress 192.168.0.18 -Confirm:$false -ErrorAction SilentlyContinue;" ^
  "Set-NetIPInterface -InterfaceAlias Ethernet -Dhcp Enabled;" ^
  "Set-DnsClientServerAddress -InterfaceAlias Ethernet -ResetServerAddresses"
ipconfig /renew Ethernet >nul 2>&1

echo.
echo Red restaurada. IP actual del cable:
powershell -NoProfile -Command "Get-NetIPAddress -InterfaceAlias Ethernet -AddressFamily IPv4 | Format-Table IPAddress,PrefixOrigin -AutoSize"
pause
