@echo off
rem Arranca servidor-1.20.1 con -Xmx1G (RCON en 127.0.0.1:25577)
cd /d "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\servidor-1.20.1"
"C:\Program Files\Eclipse Adoptium\jdk-25.0.5.8-hotspot\bin\java.exe" -Xms512M -Xmx1G -jar "server.jar" nogui
pause
