# Exporta todo lo necesario para fabricar y documentar la PCB v2.
# Uso:  .\scripts\exportar_fabricacion.ps1      (desde 06_PCB\v2_optimizada)
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot -Parent)
$cli = "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
$pcb = "BancoFAM_v2.kicad_pcb"
$sch = "BancoFAM_v2.kicad_sch"

$fab = "fabricacion"
Remove-Item $fab -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$fab\gerbers", "$fab\ensamble", "$fab\docs" | Out-Null

# Gerbers + taladros (formato aceptado por JLCPCB / PCBWay)
& $cli pcb export gerbers --layers "F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts" `
    --subtract-soldermask --use-drill-file-origin -o "$fab\gerbers" $pcb | Out-Null
& $cli pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 `
    -o "$fab\gerbers\" $pcb | Out-Null
Compress-Archive -Path "$fab\gerbers\*" -DestinationPath "$fab\BancoFAM_v2_gerbers.zip" -Force

# Lista de materiales y posiciones
& $cli sch export bom --fields "Reference,Value,Footprint,`${QUANTITY}" --labels "Referencia,Valor,Huella,Cantidad" `
    --group-by "Value,Footprint" --exclude-dnp -o "$fab\ensamble\BOM.csv" $sch | Out-Null
& $cli pcb export pos --format csv --units mm --side both -o "$fab\ensamble\posiciones.csv" $pcb | Out-Null

# Documentación: esquemático, placa por capas, modelo 3D e imágenes
& $cli sch export pdf -o "$fab\docs\Esquematico_BancoFAM_v2.pdf" $sch | Out-Null
& $cli pcb export pdf --layers "F.Cu,F.Silkscreen,Edge.Cuts" --mode-single -o "$fab\docs\PCB_cara_superior.pdf" $pcb | Out-Null
& $cli pcb export pdf --layers "B.Cu,B.Silkscreen,Edge.Cuts" --mode-single --mirror -o "$fab\docs\PCB_cara_inferior.pdf" $pcb | Out-Null
& $cli pcb export step --subst-models --no-dnp -o "$fab\docs\BancoFAM_v2.step" $pcb | Out-Null
& $cli pcb render --side top --quality high --width 1800 --height 1200 -o "$fab\docs\render_superior.png" $pcb | Out-Null
& $cli pcb render --side bottom --quality high --width 1800 --height 1200 -o "$fab\docs\render_inferior.png" $pcb | Out-Null
& $cli pcb render --side top --rotate "-35,0,25" --zoom 0.9 --quality high --width 1800 --height 1200 -o "$fab\docs\render_3d.png" $pcb | Out-Null
Write-Host "Archivos de fabricacion en $fab" -ForegroundColor Green

# BOM y CPL en el formato de JLCPCB (solo se usan si se pide ensamble)
& "C:\Program Files\KiCad\10.0\bin\python.exe" scripts\exportar_jlc.py "$fab\ensamble" | Out-Null
