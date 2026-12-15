@echo off
rem Arranca servidor-1.5.2 con -Xmx1G (puerto 25570, RCON en 127.0.0.1:25579)
cd /d "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\servidor-1.5.2"
"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\servidor-1.2.5\jre8\bin\java.exe" -Xms512M -Xmx1G -jar "minecraft_server.1.5.2.jar" nogui
pause
