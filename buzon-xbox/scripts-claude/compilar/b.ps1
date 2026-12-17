param([string]$which = "both")
Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"
$env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
$c="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$sp="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\scripts-claude\compilar"
$jobs = @()
if ($which -ne "xbox") { $jobs += Start-Job { param($c,$sp) Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"; & $c --build --preset ps2-release -- -k 0 *> "$sp\ps2.log"; "PS2 exit $LASTEXITCODE" } -ArgumentList $c,$sp }
if ($which -ne "ps2") { $jobs += Start-Job { param($c,$sp) $env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"; Set-Location "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"; & $c --build --preset xbox-release -- -k 0 *> "$sp\xbox.log"; "XBOX exit $LASTEXITCODE" } -ArgumentList $c,$sp }
$jobs | Wait-Job | Receive-Job
if ($which -ne "xbox") { Select-String -Path "$sp\ps2.log" -Pattern ": error|undefined reference|FAILED" | Select-Object -First 30 | ForEach-Object { $_.Line } }
if ($which -ne "ps2") { Select-String -Path "$sp\xbox.log" -Pattern "error C|error LNK|FAILED|fatal error" | Select-Object -First 30 | ForEach-Object { $_.Line } }
