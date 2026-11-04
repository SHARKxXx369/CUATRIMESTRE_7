# Compila la variante de autoprueba y la ejecuta en Wokwi CLI.
# Requiere: Wokwi CLI instalado y la variable WOKWI_CLI_TOKEN (wokwi.com/dashboard/ci).
# Uso:  .\test\ejecutar_autoprueba.ps1
$ErrorActionPreference = "Stop"
$proyecto = Split-Path $PSScriptRoot -Parent
Set-Location $proyecto

if (-not $env:WOKWI_CLI_TOKEN) {
    $env:WOKWI_CLI_TOKEN = [Environment]::GetEnvironmentVariable("WOKWI_CLI_TOKEN", "User")
}
if (-not $env:WOKWI_CLI_TOKEN) { throw "Falta la variable WOKWI_CLI_TOKEN" }

if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    . C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1
}

idf.py -B build_autoprueba `
       -D SDKCONFIG=build_autoprueba/sdkconfig `
       -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;test/sdkconfig.autoprueba" `
       build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$log = Join-Path $proyecto "build_autoprueba\autoprueba.log"
& "$env:USERPROFILE\.wokwi\bin\wokwi-cli.exe" test `
    --diagram-file (Join-Path $proyecto "diagram.json") `
    --scenario (Join-Path $PSScriptRoot "escenario_autoprueba.yaml") `
    --timeout 600000 `
    --serial-log-file $log
$codigo = $LASTEXITCODE

Write-Host ""
Select-String -Path $log -Pattern "^AP |AUTOPRUEBA" | ForEach-Object { $_.Line }
exit $codigo
