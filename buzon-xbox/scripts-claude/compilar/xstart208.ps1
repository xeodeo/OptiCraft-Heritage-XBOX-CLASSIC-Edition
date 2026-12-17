$iso = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164\bin\xbox-autotest\OptiCraft.iso"
$p = Start-Process -FilePath "C:\RetroXeo\emulators\xemu\xemu.exe" -ArgumentList "-dvd_path `"$iso`" -gdb tcp:127.0.0.1:1235" -PassThru
$p.Id | Set-Content "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar\xemu208.pid"
"xemu pid $($p.Id)"
