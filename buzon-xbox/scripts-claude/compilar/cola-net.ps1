# net-1710 (buzon 245): espera el candado y compila autotest + exp + normal en un solo turno.
$sp = $PSScriptRoot; $L = "$sp\..\..\BUILD.lock"
while (Test-Path $L) { Start-Sleep 30 }
"net-1710: autotest+exp+normal $(Get-Date -Format HH:mm)" | Set-Content $L
try { & "$sp\at1710-net.ps1"; & "$sp\bx1710-net.ps1" } finally { Remove-Item $L -ErrorAction SilentlyContinue; "candado libre $(Get-Date -Format HH:mm)" }
