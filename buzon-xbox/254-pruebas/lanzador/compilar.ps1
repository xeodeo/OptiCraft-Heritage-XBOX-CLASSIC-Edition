# Compiles the launcher in wt-wifi. Run under BUILD.lock (turno.sh). -Prueba: XBOX_LAUNCHER_TEST build.
param([switch]$Prueba,[switch]$Limpio)
$top = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
$cm = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$env:XBOX_XDK_ROOT = "$top\xdk\5849\sdk\XDK\xbox"
$env:XBOX_MSVC_ROOT = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
$env:XBOX_WINSDK_ROOT = "C:\Program Files (x86)\Windows Kits\10"
Set-Location "$top\wt-wifi"
$n = if ($Prueba) { "xbox-launcher-test" } else { "xbox-launcher" }
$t = if ($Prueba) { "ON" } else { "OFF" }
& $cm --preset xbox-launcher -B "build/$n" "-DXBOX_BIN_SUBDIR=$n" "-DXBOX_LAUNCHER_TEST=$t" "-DXBOX_XDK_ROOT=$top\xdk\5849\sdk\XDK\xbox" 2>&1 | Select-Object -Last 1
$b = @("--build","build/$n"); if ($Limpio) { $b += "--clean-first" }
& $cm @b 2>&1 | Select-String -Pattern "error C|error LNK|fatal|warning C4|FAILED"
"exit $LASTEXITCODE"
Get-Item "bin\$n\iso\default.xbe" | ForEach-Object { "$($_.FullName) $($_.Length) $($_.LastWriteTime)" }
