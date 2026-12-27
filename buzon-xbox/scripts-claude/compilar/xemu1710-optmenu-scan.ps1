# optmenu-1710 (buzon 243): boots scan-<Tag>.iso (see XboxAutotest243.cpp "scan").
param([string]$Tag = "final")
$src = Get-Content "$PSScriptRoot\xemu1710-optmenu.ps1" -Raw
$src = $src -replace '(?m)^Run-Iso "\$bin\\menus.*$', '' -replace '(?m)^if \(-not \$NoReload\).*$', 'Run-Iso "$bin\scan-$Tag.iso" "$dir\log-$Tag-scan.txt" "reload done" 240 $false'
& ([scriptblock]::Create($src)) -Tag $Tag
