# Regenera la PCB v2 completa: colocación -> autoruteo -> planos GND -> DRC -> fabricación.
# Uso:  .\scripts\generar_todo.ps1      (desde 06_PCB\v2_optimizada)
# Requiere KiCad 10 y Java 21+; descarga Freerouting la primera vez.
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot -Parent)
$K = "C:\Program Files\KiCad\10.0\bin"
$fr = Join-Path $env:LOCALAPPDATA "freerouting\freerouting-2.1.0.jar"
if (-not (Test-Path $fr)) {
    New-Item -ItemType Directory -Force (Split-Path $fr) | Out-Null
    Invoke-WebRequest "https://github.com/freerouting/freerouting/releases/download/v2.1.0/freerouting-2.1.0.jar" -OutFile $fr
}

Remove-Item BancoFAM_v2.kicad_pcb, BancoFAM_v2.dsn, BancoFAM_v2.ses -ErrorAction SilentlyContinue
function Paso($nombre, [scriptblock]$accion) {
    Write-Host "== $nombre" -ForegroundColor Cyan
    & $accion
    if ($LASTEXITCODE -ne 0) { throw "Fallo el paso: $nombre" }
}

Paso "Esquematico" { & "$K\python.exe" scripts\gen_sch.py . }
Paso "Colocacion" { & "$K\python.exe" scripts\gen_pcb.py . }
Paso "Autoruteo (Freerouting)" {
    & java -jar $fr -de BancoFAM_v2.dsn -do BancoFAM_v2.ses -mp 100 -mt 8 --gui.enabled=false | Out-Null
}
Paso "Planos GND" { & "$K\python.exe" scripts\terminar_pcb.py . }
& "$K\kicad-cli.exe" pcb drc --refill-zones --schematic-parity --exit-code-violations -o drc.rpt BancoFAM_v2.kicad_pcb
if ($LASTEXITCODE -ne 0) { Write-Warning "El DRC encontro problemas, revisa drc.rpt" }
& (Join-Path $PSScriptRoot "exportar_fabricacion.ps1")
