# Compila la variante para el simulador Wokwi en build_wokwi/ (no toca build/).
# Uso: en una terminal de VS Code ejecutar  .\compilar_wokwi.ps1
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    . C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1
}

python ..\..\05_codigo_fuente_y_pruebas\build.py
idf.py -B build_wokwi `
       -D SDKCONFIG=build_wokwi/sdkconfig `
       -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.wokwi" `
       build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "Listo. En VS Code abre esta carpeta y usa F1 -> 'Wokwi: Start Simulator'." -ForegroundColor Green
Write-Host "La pagina queda en http://localhost:8180" -ForegroundColor Green
