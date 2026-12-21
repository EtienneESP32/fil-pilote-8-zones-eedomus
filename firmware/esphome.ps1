# Lance ESPHome dans Ubuntu (WSL), depuis PowerShell.
# Exemple : .\esphome.ps1 compile fil-pilote.yaml
$env:WSL_UTF8 = '1'
Push-Location $PSScriptRoot
try { & wsl.exe -d Ubuntu -- bash ./esphome.sh @args; $code = $LASTEXITCODE } finally { Pop-Location }
exit $code
